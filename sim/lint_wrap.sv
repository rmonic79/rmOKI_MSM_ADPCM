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

// sim/lint_wrap.sv - LINT-ONLY wrappers for the configurations that change the save-state map and
// for the parametric top (an enum cannot be passed from the command line).
module lw_6258sa import rmOKIADPCM_pkg::*; (
    input logic clk, cen, rst, mode4b, cs_n, rd_n, wr_n, dc, res_pin, sick, adsi, iad_ead, mpu, rec_play, st_sp, pause, vds, frst, d_sram,
    input logic [1:0] sel, rams, input logic [7:0] din, input logic [2:0] ca, input logic [4:0] ss_addr, input logic [31:0] ss_wdata, input logic ss_we,
    output logic [7:0] dout, output logic dout_oe, vck, mck, playm, recm, ovf, snd_sample, sock, daso, ovf_fst, ras_oe_n, cas_n, we_n,
    output logic [11:0] snd, output logic [18:0] a_out, output logic [31:0] ss_rdata);
    rmMSM6258 #(.P6258_SA(1), .P_ENC_EN(1), .P6258_MEM(MEM_SRAM_ROM)) u (.*, .ss_addr(ss_addr[u.SS_AW-1:0]),
        .tap_pred(), .tap_idx(), .tap_scur(), .tap_nib(), .tap_stb());
endmodule
module lw_5218min import rmOKIADPCM_pkg::*; (
    input logic clk, cen, rst, mode4b, ana_syn, adsi, sick, das, bin_toc, res_pin, input logic [1:0] sel, input logic [3:0] din,
    input logic [4:0] ss_addr, input logic [31:0] ss_wdata, input logic ss_we,
    output logic [3:0] dout, output logic dout_oe, scon_n, sock, so, vck, snd_sample, output logic [11:0] snd, output logic [31:0] ss_rdata);
    rmMSM5218 #(.P_SER_EN(0), .P_ENC_EN(0), .P_VER_TAPS(1)) u (.*, .ss_addr(ss_addr[u.SS_AW-1:0]),
        .tap_pred(), .tap_idx(), .tap_scur(), .tap_nib(), .tap_stb());
endmodule
module lw_top_5205 import rmOKIADPCM_pkg::*; (
    input logic clk, cen, rst, mode4b, res_pin, ana_syn, das, bin_toc, adsi, sick, iad_ead, cs_n, rd_n, wr_n, dc, mpu, rec_play, st_sp, pause, vds, frst, d_sram, ss, rom_ok, ss_we,
    input logic [1:0] sel, rams, input logic [7:0] din, ibus_in, rom_data, input logic [2:0] ca, input logic [4:0] ss_addr, input logic [31:0] ss_wdata,
    output logic vck, snd_sample, dout_oe, scon_n, so, sock, daso, mck, playm, recm, ovf, ovf_fst, ras_oe_n, cas_n, we_n, ibus_oe, tap_stb,
    output logic [11:0] snd, tap_pred, output logic [7:0] dout, output logic [18:0] a_out, output logic [3:0] ibus_out, tap_nib, output logic [17:0] rom_addr,
    output logic [31:0] ss_rdata, output logic [5:0] tap_idx, output logic [10:0] tap_scur, output logic signed [13:0] snd_mix);
    rmOKIADPCM #(.P_VARIANT(V5205)) u (.*);
endmodule
module lw_top_5218 import rmOKIADPCM_pkg::*; (
    input logic clk, cen, rst, mode4b, res_pin, ana_syn, das, bin_toc, adsi, sick, iad_ead, cs_n, rd_n, wr_n, dc, mpu, rec_play, st_sp, pause, vds, frst, d_sram, ss, rom_ok, ss_we,
    input logic [1:0] sel, rams, input logic [7:0] din, ibus_in, rom_data, input logic [2:0] ca, input logic [4:0] ss_addr, input logic [31:0] ss_wdata,
    output logic vck, snd_sample, dout_oe, scon_n, so, sock, daso, mck, playm, recm, ovf, ovf_fst, ras_oe_n, cas_n, we_n, ibus_oe, tap_stb,
    output logic [11:0] snd, tap_pred, output logic [7:0] dout, output logic [18:0] a_out, output logic [3:0] ibus_out, tap_nib, output logic [17:0] rom_addr,
    output logic [31:0] ss_rdata, output logic [5:0] tap_idx, output logic [10:0] tap_scur, output logic signed [13:0] snd_mix);
    rmOKIADPCM #(.P_VARIANT(V5218)) u (.*);
endmodule
module lw_top_6258 import rmOKIADPCM_pkg::*; (
    input logic clk, cen, rst, mode4b, res_pin, ana_syn, das, bin_toc, adsi, sick, iad_ead, cs_n, rd_n, wr_n, dc, mpu, rec_play, st_sp, pause, vds, frst, d_sram, ss, rom_ok, ss_we,
    input logic [1:0] sel, rams, input logic [7:0] din, ibus_in, rom_data, input logic [2:0] ca, input logic [4:0] ss_addr, input logic [31:0] ss_wdata,
    output logic vck, snd_sample, dout_oe, scon_n, so, sock, daso, mck, playm, recm, ovf, ovf_fst, ras_oe_n, cas_n, we_n, ibus_oe, tap_stb,
    output logic [11:0] snd, tap_pred, output logic [7:0] dout, output logic [18:0] a_out, output logic [3:0] ibus_out, tap_nib, output logic [17:0] rom_addr,
    output logic [31:0] ss_rdata, output logic [5:0] tap_idx, output logic [10:0] tap_scur, output logic signed [13:0] snd_mix);
    rmOKIADPCM #(.P_VARIANT(V6258)) u (.*);
endmodule
module lw_top_6295 import rmOKIADPCM_pkg::*; (
    input logic clk, cen, rst, mode4b, res_pin, ana_syn, das, bin_toc, adsi, sick, iad_ead, cs_n, rd_n, wr_n, dc, mpu, rec_play, st_sp, pause, vds, frst, d_sram, ss, rom_ok, ss_we,
    input logic [1:0] sel, rams, input logic [7:0] din, ibus_in, rom_data, input logic [2:0] ca, input logic [4:0] ss_addr, input logic [31:0] ss_wdata,
    output logic vck, snd_sample, dout_oe, scon_n, so, sock, daso, mck, playm, recm, ovf, ovf_fst, ras_oe_n, cas_n, we_n, ibus_oe, tap_stb,
    output logic [11:0] snd, tap_pred, output logic [7:0] dout, output logic [18:0] a_out, output logic [3:0] ibus_out, tap_nib, output logic [17:0] rom_addr,
    output logic [31:0] ss_rdata, output logic [5:0] tap_idx, output logic [10:0] tap_scur, output logic signed [13:0] snd_mix);
    rmOKIADPCM #(.P_VARIANT(V6295)) u (.*);
endmodule
module lw_top_6585 import rmOKIADPCM_pkg::*; (
    input logic clk, cen, rst, mode4b, res_pin, ana_syn, das, bin_toc, adsi, sick, iad_ead, cs_n, rd_n, wr_n, dc, mpu, rec_play, st_sp, pause, vds, frst, d_sram, ss, rom_ok, ss_we,
    input logic [1:0] sel, rams, input logic [7:0] din, ibus_in, rom_data, input logic [2:0] ca, input logic [4:0] ss_addr, input logic [31:0] ss_wdata,
    output logic vck, snd_sample, dout_oe, scon_n, so, sock, daso, mck, playm, recm, ovf, ovf_fst, ras_oe_n, cas_n, we_n, ibus_oe, tap_stb,
    output logic [11:0] snd, tap_pred, output logic [7:0] dout, output logic [18:0] a_out, output logic [3:0] ibus_out, tap_nib, output logic [17:0] rom_addr,
    output logic [31:0] ss_rdata, output logic [5:0] tap_idx, output logic [10:0] tap_scur, output logic signed [13:0] snd_mix);
    rmOKIADPCM #(.P_VARIANT(V6585)) u (.*);
endmodule
