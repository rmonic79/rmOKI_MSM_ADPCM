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

// sim/tb_edge6295.cpp - the "edge cases" gate of the MSM6295 (added in 1.1), default parameters, no reference model.
//   1  channel 1 and channel 4 decode the bytes in order at every clk / fosc ratio (docs/12 section 2.8.3)
//   2  a phrase that ends at the last byte of the ROM (0x3FFFF) ends (docs/12 section 2.7.2)
//   3  with a late rom_ok no read is skipped and no old byte is used again (docs/12 section 2.8.2)
//   4  the write counts also if cs_n rises together with wr_n; the data has to hold for 3 clk edges (docs/12 section 2.10)
//   5  snd_mix is the sum of the voices before the 12-bit limit: snd is always its limited value (docs/12 section 2.9.3)
// The data of the phrases tell which byte every nibble comes from: byte j = high nibble i, low nibble 8 + i, with
// i = (j + off) mod 8. In the printout: digit 0-7 = high nibble of byte i, letter a-h = low nibble of byte i; in order
// (off 3): 3d4e5f6g7h0a1b2c... The nibble is read from the verification taps (tap_nib at every tap_stb).
// Usage: Vrm_edge6295 [1|2|3|4|5]   (no argument: all). Exit code 0 = PASS.
#include "Vrm_edge6295.h"
#include "verilated.h"
#include <cstdio>
#include <cstdarg>
#include <cstdint>
#include <cstring>
#include <vector>
#include <string>
#include <map>
#include <algorithm>
double sc_time_stamp() { return 0; }

static uint8_t rom[1 << 18];
static void pl(const char* f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); putchar(10); fflush(stdout); }
static uint8_t pat(int j, int off) { const int i = (j + off) & 7; return uint8_t((i << 4) | 8 | i); }
static void put_phrase(int p, uint32_t sa, uint32_t ea) {
    uint8_t* t = rom + p * 8;
    t[0] = uint8_t(sa >> 16 & 3); t[1] = uint8_t(sa >> 8); t[2] = uint8_t(sa);
    t[3] = uint8_t(ea >> 16 & 3); t[4] = uint8_t(ea >> 8); t[5] = uint8_t(ea);
}
static void build_rom() {
    memset(rom, 0, sizeof rom);
    for (int j = 0; j < 256; ++j) { rom[0x1000 + j] = pat(j, 3); rom[0x2000 + j] = pat(j, 5); }
    for (int a = 0x3FF00; a <= 0x3FFFF; ++a) rom[a] = pat(a, 0);
    put_phrase(1, 0x1000, 0x10FF); put_phrase(2, 0x3FFF0, 0x3FFFF); put_phrase(3, 0x3FFEF, 0x3FFFE); put_phrase(4, 0x2000, 0x20FF);
    for (int j = 0; j < 256; ++j) rom[0x3000 + j] = ((j / 48) & 1) ? 0xFF : 0x77;      // phrase 5: full-scale ramps, up and down
    put_phrase(5, 0x3000, 0x30FF);
}
static char nc(int n) { return char(n < 8 ? '0' + n : 'a' + (n - 8)); }
static int exp_nib(size_t k, int off) { const int i = int(k / 2 + off) & 7; return (k & 1) ? (8 | i) : i; }
static std::string sub(const std::string& s, size_t pos, size_t len) { return s.size() > pos ? s.substr(pos, len) : std::string(); }

struct Ev { uint64_t t, c; uint8_t nib; };
struct Sim {
    Vrm_edge6295* t; uint64_t n = 0, cenc = 0;
    int mode; uint32_t S, add, mod, acc = 0;
    uint64_t rok_a = 1, rok_b = 0;                 // rom_ok low for the cen numbers [rok_a, rok_b)
    bool cs = true, wr = true, rd = true, rst = false, pstb = false; uint8_t d = 0;
    std::vector<Ev> ev;                            // every nibble given to the core: clock, cen already seen, value
    Sim(int mode_, uint32_t S_, uint32_t add_ = 0, uint32_t mod_ = 1) : mode(mode_), S(S_), add(add_), mod(mod_) {
        t = new Vrm_edge6295; t->clk = 0; t->ss = 1; t->res_pin = 1; t->rom_data = 0; t->rom_ok = 1;
    }
    ~Sim() { t->final(); delete t; }
    void step() {
        bool cen;
        if (mode == 0) cen = (n % S) == 0; else { acc += add; cen = acc >= mod; if (cen) acc -= mod; }
        t->cen = cen; t->rst = rst; t->ibus_in = d; t->cs_n = cs; t->wr_n = wr; t->rd_n = rd;
        t->rom_ok = !(cenc >= rok_a && cenc < rok_b);
        t->clk = 0; t->eval();
        t->rom_data = rom[t->rom_addr & 0x3FFFF]; t->eval();
        const bool stb = t->tap_stb;
        if (stb && !pstb) ev.push_back(Ev{n, cenc, uint8_t(t->tap_nib)});
        pstb = stb;
        t->clk = 1; t->eval(); ++n; if (cen) ++cenc;
    }
    void steps(int k) { for (int i = 0; i < k; ++i) step(); }
    void cens(uint64_t k) { const uint64_t e = cenc + k; while (cenc < e) step(); }
    void reset() { rst = true; steps(4); rst = false; cens(200); }
    // wr_n low for 4 edges; then wr_n high: cs_n stays low for hc edges (0 = it rises together with wr_n), the data
    // stays D for hd edges and then becomes alt. Edge 0 = the first clock edge that sees wr_n high.
    void write(uint8_t D, int hc, int hd, uint8_t alt) {
        cs = false; wr = true; d = D; steps(2);
        wr = false; steps(4);
        wr = true;
        for (int i = 0; i < 8; ++i) { cs = !(i < hc); d = i < hd ? D : alt; step(); }
        cs = true; d = 0; steps(10);
    }
    int read() { cs = false; rd = false; steps(6); const int v = t->ibus_out; rd = true; cs = true; steps(4); return v; }
};

// ---- point 1: channel 1 and channel 4, the same 256-byte phrase, at one clk / fosc ratio
static bool test1(const char* name, int mode, uint32_t S, uint32_t add, uint32_t mod) {
    bool ok = true;
    for (int ch : {0, 3}) {
        Sim s(mode, S, add, mod); s.reset(); s.write(0x81, 8, 8, 0); s.write(uint8_t(0x10 << ch), 8, 8, 0); s.cens(132 * 560);
        const size_t n = s.ev.size(); int hE = 0, hL = 0, lE = 0; std::string first;
        for (size_t k = 0; k < n; ++k) {
            const int v = s.ev[k].nib;
            if (k & 1) { if (v == exp_nib(k, 3)) ++lE; }
            else { if (v == exp_nib(k, 3)) ++hE; if (v == exp_nib(k, 2)) ++hL; }
            if (k < 14) first += nc(v);
        }
        const bool o = n == 512 && hE == 256 && hL == 0 && lE == 256; ok = ok && o;
        pl("%-18s channel %d: nibbles %3zu, high in order %3d, high from the byte before %3d, low in order %3d, first: %s  %s",
           name, ch + 1, n, hE, hL, lE, first.c_str(), o ? "ok" : "FAIL");
    }
    return ok;
}

// ---- point 2: a phrase that ends at 0x3FFFF (and, as a control, at 0x3FFFE)
static bool test2() {
    bool ok = true;
    {
        Sim s(0, 1); s.reset(); s.write(0x83, 8, 8, 0); s.write(0x10, 8, 8, 0); s.cens(132 * 2000);
        const int b = s.read(); const bool o = s.ev.size() == 32 && b == 0; ok = ok && o;
        pl("phrase 0x3FFEF-0x3FFFE (16 bytes), after 2000 samples: nibbles decoded %zu, busy %X  %s", s.ev.size(), b, o ? "ok" : "FAIL");
    }
    Sim s(0, 1); s.reset(); s.write(0x82, 8, 8, 0); s.write(0x10, 8, 8, 0);
    const uint64_t cp[] = {2000, 262200, 527000}; uint64_t done = 0;
    for (uint64_t c : cp) {
        s.cens(132 * (c - done)); done = c; const int b = s.read(); const bool o = s.ev.size() == 32 && b == 0; ok = ok && o;
        pl("phrase 0x3FFF0-0x3FFFF (16 bytes), after %6llu samples: nibbles decoded %zu, busy %X  %s",
           (unsigned long long)c, s.ev.size(), b, o ? "ok" : "FAIL");
    }
    std::string f; bool ord = s.ev.size() == 32;
    for (size_t k = 0; k < 44 && k < s.ev.size(); ++k) { f += nc(s.ev[k].nib); if (s.ev[k].nib != exp_nib(k, 0)) ord = false; }
    pl("nibbles of the phrase 0x3FFF0-0x3FFFF: %s  %s", f.c_str(), ord ? "in order" : "FAIL");
    return ok && ord;
}

// ---- point 3: rom_ok low for W cen, at every position in the sample; channel 1 (phrase off 3) and channel 2 (phrase off 5)
static bool test3() {
    bool ok = true; std::string ref;
    for (int W : {0, 1, 3, 12, 140}) {
        int runs = 0, bad = 0; std::string ex;
        for (int K : {10, 11}) for (int o = 0; o < 132; ++o) {
            if (W == 0 && (K != 10 || o != 0)) continue;
            Sim s(0, 2); s.reset(); s.write(0x81, 8, 8, 0); s.write(0x10, 8, 8, 0); s.write(0x84, 8, 8, 0); s.write(0x20, 8, 8, 0);
            int guard = 0; while (s.ev.empty() && guard < 2000000) { s.step(); ++guard; }
            if (s.ev.empty()) { pl("bench ERROR: no nibble"); return false; }
            s.rok_a = s.ev[0].c + 132 * K + o; s.rok_b = s.rok_a + W;
            s.cens(132 * 36);
            // channel 2 = the strobe exactly 21 clocks after the previous one (same turn); true also while the chip time stands still
            std::string a, b; uint64_t pt = 0; bool first = true;
            for (auto& e : s.ev) { const uint64_t g = first ? 0 : e.t - pt; ((!first && g == 21) ? b : a) += nc(e.nib); pt = e.t; first = false; }
            bool oa = a.size() >= 30, ob = b.size() >= 30;
            for (size_t k = 0; k < a.size(); ++k) if (a[k] != nc(exp_nib(k, 3))) oa = false;
            for (size_t k = 0; k < b.size(); ++k) if (b[k] != nc(exp_nib(k, 5))) ob = false;
            ++runs;
            if (W == 0) {
                ref = sub(a, 6, 20) + " | " + sub(b, 5, 20);
                pl("no wait: channel 1 in order %s (%zu nibbles), channel 2 in order %s (%zu nibbles): %s", oa ? "YES" : "NO", a.size(), ob ? "YES" : "NO", b.size(), ref.c_str());
            }
            if (!(oa && ob)) { ++bad; if (ex.empty()) ex = "sample " + std::to_string(K) + " position " + std::to_string(o) + ": " + sub(a, 6, 20) + " | " + sub(b, 5, 20); }
        }
        ok = ok && bad == 0;
        if (W) pl("rom_ok low for %3d cen: %d runs (2 samples x 132 positions), out of order %d  %s%s", W, runs, bad, bad ? "FAIL, first: " : "ok", ex.c_str());
        else if (bad) pl("FAIL: the run without a wait is not in order");
    }
    return ok;
}

// ---- point 4: hold of cs_n and of the data after the rise of wr_n
static bool test4() {
    bool ok = true;
    for (int ph = 0; ph < 2; ++ph) {
        pl("bus phase against cen: %d. Rows: cs_n low for N edges after the rise of wr_n (0 = it rises together). Columns: data held for 0..4 edges.", ph);
        pl(" first byte (0x81, then 0x84 on the bus): A = the right phrase starts, B = the one of the later data, - = write lost (expected B B B A A)");
        for (int hc = 0; hc <= 4; ++hc) {
            std::string r;
            for (int hd = 0; hd <= 4; ++hd) {
                Sim s(0, 2); s.reset(); if (ph) s.step(); s.write(0x81, hc, hd, 0x84); s.write(0x10, 8, 8, 0); s.cens(132 * 20);
                r += s.ev.empty() ? '-' : s.ev[0].nib == 3 ? 'A' : s.ev[0].nib == 5 ? 'B' : '?'; r += ' ';
            }
            const bool o = r == "B B B A A "; ok = ok && o;
            pl("   cs %d:  %s %s", hc, r.c_str(), o ? "ok" : "FAIL");
        }
        pl(" second byte (0x10 = channel 1, then 0x20 = channel 2 on the bus): busy read afterwards, 1 = channel 1, 2 = channel 2, 0 = none (expected 2 2 2 1 1)");
        for (int hc = 0; hc <= 4; ++hc) {
            std::string r;
            for (int hd = 0; hd <= 4; ++hd) {
                Sim s(0, 2); s.reset(); if (ph) s.step(); s.write(0x81, 8, 8, 0); s.write(0x10, hc, hd, 0x20); s.cens(132 * 20);
                r += nc(s.read() & 7); r += ' ';
            }
            const bool o = r == "2 2 2 1 1 "; ok = ok && o;
            pl("   cs %d:  %s %s", hc, r.c_str(), o ? "ok" : "FAIL");
        }
    }
    return ok;
}

// ---- point 5: snd_mix (the sum before the limit) and snd (limited and recentred) at every clock
static bool test5() {
    bool ok = true;
    for (int nv : {1, 4}) {
        Sim s(0, 2); s.reset();
        for (int c = 0; c < nv; ++c) { s.write(0x85, 8, 8, 0); s.write(uint8_t(0x10 << c), 8, 8, 0); }
        long bad = 0, clip = 0, n = 0; int mx = -99999, mn = 99999;
        for (long i = 0; i < 132L * 2 * 620; ++i) {
            s.step(); int m = s.t->snd_mix & 0x3FFF; if (m & 0x2000) m -= 0x4000;
            const int lim = m > 2047 ? 2047 : m < -2048 ? -2048 : m;
            ++n; if (int(s.t->snd) != lim + 2048) ++bad; if (lim != m) ++clip; if (m > mx) mx = m; if (m < mn) mn = m;
        }
        const bool o = bad == 0 && (nv == 1 ? (clip == 0 && mx == 2047 && mn == -2048) : (clip > 0 && mx > 6000 && mn < -6000));
        ok = ok && o;
        pl("voices %d: clocks %ld, snd different from the limit of snd_mix %ld, clocks beyond 12 bits %ld, snd_mix from %d to %d  %s", nv, n, bad, clip, mn, mx, o ? "ok" : "FAIL");
    }
    return ok;
}

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv); build_rom();
    const std::string w = argc > 1 ? argv[1] : "all";
    bool o1 = true, o2 = true, o3 = true, o4 = true, o5 = true;
    if (w == "all" || w == "1") {
        pl("== point 1: the same phrase on channel 1 and on channel 4 (256 bytes = 512 nibbles; in order: 3d4e5f6g7h0a1b...)");
        for (uint32_t S : {1u, 21u, 38u, 39u, 45u, 46u, 48u, 63u, 64u, 65u, 96u, 97u}) {
            char nm[32]; snprintf(nm, sizeof nm, "clk/fosc = %u", S); o1 = test1(nm, 0, S, 0, 1) && o1;
        }
        o1 = test1("38.4 (5/192)", 1, 0, 5, 192) && o1;
        o1 = test1("45.07 (71/3200)", 1, 0, 71, 3200) && o1;
        o1 = test1("63.5 (2/127)", 1, 0, 2, 127) && o1;
    }
    if (w == "all" || w == "4") { pl("== point 4"); o4 = test4(); }
    if (w == "all" || w == "3") { pl("== point 3"); o3 = test3(); }
    if (w == "all" || w == "2") { pl("== point 2"); o2 = test2(); }
    if (w == "all" || w == "5") { pl("== point 5: a full-scale phrase on one voice and on four (expected: never beyond 12 bits with one voice, beyond with four)"); o5 = test5(); }
    const bool ok = o1 && o2 && o3 && o4 && o5;
    pl("== RESULT edge6295: point 1 %s, point 2 %s, point 3 %s, point 4 %s, point 5 %s -> %s", o1 ? "ok" : "FAIL", o2 ? "ok" : "FAIL", o3 ? "ok" : "FAIL", o4 ? "ok" : "FAIL", o5 ? "ok" : "FAIL", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
