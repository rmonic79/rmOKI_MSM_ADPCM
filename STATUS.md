# Status — rmOKI_MSM_ADPCM

Updated 2026-11-24. Every number below was measured; the date of each Quartus build is given.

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

`make test` on the current RTL, 2026-11-24: **22 PASS, 0 FAIL**, 0 lint warnings in the build.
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
6258 CPU 165 in 6, 6295 547 in 21.

## 3. Quartus 17.0, Cyclone V `5CSEBA6U23I7`, 96 MHz

Per entity (`u_chip`), wrapper total in brackets; setup slack at the slow corners 100 °C / −40 °C,
fast corners in the second pair. M10K = 0 and DSP = 0 on every row of every project.

| project | ALMs | registers | slow 100 °C / −40 °C | fast 100 °C / −40 °C | build |
|---|---|---|---|---|---|
| `m5205` | 76.2 (92) | 127 | +6.050 / +6.158 ns | +8.176 / +8.530 ns | 2026-09-29, rebuilt 2026-11-25 on the published RTL: identical |
| `m5205full` | 123.3 (192) | 134 | +3.582 / +3.631 ns | +6.696 / +7.253 ns | 2026-09-29, rebuilt 2026-11-25 on the published RTL: identical |
| `m5218` | 231.2 (316) | 225 | +2.395 / +2.116 ns | +6.621 / +7.051 ns | 2026-09-29, rebuilt 2026-11-25 on the published RTL: identical |
| `m6585` | 120.1 (186) | 143 | +4.604 / +4.652 ns | +7.402 / +7.873 ns | 2026-09-29, rebuilt 2026-11-25 on the published RTL: identical |
| `m6258cpu` | 261.4 (376) | 251 | +3.164 / +3.242 ns | +6.472 / +7.091 ns | 2026-09-29, rebuilt 2026-11-25 on the published RTL: identical |
| `m6258` | 606.4 (731) | 612 | +3.070 / +2.908 ns | +6.409 / +6.997 ns | 2026-09-29, rebuilt 2026-11-25 on the published RTL: identical |
| `m6295` | 948.4 (1,077) | 715 | +2.001 / +1.917 ns | +5.997 / +6.634 ns | 2026-11-17 |

The six projects other than `m6295` were recompiled on 2026-11-25 on the published RTL (commit of the private tree
identical to this release) and gave the same ALMs, registers and slacks to the decimal as the builds of 2026-09-29: those
builds were already on the reworked core, and no later change touched the five smaller chips.

Inside the 6295: core 212.9 ALMs (the two overflow detectors of the saturating predictor cost
about 2.6 ALMs and 0.5 ns against the wrapping one), voice machine 572.5. Inside the stand-alone
6258: memory machine 250.2, bus 78.3, core 109.8.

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
