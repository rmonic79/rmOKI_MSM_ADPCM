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

// sim/tb_edge6258.cpp - the "CS together with WR" gate of the MSM6258, CPU version (added in 1.1), default parameters, no
// reference model. The 1994 data book gives tCW (CS set up / hold against WR) = 0 ns: CS may rise together with WR
// (docs/12 section 1.5.1). START command in playback (D/C = 0, data 0x02); after the hold the bus carries 0x04 (recording).
// Rows: cs_n low for N clk edges after the rise of wr_n (0 = it rises together). Columns: data held for 0..4 edges.
// P = PLAYM rises (right command), R = RECM rises (the later data was taken), - = write lost. Expected: R R R P P.
// Usage: Vrm_edge6258      Exit code 0 = PASS.
#include "Vrm_edge6258.h"
#include "verilated.h"
#include <cstdio>
#include <cstdarg>
#include <string>
double sc_time_stamp() { return 0; }
static void pl(const char* f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); putchar(10); fflush(stdout); }

struct Sim {
    Vrm_edge6258* t; bool sp = false, sr = false;
    Sim() { t = new Vrm_edge6258; t->clk = 0; t->cen = 1; t->rst = 0; t->din = 0; t->cs_n = 1; t->wr_n = 1; t->dc = 0; t->res_pin = 0; t->eval(); }
    ~Sim() { t->final(); delete t; }
    void step() { t->clk = 0; t->eval(); t->clk = 1; t->eval(); if (t->playm) sp = true; if (t->recm) sr = true; }
    void steps(int k) { for (int i = 0; i < k; ++i) step(); }
    // wr_n low for 24 edges; then wr_n high: cs_n stays low for hc edges, the data stays D for hd edges and then becomes alt
    void write(int D, int hc, int hd, int alt) {
        t->cs_n = 0; t->dc = 0; t->din = D; steps(6);
        t->wr_n = 0; steps(24);
        t->wr_n = 1;
        for (int i = 0; i < 8; ++i) { t->cs_n = !(i < hc); t->din = i < hd ? D : alt; step(); }
        t->cs_n = 1; t->din = 0; steps(10);
    }
};

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);
    bool ok = true;
    for (int ph = 0; ph < 2; ++ph) {
        pl("phase %d: rows = cs_n low for N edges after the rise of wr_n (0 = it rises together); columns = data held for 0..4 edges; expected R R R P P", ph);
        for (int hc = 0; hc <= 4; ++hc) {
            std::string r;
            for (int hd = 0; hd <= 4; ++hd) {
                Sim s; s.t->rst = 1; s.steps(4); s.t->rst = 0; s.steps(200 + ph);
                s.write(0x02, hc, hd, 0x04); s.steps(40000);
                r += (s.sp && !s.sr) ? 'P' : (s.sr && !s.sp) ? 'R' : (!s.sp && !s.sr) ? '-' : '?'; r += ' ';
            }
            const bool o = r == "R R R P P "; ok = ok && o;
            pl("   cs %d:  %s %s", hc, r.c_str(), o ? "ok" : "FAIL");
        }
    }
    pl("== RESULT edge6258: %s", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
