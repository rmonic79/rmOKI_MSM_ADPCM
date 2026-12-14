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

// ---------------------------------------------------------------------------
// rtl/rmOKIADPCM.sv  -  PARAMETRIC top: a single generate that instantiates the shell
// of the chosen variant (docs/13 section 4.2). The ports are the UNION of the ports of
// the five shells: the inputs the variant does not have are ignored, the outputs it
// does not have are tied to constants INSIDE the branch. P_VARIANT has no default: it
// must be given.
//
// For the MEASUREMENT of area and timing the shell of the variant is used, not this
// top (docs/13 section 4.2: the extra ports would distort the number).
// Width of ss_addr: the one of the largest variant (5 bits), the extra bits are
// ignored by the chosen shell (which compares only its own SS_AW bits).
// ---------------------------------------------------------------------------
module rmOKIADPCM
    import rmOKIADPCM_pkg::*;
#(
    parameter variant_e      P_VARIANT,                              // no default: it must be given
    parameter bit            P_SS           = 1'b1,
    parameter bit            P_VER_TAPS     = 1'b0,
    parameter tbl_src_e      P_TBL_SRC      = TBL_MEAS,
    parameter bit            P_SER_EN       = dflt_ser_en(P_VARIANT),
    parameter bit            P_ENC_EN       = dflt_enc_en(P_VARIANT),
    parameter bit            P6258_SA       = 1'b0,
    parameter  int SS_AW_MAX = 5
)(
    input  logic              clk,
    input  logic              cen,
    input  logic              rst,
    // common
    input  logic [1:0]        sel,          // S1/S2, SAM1/SAM2 (not on the 6295)
    input  logic              mode4b,       // 4B/3B (5205, 5218, 6258)
    input  logic              res_pin,      // RESET / AC / inverted RESET (active low on the 6295 only)
    output logic              vck,
    output logic [11:0]       snd,
    output logic signed [13:0] snd_mix,     // MSM6295 only (0 on the other variants): the mix before the 12-bit limit
    output logic              snd_sample,
    // 5205 / 5218 / 6585: D0..D3; 6258: D0..D7
    input  logic [7:0]        din,
    output logic [7:0]        dout,
    output logic              dout_oe,
    // 5218
    input  logic              ana_syn,
    input  logic              das,
    input  logic              bin_toc,
    output logic              scon_n,
    output logic              so,
    // 5218 / 6258 serial paths
    input  logic              adsi,
    input  logic              sick,
    output logic              sock,
    output logic              daso,
    input  logic              iad_ead,
    // 6258 CPU bus
    input  logic              cs_n,
    input  logic              rd_n,
    input  logic              wr_n,
    input  logic              dc,
    output logic              mck,
    output logic              playm,
    output logic              recm,
    output logic              ovf,
    // 6258 stand-alone
    input  logic              mpu,
    input  logic              rec_play,
    input  logic              st_sp,
    input  logic              pause,
    input  logic              vds,
    input  logic              frst,
    input  logic [2:0]        ca,
    output logic              ovf_fst,
    output logic [18:0]       a_out,
    input  logic              d_sram,
    input  logic [1:0]        rams,
    output logic              ras_oe_n,
    output logic              cas_n,
    output logic              we_n,
    // 6295
    input  logic              ss,
    input  logic [7:0]        ibus_in,
    output logic [3:0]        ibus_out,
    output logic              ibus_oe,
    output logic [17:0]       rom_addr,
    input  logic [7:0]        rom_data,
    input  logic              rom_ok,
    // save state
    input  logic [SS_AW_MAX-1:0] ss_addr,
    input  logic [31:0]       ss_wdata,
    input  logic              ss_we,
    output logic [31:0]       ss_rdata,
    output logic [11:0]       tap_pred,
    output logic [5:0]        tap_idx,
    output logic [10:0]       tap_scur,
    output logic [3:0]        tap_nib,
    output logic              tap_stb
);
    generate
        if (P_VARIANT == V5205) begin : g_5205
            rmMSM5205 #(.P_SS(P_SS), .P_VER_TAPS(P_VER_TAPS), .P_TBL_SRC(P_TBL_SRC)) u (
                .clk, .cen, .rst, .sel, .mode4b, .din(din[3:0]), .res_pin, .vck, .snd, .snd_sample,
                .ss_addr(ss_addr[u.SS_AW-1:0]), .ss_wdata, .ss_we, .ss_rdata,
                .tap_pred, .tap_idx, .tap_scur, .tap_nib, .tap_stb);
            assign dout = '0; assign dout_oe = 1'b0; assign scon_n = 1'b1; assign so = 1'b0; assign sock = 1'b0; assign daso = 1'b0;
            assign mck = 1'b0; assign playm = 1'b0; assign recm = 1'b0; assign ovf = 1'b0; assign ovf_fst = 1'b0;
            assign a_out = '0; assign ras_oe_n = 1'b1; assign cas_n = 1'b1; assign we_n = 1'b1;
            assign ibus_out = '0; assign ibus_oe = 1'b0; assign rom_addr = '0; assign snd_mix = '0;
        end else if (P_VARIANT == V6585) begin : g_6585
            rmMSM6585 #(.P_SS(P_SS), .P_VER_TAPS(P_VER_TAPS), .P_TBL_SRC(P_TBL_SRC)) u (
                .clk, .cen, .rst, .sel, .din(din[3:0]), .res_pin, .vck, .snd, .snd_sample,
                .ss_addr(ss_addr[u.SS_AW-1:0]), .ss_wdata, .ss_we, .ss_rdata,
                .tap_pred, .tap_idx, .tap_scur, .tap_nib, .tap_stb);
            assign dout = '0; assign dout_oe = 1'b0; assign scon_n = 1'b1; assign so = 1'b0; assign sock = 1'b0; assign daso = 1'b0;
            assign mck = 1'b0; assign playm = 1'b0; assign recm = 1'b0; assign ovf = 1'b0; assign ovf_fst = 1'b0;
            assign a_out = '0; assign ras_oe_n = 1'b1; assign cas_n = 1'b1; assign we_n = 1'b1;
            assign ibus_out = '0; assign ibus_oe = 1'b0; assign rom_addr = '0; assign snd_mix = '0;
        end else if (P_VARIANT == V5218) begin : g_5218
            logic [3:0] dout4;
            rmMSM5218 #(.P_SS(P_SS), .P_VER_TAPS(P_VER_TAPS), .P_TBL_SRC(P_TBL_SRC), .P_ENC_EN(P_ENC_EN), .P_SER_EN(P_SER_EN)) u (
                .clk, .cen, .rst, .sel, .mode4b, .ana_syn, .din(din[3:0]), .dout(dout4), .dout_oe,
                .adsi, .sick, .scon_n, .sock, .so, .das, .bin_toc, .res_pin, .vck, .snd, .snd_sample,
                .ss_addr(ss_addr[u.SS_AW-1:0]), .ss_wdata, .ss_we, .ss_rdata,
                .tap_pred, .tap_idx, .tap_scur, .tap_nib, .tap_stb);
            assign dout = {4'b0000, dout4}; assign daso = 1'b0;
            assign mck = 1'b0; assign playm = 1'b0; assign recm = 1'b0; assign ovf = 1'b0; assign ovf_fst = 1'b0;
            assign a_out = '0; assign ras_oe_n = 1'b1; assign cas_n = 1'b1; assign we_n = 1'b1;
            assign ibus_out = '0; assign ibus_oe = 1'b0; assign rom_addr = '0; assign snd_mix = '0;
        end else if (P_VARIANT == V6258) begin : g_6258
            rmMSM6258 #(.P_SS(P_SS), .P_VER_TAPS(P_VER_TAPS), .P_TBL_SRC(P_TBL_SRC), .P6258_SA(P6258_SA), .P_SER_EN(P_SER_EN), .P_ENC_EN(P_ENC_EN)) u (
                .clk, .cen, .rst, .sel, .mode4b, .din, .dout, .dout_oe, .cs_n, .rd_n, .wr_n, .dc, .res_pin,
                .vck, .mck, .playm, .recm, .ovf, .snd, .snd_sample, .sock, .daso, .sick, .adsi, .iad_ead,
                .mpu, .rec_play, .st_sp, .pause, .vds, .frst, .ca, .ovf_fst, .a_out, .d_sram, .rams, .ras_oe_n, .cas_n, .we_n,
                .ss_addr(ss_addr[u.SS_AW-1:0]), .ss_wdata, .ss_we, .ss_rdata,
                .tap_pred, .tap_idx, .tap_scur, .tap_nib, .tap_stb);
            assign scon_n = 1'b1; assign so = 1'b0;
            assign ibus_out = '0; assign ibus_oe = 1'b0; assign rom_addr = '0; assign snd_mix = '0;
        end else begin : g_6295
            rmMSM6295 #(.P_SS(P_SS), .P_VER_TAPS(P_VER_TAPS), .P_TBL_SRC(P_TBL_SRC)) u (
                .clk, .cen, .rst, .ss, .ibus_in, .ibus_out, .ibus_oe, .cs_n, .wr_n, .rd_n, .res_pin,
                .rom_addr, .rom_data, .rom_ok, .snd, .snd_mix, .snd_sample,
                .ss_addr(ss_addr[u.SS_AW-1:0]), .ss_wdata, .ss_we, .ss_rdata,
                .tap_pred, .tap_idx, .tap_scur, .tap_nib, .tap_stb);
            assign vck = 1'b0; assign dout = '0; assign dout_oe = 1'b0; assign scon_n = 1'b1; assign so = 1'b0; assign sock = 1'b0; assign daso = 1'b0;
            assign mck = 1'b0; assign playm = 1'b0; assign recm = 1'b0; assign ovf = 1'b0; assign ovf_fst = 1'b0;
            assign a_out = '0; assign ras_oe_n = 1'b1; assign cas_n = 1'b1; assign we_n = 1'b1;
        end
    endgenerate
    /* verilator lint_off UNUSEDSIGNAL */
    wire unused_ok = (^sel) ^ mode4b ^ (^din) ^ ana_syn ^ das ^ bin_toc ^ adsi ^ sick ^ iad_ead ^ cs_n ^ rd_n ^ wr_n ^ dc ^
                     mpu ^ rec_play ^ st_sp ^ pause ^ vds ^ frst ^ (^ca) ^ d_sram ^ (^rams) ^ ss ^ (^ibus_in) ^ (^rom_data) ^ rom_ok ^ (^ss_addr);
    /* verilator lint_on UNUSEDSIGNAL */
endmodule
