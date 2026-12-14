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

// sim/rm_t1.sv - wrapper of the T1 target (manufacturer gates and bench invariants, WITHOUT any reference model).
// It holds one instance per shell, plus three bare cores for gate G2 (2:1 ratio of the 3-bit
// mode: P_MODE = M3 exists only for this). Every port carries the prefix of its variant.
// RM_BANCO is defined by the build: no degenerate table is used here anyway (P_TBL_SRC = TBL_MEAS).
module rm_t1
    import rmOKIADPCM_pkg::*;
(
    input  logic        clk,
    input  logic        cen,
    input  logic        rst,
    // ---- MSM5205 (P_VER_TAPS = 1 to observe the capture and the nibble) ----
    input  logic [1:0]  a_sel,
    input  logic        a_mode4b,
    input  logic [3:0]  a_din,
    input  logic        a_res_pin,
    output logic        a_vck,
    output logic [11:0] a_snd,
    output logic        a_snd_sample,
    input  logic [4:0]  a_ss_addr,
    input  logic [31:0] a_ss_wdata,
    input  logic        a_ss_we,
    output logic [31:0] a_ss_rdata,
    output logic        a_tap_stb,
    output logic [3:0]  a_tap_nib,
    output logic [11:0] a_tap_pred,
    output logic [5:0]  a_tap_idx,
    output logic [10:0] a_tap_scur,
    // ---- MSM5218 (synthesis; analysis with b_ana_syn = 1 and the serial path ADSI/SICK) ----
    input  logic [1:0]  b_sel,
    input  logic        b_mode4b,
    input  logic        b_ana_syn,
    input  logic [3:0]  b_din,
    output logic [3:0]  b_dout,
    input  logic        b_adsi,
    input  logic        b_sick,
    input  logic        b_das,
    input  logic        b_bin_toc,
    input  logic        b_res_pin,
    output logic        b_vck,
    output logic [11:0] b_snd,
    output logic        b_snd_sample,
    output logic        b_tap_stb,
    output logic        b_sock,
    output logic        b_so,
    output logic        b_scon_n,
    // ---- MSM6585 ----
    input  logic [1:0]  e_sel,
    input  logic [3:0]  e_din,
    input  logic        e_res_pin,
    output logic        e_vck,
    output logic [11:0] e_snd,
    output logic        e_snd_sample,
    output logic        e_tap_stb,
    // ---- MSM6258, CPU version ----
    input  logic [1:0]  c_sel,
    input  logic        c_mode4b,
    input  logic [7:0]  c_din,
    output logic [7:0]  c_dout,
    output logic        c_dout_oe,
    input  logic        c_cs_n,
    input  logic        c_rd_n,
    input  logic        c_wr_n,
    input  logic        c_dc,
    input  logic        c_res_pin,
    output logic        c_vck,
    output logic        c_mck,
    output logic        c_playm,
    output logic        c_recm,
    output logic        c_ovf,
    output logic [11:0] c_snd,
    output logic        c_snd_sample,
    output logic        c_tap_stb,
    output logic [3:0]  c_tap_nib,
    // ---- MSM6295 ----
    input  logic        d_ss,
    input  logic [7:0]  d_ibus_in,
    output logic [3:0]  d_ibus_out,
    output logic        d_ibus_oe,
    input  logic        d_cs_n,
    input  logic        d_wr_n,
    input  logic        d_rd_n,
    input  logic        d_res_pin,
    output logic [17:0] d_rom_addr,
    input  logic [7:0]  d_rom_data,
    input  logic        d_rom_ok,
    output logic [11:0] d_snd,
    output logic        d_snd_sample,
    input  logic [4:0]  d_ss_addr,
    input  logic [31:0] d_ss_wdata,
    input  logic        d_ss_we,
    output logic [31:0] d_ss_rdata,
    output logic        d_tap_stb,
    output logic [3:0]  d_tap_nib,
    // ---- bare cores for G2: M3 with the HIGH map, M3 with the LOW map, M4 ----
    input  logic        k_ld_stb,
    input  logic [3:0]  k_ln,
    output logic [11:0] k3h_pred,
    output logic [11:0] k3l_pred,
    output logic [11:0] k4_pred,
    output logic        k_busy,
    // ---- derived constants, read by the bench ----
    output int          a_ss_words,
    output int          a_ssw,
    output int          d_ss_words,
    output int          d_ssw,
    output int          c_ss_words,
    output int          c_ssw,
    output int          b_ss_words,
    output int          b_ssw,
    output int          e_ss_words,
    output int          e_ssw
);
    rmMSM5205 #(.P_VER_TAPS(1)) u5205 (
        .clk, .cen, .rst, .sel(a_sel), .mode4b(a_mode4b), .din(a_din), .res_pin(a_res_pin),
        .vck(a_vck), .snd(a_snd), .snd_sample(a_snd_sample),
        .ss_addr(a_ss_addr[u5205.SS_AW-1:0]), .ss_wdata(a_ss_wdata), .ss_we(a_ss_we), .ss_rdata(a_ss_rdata),
        .tap_pred(a_tap_pred), .tap_idx(a_tap_idx), .tap_scur(a_tap_scur), .tap_nib(a_tap_nib), .tap_stb(a_tap_stb));
    assign a_ss_words = u5205.SS_WORDS; assign a_ssw = u5205.SSW;

    logic b_dout_oe;
    rmMSM5218 #(.P_VER_TAPS(1)) u5218 (
        .clk, .cen, .rst, .sel(b_sel), .mode4b(b_mode4b), .ana_syn(b_ana_syn), .din(b_din), .dout(b_dout), .dout_oe(b_dout_oe),
        .adsi(b_adsi), .sick(b_sick), .scon_n(b_scon_n), .sock(b_sock), .so(b_so), .das(b_das), .bin_toc(b_bin_toc), .res_pin(b_res_pin),
        .vck(b_vck), .snd(b_snd), .snd_sample(b_snd_sample),
        .ss_addr('0), .ss_wdata('0), .ss_we(1'b0), .ss_rdata(),
        .tap_pred(), .tap_idx(), .tap_scur(), .tap_nib(), .tap_stb(b_tap_stb));
    assign b_ss_words = u5218.SS_WORDS; assign b_ssw = u5218.SSW;

    rmMSM6585 #(.P_VER_TAPS(1)) u6585 (
        .clk, .cen, .rst, .sel(e_sel), .din(e_din), .res_pin(e_res_pin),
        .vck(e_vck), .snd(e_snd), .snd_sample(e_snd_sample),
        .ss_addr('0), .ss_wdata('0), .ss_we(1'b0), .ss_rdata(),
        .tap_pred(), .tap_idx(), .tap_scur(), .tap_nib(), .tap_stb(e_tap_stb));
    assign e_ss_words = u6585.SS_WORDS; assign e_ssw = u6585.SSW;

    rmMSM6258 #(.P_VER_TAPS(1)) u6258 (
        .clk, .cen, .rst, .sel(c_sel), .mode4b(c_mode4b), .din(c_din), .dout(c_dout), .dout_oe(c_dout_oe),
        .cs_n(c_cs_n), .rd_n(c_rd_n), .wr_n(c_wr_n), .dc(c_dc), .res_pin(c_res_pin),
        .vck(c_vck), .mck(c_mck), .playm(c_playm), .recm(c_recm), .ovf(c_ovf), .snd(c_snd), .snd_sample(c_snd_sample),
        .sock(), .daso(), .sick(1'b0), .adsi(1'b0), .iad_ead(1'b1),
        .mpu(1'b1), .rec_play(1'b0), .st_sp(1'b0), .pause(1'b0), .vds(1'b0), .frst(1'b0), .ca(3'd0), .ovf_fst(),
        .a_out(), .d_sram(1'b0), .rams(2'b00), .ras_oe_n(), .cas_n(), .we_n(),
        .ss_addr('0), .ss_wdata('0), .ss_we(1'b0), .ss_rdata(),
        .tap_pred(), .tap_idx(), .tap_scur(), .tap_nib(c_tap_nib), .tap_stb(c_tap_stb));
    assign c_ss_words = u6258.SS_WORDS; assign c_ssw = u6258.SSW;

    rmMSM6295 #(.P_VER_TAPS(1)) u6295 (
        .clk, .cen, .rst, .ss(d_ss), .ibus_in(d_ibus_in), .ibus_out(d_ibus_out), .ibus_oe(d_ibus_oe),
        .cs_n(d_cs_n), .wr_n(d_wr_n), .rd_n(d_rd_n), .res_pin(d_res_pin),
        .rom_addr(d_rom_addr), .rom_data(d_rom_data), .rom_ok(d_rom_ok), .snd(d_snd), .snd_mix(), .snd_sample(d_snd_sample),
        .ss_addr(d_ss_addr[u6295.SS_AW-1:0]), .ss_wdata(d_ss_wdata), .ss_we(d_ss_we), .ss_rdata(d_ss_rdata),
        .tap_pred(), .tap_idx(), .tap_scur(), .tap_nib(d_tap_nib), .tap_stb(d_tap_stb));
    assign d_ss_words = u6295.SS_WORDS; assign d_ssw = u6295.SSW;

    // bare cores: the same save-state map as the 5205 (irrelevant: P_SS = 0)
    logic [11:0] k_pcm_unused [0:2]; logic [10:0] k_scur_unused [0:2]; logic [5:0] k_idx_unused [0:2];
    logic [11:0] k_pcmch_unused [0:2]; logic k_busy3h, k_busy3l, k_busy4;
    rmOKIADPCM_core #(.P_VARIANT(V5205), .P_MODE(M3), .P_MODE3_MAP(HIGH), .P_SS(0)) uk3h (
        .clk, .rst, .core_rst(1'b0), .ld_stb(k_ld_stb), .ln_i(k_ln), .ch_i(1'b0), .mode3_i(1'b1), .out_stb(1'b0),
        .ch_init_stb(1'b0), .init_idx_i('0), .pcm_o(k_pcm_unused[0]), .pcm_ch_o(k_pcmch_unused[0]), .busy_o(k_busy3h),
        .pred_o(k3h_pred), .s_cur_o(k_scur_unused[0]), .idx_o(k_idx_unused[0]), .ss_do(), .ss_di('0), .ss_wsel(1'b0));
    rmOKIADPCM_core #(.P_VARIANT(V6258), .P_MODE(M3), .P_MODE3_MAP(LOW), .P_SS(0), .P_CH_INIT(0), .P_OVF(WRAP)) uk3l (
        .clk, .rst, .core_rst(1'b0), .ld_stb(k_ld_stb), .ln_i(k_ln), .ch_i(1'b0), .mode3_i(1'b1), .out_stb(1'b0),
        .ch_init_stb(1'b0), .init_idx_i('0), .pcm_o(k_pcm_unused[1]), .pcm_ch_o(k_pcmch_unused[1]), .busy_o(k_busy3l),
        .pred_o(k3l_pred), .s_cur_o(k_scur_unused[1]), .idx_o(k_idx_unused[1]), .ss_do(), .ss_di('0), .ss_wsel(1'b0));
    rmOKIADPCM_core #(.P_VARIANT(V5205), .P_MODE(M4), .P_SS(0)) uk4 (
        .clk, .rst, .core_rst(1'b0), .ld_stb(k_ld_stb), .ln_i(k_ln), .ch_i(1'b0), .mode3_i(1'b0), .out_stb(1'b0),
        .ch_init_stb(1'b0), .init_idx_i('0), .pcm_o(k_pcm_unused[2]), .pcm_ch_o(k_pcmch_unused[2]), .busy_o(k_busy4),
        .pred_o(k4_pred), .s_cur_o(k_scur_unused[2]), .idx_o(k_idx_unused[2]), .ss_do(), .ss_di('0), .ss_wsel(1'b0));
    assign k_busy = k_busy3h | k_busy3l | k_busy4;
endmodule
