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

// sim/rm_edge6258.sv - wrapper of the "CS together with WR" gate of the MSM6258, CPU version (added in 1.1): rmMSM6258
// with the default parameters. No reference model.
module rm_edge6258 (
    input  logic        clk, cen, rst,
    input  logic [7:0]  din,
    input  logic        cs_n, wr_n, dc, res_pin,
    output logic        playm, recm
);
    rmMSM6258 u6258 (
        .clk(clk), .cen(cen), .rst(rst), .sel(2'd1), .mode4b(1'b1), .din(din), .dout(), .dout_oe(),
        .cs_n(cs_n), .rd_n(1'b1), .wr_n(wr_n), .dc(dc), .res_pin(res_pin),
        .vck(), .mck(), .playm(playm), .recm(recm), .ovf(), .snd(), .snd_sample(),
        .sock(), .daso(), .sick(1'b0), .adsi(1'b0), .iad_ead(1'b1),
        .mpu(1'b1), .rec_play(1'b0), .st_sp(1'b0), .pause(1'b0), .vds(1'b0), .frst(1'b0), .ca(3'd0), .ovf_fst(),
        .a_out(), .d_sram(1'b0), .rams(2'b00), .ras_oe_n(), .cas_n(), .we_n(),
        .ss_addr('0), .ss_wdata('0), .ss_we(1'b0), .ss_rdata(),
        .tap_pred(), .tap_idx(), .tap_scur(), .tap_nib(), .tap_stb());
endmodule
