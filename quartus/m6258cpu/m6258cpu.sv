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

// quartus/m6258cpu/m6258cpu.sv - MEASUREMENT wrapper: every port of the module registered inside the wrapper, and nothing
// else (docs/13 section 4.12.2). Area and timing are always measured with P_VER_TAPS = 0.
// CPU version (P6258_SA = 0, the default): the configuration the X68000 needs.
module m6258cpu(
    input  logic        clk,
    input  logic        cen,
    input  logic        rst,
    input  logic [1:0]  sel,
    input  logic        mode4b,
    input  logic [7:0]  din,
    input  logic        cs_n,
    input  logic        rd_n,
    input  logic        wr_n,
    input  logic        dc,
    input  logic        res_pin,
    input  logic        sick,
    input  logic        adsi,
    input  logic        iad_ead,
    input  logic        mpu,
    input  logic        rec_play,
    input  logic        st_sp,
    input  logic        pause,
    input  logic        vds,
    input  logic        frst,
    input  logic [2:0]  ca,
    input  logic        d_sram,
    input  logic [1:0]  rams,
    input  logic [4:0]  ss_addr,
    input  logic [31:0] ss_wdata,
    input  logic        ss_we,
    output logic [31:0] ss_rdata,
    output logic [7:0]  dout,
    output logic        dout_oe,
    output logic        vck,
    output logic        mck,
    output logic        playm,
    output logic        recm,
    output logic        ovf,
    output logic [11:0] snd,
    output logic        snd_sample,
    output logic        sock,
    output logic        daso,
    output logic        ovf_fst,
    output logic [18:0] a_out,
    output logic        ras_oe_n,
    output logic        cas_n,
    output logic        we_n
);
    /* verilator lint_off UNUSEDSIGNAL */   // ss_addr is 5 bits wide even where the variant uses 3
    // Width of ss_addr: DERIVED with the same functions and the same arguments the shell uses to compute it. It is NOT
    // written by hand and NOT read from u_chip.SS_AW: a hierarchical identifier inside a constant expression is refused by
    // Quartus 17 ("constant expression cannot contain a hierarchical identifier"). The four parameters that enter the map
    // (P6258_SA, P_SER_EN, P_ENC_EN, TW) are declared HERE and passed to the instance: they cannot diverge.
    localparam bit L_SA  = 1'b0;
    localparam bit L_SER = rmOKIADPCM_pkg::dflt_ser_en(rmOKIADPCM_pkg::V6258);
    localparam bit L_ENC = rmOKIADPCM_pkg::dflt_enc_en(rmOKIADPCM_pkg::V6258);
    localparam int L_TW  = 10;
    localparam int L_AW  = rmOKIADPCM_pkg::ss_aw(rmOKIADPCM_pkg::ss_nwords(
                               rmOKIADPCM_pkg::ss_build(rmOKIADPCM_pkg::V6258, 1,
                                   rmOKIADPCM_pkg::w_acc_of(rmOKIADPCM_pkg::M_PIN),
                                   L_TW, L_SER, L_ENC, L_SA)));
    logic cen_q, rst_q, m4_q, cs_q, rd_q, wr_q, dc_q, rp_q, sick_q, adsi_q, ie_q, mpu_q, rpl_q, stsp_q, pau_q, vds_q, frst_q, dsr_q, we_q;
    logic [1:0] sel_q, rams_q; logic [7:0] din_q; logic [2:0] ca_q; logic [4:0] sa_q; logic [31:0] wd_q;
    always_ff @(posedge clk) begin
        cen_q <= cen; rst_q <= rst; m4_q <= mode4b; din_q <= din; cs_q <= cs_n; rd_q <= rd_n; wr_q <= wr_n; dc_q <= dc; rp_q <= res_pin;
        sick_q <= sick; adsi_q <= adsi; ie_q <= iad_ead; mpu_q <= mpu; rpl_q <= rec_play; stsp_q <= st_sp; pau_q <= pause; vds_q <= vds; frst_q <= frst;
        ca_q <= ca; dsr_q <= d_sram; rams_q <= rams; sel_q <= sel; sa_q <= ss_addr; wd_q <= ss_wdata; we_q <= ss_we;
    end
    logic [7:0] dout_w; logic oe_w, vck_w, mck_w, pl_w, rc_w, ov_w, ss_w, sock_w, daso_w, of_w, ras_w, cas_w, wen_w; logic [11:0] snd_w; logic [18:0] a_w; logic [31:0] rd_w;
    rmMSM6258 #(.P_SS(1), .P_VER_TAPS(0), .P6258_SA(L_SA), .P_SER_EN(L_SER), .P_ENC_EN(L_ENC), .TW(L_TW)) u_chip(
        .clk(clk), .cen(cen_q), .rst(rst_q), .sel(sel_q), .mode4b(m4_q), .din(din_q), .dout(dout_w), .dout_oe(oe_w),
        .cs_n(cs_q), .rd_n(rd_q), .wr_n(wr_q), .dc(dc_q), .res_pin(rp_q),
        .vck(vck_w), .mck(mck_w), .playm(pl_w), .recm(rc_w), .ovf(ov_w), .snd(snd_w), .snd_sample(ss_w),
        .sock(sock_w), .daso(daso_w), .sick(sick_q), .adsi(adsi_q), .iad_ead(ie_q),
        .mpu(mpu_q), .rec_play(rpl_q), .st_sp(stsp_q), .pause(pau_q), .vds(vds_q), .frst(frst_q), .ca(ca_q), .ovf_fst(of_w),
        .a_out(a_w), .d_sram(dsr_q), .rams(rams_q), .ras_oe_n(ras_w), .cas_n(cas_w), .we_n(wen_w),
        .ss_addr(sa_q[L_AW-1:0]), .ss_wdata(wd_q), .ss_we(we_q), .ss_rdata(rd_w),
        .tap_pred(), .tap_idx(), .tap_scur(), .tap_nib(), .tap_stb());
    always_ff @(posedge clk) begin
        dout <= dout_w; dout_oe <= oe_w; vck <= vck_w; mck <= mck_w; playm <= pl_w; recm <= rc_w; ovf <= ov_w; snd <= snd_w; snd_sample <= ss_w;
        sock <= sock_w; daso <= daso_w; ovf_fst <= of_w; a_out <= a_w; ras_oe_n <= ras_w; cas_n <= cas_w; we_n <= wen_w; ss_rdata <= rd_w;
    end
endmodule
