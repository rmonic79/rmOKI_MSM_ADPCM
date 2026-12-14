# Status — rmOKI_MSM_ADPCM

Updated 2026-12-14 (release 1.1). Every number below was measured; the date of each Quartus build is given.

## 1. The chips

| shell | blocks | state | verification against the references (private tree) | hardware |
|---|---|---|---|---|
| `rmMSM5205` | core, tick | complete | zero mismatches over 3,496 samples against the 5205 reference (sine gate) | runs in a commercial arcade program on the DE10-Nano |
| `rmMSM5218` | core, tick, encoder, serial paths | complete from the data book | no reference exists: analysis/synthesis consistency and serial paths checked in the public bench (T5a, T5b) | not tried |
| `rmMSM6585` | core, tick | complete from the data book | no reference exists: the same stream as the 5205 decodes identically (G15) | not tried |
| `rmMSM6258` CPU version | core, bus, serial paths, encoder | complete | zero mismatches over 3,277 samples against the 6258 reference | not tried |
| `rmMSM6258` stand-alone | core, bus, memory machine (SRAM/ROM), encoder | complete except the DRAM branch (declared not written, refused at elaboration) and the voice detector (thresholds not printed) | no reference exists for the stand-alone part | not tried |
| `rmMSM6295` | core (4 channels), voice machine | complete | zero mismatches over 3,277 samples on the sine stream; corner cases measured: restart on a busy or starting channel, start during a table read, table read across the sample boundary, overflow on real phrases (`docs/14` sections 5.3.5, 5.3.6) | runs in a commercial arcade program on the DE10-Nano |

## 2. The public bench (`sim/`, Verilator, no external core)

`make test` on the current RTL, 2026-12-14: **22 PASS, 0 FAIL**, 0 lint warnings in the build.
`make test_edge` (the two gates added in 1.1), 2026-12-14: **PASS** on both, see below.
`make lint` (five shells and seven lint-only wrappers, `-Wall` with the waivers of `sim/lint.vlt`):
**0 warnings**.

| group | checks | result |
|---|---|---|
| decoder law (5205, bare cores) | G1, G3, G2, G4 | +2 / −2 units per sample, 2:1 ratio exact, 208 wraps and no saturation |
| manufacturer sine sequences | G13a, G13b, G13c | 1221 / 688 / 2164 units (printed 1228.8 / 696.3 / 2129.9), period 6 exact |
| five chips, one stream | G15, G12, A16 | 120 samples identical on 5205, 5218, 6585, 6258, 6295; nibble order 0337F7F4 on both bus chips; 161 VCK periods, 160 samples, 79 MCK pulses |
| 6295 timing and levels | A6H, A6L, A6b, A7, G19a, G19b | period 132 / 165; busy after 64 periods (60 + synchroniser); stop in 113 periods; rest 2048 with every code; 0h 1221 p-p, 8h 76 p-p |
| determinism and save state | I1, I5, I8a, I8b | identical fingerprints; identical with `cen` every clock and every 250; 5205 tail of 83 samples and 6295 tail of 150 samples identical after a restore |
| 5218 analysis and serial paths | T5a, T5b | ramp followed within 10 units (threshold 64); 497 periods of 499 with 12 pulses, 0 word mismatches |

Save-state widths printed by the bench: 5205 76 bits in 3 words, 5218 133 in 5, 6585 75 in 3,
6258 CPU 165 in 6, 6295 561 in 21 (547 in 1.0: the 14 bits of `snd_mix`).

The edge-case gates (`sim/README.md`):

| gate | rows | result |
|---|---|---|
| `edge6295`, point 1 | channel 1 and channel 4, 256-byte phrase, 1, 21, 38, 39, 45, 46, 48, 63, 64, 65, 96, 97 `clk` cycles per fosc period and three fractional ratios | 512 nibbles in order on both channels at every ratio (in 1.0: channel 4 took the high nibble from the previous byte, 255 times out of 256, from 64 cycles upwards) |
| `edge6295`, point 2 | phrase `0x3FFF0`-`0x3FFFF` | 32 nibbles, then busy 0, checked up to 527,000 samples (in 1.0: 527,000 nibbles, busy 1) |
| `edge6295`, point 3 | `rom_ok` low for 1, 3, 12, 140 periods at each of the 132 positions of the sample, 1,056 runs | 0 runs out of order (in 1.0: a byte decoded twice from 3 periods upwards at the slot of another channel) |
| `edge6295`, point 4 | `cs_n` held 0 to 4 edges after the rise of `wr_n`, data held 0 to 4 edges, both bytes of a command | taken at every `cs_n` hold, right data from 3 edges (in 1.0: lost with `cs_n` held 0 edges) |
| `edge6295`, point 5 | a full-scale phrase on one voice and on four, `snd` against `snd_mix` at every clock | `snd` equal to the limited value of `snd_mix` at every clock; `snd_mix` within 12 bits with one voice, from -8192 to +8188 with four (in 1.0 the output `snd_mix` did not exist) |
| `edge6258` | the same holds on the START command of the 6258 | taken at every `cs_n` hold, right data from 3 edges (in 1.0: lost with `cs_n` held 0 edges) |

## 3. Quartus 17.0, Cyclone V `5CSEBA6U23I7`, 96 MHz

Per entity (`u_chip`), wrapper total in brackets; setup slack at the slow corners 100 °C / −40 °C,
fast corners in the second pair. M10K = 0 and DSP = 0 on every row of every project.

| project | ALMs | registers | slow 100 °C / −40 °C | fast 100 °C / −40 °C | build |
|---|---|---|---|---|---|
| `m5205` | 76.2 (92) | 127 | +6.050 / +6.158 ns | +8.176 / +8.530 ns | 2026-09-29, rebuilt 2026-11-25 on the published RTL: identical |
| `m5205full` | 123.3 (192) | 134 | +3.582 / +3.631 ns | +6.696 / +7.253 ns | 2026-09-29, rebuilt 2026-11-25 on the published RTL: identical |
| `m5218` | 231.2 (316) | 225 | +2.395 / +2.116 ns | +6.621 / +7.051 ns | 2026-09-29, rebuilt 2026-11-25 on the published RTL: identical |
| `m6585` | 120.1 (186) | 143 | +4.604 / +4.652 ns | +7.402 / +7.873 ns | 2026-09-29, rebuilt 2026-11-25 on the published RTL: identical |
| `m6258cpu` | 262.3 (376) | 247 | +3.278 / +3.279 ns | +6.424 / +7.059 ns | 2026-12-14, release 1.1 (1.0: 261.4 (376), 251, +3.164 / +3.242) |
| `m6258` | 603.4 (727) | 601 | +3.522 / +3.439 ns | +6.642 / +7.231 ns | 2026-12-14, release 1.1 (1.0: 606.4 (731), 612, +3.070 / +2.908) |
| `m6295` | 911.4 (1,042) | 724 | +2.201 / +2.102 ns | +5.932 / +6.569 ns | 2026-12-14, release 1.1 (1.0: 948.4 (1,077), 715, +2.001 / +1.917) |

The six projects other than `m6295` were recompiled on 2026-11-25 on the RTL of release 1.0 and gave the same ALMs,
registers and slacks to the decimal as the builds of 2026-09-29. Release 1.1 changes `rmOKI_6295_voice.sv` and
`rmOKI_6258_bus.sv` only: the three projects that contain them were rebuilt on 2026-12-14 (the code of this release,
compared file by file with the tree that was built), the other four are unchanged. The registers of the designs are
the same as in 1.0 in the two 6258 projects (324 and 678 design registers; 324 and 681 in 1.0); `m6295` has 751 against
723, the 14 bits of `snd_mix` and the 14 output registers of its wrapper. The per-entity figures of the table include
the copies the router adds, which vary from build to build (117, 40 and 68 here; 122, 44 and 79 in 1.0). Without
`snd_mix` the same voice machine measured 907.3 ALMs (project 1,031), +2.096 / +1.969 ns.

Inside the 6295: core 216.6 ALMs (the two overflow detectors of the saturating predictor cost
about 2.6 ALMs and 0.5 ns against the wrapping one, measured on 1.0), voice machine 521.6 (572.5 in 1.0: the five
pointer increments became one, and the 14-bit register of `snd_mix` was added). Inside the stand-alone 6258: memory machine 248.4, bus 77.5, core 107.8.

## 4. Declared choices and open points

- **Restart policy of the 6295** (`P6295_RESTART_ACTIVE`, default 1): a start on a channel that is
  busy or starting is ignored. `[NO MANUFACTURER SOURCE]`: the data books do not say; the two
  6295 references differ: the one observed through a recorded program ignores the start, the one measured at the pins reloads the voice. The default follows the former, by the author's decision; with 0 the chip reloads; both paths are
  verified.
- **Predictor overflow** (`P_OVF`): the 5205 wraps `[READ]`; the 6295 shell saturates
  `[NO MANUFACTURER SOURCE]`, chosen because real phrases overflow the predictor and the wrapping
  version produced audible jumps. The core default stays `WRAP` `[UNKNOWN]`.
- **Amplitude on real phrases** `[OPEN]`: on two real phrases the 6295 reference measured at the pins
  outputs a lower amplitude than this core (1252 against 2048; 448 against 1031) while the two
  coincide on the sine stream: high step indices and extremes are not covered by the sine gate.
  Whether the reference or this core is right needs a real chip.
- **Start latency of the 6295**: busy rises 15 × n periods after the second byte `[READ]`; the
  printed "48 × n" to the first sample is not realised as a counter (it does not fit the state
  inventory) and is declared (`docs/12` section 2.8.4).
- **6258 status register**: the two data-book editions differ; the default is the measured map,
  the other is `P6258_STATUS_MAP = 87`.
- **Not written**: the DRAM branch and the voice detector of the stand-alone 6258 (refused at
  elaboration), the behaviour with both SAM pins high (`P6258_SAM_HH`, `[UNKNOWN]`).
- The full closed list of `[UNKNOWN]` items with their parameters is `SPECIFICATION.md` section 4
  and `docs/10` section 13.

## 5. History

- 2026-09-29: delivery of the 16 RTL files; step table measured at the pins and confirmed by the
  manufacturer sine sequences; seven Quartus projects measured.
- 2026-11-14 to 17: MSM6295 corner cases measured on real command traces (repeated starts on the
  same channel, table read across the sample boundary); two defects of the voice machine
  corrected (the accepted start overwritten by a fetch in flight; the table pointer overwritten
  by another channel's slot); restart policy and saturation made parameters with the defaults
  above; `m6295` rebuilt.
- 2026-11-24: public release 1.0 — English documentation derived from the private specification,
  self-contained bench, GPL-3.0-or-later with a commercial option.
- 2026-12-14: release 1.1 — four edge cases of the MSM6295 and one of the MSM6258 corrected, found by a clock-level
  comparison with a software model of the chip and confirmed at the verification taps. MSM6295: (1) the decoding
  turn started one fosc period before the byte of the fourth slot was written, so channel 4 read the previous byte
  with 64 or more `clk` cycles per fosc period; the turn now starts with the clock that writes that byte, and the
  output is updated one fosc period later with the same values (`docs/12` section 2.8.3); (2) a phrase ending at
  `0x3FFFF` never ended, the address wrapping to 0 (section 2.7.2); (3) with `rom_ok` late a channel skipped a read
  and repeated a byte; the time of the chip now stands still while a read waits (section 2.8.2); (4) a write was
  lost when `CS` rose together with `WR`, which the data book allows (`tCWH` = 0 ns, section 2.10). MSM6258: the same
  as (4) (`tCW` = 0 ns in the 1994 data book, section 1.5.1). The corrections add no register and keep the save-state map (the bit
  that held the unused third stage of `RD` now holds the third stage of `CS`); the five pointer increments of the 6295
  became one. The MSM6295 gains the output `snd_mix`, the mix of the four voices before the 12-bit limit (one 14-bit
  register appended to the save-state map, still 21 words): in real use overlapping voices reach the limit of `snd`,
  and what the real chip does there is not documented. Two gates added to the public bench (`make test_edge`). The new voice machine was also
  compared at every clock with the one of the intermediate form that passed the whole private bench: 90 million
  clocks, outputs and save-state words, no difference.
