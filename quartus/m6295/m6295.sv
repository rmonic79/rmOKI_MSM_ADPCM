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

// quartus/m6295/m6295.sv - MEASUREMENT wrapper: every port of the module registered inside the wrapper, and nothing
// else (docs/13 section 4.12.2). Area and timing are always measured with P_VER_TAPS = 0.
module m6295(
    input  logic        clk,
    input  logic        cen,
    input  logic        rst,
    input  logic        ss,
    input  logic [7:0]  ibus_in,
    input  logic        cs_n,
    input  logic        wr_n,
    input  logic        rd_n,
    input  logic        res_pin,
    input  logic [7:0]  rom_data,
    input  logic        rom_ok,
    input  logic [4:0]  ss_addr,
    input  logic [31:0] ss_wdata,
    input  logic        ss_we,
    output logic [31:0] ss_rdata,
    output logic [3:0]  ibus_out,
    output logic        ibus_oe,
    output logic [17:0] rom_addr,
    output logic [11:0] snd,
    output logic signed [13:0] snd_mix,
    output logic        snd_sample
);
    logic cen_q, rst_q, ss_q, cs_q, wr_q, rd_q, rp_q, ok_q, we_q; logic [7:0] ib_q, rd_q8; logic [4:0] sa_q; logic [31:0] wd_q;
    always_ff @(posedge clk) begin
        cen_q <= cen; rst_q <= rst; ss_q <= ss; ib_q <= ibus_in; cs_q <= cs_n; wr_q <= wr_n; rd_q <= rd_n; rp_q <= res_pin; rd_q8 <= rom_data; ok_q <= rom_ok;
        sa_q <= ss_addr; wd_q <= ss_wdata; we_q <= ss_we;
    end
    logic [3:0] ibo_w; logic oe_w, ss_w; logic [17:0] ra_w; logic [11:0] snd_w; logic signed [13:0] mix_w; logic [31:0] rdw;
    rmMSM6295 #(.P_SS(1), .P_VER_TAPS(0)) u_chip(
        .clk(clk), .cen(cen_q), .rst(rst_q), .ss(ss_q), .ibus_in(ib_q), .ibus_out(ibo_w), .ibus_oe(oe_w),
        .cs_n(cs_q), .wr_n(wr_q), .rd_n(rd_q), .res_pin(rp_q), .rom_addr(ra_w), .rom_data(rd_q8), .rom_ok(ok_q),
        .snd(snd_w), .snd_mix(mix_w), .snd_sample(ss_w),
        .ss_addr(sa_q), .ss_wdata(wd_q), .ss_we(we_q), .ss_rdata(rdw),
        .tap_pred(), .tap_idx(), .tap_scur(), .tap_nib(), .tap_stb());
    always_ff @(posedge clk) begin
        ibus_out <= ibo_w; ibus_oe <= oe_w; rom_addr <= ra_w; snd <= snd_w; snd_mix <= mix_w; snd_sample <= ss_w; ss_rdata <= rdw;
    end
endmodule
