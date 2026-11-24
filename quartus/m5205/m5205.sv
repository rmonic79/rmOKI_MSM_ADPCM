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

// quartus/m5205/m5205.sv - MEASUREMENT wrapper: every port of the module registered inside the wrapper, and nothing
// else (docs/13 section 4.12.2). Area and timing are always measured with P_VER_TAPS = 0.
// Boundary equal to the one of the part it replaces in the host core: sel CONSTANT as in that host (S1 = H, S2 = L -> /48),
// res_pin at zero (the host uses rst), snd_sample unconnected (hypothesis: in the host instantiation one output is
// unconnected and therefore pruned; to check on the host, docs/13 section 4.12.2).
module m5205(
    input  logic        clk,
    input  logic        cen,
    input  logic        rst,
    input  logic [3:0]  din,
    input  logic        mode4b,
    output logic [11:0] snd,
    output logic        vck
);
    logic cen_q, rst_q, m4_q;  logic [3:0] din_q;
    always_ff @(posedge clk) begin
        cen_q <= cen; rst_q <= rst; m4_q <= mode4b; din_q <= din;
    end
    logic [11:0] snd_w;  logic vck_w;
    rmMSM5205 #(.P_SS(1), .P_VER_TAPS(0), .P_TBL_SRC(rmOKIADPCM_pkg::TBL_MEAS)) u_chip(
        .clk(clk), .cen(cen_q), .rst(rst_q),
        .sel(2'b10),          // S1 = H, S2 = L -> /48 -> 8 kHz: CONSTANT, as in the host
        .mode4b(m4_q), .din(din_q), .res_pin(1'b0),
        .vck(vck_w), .snd(snd_w), .snd_sample(),
        .ss_addr('0), .ss_wdata('0), .ss_we(1'b0), .ss_rdata(),
        .tap_pred(), .tap_idx(), .tap_scur(), .tap_nib(), .tap_stb());
    always_ff @(posedge clk) begin
        snd <= snd_w; vck <= vck_w;
    end
endmodule
