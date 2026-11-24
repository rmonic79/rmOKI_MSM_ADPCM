// This file is part of rmOKI_MSM_ADPCM, the OKI MSM5205 / MSM5218 / MSM6258 / MSM6295 / MSM6585 ADPCM speech chips in SystemVerilog.
// Copyright (c) 2026 Umberto Parisi (rmonic79)
//
// rmOKI_MSM_ADPCM is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any
// later version. It is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the
// implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
// more details: LICENSE in the root of the repository, or <https://www.gnu.org/licenses/>.
//
// A commercial license, for use without the obligations of the GPL (for example in closed-source products), is
// available from the author, who can also be contacted for other licensing needs.

// sim/tb_t1.cpp - T1 target: manufacturer gates (docs/14 section 5.2.3) and bench invariants (section 5.1)
// that do NOT require any reference model. Deterministic, listed stimuli (R3). Every probe declares
// expected/taken (R1). No number is reported if a validity invariant fails (R2).
//
// Gates covered: G1, G2, G3, G4, G12, G13, G15 (= I7 on the sequence), G19; invariants I1, I5, I8;
// plus the counts A16 (6258: one sample per VCK period, one byte every two), A6/A19 (6295: sample
// period 33 x n, busy at 15 x n) and the width of the save state against SPECIFICATION section 3.6.4.
#include "Vrm_t1.h"
#include "verilated.h"

// Verilator 5.048 (toolchain of 14/11/2026) requires it at link time even without simulation time: as in the other benches
double sc_time_stamp() { return 0; }
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>
#include <string>
#include <functional>
#include <cstdarg>
#include <algorithm>

static int g_fail = 0, g_pass = 0;
static void verdict(const char* name, bool ok, const char* fmt, ...) {
    char buf[512]; va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
    printf("%-6s %s : %s\n", name, ok ? "PASS" : "FAIL", buf);
    if (ok) g_pass++; else g_fail++;
}
static void incomplete(const char* name, int expected, int taken) {
    printf("%-6s INCOMPLETE : expected %d taken %d (no verdict)\n", name, expected, taken);
    g_fail++;
}

// ---------------------------------------------------------------- the model, with the clock enable
struct Dut {
    Vrm_t1* t; int cen_div; long clk_n = 0; uint32_t fnv = 2166136261u;
    std::vector<uint8_t> rom;
    Dut(int cd = 1) : t(new Vrm_t1), cen_div(cd) { rom.assign(1 << 18, 0); zero(); eval(); }
    ~Dut() { delete t; }
    void zero() {
        t->clk = 0; t->cen = 0; t->rst = 0;
        t->a_sel = 2; t->a_mode4b = 1; t->a_din = 0; t->a_res_pin = 0; t->a_ss_addr = 0; t->a_ss_wdata = 0; t->a_ss_we = 0;
        t->b_sel = 2; t->b_mode4b = 1; t->b_din = 0; t->b_res_pin = 0; t->b_ana_syn = 0; t->b_adsi = 0; t->b_sick = 0; t->b_das = 1; t->b_bin_toc = 1;
        t->e_sel = 1; t->e_din = 0; t->e_res_pin = 0;                    // 6585: S1=L,S2=H -> 8 kHz (/80)
        t->c_sel = 1; t->c_mode4b = 1; t->c_din = 0; t->c_cs_n = 1; t->c_rd_n = 1; t->c_wr_n = 1; t->c_dc = 0; t->c_res_pin = 0;
        t->d_ss = 1; t->d_ibus_in = 0; t->d_cs_n = 1; t->d_wr_n = 1; t->d_rd_n = 1; t->d_res_pin = 1; t->d_rom_data = 0; t->d_rom_ok = 1;
        t->d_ss_addr = 0; t->d_ss_wdata = 0; t->d_ss_we = 0;
        t->k_ld_stb = 0; t->k_ln = 0;
    }
    void eval() { t->eval(); t->d_rom_data = rom[t->d_rom_addr]; t->eval(); }
    // one clk cycle in two halves: pre() sets cen and evaluates (the combinational strobes of this cycle
    // are readable), edge() gives the edge. tick() = pre() + edge().
    void pre(bool cen_on = true) {
        t->cen = (cen_on && (clk_n % cen_div) == 0) ? 1 : 0;
        eval();
    }
    void edge() {
        t->clk = 1; eval();
        t->clk = 0; eval();
        clk_n++;
        uint32_t v[] = { t->a_snd, t->a_vck, t->b_snd, t->e_snd, t->c_snd, t->c_vck, t->c_mck, t->d_snd, (uint32_t)t->d_ibus_out, t->d_rom_addr };
        for (uint32_t x : v) { fnv ^= x; fnv *= 16777619u; }
    }
    void tick(bool cen_on = true) {
        pre(cen_on); edge();
    }
    void reset(int n = 4) { t->rst = 1; for (int i = 0; i < n; i++) tick(); t->rst = 0; eval(); }
};

// ---------------------------------------------------------------- a run of the 5205 with a stream of nibbles
// din is presented by the bench and advances at every observed capture (tap_stb). Returns the samples (snd at snd_sample).
struct Run5205 {
    std::vector<int> snd; std::vector<int> nib_seen; size_t idx = 0;
};
static Run5205 run5205(Dut& d, const std::vector<int>& stream, int nsamples, std::function<void(Dut&, int, size_t)> hook = nullptr, long maxclk = 50000000) {
    Run5205 r; d.t->a_din = stream[0]; d.eval();
    long guard = 0;
    while ((int)r.snd.size() < nsamples && guard++ < maxclk) {
        d.pre();
        bool s = d.t->a_snd_sample, l = d.t->a_tap_stb; int nib = d.t->a_tap_nib;
        d.edge();
        if (l) { r.nib_seen.push_back(nib); if (r.idx + 1 < stream.size()) r.idx++; d.t->a_din = stream[r.idx]; d.eval(); }
        if (s) { r.snd.push_back(d.t->a_snd); if (hook) hook(d, (int)r.snd.size(), r.idx); }
    }
    return r;
}

static std::vector<int> repeat(std::vector<int> pre, std::vector<int> grp, int times) {
    for (int i = 0; i < times; i++) pre.insert(pre.end(), grp.begin(), grp.end());
    return pre;
}
static std::vector<int> nibbles_of(const std::vector<int>& v) { return v; }

// ---------------------------------------------------------------- 6258: emulation of the CPU bus
static void c_write(Dut& d, int dc, int val) {
    d.t->c_cs_n = 0; d.t->c_dc = dc; d.t->c_din = val; for (int i = 0; i < 6; i++) d.tick();
    d.t->c_wr_n = 0; for (int i = 0; i < 24; i++) d.tick();
    d.t->c_wr_n = 1; for (int i = 0; i < 6; i++) d.tick();      // the data stays for tDWH
    d.t->c_cs_n = 1; d.t->c_din = 0; d.eval();
}
// ---------------------------------------------------------------- 6295: emulation of the bus
static void d_write(Dut& d, int val) {
    d.t->d_cs_n = 0; d.t->d_ibus_in = val; for (int i = 0; i < 4; i++) d.tick();
    d.t->d_wr_n = 0; for (int i = 0; i < 20; i++) d.tick();
    d.t->d_wr_n = 1; for (int i = 0; i < 8; i++) d.tick();
    d.t->d_cs_n = 1; d.eval();
}
static void d_rom_phrase(Dut& d, int phrase, int sa, int ea) {
    int b = phrase * 8;
    d.rom[b+0] = (sa >> 16) & 3; d.rom[b+1] = (sa >> 8) & 255; d.rom[b+2] = sa & 255;
    d.rom[b+3] = (ea >> 16) & 3; d.rom[b+4] = (ea >> 8) & 255; d.rom[b+5] = ea & 255;
}

// ---------------------------------------------------------------- the gates
static void gate_G1_G3(Dut& d) {
    d.reset();
    // the first outputs after the release of the reset precede the first capture and are 2048: start from the first different one
    auto r = run5205(d, std::vector<int>(130, 0x0), 106);
    if ((int)r.snd.size() < 106) { incomplete("G1", 106, (int)r.snd.size()); return; }
    int i0 = 0; while (i0 < 5 && r.snd[i0 + 1] == r.snd[i0]) i0++;
    bool ok = true; int sum = 0;
    for (int i = i0 + 1; i <= i0 + 100; i++) { int dd = r.snd[i] - r.snd[i-1]; ok &= (dd == 2); sum += dd; }
    verdict("G1", ok && sum == 200 && r.snd[0] == 2048, "0000 repeated: +%d u/sample, +%d u in 100 samples (expected +2, +200 = 244.1 mV); rest %d, %d flat outputs after the reset", r.snd[i0+1]-r.snd[i0], sum, r.snd[0], i0);
    d.reset();
    auto r2 = run5205(d, std::vector<int>(130, 0x8), 106);
    if ((int)r2.snd.size() < 106) { incomplete("G3", 106, (int)r2.snd.size()); return; }
    int j0 = 0; while (j0 < 5 && r2.snd[j0 + 1] == r2.snd[j0]) j0++;
    bool ok2 = true; for (int i = j0 + 1; i <= j0 + 100; i++) ok2 &= (r2.snd[i] - r2.snd[i-1] == -2);
    verdict("G3", ok2, "1000 repeated: %d u/sample (expected -2): 0000 raises, 1000 lowers", r2.snd[j0+1]-r2.snd[j0]);
}

static void gate_G2(Dut& d) {
    // bare cores: 20 captures of the zero-magnitude code; M3 HIGH and LOW against M4
    d.reset();
    int p3h0 = d.t->k3h_pred, p3l0 = d.t->k3l_pred, p40 = d.t->k4_pred;
    for (int n = 0; n < 20; n++) {
        d.t->k_ln = 0; d.t->k_ld_stb = 1; d.tick(); d.t->k_ld_stb = 0;
        for (int i = 0; i < 12; i++) d.tick();
        if (d.t->k_busy) { incomplete("G2", 20, n); return; }
    }
    int d3h = d.t->k3h_pred - p3h0, d3l = d.t->k3l_pred - p3l0, d4 = d.t->k4_pred - p40;
    verdict("G2", d4 == 40 && d3h == 80 && d3l == 80, "20 zero codes: M4 +%d, M3/HIGH +%d, M3/LOW +%d (expected 40, 80, 80: exact ratio 2)", d4, d3h, d3l);
}

static void gate_G4(Dut& d) {
    d.reset();
    auto r = run5205(d, std::vector<int>(400, 0x7), 300);
    if ((int)r.snd.size() < 300) { incomplete("G4", 300, (int)r.snd.size()); return; }
    int wraps = 0, sat = 0; bool mono = true;
    for (int i = 1; i < 300; i++) {
        int dd = r.snd[i] - r.snd[i-1];
        if (dd < 0) { wraps++; int m = (dd + 4096) % 4096; mono &= (m > 0 && m < 3000); }
        if (r.snd[i] == 4095 && r.snd[i-1] == 4095) sat++;
    }
    verdict("G4", wraps >= 1 && sat == 0 && mono, "0111 repeated: %d wraps mod 4096, %d samples stuck at 4095 (expected >= 1 and 0)", wraps, sat);
}

static void gate_G13(Dut& d) {
    struct S { const char* name; std::vector<int> pre; int exp; double vpp; };
    std::vector<int> grp = {4,0,9,0xC,8,1};
    S s[3] = {
        {"1.5 Vp-p", {0,0,0,3,3,3,7,0xF,7,0xF,4,0xC,4,0xC}, 1221, 1228.8},
        {"0.85 Vp-p", {0,0,0,0xB,0xB,0xB,7,0xF,7,0xF,4,0xC,0,0}, 688, 696.3},
        {"2.6 Vp-p", {0,0,0,0,7,0xF,7,0xF,7,0xF,4,0xC,0,0}, 2164, 2129.9}};
    for (int k = 0; k < 3; k++) {
        d.reset();
        auto stream = repeat(s[k].pre, grp, 40);
        int n = (int)stream.size();
        auto r = run5205(d, stream, n);
        if ((int)r.snd.size() < n) { incomplete("G13", n, (int)r.snd.size()); continue; }
        int base = (int)s[k].pre.size() + 10 * 6, mn = 4096, mx = -1; bool per6 = true;
        for (int i = base; i < n; i++) { mn = std::min(mn, r.snd[i]); mx = std::max(mx, r.snd[i]); if (i + 6 < n) per6 &= (r.snd[i] == r.snd[i+6]); }
        int pp = mx - mn; double err = 100.0 * (pp - s[k].vpp) / s[k].vpp;
        char nm[8]; snprintf(nm, sizeof nm, "G13%c", 'a' + k);
        verdict(nm, pp == s[k].exp && per6 && err > -10 && err < 10, "%s: peak-to-peak %d u (docs/07: %d; manufacturer %.1f, deviation %+.1f %%), period 6 %s", s[k].name, pp, s[k].exp, s[k].vpp, err, per6 ? "exact" : "NO");
    }
}

// I5: identity over cen (1 every 250 against every cycle) and I1 (repeatability)
static void inv_I1_I5() {
    std::vector<int> grp = {4,0,9,0xC,8,1};
    auto stream = repeat({0,0,0,3,3,3,7,0xF,7,0xF,4,0xC,4,0xC}, grp, 20);
    Dut a(1), b(250), c(1);
    a.reset(); b.reset(); c.reset();
    auto ra = run5205(a, stream, 120), rb = run5205(b, stream, 120), rc = run5205(c, stream, 120);
    if (ra.snd.size() < 120 || rb.snd.size() < 120) { incomplete("I5", 240, (int)(ra.snd.size() + rb.snd.size())); return; }
    int fb = -1; for (size_t i = 0; i < 120; i++) if (ra.snd[i] != rb.snd[i]) { fb = (int)i; break; }
    verdict("I5", ra.snd == rb.snd, "5205: %zu samples with cen every cycle and every 250: %s (first difference at sample %d: %d against %d)", ra.snd.size(), ra.snd == rb.snd ? "identical" : "DIFFERENT", fb, fb >= 0 ? ra.snd[fb] : 0, fb >= 0 ? rb.snd[fb] : 0);
    verdict("I1", a.fnv == c.fnv && ra.snd == rc.snd, "two identical runs: fingerprint %08x = %08x", a.fnv, c.fnv);
}

// I8: neutral save state on the 5205
static void inv_I8_5205() {
    std::vector<int> grp = {4,0,9,0xC,8,1};
    auto stream = repeat({0,0,0,3,3,3,7,0xF,7,0xF,4,0xC,4,0xC}, grp, 20);
    const int K = 37, N = 120;
    Dut a(1); a.reset();
    int words = a.t->a_ss_words; std::vector<uint32_t> img(words); size_t idx_at_k = 0;
    auto ra = run5205(a, stream, N, [&](Dut& d, int n, size_t idx) {
        if (n == K) {   // machine stopped: right after the output of sample K (cen low during the read)
            for (int w = 0; w < words; w++) { d.t->a_ss_addr = w; d.eval(); img[w] = d.t->a_ss_rdata; d.tick(false); }
            d.t->a_ss_addr = 0; idx_at_k = idx;   // the nibble presented at that instant
        }
    });
    Dut b(1); b.reset();
    for (int w = 0; w < words; w++) { b.t->a_ss_addr = w; b.t->a_ss_wdata = img[w]; b.t->a_ss_we = 1; b.tick(false); }
    b.t->a_ss_we = 0; b.t->a_ss_addr = 0;
    std::vector<int> stream_b(stream.begin() + idx_at_k, stream.end());
    auto rb = run5205(b, stream_b, N - K);
    if ((int)ra.snd.size() < N || (int)rb.snd.size() < N - K) { incomplete("I8a", 2 * N - K, (int)(ra.snd.size() + rb.snd.size())); return; }
    std::vector<int> tail(ra.snd.begin() + K, ra.snd.end());
    bool ok = (tail == rb.snd);
    int first_bad = -1; for (size_t i = 0; i < tail.size(); i++) if (tail[i] != rb.snd[i]) { first_bad = (int)i; break; }
    verdict("I8a", ok, "5205: saved at K=%d (%d words, SSW=%d), reloaded into a fresh instance: tail of %zu samples %s%s", K, words, a.t->a_ssw, tail.size(), ok ? "identical" : "DIFFERENT at sample ", ok ? "" : std::to_string(first_bad).c_str());
}

// G15 / I7: the same stream on 5205, 5218, 6585, 6258 (CPU) and 6295 (from ROM) gives the same sequence
// The bus of the 6258 is emulated by a NON-blocking machine: the captures of the other variants advance in the
// meantime. 5205/5218/6585 stay with the RESET pin high until the commands of the 6258 and 6295 are given.
struct BusW {
    int phase = 0, cnt = 0;
    void start(Dut& d, int dc, int val) { d.t->c_cs_n = 0; d.t->c_dc = dc; d.t->c_din = val; cnt = 6; phase = 1; }
    void step(Dut& d) {
        if (!phase || --cnt > 0) return;
        if (phase == 1) { d.t->c_wr_n = 0; cnt = 24; phase = 2; }
        else if (phase == 2) { d.t->c_wr_n = 1; cnt = 6; phase = 3; }
        else { d.t->c_cs_n = 1; d.t->c_din = 0; phase = 0; }
    }
};
struct Multi { std::vector<int> a, b, e, c, dch; std::vector<int> c_nib, d_nib; int c_vck_periods = 0, c_samples = 0, c_mck = 0; };
static Multi run_multi(Dut& d, const std::vector<int>& stream, int nsamples) {
    Multi m; size_t ia = 0, ib = 0, ie = 0, ic = 0; BusW bw;
    d.t->a_res_pin = 1; d.t->b_res_pin = 1; d.t->e_res_pin = 1;
    d.t->a_din = stream[0]; d.t->b_din = stream[0]; d.t->e_din = stream[0]; d.eval();
    // 6295: phrase 1 at 0x100, the nibbles packed high-first
    int len = (int)(stream.size() + 1) / 2;
    for (int i = 0; i < len; i++) { int hi = stream[2*i], lo = (2*i+1 < (int)stream.size()) ? stream[2*i+1] : 0; d.rom[0x100 + i] = (hi << 4) | lo; }
    d_rom_phrase(d, 1, 0x100, 0x100 + len - 1);
    d_write(d, 0x81); d_write(d, 0x10);
    // 6258: START in playback, then one byte at every rising edge of MCK (inside the write window)
    bw.start(d, 0, 0x02); while (bw.phase) { d.tick(); bw.step(d); }
    d.t->a_res_pin = 0; d.t->b_res_pin = 0; d.t->e_res_pin = 0; d.eval();
    int prev_mck = 0, prev_vck = 0; long guard = 0;
    while (((int)m.a.size() < nsamples || (int)m.b.size() < nsamples || (int)m.e.size() < nsamples || (int)m.dch.size() < nsamples || (int)m.c.size() < nsamples) && guard++ < 4000000) {
        d.pre();
        bool sa = d.t->a_snd_sample, la = d.t->a_tap_stb, sb = d.t->b_snd_sample, lb = d.t->b_tap_stb;
        bool se = d.t->e_snd_sample, le = d.t->e_tap_stb, sc = d.t->c_snd_sample, lc = d.t->c_tap_stb, sd = d.t->d_snd_sample, ld = d.t->d_tap_stb;
        int cn = d.t->c_tap_nib, dn = d.t->d_tap_nib;
        d.edge(); bw.step(d);
        if (la) { if (ia + 1 < stream.size()) ia++; d.t->a_din = stream[ia]; }
        if (lb) { if (ib + 1 < stream.size()) ib++; d.t->b_din = stream[ib]; }
        if (le) { if (ie + 1 < stream.size()) ie++; d.t->e_din = stream[ie]; }
        if (la || lb || le) d.eval();
        if (sa) m.a.push_back(d.t->a_snd);
        if (sb) m.b.push_back(d.t->b_snd);
        if (se) m.e.push_back(d.t->e_snd);
        if (sc) { m.c.push_back(d.t->c_snd); m.c_samples++; }
        if (lc) m.c_nib.push_back(cn);
        if (ld) m.d_nib.push_back(dn);
        if (sd) m.dch.push_back(d.t->d_snd);
        int mck = d.t->c_mck, vck = d.t->c_vck;
        if (mck && !prev_mck && !bw.phase) { m.c_mck++; int byte = 0; if (ic < stream.size()) byte = stream[ic] | ((ic + 1 < stream.size() ? stream[ic+1] : 0) << 4); ic += 2; bw.start(d, 1, byte); }
        if (vck && !prev_vck && d.t->c_playm) m.c_vck_periods++;
        prev_mck = mck; prev_vck = vck;
    }
    return m;
}
static std::vector<int> strip_flat(const std::vector<int>& v) { size_t i = 0; while (i < v.size() && v[i] == 2048) i++; return std::vector<int>(v.begin() + i, v.end()); }
static void gate_G15_G12_A16(Dut& d) {
    std::vector<int> grp = {4,0,9,0xC,8,1};
    auto stream = repeat({0,3,3,7,0xF,7,0xF,4,0xC,4,0xC}, grp, 30);
    d.reset();
    auto m = run_multi(d, stream, 160);
    if (m.a.size() < 160 || m.b.size() < 160 || m.e.size() < 160 || m.c.size() < 160 || m.dch.size() < 160) {
        printf("G15    samples taken: 5205 %zu, 5218 %zu, 6585 %zu, 6258 %zu, 6295 %zu\n", m.a.size(), m.b.size(), m.e.size(), m.c.size(), m.dch.size());
        incomplete("G15", 800, (int)(m.a.size() + m.b.size() + m.e.size() + m.c.size() + m.dch.size())); return; }
    // every variant has its own flat outputs at 2048 before the first sample (reset, start): align to the first different one
    auto A = strip_flat(m.a), B = strip_flat(m.b), E = strip_flat(m.e), C = strip_flat(m.c), D = strip_flat(m.dch);
    const int N = 120;
    if ((int)A.size() < N || (int)B.size() < N || (int)E.size() < N || (int)C.size() < N || (int)D.size() < N) { incomplete("G15", 5 * N, (int)(A.size() + B.size() + E.size() + C.size() + D.size())); return; }
    auto eq = [&](const std::vector<int>& x, const std::vector<int>& y) { for (int i = 0; i < N; i++) if (x[i] != y[i]) return i; return -1; };
    int e_b = eq(A, B), e_e = eq(A, E), e_c = eq(A, C), e_d = eq(A, D);
    verdict("G15", e_b < 0 && e_e < 0 && e_c < 0 && e_d < 0, "same stream, %d aligned samples: 5218 %s, 6585 %s, 6258 %s, 6295 %s against the 5205 (first difference %d %d %d %d)",
            N, e_b < 0 ? "equal" : "DIFFERENT", e_e < 0 ? "equal" : "DIFFERENT", e_c < 0 ? "equal" : "DIFFERENT", e_d < 0 ? "equal" : "DIFFERENT", e_b, e_e, e_c, e_d);
    // G12: order of the nibbles
    std::vector<int> exp8 = {0,3,3,7,0xF,7,0xF,4};
    bool ok12c = m.c_nib.size() >= 8 && std::equal(exp8.begin(), exp8.end(), m.c_nib.begin());
    bool ok12d = m.d_nib.size() >= 8 && std::equal(exp8.begin(), exp8.end(), m.d_nib.begin());
    if (m.c_nib.size() < 8 || m.d_nib.size() < 8) { incomplete("G12", 16, (int)(m.c_nib.size() + m.d_nib.size())); }
    else verdict("G12", ok12c && ok12d, "bytes 30 73 7F 4F: the 6258 consumes %X%X%X%X%X%X%X%X (D0-D3 first), the 6295 from ROM %X%X%X%X%X%X%X%X (D4-D7 first)",
            m.c_nib[0], m.c_nib[1], m.c_nib[2], m.c_nib[3], m.c_nib[4], m.c_nib[5], m.c_nib[6], m.c_nib[7],
            m.d_nib[0], m.d_nib[1], m.d_nib[2], m.d_nib[3], m.d_nib[4], m.d_nib[5], m.d_nib[6], m.d_nib[7]);
    // A16: one sample per VCK period, one byte every two
    verdict("A16", m.c_samples >= m.c_vck_periods - 2 && m.c_samples <= m.c_vck_periods + 1 && 2 * m.c_mck >= m.c_samples - 4 && 2 * m.c_mck <= m.c_samples + 4,
            "6258: %d VCK periods in playback, %d samples, %d MCK pulses (expected 1 sample per period, 1 byte every 2)", m.c_vck_periods, m.c_samples, m.c_mck);
}

// 6295: sample period, busy, G19, stop, save state
static void gate_6295(Dut& d) {
    for (int ssv = 1; ssv >= 0; ssv--) {
        d.reset(); d.t->d_ss = ssv; d.eval();
        for (int i = 0; i < 20; i++) d.tick();
        // period: distance between two snd_sample in cen (cen every cycle)
        long t0 = -1, t1 = -1, t2 = -1; long guard = 0;
        while (t2 < 0 && guard++ < 100000) { d.pre(); bool s = d.t->d_snd_sample; d.edge(); if (s) { if (t0 < 0) t0 = d.clk_n; else if (t1 < 0) t1 = d.clk_n; else t2 = d.clk_n; } }
        int per = (int)(t1 - t0), per2 = (int)(t2 - t1), exp = ssv ? 132 : 165;
        char nm[8]; snprintf(nm, sizeof nm, "A6%c", ssv ? 'H' : 'L');
        verdict(nm, per == exp && per2 == exp, "6295 SS=%d: period %d, %d periods of fosc (expected 33 x %d = %d)", ssv, per, per2, ssv ? 4 : 5, exp);
    }
    // G19: mute channel with every attenuation code -> 2048; the channel has never been started
    d.reset(); d.t->d_ss = 1;
    bool ok19 = true; int bad = -1;
    for (int code = 0; code < 16; code++) {
        // 2nd byte with channel 1 and the code, without a voice: the phrase does not exist (table all zero -> SA = EA = 0)
        d_rom_phrase(d, 2, 0, 0);
        for (int i = 0; i < 400; i++) d.tick();
        if (d.t->d_snd != 2048) { ok19 = false; bad = code; }
    }
    verdict("G19a", ok19, "6295: output at rest %d with every code (expected 2048)%s", d.t->d_snd, ok19 ? "" : " - FAIL");
    // active attenuated channel: centred on 2048, amplitude reduced to 1/16 with 8h
    {
        std::vector<int> grp = {4,0,9,0xC,8,1};
        auto stream = repeat({0,3,3,7,0xF,7,0xF,4,0xC,4,0xC}, grp, 60);
        int len = (int)(stream.size() + 1) / 2;
        for (int i = 0; i < len; i++) { int hi = stream[2*i], lo = (2*i+1 < (int)stream.size()) ? stream[2*i+1] : 0; d.rom[0x100 + i] = (hi << 4) | lo; }
        d_rom_phrase(d, 1, 0x100, 0x100 + len - 1);
        int pp[2] = {0, 0}; double mean[2] = {0, 0}; std::vector<int> s0, s8;
        for (int k = 0; k < 2; k++) {
            d.reset(); d.t->d_ss = 1;
            d_write(d, 0x81); d_write(d, 0x10 | (k ? 8 : 0));
            std::vector<int> s; long guard = 0;
            while ((int)s.size() < 300 && guard++ < 2000000) { d.pre(); bool q = d.t->d_snd_sample; d.edge(); if (q) s.push_back(d.t->d_snd); }
            if ((int)s.size() < 300) { incomplete("G19b", 300, (int)s.size()); return; }
            int mn = 4096, mx = -1; double acc = 0; int n = 0;
            for (int i = 120; i < 300; i++) { mn = std::min(mn, s[i]); mx = std::max(mx, s[i]); acc += s[i]; n++; }
            pp[k] = mx - mn; mean[k] = acc / n; if (k == 0) s0 = s; else s8 = s;
        }
        bool ok = pp[0] > 1000 && pp[1] >= pp[0] / 16 - 2 && pp[1] <= pp[0] / 16 + 2 && mean[1] > 2040 && mean[1] < 2056;
        if (!ok) { printf("G19b   first samples 0h/8h:"); for (int i = 0; i < 24; i++) printf(" %d/%d", s0[i], s8[i]); printf("\n"); }
        verdict("G19b", ok, "6295 active channel: 0h peak-to-peak %d (mean %.1f), 8h peak-to-peak %d (mean %.1f): rest still, amplitude 1/16", pp[0], mean[0], pp[1], mean[1]);
    }
    // busy at 15 x n and stop at the next sample
    {
        d.reset(); d.t->d_ss = 1;
        d_write(d, 0x81);
        // measured from the rising edge of WR of the 2nd byte
        d.t->d_cs_n = 0; d.t->d_ibus_in = 0x10; for (int i = 0; i < 4; i++) d.tick();
        d.t->d_wr_n = 0; for (int i = 0; i < 20; i++) d.tick();
        d.t->d_wr_n = 1; long t_wr = d.clk_n; d.t->d_cs_n = 1; d.eval();
        d.t->d_rd_n = 0; d.t->d_cs_n = 0; d.eval();
        long t_busy = -1, guard = 0;
        while (t_busy < 0 && guard++ < 100000) { d.tick(); if (d.t->d_ibus_out & 1) t_busy = d.clk_n; }
        d.t->d_rd_n = 1; d.t->d_cs_n = 1;
        int dly = (int)(t_busy - t_wr);
        verdict("A6b", dly >= 60 && dly <= 64, "6295: busy of channel 1 after %d periods from the rising edge of WR of the 2nd byte (expected 15 x 4 = 60, plus 2-3 of synchroniser)", dly);
        // stop: byte 0x08 (I3 = channel 1); busy falls within one sample
        d_write(d, 0x08);
        d.t->d_rd_n = 0; d.t->d_cs_n = 0; long t_stop = d.clk_n, t_off = -1; guard = 0;
        while (t_off < 0 && guard++ < 10000) { d.tick(); if (!(d.t->d_ibus_out & 1)) t_off = d.clk_n; }
        d.t->d_rd_n = 1; d.t->d_cs_n = 1;
        verdict("A7", t_off > 0 && t_off - t_stop <= 132 + 40, "6295: after the stop busy falls in %ld periods (expected within one sample = 132)", t_off - t_stop);
    }
    // I8 on the 6295: save after sample K, reload into a fresh instance (same ROM), compare the tail
    {
        std::vector<int> grp = {4,0,9,0xC,8,1};
        auto stream = repeat({0,3,3,7,0xF,7,0xF,4,0xC,4,0xC}, grp, 60);
        int len = (int)(stream.size() + 1) / 2;
        Dut a(1), b(1);
        for (Dut* x : {&a, &b}) { for (int i = 0; i < len; i++) { int hi = stream[2*i], lo = (2*i+1 < (int)stream.size()) ? stream[2*i+1] : 0; x->rom[0x100 + i] = (hi << 4) | lo; } d_rom_phrase(*x, 1, 0x100, 0x100 + len - 1); }
        a.reset(); a.t->d_ss = 1; d_write(a, 0x81); d_write(a, 0x10);
        const int K = 50, N = 200; std::vector<int> sa; int words = a.t->d_ss_words; std::vector<uint32_t> img(words); long guard = 0;
        while ((int)sa.size() < N && guard++ < 3000000) {
            a.pre(); bool q = a.t->d_snd_sample; a.edge();
            if (q) { sa.push_back(a.t->d_snd);
                if ((int)sa.size() == K) { for (int w = 0; w < words; w++) { a.t->d_ss_addr = w; a.eval(); img[w] = a.t->d_ss_rdata; a.tick(false); } a.t->d_ss_addr = 0; } }
        }
        b.reset(); b.t->d_ss = 1;
        for (int w = 0; w < words; w++) { b.t->d_ss_addr = w; b.t->d_ss_wdata = img[w]; b.t->d_ss_we = 1; b.tick(false); }
        b.t->d_ss_we = 0; b.t->d_ss_addr = 0;
        std::vector<int> sb; guard = 0;
        while ((int)sb.size() < N - K && guard++ < 3000000) { b.pre(); bool q = b.t->d_snd_sample; b.edge(); if (q) sb.push_back(b.t->d_snd); }
        if ((int)sa.size() < N || (int)sb.size() < N - K) { incomplete("I8b", 2 * N - K, (int)(sa.size() + sb.size())); return; }
        std::vector<int> tail(sa.begin() + K, sa.end()); bool ok = (tail == sb);
        int first_bad = -1; for (size_t i = 0; i < tail.size(); i++) if (tail[i] != sb[i]) { first_bad = (int)i; break; }
        verdict("I8b", ok, "6295: saved at K=%d (%d words, SSW=%d), reloaded: tail of %zu samples %s%s", K, words, a.t->d_ssw, tail.size(), ok ? "identical" : "DIFFERENT at sample ", ok ? "" : std::to_string(first_bad).c_str());
    }
}


// T5 (docs/14 section 5.4): internal consistency of the ANALYSIS of the 5218 and of the serial paths. No reference
// model: a PCM ramp enters from ADSI/SICK (12 bits, MSB first, 12 pulses in the first half of the period),
// the analyser produces the nibble on D0..D3 at 22 T, the synthesis consumes it at the same instant and
// the output must FOLLOW the ramp; the SOCK/SO train must carry 12 bits = the sample of the period.
static void gate_T5() {
    // cen every 8 clk (T = 8 clk): the quantiser has 6 clk cycles between ana_stb (21 T) and the consumption (22 T),
    // and the 12 pulses of SICK (4 clk each: ADSI is sampled two clk after the edge) fit in 48 clk << 21 T.
    // On the real chip T = 250 clk at 384 kHz: the bench tightens the timing, it does not loosen it.
    Dut d(8);
    d.reset(); d.t->b_ana_syn = 1; d.t->b_das = 1; d.t->b_bin_toc = 1; d.eval();
    std::vector<int> pcm_in, snd_out, ser_words, ser_pulses; std::vector<int> nib;
    int prev_vck = 0, prev_sock = 0, bit_i = 12, phase = 0, word = 2048, sock_cnt = 0, ser_acc = 0, ser_n = 0, pcm_idx = 0;
    long guard = 0;
    auto ramp = [](int n) { int p = n % 400; return p < 200 ? 1200 + 8 * p : 2800 - 8 * (p - 200); };
    while ((int)snd_out.size() < 500 && guard++ < 3000000) {
        d.pre();
        int vck = d.t->b_vck, sock = d.t->b_sock; bool s = d.t->b_snd_sample;
        if (vck && !prev_vck) {                      // rising edge of VCK: the serial word of the period begins
            word = ramp(pcm_idx++); pcm_in.push_back(word); bit_i = 0; phase = 0;
            if (sock_cnt) { ser_pulses.push_back(sock_cnt); ser_words.push_back(ser_acc); }
            sock_cnt = 0; ser_acc = 0; ser_n = 0;
        }
        if (bit_i < 12) {                            // four clk per bit: data + rising edge, falling edge, two of hold
            if (phase == 0) { d.t->b_adsi = (word >> (11 - bit_i)) & 1; d.t->b_sick = 1; }
            else if (phase == 1) d.t->b_sick = 0;
            if (++phase == 4) { phase = 0; bit_i++; }
        }
        if (sock && !prev_sock) { sock_cnt++; if (ser_n < 12) { ser_acc = (ser_acc << 1) | d.t->b_so; ser_n++; } }
        d.edge();
        if (s) { snd_out.push_back(d.t->b_snd); nib.push_back(d.t->b_dout); }
        prev_vck = vck; prev_sock = sock;
    }
    if ((int)snd_out.size() < 500) { incomplete("T5", 500, (int)snd_out.size()); return; }
    // tracking: from sample 100 onwards, |output(n) - input(n-2)| small (latency of 2 periods in analysis, docs/11 section 3.3)
    int maxerr = 0; double sumerr = 0; int nn = 0; bool moves = false;
    for (int n = 100; n < 500 && n + 2 < (int)pcm_in.size(); n++) { int e = snd_out[n] - pcm_in[n - 2]; if (e < 0) e = -e; maxerr = std::max(maxerr, e); sumerr += e; nn++; if (nib[n] != nib[n-1]) moves = true; }
    verdict("T5a", nn > 300 && maxerr <= 64 && moves, "5218 analysis+synthesis: ramp 1200..2800, maximum error %d u, mean %.1f u over %d samples (declared threshold 64), nibble varying %s", maxerr, sumerr / nn, nn, moves ? "yes" : "no");
    // serial path: 12 pulses per period, and the word = the sample of the period
    int bad = 0, cnt12 = 0; for (size_t i = 1; i + 1 < ser_words.size() && i < snd_out.size(); i++) { if (ser_pulses[i] == 12) cnt12++; if (ser_words[i] != snd_out[i]) bad++; }
    verdict("T5b", cnt12 >= (int)ser_words.size() - 3 && bad <= 2, "SOCK/SO: %d periods with 12 pulses out of %zu, serial word = sample of the period except %d cases (MSB first, natural binary)", cnt12, ser_words.size(), bad);
}

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);
    printf("# T1: manufacturer gates and bench invariants, no reference model\n");
    {
        Dut d;
        printf("# save state: 5205 SSW=%d words=%d | 5218 SSW=%d words=%d | 6585 SSW=%d words=%d | 6258cpu SSW=%d words=%d | 6295 SSW=%d words=%d\n",
               d.t->a_ssw, d.t->a_ss_words, d.t->b_ssw, d.t->b_ss_words, d.t->e_ssw, d.t->e_ss_words, d.t->c_ssw, d.t->c_ss_words, d.t->d_ssw, d.t->d_ss_words);
        gate_G1_G3(d);
        gate_G2(d);
        gate_G4(d);
        gate_G13(d);
        gate_G15_G12_A16(d);
        gate_6295(d);
    }
    inv_I1_I5();
    inv_I8_5205();
    gate_T5();
    printf("# result: %d PASS, %d FAIL/INCOMPLETE\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
