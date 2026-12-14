# rmOKI_MSM_ADPCM — the OKI MSM ADPCM speech chips in SystemVerilog

![version](https://img.shields.io/badge/version-1.1-blue) [![license](https://img.shields.io/badge/license-GPL--3.0--or--later-green)](LICENSE)

A from-scratch FPGA implementation of OKI's 4-bit ADPCM speech family — **MSM5205, MSM5218,
MSM6258 (CPU and stand-alone versions), MSM6295 and MSM6585** — written from the manufacturer's
data books and from behaviour measured at the pins, and verified sample by sample: in
simulation, against black-box references, and on real hardware (Cyclone V, DE10-Nano) for the
two parts that arcade boards use most.

One parametric decoder core serves the five chips. Each chip is a thin shell around it: the
timing and reset of the 5205/5218/6585, the CPU bus and the memory machine of the 6258, the
four-channel voice machine of the 6295. The core itself holds no multiplier and no memory
block: **M10K = 0 and DSP = 0 by structure**, on every variant, with the save state inside.

---

## Table of contents

- [Status](#status) · [Size and speed](#size-and-speed) · [How it is built](#how-it-is-built)
- [How this was written](#how-this-was-written) · [Verification](#verification) · [Reproducing the tests](#reproducing-the-tests)
- [Using the core](#using-the-core) · [Repository layout](#repository-layout)
- [What is not here](#what-is-not-here) · [Documentation](#documentation) · [License](#license)

---

## Status

| chip | what it is | state |
|---|---|---|
| **MSM5205** | one voice, nibbles handed over by the CPU, 4-bit or 3-bit mode, VCK out, 12-bit DAC | **done.** Runs in a commercial arcade program on hardware |
| **MSM5218** | the 5205 plus the **analysis** side: 12-bit PCM in through a serial port (ADSI/SICK), ADPCM nibble out, serial PCM out (SOCK/SO) | **done.** Analysis and synthesis consistent in the bench; no reference exists |
| **MSM6258 / 6258V** | CPU version: 8-bit bus, command and status registers, playback and recording. Stand-alone version: 8 channels, internal address RAM, SRAM/ROM memory machine, flags, pause | **done** from the data books; CPU version measured at the pins of a reference |
| **MSM6295** | four voices mixed, read by the chip itself from an external ROM through a voice table, two-byte commands, 16-step attenuation per channel, busy status | **done.** Runs in a commercial arcade program on hardware |
| **MSM6585** | the 5205 at a 16 times faster clock, 4-bit only, a different divider map | **done.** Verified in the bench; no reference exists |

Save states are inside the chip, not bolted on from outside: the whole machine state is
reachable through the chip's own ports, and a save taken mid-stream and restored into a fresh
instance reproduces the following samples bit for bit (bench checks I8a and I8b).

**Release 1.1** corrects four edge cases of the MSM6295 and one of the MSM6258; the corrections add no register and keep
the save-state map: channel 4 read the previous byte when the host clock ran 64 or more cycles per chip clock
period; a phrase ending at the last byte of the ROM never ended; a late `rom_ok` made a channel skip a read; a
write was lost when `CS` rose together with `WR` (both chips; the data books allow it). The MSM6295 output is
updated one chip clock period later than in 1.0, with the same sample values. The MSM6295 also gains the output
`snd_mix`, the mix of the four voices before the 12-bit limit. Details in `STATUS.md`, section 5.

## Size and speed

Measured with Quartus Prime 17.0 for a Cyclone V `5CSEBA6U23I7` at **96 MHz**, per entity, with
every port registered at the pins so that the fitter reports the chip alone (`quartus/`), at the
slow corners 100 °C / −40 °C. ALMs and registers are those of the chip entity (`u_chip`); the
wrapper total is in brackets.

| project | configuration | ALMs | registers | M10K | DSP | setup slack 100 °C / −40 °C |
|---|---|---|---|---|---|---|
| `m5205` | MSM5205, measurement boundary (frequency select constant, one output unconnected) | 76.2 (92) | 127 | **0** | **0** | +6.050 / +6.158 ns |
| `m5205full` | MSM5205, every pin | 123.3 (192) | 134 | 0 | 0 | +3.582 / +3.631 ns |
| `m5218` | MSM5218, synthesis and analysis, serial paths | 231.2 (316) | 225 | 0 | 0 | +2.395 / +2.116 ns |
| `m6585` | MSM6585 | 120.1 (186) | 143 | 0 | 0 | +4.604 / +4.652 ns |
| `m6258cpu` | MSM6258 CPU version, serial paths | 262.3 (376) | 247 | 0 | 0 | +3.278 / +3.279 ns |
| `m6258` | MSM6258 stand-alone, SRAM/ROM memory, encoder | 603.4 (727) | 601 | 0 | 0 | +3.522 / +3.439 ns |
| `m6295` | MSM6295, four channels, saturating predictor | 911.4 (1,042) | 724 | **0** | **0** | +2.201 / +2.102 ns |

The `m6295`, `m6258cpu` and `m6258` rows are the builds of 2026-12-14 on the RTL of release 1.1 (in 1.0: 948.4,
261.4 and 606.4 ALMs); the other four are the builds of 2026-11-25, and release 1.1 does not touch their RTL.

The step table, the index table and the attenuation coefficients are packed constant vectors
read bit by bit, never arrays; the attenuator of the 6295 is a Horner loop on one adder; the
address RAM of the stand-alone 6258 is one MLAB. The zero in the M10K column therefore does not
depend on the fitter's mood, but the `.qsf` files still switch `AUTO_ROM_RECOGNITION` and
`AUTO_SHIFT_REGISTER_RECOGNITION` off, so that an 18-bit shift register or a constant table is
never promoted to a memory block behind the designer's back (`docs/13` section 4.7).

## How it is built

**One core, nine micro-steps, one adder.** The decoder (`rtl/rmOKIADPCM_core.sv`) computes a
sample as the manufacturer's formula says — four terms of the step, each one shifted and
**truncated on its own**, then added to a 12-bit predictor — over nine clock cycles on a single
adder. Every period of the chip's oscillator is worth hundreds of 96 MHz clocks, so the
micro-steps cost nothing in time and keep the critical path to one adder and one multiplexer.
The 3-bit mode of the 5205/5218/6258 is the same computation with the shift base moved by one
(bench check G2: exact 2:1 ratio).

**The step table is measured, not copied.** The data books print the formula and three sine
sequences, not the 49 numbers. The table in `rtl/rmOKIADPCM_steps.svh` was extracted at the pins
of two independent black-box references, in two different languages, with the increments
coinciding bit for bit (`docs/06`), and is **confirmed by the manufacturer's own sine sequences**:
peak-to-peak 1221, 688 and 2164 units against the printed 1228.8, 696.3 and 2129.9 (−0.6 %,
−1.2 %, +1.6 %), with an exact 6-sample period (`docs/07`, bench checks G13a–c). The number of
entries, the per-term truncation and the 8-value index step function were all declared as
hypotheses before the measurement and discriminated by it; the file carries that provenance in
its header.

**Five shells, one contract.** Every shell (`rtl/rmMSM*.sv`) instantiates the core plus the
blocks it needs: the oscillator divider and the capture/output instants (`rmOKIADPCM_tick`), the
encoder (`rmOKIADPCM_enc`, 5218 and 6258), the serial paths (`rmOKI_ser`), the CPU bus of the
6258 (`rmOKI_6258_bus`), its stand-alone memory machine (`rmOKI_6258_mem`), the voice machine of
the 6295 (`rmOKI_6295_voice`). The parametric top `rmOKIADPCM` selects a variant with one
parameter. Every compile-time parameter has a documented default and a declared source tag; the
values that only one realisation supports are refused at elaboration by a guard module, so that a
wrong parameter is a build error, not a silent fallback.

**Re-centred mixing on the 6295.** The 6295 mixes four 12-bit predictors on its own 14-bit adder,
attenuates each channel with a 9-bit coefficient through a Horner loop (no `*` anywhere), limits
on the centred value and returns to natural binary: a mute channel gives exactly 2048, and the
rest value never moves (bench checks G19a and G19b).

**Save state inside.** Every register of every block is in one flat inventory
(`rtl/rmOKIADPCM_ss.svh`, `docs/13` section 4.10): 3 words of 32 bits for the 5205 and the 6585,
5 for the 5218, 6 for the 6258 CPU version, 21 for the 6295. The read is a registered
multiplexer, the write is one word per clock; signals that rebuild themselves within a sample
are declared and left out.

## How this was written

Nothing here derives from another implementation. The sources are the two OKI data books
(`docs/00-sources.md`, cited page by page as `[87]` and `[94]`), measurements at the pins of
black-box references that are not part of this repository and are not named, and the author's
own reasoning. No third-party RTL or emulator source was read.

Every datum in `docs/` and in the RTL comments carries a tag: `[READ]` with the page,
`[MEASURED]` with the probe, `[COMPUTED]` with the formula, `[ASSUMED]`, `[INTERPRETATION]`,
`[UNKNOWN]`, or `[NO MANUFACTURER SOURCE]` for the few behaviours that only the references
exhibit (the restart policy of the 6295, the saturation of its predictor). The `[UNKNOWN]` items
are a closed list (`SPECIFICATION.md` section 4), each with the parameter that lets a future
measurement change it without touching the structure.

The two data-book editions do not agree on everything: the 6258 status register and four bus
timings differ between them. Both readings are documented, the choice is a parameter, and the
default is the measured one (`docs/12` section 1.3.2).

## Verification

**The public bench** (`sim/`) is self-contained: it needs no external core, no ROM dump, and
checks the five chips against the manuals and the documented behaviour — 22 checks in a few
seconds, with the source of every expected value written beside it (`sim/README.md`):

- the minimum step of the decoder (+2 units per sample = 244.1 mV), its sign, the 2:1 ratio of
  the 3-bit mode, the 12-bit wrap of the 5205;
- the three manufacturer sine sequences within tolerance, with the exact 6-sample period;
- the same nibble stream decoded identically by the five chips, fed through a CPU bus, a ROM and
  a nibble port; the nibble order of the 6258 (low first) and of the 6295 (high first);
- one sample per VCK period and one byte every two on the 6258; the 33 × n sample period, the
  15 × n busy delay and the one-sample stop of the 6295; the rest value with every attenuation
  code and the 1/16 amplitude at code 8h;
- determinism (two runs, one fingerprint), independence from the clock-enable duty, and the save
  state restored into a fresh instance on the 5205 and on the 6295;
- the 5218 analysis side: a PCM ramp through the serial input is reproduced by the synthesis
  within 10 units, and the serial output carries 12 bits per period equal to the sample.

Since 1.1 two more self-contained gates (`make test_edge`) cover the edge cases corrected in that release: on the
MSM6295, channel 1 and channel 4 decoding in order with 1 to 97 host clock cycles per chip clock period, a phrase
ending at the last byte of the ROM, a late `rom_ok` at every position of the sample, and the holds of `CS` and of the
data after the rise of `WR`; on the MSM6258, the same holds on the START command.

**During development** the core was also compared sample by sample with the black-box
references: zero mismatches over thousands of samples on the 5205, the 6258 and the 6295, and
corner cases of the 6295 (restart on a busy channel, start during a table read, table read
split across the sample boundary, overflow of the predictor on real phrases) measured and
documented in `docs/14`. Those benches and the references are not part of this repository, and a
zero mismatch is not presented as a proof of correctness: `SPECIFICATION.md` section 2.3 says what
it can and cannot show.

**On hardware** the MSM5205 and the MSM6295 run inside arcade cores on the DE10-Nano. The 5218,
the 6585 and the 6258 are verified in simulation only.

## Reproducing the tests

```sh
cd sim
make test     # Verilator: builds the T1 bench and runs the 22 checks
make test_edge  # the two edge-case gates of 1.1 (MSM6295, MSM6258), about a minute
make lint     # Verilator -Wall on the five shells and the lint-only wrappers: 0 warnings
```

Verilator 5.048 was used. The Quartus projects in `quartus/` rebuild the numbers of the table
above (`quartus_sh --flow compile <project>` in each folder).

## Using the core

Instantiate the shell of the chip you need (`rmMSM5205`, `rmMSM5218`, `rmMSM6258`, `rmMSM6295`,
`rmMSM6585`), or the parametric top `rmOKIADPCM` with `P_VARIANT`. Common to all:

- `clk` is the system clock (96 MHz in the measurements); `cen` is one pulse per period of the
  chip's oscillator (384 kHz on the 5205, 640 kHz on the 6585, 1–5 MHz on the 6295, 4–8 MHz on
  the 6258); `rst` is the synchronous system reset; the chip's own reset pin is a separate input
  with the polarity of the real pin.
- `snd[11:0]` is the DAC value in natural binary (2048 at rest), `snd_sample` the strobe of a new
  sample; on the 6295, `snd_mix[13:0]` (since 1.1) is the sum of the four voices before the 12-bit limit, signed, 0 at
  rest, for a mixer with more headroom than the DAC: overlapping voices reach the limit of `snd` in real use; the real pins are present with their names (`vck`, `mck`, `playm`, `recm`, `ovf`,
  `sock`, `so`, `daso`, `scon_n`, `ibus_*`, `rom_*`, `a_out`, `we_n`, …).
- the 6295 reads its ROM through `rom_addr[17:0]` / `rom_data[7:0]` / `rom_ok`: the host must
  answer within the access time of the real part (5 periods of fosc); `rom_ok` low stretches the
  access.
- save state: `ss_addr`, `ss_wdata[31:0]`, `ss_we`, `ss_rdata[31:0]`; `SS_WORDS` and `SS_AW` are
  exposed by every shell.
- `P_VER_TAPS = 1` exposes the capture strobe, the nibble, the predictor, the index and the step
  for a bench; leave it at 0 in a release.

The default parameters follow the data books wherever they speak: the 5205 wraps its predictor
`[READ]`, the nibble order, the dividers and the timings are the printed ones. Where the data books
are silent the choice is declared with its tag and is a parameter: the 6295 ignores a start on a
channel that is busy or starting (`P6295_RESTART_ACTIVE = 1`) and saturates its predictor
(`P_OVF = SAT` in the shell), both `[NO MANUFACTURER SOURCE]`, each taken from one of the two 6295
references and not measured on a real chip; `STATUS.md` section 4 lists every such choice.

## Repository layout

```
rtl/        16 files: the core, its blocks, the five shells, the parametric top, the two headers
sim/        the self-contained bench (tb_t1.cpp, rm_t1.sv), the edge-case gates (tb_edge6295.cpp, tb_edge6258.cpp),
            the lint waivers and wrappers, Makefile
quartus/    seven measurement projects, one folder each, with the registered wrapper
docs/       the specification, the sources, the measured step table and its gate, the delivery notes
LICENSE     GPL-3.0-or-later
STATUS.md   the current state and every measured number behind it
```

## What is not here

- **The differential benches and the references.** The comparison against the black-box
  references needs those references; the public bench checks the chips against the manuals and
  the documented behaviour instead.
- **The DRAM branch of the stand-alone 6258.** The data book prints its timings; the branch is
  declared not written and refused at elaboration (`P6258_MEM = DRAM`). The voice detector of the
  stand-alone part (`VDS`) is refused for the same reason: its thresholds are not printed.
- **The analogue side.** The internal ADC of the 6258, the DAC and the low-pass filter of the
  6585 are outside the module boundary; the output is the 12-bit DAC value.

## Documentation

| file | what it covers |
|---|---|
| `docs/SPECIFICATION.md` | the entry point: the ten corrections after the measurement, the deliverables, the constraints, the parameter contract, the `[UNKNOWN]` list, what not to do |
| `docs/00-sources.md` | the data books, what they cover and do not, how they were read, the closed search for the step table |
| `docs/06-step-table.md` | the 49-entry table measured at the pins, how, and the three witnesses |
| `docs/07-sine-gate.md` | the acceptance gate: the three manufacturer sine sequences |
| `docs/10-core.md` | the decoder core: the code convention, the sample law, overflow, the step machine, micro-steps, reset, save state, invariants |
| `docs/11-timing-and-reset.md` | MSM5205, MSM5218, MSM6585: dividers, capture and output instants, reset machines, the analysis side |
| `docs/12-bus-and-commands.md` | MSM6258 and MSM6295: registers, commands, timings, memory, voice table, attenuator, state inventories |
| `docs/13-parametric-structure.md` | file tree, ports, parameters, M10K = 0, timing, save-state inventory, measurement projects |
| `docs/14-verification.md` | the bench rules, the manufacturer gates, what was measured against the references and what it does not prove |
| `docs/15-delivery.md` | the delivery notes: file list, state per variant, every default used, the author's choices |
| `sim/README.md` | every check of the public bench with its source |
| `STATUS.md` | the current state and every measured number behind it |

## License

rmOKI_MSM_ADPCM is Copyright (c) 2026 Umberto Parisi (rmonic79). It is released under the **GNU
General Public License, version 3 or (at your option) any later version**: the full text is in
`LICENSE`, and every source file carries the notice.

A **commercial license**, for use without the obligations of the GPL (for example in
closed-source products), is available from the author, who can also be contacted for other
licensing needs.

The point of writing this from scratch was to keep that choice open: nothing here is derived
from a licensed work, so the licence is the author's to pick.
