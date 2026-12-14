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

// sim/rm_edge6295.sv - wrapper of the "edge cases" gate of the MSM6295 (added in 1.1): rmMSM6295 with the default
// parameters and, in addition, only the verification taps (P_VER_TAPS: the nibble given to the core and its strobe).
// No reference model.
module rm_edge6295 (
    input  logic        clk, cen, rst, ss,
    input  logic [7:0]  ibus_in,
    output logic [3:0]  ibus_out,
    input  logic        cs_n, wr_n, rd_n, res_pin,
    output logic [17:0] rom_addr,
    input  logic [7:0]  rom_data,
    input  logic        rom_ok,
    output logic [11:0] snd,
    output logic signed [13:0] snd_mix,
    output logic        snd_sample,
    output logic [3:0]  tap_nib,
    output logic        tap_stb
);
    rmMSM6295 #(.P_VER_TAPS(1'b1)) u_chip (
        .clk(clk), .cen(cen), .rst(rst), .ss(ss), .ibus_in(ibus_in), .ibus_out(ibus_out), .ibus_oe(),
        .cs_n(cs_n), .wr_n(wr_n), .rd_n(rd_n), .res_pin(res_pin),
        .rom_addr(rom_addr), .rom_data(rom_data), .rom_ok(rom_ok), .snd(snd), .snd_mix(snd_mix), .snd_sample(snd_sample),
        .ss_addr('0), .ss_wdata('0), .ss_we(1'b0), .ss_rdata(),
        .tap_pred(), .tap_idx(), .tap_scur(), .tap_nib(tap_nib), .tap_stb(tap_stb));
endmodule
