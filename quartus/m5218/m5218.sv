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

// quartus/m5218/m5218.sv - MEASUREMENT wrapper: every port of the module registered inside the wrapper, and nothing
// else (docs/13 section 4.12.2). Area and timing are always measured with P_VER_TAPS = 0.
module m5218(
    input  logic        clk,
    input  logic        cen,
    input  logic        rst,
    input  logic [1:0]  sel,
    input  logic        mode4b,
    input  logic        ana_syn,
    input  logic [3:0]  din,
    input  logic        adsi,
    input  logic        sick,
    input  logic        das,
    input  logic        bin_toc,
    input  logic        res_pin,
    input  logic [2:0]  ss_addr,
    input  logic [31:0] ss_wdata,
    input  logic        ss_we,
    output logic [31:0] ss_rdata,
    output logic [3:0]  dout,
    output logic        dout_oe,
    output logic        scon_n,
    output logic        sock,
    output logic        so,
    output logic [11:0] snd,
    output logic        snd_sample,
    output logic        vck
);
    logic cen_q, rst_q, m4_q, as_q, adsi_q, sick_q, das_q, bt_q, rp_q, we_q; logic [1:0] sel_q; logic [2:0] sa_q; logic [3:0] din_q; logic [31:0] wd_q;
    always_ff @(posedge clk) begin
        cen_q <= cen; rst_q <= rst; m4_q <= mode4b; as_q <= ana_syn; din_q <= din; adsi_q <= adsi; sick_q <= sick; das_q <= das; bt_q <= bin_toc;
        sel_q <= sel; rp_q <= res_pin; sa_q <= ss_addr; wd_q <= ss_wdata; we_q <= ss_we;
    end
    logic [11:0] snd_w; logic vck_w, ss_w, oe_w, scon_w, sock_w, so_w; logic [3:0] dout_w; logic [31:0] rd_w;
    rmMSM5218 #(.P_SS(1), .P_VER_TAPS(0)) u_chip(
        .clk(clk), .cen(cen_q), .rst(rst_q), .sel(sel_q), .mode4b(m4_q), .ana_syn(as_q), .din(din_q), .dout(dout_w), .dout_oe(oe_w),
        .adsi(adsi_q), .sick(sick_q), .scon_n(scon_w), .sock(sock_w), .so(so_w), .das(das_q), .bin_toc(bt_q), .res_pin(rp_q),
        .vck(vck_w), .snd(snd_w), .snd_sample(ss_w),
        .ss_addr(sa_q), .ss_wdata(wd_q), .ss_we(we_q), .ss_rdata(rd_w),
        .tap_pred(), .tap_idx(), .tap_scur(), .tap_nib(), .tap_stb());
    always_ff @(posedge clk) begin
        snd <= snd_w; vck <= vck_w; snd_sample <= ss_w; ss_rdata <= rd_w; dout <= dout_w; dout_oe <= oe_w; scon_n <= scon_w; sock <= sock_w; so <= so_w;
    end
endmodule
