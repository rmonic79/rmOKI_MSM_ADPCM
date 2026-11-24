# Simulation: the T1 bench and the lint

Everything here runs with Verilator alone. No reference model, no third-party core, no ROM dump: the stimuli are
written in the bench, and the expected values come from the manufacturer data books ([87], [94], see
`docs/00-sources.md`) and from the measured step table (`docs/06-step-table.md`, `docs/07-sine-gate.md`).

```sh
cd sim
make test     # builds obj_dir/Vrm_t1 and runs it: 22 checks, a few seconds
make lint     # Verilator -Wall on the five shells and on the lint-only wrappers, 0 warnings expected
make clean
```

Verilator 5.048 (MSYS2/MinGW64) was used. The `lint` rule passes `--no-std --no-std-waiver` because that
installation does not ship `verilated_std.sv`; the build does not need them. The macro `RM_BANCO` is defined by
the Makefile and by nothing else: it allows a bench to compile the degenerate step table, which a release project
must refuse (SPECIFICATION section 3.7). The T1 target uses the measured table anyway.

## What the bench instantiates

`rm_t1.sv` holds one instance of each shell with the verification taps enabled (`P_VER_TAPS = 1`): `rmMSM5205`,
`rmMSM5218`, `rmMSM6585`, `rmMSM6258` (CPU version), `rmMSM6295`, plus three bare `rmOKIADPCM_core` instances for
gate G2 (3-bit mode with the HIGH map, 3-bit mode with the LOW map, 4-bit mode). The bench drives `cen` every
clock (or every N clocks where a check says so), emulates the CPU bus of the 6258 and of the 6295, serves the
ROM of the 6295 from an array with zero latency, and reads the save-state ports.

## The 22 checks

| Check | What it measures | Expected, and where it comes from |
|---|---|---|
| G1 | 5205, code 0000 repeated: output slope | +2 units per sample, +200 in 100 samples (= 244.1 mV): the minimum step of the data book, `docs/10` invariant I1 |
| G3 | 5205, code 1000 repeated | -2 units per sample: the sign bit lowers, `docs/10` I2 |
| G2 | bare cores, 20 zero codes: 4-bit mode against the two 3-bit maps | +40 against +80 and +80: exact 2:1 ratio between the modes, `docs/10` I3 |
| G4 | 5205, code 0111 repeated: 12-bit wrap | at least one wrap modulo 4096, never stuck at 4095, `docs/10` I4 |
| G13a-c | the three sine sequences printed by the manufacturer (1.5, 0.85, 2.6 Vp-p) | peak-to-peak 1221, 688, 2164 units (data book 1228.8, 696.3, 2129.9: -0.6 %, -1.2 %, +1.6 %), exact 6-sample period, `docs/07` |
| G15 | the same nibble stream on 5205, 5218, 6585, 6258 (CPU bus) and 6295 (ROM) | 120 aligned samples identical on the five variants, `docs/10` I8 |
| G12 | nibble order | the 6258 consumes D0-D3 first, the 6295 D4-D7 first, `docs/12` |
| A16 | 6258 in playback | one sample per VCK period, one byte every two periods (MCK), `docs/12` section 1.7.2 |
| A6H, A6L | 6295 sample period with SS high and low | 33 x 4 = 132 and 33 x 5 = 165 periods of fosc, `docs/12` section 2.8.1 |
| G19a | 6295 at rest with every attenuation code | output 2048 (the re-centred zero), `docs/12` section 2.9.3 |
| G19b | 6295 active channel at attenuation 0h and 8h | same rest value, amplitude 1/16 with 8h, `docs/12` section 2.6 |
| A6b | 6295 busy after the second byte of a start | 15 x 4 = 60 periods, plus the synchroniser (60..64), `docs/12` section 2.8.4 |
| A7 | 6295 stop | busy falls within one sample (132 periods), `docs/12` section 2.4 |
| I8b | 6295 save state at sample 50, reloaded into a fresh instance | the following 150 samples identical, `docs/13` section 4.10 |
| I5 | 5205 with `cen` every clock and every 250 clocks | identical samples: nothing depends on the clock-enable duty, `docs/10` I5 |
| I1 | two identical runs | identical fingerprint over all outputs: determinism, `docs/10` I7 |
| I8a | 5205 save state at sample 37, reloaded into a fresh instance | the following 83 samples identical |
| T5a | 5218 analysis + synthesis on a PCM ramp through the serial input | the output follows the ramp (2-period latency), maximum error 10 units on a declared threshold of 64, `docs/11` section 3.6 |
| T5b | 5218 serial output SOCK/SO | 12 pulses per period, the serial word equals the sample of the period, `docs/11` section 3.7 |

The bench prints `PASS`/`FAIL` per check with the measured and the expected values, and `INCOMPLETE` when a
validity invariant (number of samples taken) is not met: in that case no number is reported (bench rule R2,
`docs/14` section 5.0). Exit code 0 only with 22 PASS.

## Lint waivers

`lint.vlt` lists every warning of `-Wall` that is switched off, with the reason: the fixed slice of `ss_di` read
by every module, the package constants used only by some variants, the save-state group counts, the parameters
with a single realised value kept for the contract, the loop variables named like the genvar of the per-channel
generate, the run-time 4B/3B pin unread by a core compiled with a fixed mode, and the lint-only and bench
wrappers. The file patterns carry no directory because Verilator on Windows prints included files with the
include path repeated.

`lint_wrap.sv` holds lint-only wrappers for the configurations that cannot be chosen from the command line
(enum parameters): the stand-alone 6258, the 5218 without serial path and encoder, and the parametric top
`rmOKIADPCM` on each of the five variants.
