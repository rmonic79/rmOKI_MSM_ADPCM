# 15 - Delivery of the RTL of rmOKI_MSM_ADPCM

The RTL as delivered (2026-09-29); every choice not printed in the data books carries its tag and its section.

## 1. What is in `rtl/` (16 files, 3879 lines at delivery)

| File | Content | Lines at delivery |
|---|---|---|
| `rmOKIADPCM_pkg.sv` | package: enumerations of the variants and of the parameters, `PRED_W = 12`, defaults derived from the variant (`dflt_*`), widths `w_acc_of`/`w_sum_of`/`chw_of`, dividers `div_5205`/`div_6585`/`div_6258`, packed tables (`att_tbl_t` 16 x 9, `slot_t` 4 x 8, `ptr_map_t` 32 x 6), save-state functions (`ss_pos`, `ss_nbits`, `ss_nwords`, `ss_nuseful`, `ss_aw`); includes the map | 251 |
| `rmOKIADPCM_steps.svh` | the MEASURED table: `P_NSTEP = 49`, `P_STEP_W = 11`, `IXW = 6`, `P_STEP_TBL_MEAS` (49 entries 16..1552), `P_IDX_DELTA_MEAS` {-1,-1,-1,-1,+2,+4,+6,+8}, `P_RST_IDX = 0`, `P_IDX_CLAMP = 1`, the degenerate table `TBL_FLAT`, `rm_steps_ok()`; the provenance block and the declaration of coincidence of the 49 (SPECIFICATION sections 0.3.1, 7.8). Included only by the core | 82 |
| `rmOKIADPCM_ss.svh` | the save-state MAP, written once: `ss_build(variant, nch, w_acc, tw, ser, enc, sa)` with the order of the fields (core per channel, then surroundings) and the added fields at the end. Included in the package | 146 |
| `rmOKIADPCM_core.sv` | the core: 12-bit predictor, `idx` 6, `s_cur` 11 (S = 4D), `pcm_r`, sequencer of nine states S_IDLE..S_WR on ONE adder `W_SUM` (15 bits where the 3-bit mode is synthesised, 14 elsewhere), S1 load of sh(3), S2..S4 terms, S5 sum into the predictor with `~acc + 1` and sign extension, S6 index on its own 7-bit adder with clamps 0/48, S7 `s_cur <= ROM[registered idx]`; a single ROM `romstyle = "logic"`; `P_OVF` WRAP / SAT / MSB_INJECT; 3-bit mode with base -1 (`P_MODE3_SHIFT`) and maps HIGH/LOW; `P_NCH` 1 or 4; `ch_init_stb` (centre and index); save state without shadow; guards (`P_D_REG = 0`, `TBL_FLAT` outside the bench, altered table) | 421 |
| `rmOKIADPCM_tick.sv` | timing surroundings of 5205 / 5218 / 6585: phase counter, registered VCK, REGISTERED decoded constants (`T_END`, `T_FALL`, `T_CAP`, `T_OUT`: the only state outside the save state), two-stage synchroniser of the pin, THE THREE reset machines in three generate branches (5205 two falling edges, 6585 rising edges with `dis_pend`, 5218 latch at 3 T), capture/output instants, `ana_stb`/`ana_out_stb` of the 5218 | 313 |
| `rmOKIADPCM_enc.sv` | analysis quantiser (5218, 6258 with `P_ENC_EN`): `dn = x - pred`, magnitude and sign, successive subtractions of sh(0), sh(1), sh(2) -> B2, B1, B0 (exact counterpart of the per-term law), `P_Q_RULE`/`P_Q_SAT`/`P_Q_ZERO`, 3-bit pin map; its own 13-bit adder | 172 |
| `rmOKI_ser.sv` | serial paths: 12-bit input on ADSI/SICK (SICK synchronised and edge-detected, never a clock; "only the last 12 count" for free), 12-bit output MSB first on SO/SOCK (5218: fosc/2 from 10 T; 6258: fosc/16 from 32), SCON active low; attribute `AUTO_SHIFT_REGISTER_RECOGNITION OFF` on the module | 197 |
| `rmOKI_6258_bus.sv` | 6258: divider /1024 /768 /512, registered VCK that always runs, MCK at 80..240 from the even rising edge (phase 2 play / 4 rec), CPU bus (2+1 stages on CS/RD/WR, data and D/C sampled with the edge, `d_out` continuous register, `rd_n` only on `d_oe`), command (SP/PLAY/REC, P4..P0 reversed), status map 94 (and 87), one nibble per VCK period, capture at DIV/2, output at the rising edge, return to the centre at start, `init_idx` from the pointers (`P6258_PTR_LAW`), synchronised AC, PLAYM / RECM (register at the falling edge of VCK) / OVF (80 %), hook for the stand-alone | 379 |
| `rmOKI_6258_mem.sv` | 6258 stand-alone (`P6258_SA = 1`): internal RAM 16 x 13 in MLAB ("logic" fallback), serial write (D0/D1/D4/D5), chain 13 + 8, end comparison at the carry of `cnt_lo`, flag `FST[8]`, ST.SP / PAUSE / FRST with 3 stages, 2 Hz on VCK, SRAM/ROM memory cycle at 240 / 192 + 32 / 208 in the byte period, `A0..A18`, OE/WE/CAS; guards: DRAM (declared, not written), VDS, per-channel pointers | 348 |
| `rmOKI_6295_voice.sv` | 6295: two-state bus (I7 = 1 first byte, I7 = 0 stop, 2nd byte one-hot channel + attenuation), voice table at phrase x 8 (6 bytes read in the free window), ROM fetch per slot {0,8,16,24} with `ROM_LAT = 5` and `rom_ok`, four groups of per-channel registers (`ramstyle = "logic"`), busy at 15 x n, activation and stop at the sample boundary, turn DEC(8) + ATT(9, Horner from the low bit) + MIX(1) x 4 + OUT(1) on its OWN 14-bit adder, re-centred and limited chain, mix laws 0..3, synchronised RESET, busy on I0..I3 | 552 |
| `rmMSM5205.sv` `rmMSM5218.sv` `rmMSM6258.sv` `rmMSM6295.sv` `rmMSM6585.sv` | the five shells: ports = pins of the chip (docs/13 section 4.3) + `clk`/`cen`/`rst`, `snd[11:0]`/`snd_sample`, word-wise save state (`ss_addr` of derived width `SS_AW`), `tap_*` bundle (P_VER_TAPS); the only read point of the save state; in the 5218 also `ana_syn_r` and `d_out_nib` | 117 / 225 / 282 / 139 / 108 |
| `rmOKIADPCM.sv` | parametric top: `P_VARIANT` without default, a `generate` that instantiates the shell; ports in union, unused outputs tied in the branch | 147 |

Outside `rtl/`: `sim/Makefile` with `lint.vlt` and `lint_wrap.sv` (`make lint`: Verilator `-Wall` on every variant and
on the configurations that change the map, **0 warnings**), `sim/rm_t1.sv` and `sim/tb_t1.cpp` (target T1, `make test`),
`quartus/`. The gap benches against the black-box references (5205, 6295), ready but not run, are not in this repository.

## 2. State per variant

| Variant | Complete? | What is missing or declared |
|---|---|---|
| MSM5205 | **complete** | nothing; G1 G3 G4 G13 I1 I5 I8 pass |
| MSM6585 | **complete** | the AOUT filter is outside the boundary (only `OFF`); the reset machine and the capture at tVCK/8 from the rising edge are written as docs/11 section 4 but verified only through stream equivalence (G15); no gate specific to the 6585 reset in the bench |
| MSM5218 | **complete in structure**; the quantiser rule is `[ASSUMED]` | synthesis = 5205 (G15); analysis + serial paths tested for internal consistency (T5a: ramp followed within 10 u; T5b: 12 pulses, word = sample). `P_Q_SAT = Q_WRAP` not realised (guard). No reference exists for the analysis |
| MSM6258 CPU | **complete** for playback (the X68000) | G12, A16, G15 pass; the RECORDING path (`P_ENC_EN = 1`) is written and linted but not tested on the bench; `P6258_STARVE_LAW`, `P6258_OSC_WARMUP`, `P6258_ANA_LATENCY`: default only |
| MSM6258 stand-alone | **written, linted, NOT tested on the bench** | interpretations declared in section 5; DRAM branch refused (spec); VDS refused (thresholds not printed); per-channel pointers refused (`[ASSUMED]`, not realised); chip-select decoding per memory size not written (binary output only) |
| MSM6295 | **complete** | A6 A7 G12 G15 G19 I8 pass; the start at "48 x n" is realised as "busy at 15 x n, voice at the next sample boundary" (section 3, item 1); `P6295_MULTI_START = 1`, `PRE_SILENCE`, `RESET_CYCLES`, `SLOT_ORDER`, `SECOND_BYTE_LAW`: default only (guards) |

Target T1: **22 PASS, 0 FAIL**: G1, G2 (M3 HIGH and LOW: ratio exactly 2), G3, G4 (208 wraps, no saturation), G13a/b/c
(1221 / 688 / 2164 as in docs/07-sine-gate.md, period exactly 6), G15 (5218, 6585, 6258, 6295 identical to the 5205 on
120 samples), G12, A16 (161 VCK periods, 160 samples, 79 MCK), A6H/A6L (132 / 165), A6b (busy at 64 = 60 +
synchroniser), A7, G19a/b (2048 with every code; 8h = 1/16), I1, I5 (cen every cycle = every 250), I8a/I8b (neutral
save state on 5205 and 6295), T5a/T5b. Not run at delivery: the gates against the black-box references (T0, T2 and
following) and the Quartus measurements (area, M10K, DSP, slack): the projects were written, not compiled.

## 3. Where the specification did not suffice (section, and what it should say)

| # | Where | What is missing, and what is realised |
|---|---|---|
| 1 | docs/12 section 2.13 against section 2.8.1 | `start_dly` is given as 7 bits ("max 75") but "48 x n" is 240: it does not fit. It should say either "8 bits" or "the voice starts at the sample boundary following the rise of busy". The second is realised (`[INTERPRETATION]`, consistent with docs/12 section 2.8.4 point 2). |
| 2 | docs/12 section 2.13 / SPECIFICATION section 3.6.3 | The inventory of the 6295 lacks: a "decoding" flag distinct from `busy` (which rises 15 n earlier), the mask of the starts waiting for the table, the channel whose voice is being read, the registered coefficient bit, the mask of the stops waiting for the boundary. Added at the end (`act` 4, `start_pend` 4, `tab_ch` 2, `att_bit_r` 1, `stop_pend` 4), plus `turn_ph` at 3 bits. It should list them. |
| 3 | docs/12 section 1.13.2 | RECM rises/falls at the FALLING edge of VCK (sections 1.7.4-1.7.5): a register (1 bit) that the inventory lacks; the serial write of the internal RAM needs the edge of D1 and D5 (2 bits sampled at cen). Added (`recm_r`, `d15_q`). |
| 4 | docs/12 section 1.12.2 | The SRAM/ROM timings (240 / 192 / 208) are drawn with one byte per VCK period; with one nibble per period (B3) it does not say in WHICH of the two periods the memory cycle falls. Realised in the period that carries the byte (the transfer period). It should say so. |
| 5 | docs/12 section 1.11.1 | For channel 0 (flag always H, addresses from zero) it does not say how playback ends: the end comparison does not act on channel 0 (only ST.SP). It should say so. |
| 6 | docs/12 section 1.12.1 | Which `A` pins are chip selects for each memory size, and when they move, is not written: only the binary output on `A0..A18` is realised; in standby all are zero. |
| 7 | docs/12 section 1.9.4 | The rest level of SOCK on the 6258 is not written; for the first edge at 32 to be a FALLING edge the rest level is high (`P6258_SOCK_IDLE = 1`, `[ASSUMED]`). |
| 8 | docs/12 sections 1.3.2 and 4.2 | `P6258_STATUS_MAP` admits "87 / 94 / 0": the value 0 is not defined (guard); in map 87 the VOICE bit ("voice present") has no definition: tied to 0. |
| 9 | docs/12 sections 1.9.3 / 4.2 | For the 6258 in recording, the instant at which the produced code is consumed by the synthesis is not given (only `P6258_ANA_LATENCY = 1`): realised at CAP_T + 1 period of fosc (the quantiser takes 7 clk), `[CHOICE]`. |
| 10 | docs/12 section 1.7.4 | During PAUSE (stand-alone) it does not say whether the MCK phase count and the byte cadence stop: they are suspended (`sa_hold`). |
| 11 | docs/13 section 4.10.1 / SPECIFICATION section 3.6.5 | "The single `unique case (ss_addr)`" with a PARAMETRIC number of words cannot be written as a literal `case`: it is a `for` with address comparison (same mux). The derived width `SS_AW` forces the map to be computed BEFORE the ports: `ss_build` is a package function (the `.svh` is included in the package, not in the shell as docs/13 section 4.2 says). |
| 12 | docs/11 section 3.6 / docs/14 section 5.6 | Latency of the PCM input: the quantiser reads the serial word at 21 T (`ana_stb`); the data book only says that the 12 SICK pulses must end "before the next SCON pulse" (5 T into the next period). Consistent, but it should be written. |
| 13 | SPECIFICATION section 3.3 against docs/12 section 1.7.1 | The bit order of `sel`/`sam` is opposite in the two (`sel[1] = SAM1` against `sam[0] = SAM1`). SPECIFICATION wins: `sel[1] = SAM1`, `sel[0] = SAM2`, and `div_6258` decodes `{SAM1, SAM2}` = 00 -> 1024, 10 -> 768, 01 -> 512. |
| 14 | docs/12 section 2.4.1 | "At the next sample" for stop and activation: the instant inside the sample is not given. Realised in the last four cen of the sample (`T_END-3+c`, one channel per cen, so that `ch_init_stb` never coincides with `ld_stb` of the turn and the fetches of the new sample have not started). |
| 15 | docs/12 section 2.8.3 | Where to read the 6 bytes of the voice table without colliding with the slots is not written. Free window `[DEC_T0, T_END - ROM_LAT - 1]`, one byte at a time, waiting channels in order. |
| 16 | docs/11 section 3.6 (ADSI) | "Sampled at the instant of the detected edge": with the two-stage synchroniser this is two clk after the true edge; harmless at 500 kHz, but the hold constraint of ADSI (>= 3 clk cycles after the rise of SICK) should be written for the host. |
| 17 | docs/12 section 1.6.1 point 5 | `d_out` "updated continuously with the object chosen by `dc`": `dc` is an asynchronous pin read every clk without a synchroniser (as prescribed in point 2); the metastability risk on the status mux is not discussed. |

## 4. All the `[UNKNOWN]` / `[ASSUMED]` defaults used (none changed)

Core: `P_MODE3_SHIFT = -1`; `P_MODE3_MAP` HIGH (5205, 5218) / LOW (6258); `P_OVF` WRAP in the core (5205 `[READ]`), SAT in the 6295 shell (`[NO MANUFACTURER SOURCE]`: real phrases overflow the predictor and the wrapping version produced 53 jumps on one phrase where the second black-box reference has none) /
MSB_INJECT (5218, 6258, 6585 interpretation; the lower mirror `{1'b0, sum[10:0]}` is an assumption); `P_RST_IDX = 0`
(measured on the references, unknown on the silicon); `P_RST_PRED = 2048`; `P_RST_FREEZE = 0`; `P_OUT_RST = MIDSCALE`;
`P_SIGNED = 0`. Timing and reset: `P_SEL_HH = STOP` (5205/5218: S1 = S2 = H stops the counter);
`P5205_CAP_LAW = FIXED`, 6 T after the falling edge; `P5205_OUT_LAW = FIXED`, 2 T; `P6585_CAP_DEN = 8` with `FLOOR`
(2 at 32 kHz); `P6585_OUT_T = T_FALL`; `P6585_DIS_DLY = 2`; `P5218_RST_REASSERT = LATCH_SYM`; `P5218_CAP_T = 19`,
`OUT_T = 5`, `LATCH_T = 3`, `ANA_SYNTH_T = 22`, `SCON_T = 5`, `SCON_W = 1`; `P_CEN_MULT = 1`. 5218:
`P5218_SICK_EDGE = RISING`; `ADSI_ORDER = MSB_FIRST`; `BINTOC_POL = H_IS_BIN`; `SR_RST = 0`; `SOCK_DIV = 2`,
`SOCK_START = 10`, `SOCK_PHASE = LOW_FIRST`, `SOCK_IDLE = 0`, `SO_INV = 0`; `D0_OUT_3B = ZERO`; `P_Q_RULE = FLOOR`,
`P_Q_SAT = CLIP7`, `P_Q_ZERO = CODE_0000`.

6258: `P6258_SA = 0`; `P_SER_EN = 1`; `P_ENC_EN = 0`; `TVM = 80`, `TMH = 160`; `CAP_T = DIV/2`; `OUT_T = 0`;
`MCK_PHASE_PLAY = 2`, `REC = 4`; `VCK_POL = 0`; `SAM_HH = 0` (VCK stopped); `STATUS_MAP = 94`; `PTR_LAW = DIRECT`
(`idx = {1'b0, ptr}`, indices 32..48 unreachable); `CMD_PRIORITY = 0` (SP wins); `CS_GATES_WR = 1`; `STARVE_LAW = 0`;
`FIRST_NIBBLE = 0`; `CENTER = 0x800`; `SOCK_DIV = 16`, `SOCK_START = 32`, `SOCK_IDLE = 1` (the author's `[ASSUMED]`,
section 3 item 7), `DASO_EDGE = 0` (changes on the rise); `SICK_EDGE = RISING`; `ADC8_ALIGN = 0` (no internal ADC);
`MEM = NONE`; `MEM_ADDR_AT = 240`, `WE_AT = 192`, `WE_W = 32`, `RD_AT = 208`; `SFR_W = 18`, `SFR_USED = 13`;
`CHATTER = 0`; `2HZ_SOURCE = 0` (4000 VCK periods); `SP_IN_PAUSE = 0`; `VDS = 0`; `PTR_PER_CHANNEL = 0`;
`ADDR_RAM_MLAB = 1`; `OSC_WARMUP = 0`; `ANA_LATENCY = 1`.

6295: `P6295_SMP_MUL = 33`, `BUSY_MUL = 15`, `N_SS_H = 4`, `N_SS_L = 5`; `ATT_NUM` = 256 177 128 89 64 48 32 24 16 and
seven times 16 (`ATT_CODE_HI = 0` as given), `ATT_SHIFT = 8`, `ATT_ROUND = 0`; `MIX_LAW = 0`, `MIX_W = 14`, `CLIP
+2047 / -2048`; `DEC_T0 = 30`; `SLOT_OFS = {0, 8, 16, 24}`; `ROM_LAT = 5`; `SLOT_ORDER = 0`; `EA_INCLUSIVE = 1`;
`END_STOPS_BUSY = 1`; `RESTART_ACTIVE = 1` (docs/12 I32); `SECOND_BYTE_LAW = 0`; `RESET_CLEARS_SEQ = 1`;
`MULTI_START = 0`; `PRE_SILENCE = 0`; `RESET_CYCLES = 0`; `PHRASE_RESET = CENTRO_E_INDICE`; `BUSY_BIT0_IS_CH1 = 1`;
`P_NIB_HI_FIRST` 1 (6295) / 0 (6258).

## 5. Choices of the author not prescribed by the specification (all declared in the sources)

1. **Prefixed enumeration names** where values collide in the same package: `Q_FLOOR`, `Q_ROUND_HALF_UP`, `Q_CLIP7`,
   `Q_WRAP`, `D0_ZERO`, `D0_COPY_B1`, `PTR_DIRECT/ZERO/TABLE`, `MEM_NONE/SRAM_ROM/DRAM` (aliases in the package header).
2. **Packed parameter tables** (`att_tbl_t`, `slot_t`, `ptr_map_t`) instead of unpacked arrays: an unpacked array as a
   parameter does not get through every tool.
3. **The quantiser has its own 13-bit adder** (docs/13 section 4.8.2 said "same shared adder"): moving it onto the core
   adder would add a mux in cone P1, the trade that SPECIFICATION section 2.2.1 forbids for the 6295; same priority 1.
4. **Extra ports and parameters of the core**: `init_idx_i` + `P_CH_INIT_IDX_PORT` (the initial index from the 6258
   pointers enters through a port, and the step ROM has a 2:1 address mux to load a consistent `s_cur`),
   `P_CH_INIT_LAW` (realises `P6295_PHRASE_RESET`), `rst` (host) distinct from `core_rst` (reset machine of the chip:
   `P_RST_FREEZE` acts only on the latter), `pred_o` / `s_cur_o` / `idx_o` (wires for the quantiser and `P_VER_TAPS`).
5. **Save state**: map as a package function (section 3 item 11); read with a `for` (same mux as the `unique case`);
   write with a per-field enable inside `ss_any` (a group may span two words: the bench proved it, I8); fields added at
   the end (section 3 items 2, 3); `sick_cnt` of width 0 (the 12-stage register makes "only the last 12 count" free:
   docs/11 section 3.6). Totals (useful bits / words): 5205 **75 / 3**, 6585 **74 / 3**, 5218 **132 / 5** (spec 136:
   the 4 bits are `sick_cnt`), 6258 CPU **164 / 6** (spec 163 + `recm_r`), 6258 stand-alone (SER = 1, ENC = 0) **503
   useful / 27 words** (spec 500 + `recm_r` + `d15_q`; `ss_nuseful` counts 32 per RAM word), 6295 **546 / 21** (spec
   530 + 16). Outside the save state, declared: the 28 + 1 registered tick constants (`t_end_r`, `t_fall_r`, `t_cap_r`,
   `t_out_r`, `stop_r`); in the stand-alone 6258 `iram_q` (registered MLAB output, a function of RAM and address,
   regenerated at the next clk) and `we_r` (regenerated within the period).
6. **6295**: the DEC lasts 11 clocks (load strobe + nine micro-steps + one of margin, since the timing rework: 85 clocks per sample, not 69); busy and
   activation as in section 3 item 1; activation and stop at `T_END-3+c`; voice pointer in `cur_addr[c]` until the
   table is read; table read in the free window; byte fetched in the sample that consumes the high nibble; `x = 0`
   (mute) for a channel not decoding; registered coefficient bit (`att_bit_r`) for a one-level adder cone; bus byte
   decoded on the detected edge (`i_lat` only memory); `d_out` (busy) registered every clk; fixed turn even if muted.
7. **6258**: VCK runs also with AC high; with AC high `snd` goes to the centre (2048), not to GND (the module output is
   the numerical value: SPECIFICATION section 1.4); in stand-alone MCK stays low; in REC mode the produced code is
   consumed by the synthesis at CAP_T + 1 and the two nibbles are assembled in `d_in_lat` (reused as byte buffer);
   `d_oe` in stand-alone = recording in progress; memory cycle in the byte period; channel 0 without end comparison;
   binary address output only; internal RAM write with D1/D5 sampled at cen; PAUSE suspends capture, output, MCK
   phase and addresses; PLAYM and OVF are combinational decodes of registers (`mode`, `pred`), not registers.
8. **`res_pin` is the unified name on all the shells** (SPECIFICATION section 1.4): AC active high on the 6258, RESET
   (overbar) active LOW on the 6295 (commented in the shell).
9. **Elaboration guards** with `$error` inside `generate if` (plus `$fatal` in `initial` under `ifndef SYNTHESIS`): the
   "negative-size array" form of the specification does not stop Verilator.
10. **Parameter values not realised and refused by the guard** (not "silent defaults"): `P_D_REG = 0`,
    `P_TBL_SRC = TBL_FLAT` outside `RM_BANCO`, `P_Q_SAT = Q_WRAP`, `P6258_MEM = DRAM`, `P6258_VDS = 1`,
    `P6258_PTR_PER_CHANNEL = 1`, `P6258_STATUS_MAP` not 94/87, `P6258_ANA_LATENCY != 1`, `P6258_SAM_HH` not 0/1, a
    non-zero `P6258_STARVE_LAW`, `P6258_OSC_WARMUP`, `P6258_CHATTER`, `P6258_2HZ_SOURCE`, `P6258_ADC8_ALIGN`,
    `P6295_RESET_CYCLES` or `P6295_SECOND_BYTE_LAW`, `P6295_MULTI_START = 1`, `P6295_PRE_SILENCE`, `P6295_SLOT_ORDER`,
    `P6295_ATT_SHIFT != 8`, `P6295_MIX_W != 14`, `P6585_LPF != OFF`, `P5205_OUT_LAW = PROP` with divider 64.
11. **The bench**: T1 uses no reference model; the probes with the black-box references (5205, 6295, and the 6258 on
    its own flow) are outside this repository. In the 5205 gap probe the nibble alignment between the two models
    ("whoever is ahead dictates the nibble") is a bench assumption to be verified at the pins.
12. **Quartus**: at delivery the projects were generated and linted (Verilator) but not compiled. Block B of the `.qsf`
    stays commented out (names to be confirmed). `m5205` assumes `snd_sample` is an unconnected output in the parent
    of the comparison design (docs/13 section 4.12.2: to be verified on the host instantiation).

## 6. Expected critical path and longest cone

- **Core (P1), all variants**: `acc`/`pred` register -> mux of the second operand on `st` (one 6-input LUT with a
  constant mode; with `M_PIN` the base mux adds a level) -> XOR with `~acc` for the sign (S5) -> `W_SUM`-bit adder (15
  on 5205/5218/6258, 14 on 6295/6585) -> overflow corrector (0 levels with WRAP; with MSB_INJECT two 3-bit OR detectors
  + a mux on bit 11: 1-2 levels; SAT 12 muxes) -> write mux (`rst` / `ss_any` / `core_rst` / `ch_init` / turn: 2-3
  levels of 2:1; the save-state write happens with the machine stopped) -> `pred`. **This is the longest cone of the
  chip**: on the 5205 (M_PIN, WRAP) ~2 levels + 15-bit chain + mux; on the 6258 (M_PIN, MSB_INJECT) one level more.
- **Index (P3)**: `idx` -> delta ROM (LUT) -> 7-bit adder -> two comparisons + mux -> `idx`: short.
- **Step ROM (P4)**: `idx` register (plus a 2:1 mux on the 6258) -> 49 x 11 in 6-input LUTs -> `s_cur`.
- **6295 (voice)**: `att_acc` -> shift (wires) -> operand mux (1 level) -> 14-bit adder -> write mux -> register; the
  limiting (two 14-bit comparisons + mux) is only on the OUT stroke towards `snd_out`. Not the longest cone (14 < 15).
  The coefficient ROM (`num_q`) feeds a register.
- **Surroundings on cen**: counter compared against constants (registered in the tick; chosen by the pins with a 3:1
  mux on the 6258 and 2:1 on the 6295): 1-2 levels. Bus: register-to-register synchronisers.
- The slack estimate remains the structural one of docs/13 section 4.8; it was not measured.

## 7. Status bits per variant and where they go

| Variant | Flip-flops = save state + outside the map | Where |
|---|---|---|
| 5205 | 75 + 29 (tick constants) = 104 | all ALM registers |
| 6585 | 74 + 33 (TW = 8) = 107 | registers |
| 5218 | 132 + 29 = 161 | registers; `sr_in`/`sr_out` with the attribute against `altshift_taps` |
| 6258 CPU (SER = 1) | 164 | registers; `adsi_sr`/`daso_sr` likewise |
| 6258 stand-alone (SER = 1, ENC = 0) | 503 useful, of which **208 in ONE MLAB** (16 x 13, `ramstyle = "MLAB, no_rw_check"`, fallback `"logic"`) + 13 (`iram_q`) + 1 (`we_r`) | 295 registers + 1 MLAB; `sfr` with the attribute on the module |
| 6295 | 546 | all registers (four explicit per-channel groups with `ramstyle = "logic"`, 228 bits) |

No array without an attribute; no `*` operator; no M10K block by construction. The step ROM (539 bits) is a single
one, `romstyle = "logic"`, read from the `idx` register.

## 8. How to continue

1. In `sim/`: `make lint` (0 warnings) and `make test` (22 PASS expected).
2. With the black-box references at hand: gap probes on 5205 and 6295; the 6258 on its own flow, 5205-like wrapper.
3. Quartus: `quartus/m5205` first (58.8 ALM as the comparison figure), then the others; check M10K = 0, DSP = 0 and the
   slack on every row of the report; repeat with `P_SS = 0` and with `P_VER_TAPS = 1`.
