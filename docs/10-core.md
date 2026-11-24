# 10 - Specification of the ADPCM core (common to all variants)

> Section 1 of the writing specification, self-contained: the core RTL can be written from this file alone, without
> opening any PDF or reference. Every number is written in full with its source page; where a datum is unknown, the
> parametric form of the RTL is given so that the gap blocks nothing. Cross-references go only to documents of this
> repository (`docs/00-sources.md`, `docs/06-step-table.md`, `docs/07-sine-gate.md`, `docs/11-timing-and-reset.md`,
> `docs/12-bus-and-commands.md`, `docs/13-parametric-structure.md`, `docs/14-verification.md`, `SPECIFICATION.md`).

## 0-bis. What the measured step table changed

The step table and the index law were measured at the pins of two independent references used as black boxes
(`[MEASURED]`, docs/06, md5 of the increments coinciding) and confirmed against print by the three sine waves of the
manufacturer (docs/07: `-0.6 %`, `-1.2 %`, `+1.6 %` on `+-10 %`, exact 6-sample periodicity). Hence 49 entries (16 to
1552), `s_cur` holding `S = 4D`, the per-term law (5.2) with no final shift and no `P_HALF_ROUND`, nine sequencer states (section 8.1), the
enum `P_MODE`, an 8-entry `P_IDX_DELTA`, `ss_di[31:0]` with a one-hot `ss_wsel`, `ch_init_stb`. Unchanged: boundary,
sign interpretation (5.1), overflow laws (6.2), outside instants, gap 0 being no proof (green gates and docs/07 are).

## 0. How to read this file

Every datum carries a tag:

| Tag | Meaning |
|---|---|
| `[READ]` | printed in the data book; volume and page beside it |
| `[COMPUTED]` | computed from printed or measured values; formula beside it |
| `[INTERPRETATION]` | our reading of an ambiguous printed sentence; supporting evidence beside it |
| `[ASSUMED]` | our declared choice, supported by no page |
| `[MEASURED]` | measured at the pins of a reference used as a black box |
| `[UNKNOWN]` | not known; parametric form given, and how it will be filled |
| `[NO MANUFACTURER SOURCE]` | no manufacturer page covers it; a declared choice of the author |

`[NOT PRESENT]` / `[NOT IN THE VOLUMES]`: no page says it; `[REFUTED]`: checked and unsupported. `[87]` =
`1987_OKI_Voice_Synthesis_LSI_Data_Book.pdf` (215 pages), `[94]` = `1994_OKI_Voice_Synthesis_ICs.pdf` (1124 pages), PDF
pages. An `[UNKNOWN]` is never filled with general ADPCM knowledge: the declared default stays until an admitted source
(silicon, die, manufacturer patent, pin measurement) gives the datum. **Method**: author's decision of 2026-09-29, *"a
black box: only the output is analysed, never the code, as done with the 68000"*, as for the 68000 CPU and the FM core
(5.66 billion cycles): the 539 table bits extracted at the pins may sit in `rtl/` (`docs/00-sources.md` section 9, head
of docs/06; source mark in section 7.2).

## 1. MODULE BOUNDARY

The core is `rmOKIADPCM_core` (`SPECIFICATION.md` section 1.3), without sample-clock generator, divider selection,
nibble packing, CPU or ROM bus, DAC or filter, 6295 attenuator and channel sum (section 14): the 58.8 ALM ceiling of the
reference is measured with the sample-clock generator in the parent (an 8-bit counter enabling at count 249) arriving as
one enable, a constant divider selection and one output unconnected and pruned; at an equal boundary, strobes come in.

### 1.1 Ports

| Port | Dir | Width | Description |
|---|---|---|---|
| `clk` | in | 1 | system clock, 96 MHz |
| `rst` | in | 1 | synchronous, active-high reset from the reset machine of the variant (section 9); the core samples no pin |
| `ld_stb` | in | 1 | capture strobe, 1 `clk` cycle, at the instant the variant declares (section 8.4); starts the computation |
| `ln_i` | in | 4 | ADPCM code: `ln_i[3]=B3`, `ln_i[2]=B2`, `ln_i[1]=B1`, `ln_i[0]=B0` (section 2) |
| `ch_i` | in | `CHW` | channel of `ln_i` and of `ch_init_stb`; only if `P_NCH > 1`, `CHW = $clog2(P_NCH)` |
| `mode3_i` | in | 1 | `1` = 3 bits, `0` = 4 bits; only with `P_MODE = M_PIN`: the `4B/3B` pin, brought in as is |
| `out_stb` | in | 1 | output strobe, 1 `clk` cycle: copies the predictor into the output register (one-period latency, output change **before** the next capture, as the 5205 requires, section 8.4) |
| `ch_init_stb` | in | 1 | 1 `clk` cycle: `pred[ch_i] <= P_RST_PRED`, `idx[ch_i] <= P_RST_IDX`, no other channel or sequencer touched. Only with `P_CH_INIT = 1`: phrase start on the 6295 (`P6295_PHRASE_RESET`), re-centring on the 6258 (`P6258_CENTER`) |
| `pcm_o` | out | 12 | sample, straight binary if `P_SIGNED = 0`, two's complement if `1` |
| `pcm_ch_o` | out | `12 * P_NCH` | output registers of all channels side by side (only if `P_NCH > 1`), for the 6295 voice module (section 14) |
| `busy_o` | out | 1 | high from the cycle after `ld_stb` to the end of `S1..S7`; diagnostic, on no pin |
| `ss_do` | out | `SSW_NUC` | save-state vector, flat: wires only (section 10) |
| `ss_di` | in | 32 | save-state word: the shell's `ss_wdata`, without logic; **not** `SSW_NUC` wide |
| `ss_wsel` | in | `SS_WORDS_NUC` | one-hot word strobe: `ss_wsel[k]` loads the registers of word `k`, each from a fixed slice of `ss_di`. There is no `ss_ld` |

No port is left unconnected (a variant without `pcm_ch_o` compiles with `P_NCH = 1`). No save-state shadow register:
it would cost `+SSW` flip-flops (`+61` on the 5205, which has 82 registers in all in the reference).

### 1.2 What is NOT a compile parameter

- `4B/3B` and `S1/S2` are pins; the mode still enters as `P_MODE`, because the area ceiling is measured per variant at
  fixed configuration and the mode changes the scaling, not a mask (5.3). A live mode is `M_PIN`, not two instances
  (`mode3_i`, 2-LUT translation mux, second-operand mux at two levels, 8.2): default on 5205, 5218, 6258.
- The predictor is 12 bits on all variants, not a parameter (no `P_PRED_W`, 6.1). `W_ACC`, `W_SUM`, `IXW`, `SSW_NUC`,
  `SS_WORDS_NUC` are derived (section 3): hand-written widths once produced four different save-state inventories.

## 2. CONVENTION OF THE CODE `Ln` - the internal canonical code

### 2.1 The 4-bit code, as the manufacturer prints it

`[READ]` `[87]` p. 10: *"The ADPCM data Ln is expressed as M bits of data including the polarity bit. For example, a
4-bit expression is given as `Ln = {B3, B2, B1, B0}`"*:

| Bit | Printed role | Weight |
|---|---|---|
| `B3` | polarity of `dn` | sign |
| `B2` | presence of a `4Dn` digit ("MSB") | `4D` |
| `B1` | presence of `2Dn` ("2SB") | `2D` |
| `B0` | presence of `Dn` ("LSB") | `D` |

`[READ]` `[87]` p. 139 / `[94]` p. 467: *"Sign bit = 1: waveform descending; 0: ascending"*: `B3 = 0` rises.

### 2.2 The internal canonical code `lc`

One 4-bit code inside the core, `lc = {sgn, m[2:0]}` (`m` = magnitude), addressing both `q` and the index-offset table
(section 7). The translation is a zero-cost `generate` wiring with a constant mode (`M4`, `M3`), 2 LUT with `M_PIN`:

| Configuration | `sgn` | `m[2]` | `m[1]` | `m[0]` |
|---|---|---|---|---|
| 4 bits (`M4`, or `M_PIN` with `mode3_i = 0`) | `ln_i[3]` | `ln_i[2]` | `ln_i[1]` | `ln_i[0]` |
| 3 bits, `P_MODE3_MAP = HIGH` (5205/5218) | `ln_i[3]` | `ln_i[2]` | `ln_i[1]` | `1'b0` |
| 3 bits, `P_MODE3_MAP = LOW` (6258) | `ln_i[2]` | `1'b0` | `ln_i[1]` | `ln_i[0]` |

`[READ]` `[94]` p. 44 / `[87]` p. 28 (MSM5205): *"For 3-bit ADPCM data, D0 input is not used and should be connected to
ground"*: the code is `{B3, B2, B1, 0}`, magnitude bits **high** (`4D`, `2D`): map `HIGH`. `[READ]` `[87]` p. 139 /
`[94]` p. 467 (MSM6258): `{B2 = sign, B1 = MSB, B0 = LSB}`, bits **low** (`2D`, `D`): map `LOW`. `[UNKNOWN]` which is
right: the 3-bit formula is printed nowhere, and `[MEASURED]` neither black-box reference has the `4B/3B` input
(measurement notes, items V10, G8); it closes on silicon, and until then the RTL differs only in this mux.
`[COMPUTED]` with `base = -1` (5.3), `q = m[2]*(S<<1) + m[1]*S + m[0]*(S>>1) + (S>>2)`; on `S[0] = 16` (exact values):
`HIGH` reaches `m = 0, 2, 4, 6`, `q = 4, 20, 36, 52` (`D, 5D, 9D, 13D` with `D = S/4 = 4`); `LOW` reaches `m = 0, 1, 2,
3`, `q = 4, 12, 20, 28` (`D, 3D, 5D, 7D`). The zero magnitude gives `16>>2 = 4`, twice the 4-bit `16>>3 = 2` (the exact
2:1 of 5.3). The ladders separate at the second value (`20` against `12`): one measurement of the second step on silicon
decides. They match the closed form `D * (2m+1)` only because 16 is a multiple of 4; that form is not the law (5.2).

## 3. STATE REGISTERS

The widths are derived `localparam`s, never repeated by hand:

```
  P_STEP_W = 11                                     width of one entry of the step table
  IXW      = $clog2(P_NSTEP) = $clog2(49) = 6       width of the index
  W_ACC    = (the 3-bit mode is synthesised) ? 13 : 12
  W_SUM    = W_ACC + 2                              15 where W_ACC = 13, 14 where W_ACC = 12
  CHW      = $clog2(P_NCH)                          0 with P_NCH = 1, 2 with P_NCH = 4
```

`[COMPUTED]` `1552 < 2048`: `P_STEP_W = 11`. Maximum magnitude of `q`: `1552 + 776 + 388 + 194 = 2910` at 4 bits (12
bits); `3104 + 1552 + 776 + 388 = 5820` at 3 bits (13 bits), a bound neither map reaches (true maxima `5044` with `HIGH`,
`2716` with `LOW`), but `5044` needs 13 bits too and the width must not depend on an `[UNKNOWN]` map. `W_SUM`: one sign
bit and one growth bit.

| Register | Width | Per channel | Content |
|---|---|---|---|
| `pred` | 12 | yes | the predictor `X^n` |
| `idx` | `IXW` = 6 | yes | step-table index, `0..48` |
| `s_cur` | `P_STEP_W` = 11 | yes | the table value `S` in force, `P_STEP_TBL[idx]`; `S = 4D`, and **`D` does not exist as a signal**. Only if `P_D_REG = 1` |
| `acc` | `W_ACC` = 13 (12 on 6295, 6585) | no | sum of the four terms; after `S4` it holds the **magnitude of `q`**, not its double (no final shift) |
| `lc_r` | 4 | no | captured canonical code; the sign is `lc_r[3]` (no `sgn` register) |
| `ch_r` | `CHW` | no | captured channel, only if `P_NCH > 1` |
| `st` | 4 | no | sequencer state `0..8` (idle plus eight working micro-steps: nine states) |
| `pcm_r` | 12 | yes | output register, copy of `pred` at `out_stb` |

This is the only register table of the core (any other width, 16 for `acc` or 5 for the index, is superseded).
**Flip-flops** `[COMPUTED]`: one channel `12 + 6 + 11 + 12 + 13 + 4 + 0 + 3 = 61` (60 on the 6585); 6295
`48 + 24 + 44 + 48 + 12 + 4 + 2 + 3 = 185`; all logic, none in block memory, and equal to the save-state width (the only
exclusion of the project, constants decoded from the frequency pins, is in the surrounding logic). `pcm_r` is separate
from `pred` because the 5205 wants the output to change **before** the capture of the same period (8.4), and because the
latency is one whole period on the 5205 (`[READ]` `[87]` p. 30, `[94]` p. 48), the 6585 (`[COMPUTED]` from `[94]`
p. 57) and, in synthesis only, the 5218 (`[COMPUTED]` from `[94]` p. 426): a datum of the surrounding logic.

## 4. COMPILE PARAMETERS INTRODUCED BY THIS SECTION

All constant, none a register; logic a parameter turns off sits in `generate` and is not synthesised. `P_` = enters
synthesis.

| # | Name | Type | Values and default | Effect in the silicon |
|---|---|---|---|---|
| 1 | `P_VARIANT` | `int` | `0`=5205, `1`=5218, `2`=6258, `3`=6295, `4`=6585; default `0` | no logic: chooses the other defaults (4.1) and the surrounding logic |
| 2 | `P_MODE` | enum `{M4, M3, M_PIN}` | `M_PIN` on 5205/5218/6258, `M4` on 6295/6585 | `M4`/`M3`: `base` constant, shifts are wires, 5-way mux at one LUT level. `M_PIN`: `mode3_i`, 2-LUT translation mux, sixth way, two levels (8.2). `M3` is used in hardware by no variant: it compiles a 3-bit-only core for gate `I3` (section 12) and `G2` of docs/14 |
| 3 | `P_MODE3_MAP` | enum `{HIGH, LOW}` | `HIGH` = `{B3,B2,B1,0}` (5205/5218), `LOW` = `{B2,B1,B0}` (6258) | only the wiring of `lc` (2.2): zero logic with `M4`/`M3`, 2 LUT with `M_PIN`. `[UNKNOWN]` which is right |
| 4 | `P_MODE3_SHIFT` | `int` | `-1` `[ASSUMED]` | `base = mode3 ? P_MODE3_SHIFT : 0` (5.3); `-1` gives the printed 2:1. No logic |
| 5 | `P_SIGNED` | `bit` | `0` straight binary, `1` two's complement; default `0` | `0`: silence at mid-scale, overflow on `[0, 4095]`; `1`: `[-2048, +2047]`. Two comparators, not the adder |
| 6 | `P_OVF` | enum `{WRAP, SAT, MSB_INJECT}` | core default (`dflt_ovf`): `WRAP` for 5205 and 6295, `MSB_INJECT` for 5218/6258/6585. The `rmMSM6295` shell passes `SAT` (author's choice of 2026-11-17, `[NO MANUFACTURER SOURCE]`, 6.2) | `WRAP`: no corrector (12 low bits), one level less in the critical cone. `SAT`/`MSB_INJECT`: output mux plus two detectors. `SAT` is never a core default: "saturate" is our word, not the manufacturer's |
| 7 | `P_NSTEP` | `int` | `2` to `64`; default `49` `[MEASURED]` | table entries; fixes `IXW = 6` and the ROM depth (7.1, 7.2) |
| 8 | `P_STEP_TBL` | `[P_NSTEP]` x `P_STEP_W` | the 49 measured values (7.2) | step ROM: `49 x 11 = 539` bits, one ROM shared by the channels, 11 LUT at one level (11.1). The flat table is only a bench mode (row 20) |
| 9 | `P_IDX_DELTA` | `[8]` x 7 signed bits | `{-1, -1, -1, -1, +2, +4, +6, +8}` `[MEASURED]`, indexed by the magnitude `m = 0..7` | `M(Ln)` as an index offset: 56 bits, 3 address bits, 7 LUT at one level; independent of the sign (7.3) |
| 10 | `P_IDX_CLAMP` | `bit` | `0` wraps, `1` holds at the ends; default `1` | two 7-bit comparisons, about 2 LUT. Top hold `[MEASURED]`, bottom hold `[COMPUTED]` (7.4) |
| 11 | `P_STEP_MIN` | `int` | `16` = `P_STEP_TBL[0]` | `S` at the lowest step, in units of `S` (`D = 4` units): the only table point print delivers (5.3, 7.2). Fills the flat bench table; used by `I1`. No logic |
| 12 | `P_STEP_W` | `int` | `11` | width of an entry and of `s_cur`, from `1552 < 2048`; `W_ACC`, `W_SUM` derive from it. There is no `W_D` |
| 13 | `P_D_REG` | `bit` | `0` entry read combinationally, `1` registered in `s_cur`; default `1` | `1`: 11 flip-flops per channel, ROM out of the adder cone; `0`: ROM in series with the adder. Default 1: timing is the primary constraint (8.2) |
| 14 | `P_NCH` | `int` | `1`, `4`; `4` for the 6295 | multiplies `pred`, `idx`, `s_cur`, `pcm_r`; not `acc`, the adder, the step ROM (never replicated, 11.1), the offset ROM, the sequencer. With `1` no `ch_i`, no `ch_r` |
| 15 | `P_RST_PRED` | `[11:0]` | `12'd2048` if `P_SIGNED=0`, `12'd0` if `1`; `[COMPUTED]` (6.1, 9) | `pred` at reset and at `ch_init_stb`; reset value, no logic |
| 16 | `P_RST_IDX` | `[IXW-1:0]` | `0`; `[MEASURED]` on the 5205 reference, `[UNKNOWN]` on silicon | `idx` at reset and at `ch_init_stb`. The measurement is made on the reset, where that reference is DIVERGENT from the data book (5205 measurement notes, V5, V6): not a fact of the chip. Harmless (7.2, 9) |
| 17 | `P_RST_FREEZE` | `bit` | `0` reset clears, `1` freezes; default `0`, `[UNKNOWN]` (9) | `1`: the reset blocks the enables instead of loading constants |
| 18 | `P_SS` | `bit` | `0` no save state, `1` save state; default `1` | `1`: a 2-way mux at each state flip-flop input, zero extra flip-flops (10) |
| 19 | `P_CH_INIT` | `bit` | derived: `1` on 6258 and 6295, `0` elsewhere | port `ch_init_stb`: OR on the `pred`/`idx` load enable plus channel decode; about 4 LUT on the 6295, 1 on the 6258, zero flip-flops |
| 20 | `P_TBL_SRC` | enum `{TBL_MEAS, TBL_FLAT}` | `TBL_MEAS`; declared in `SPECIFICATION.md` section 3.7, enters synthesis | `TBL_FLAT` = flat table at `P_STEP_MIN`, zero offsets: bench only (`I5`), forbidden for hardware by an elaboration guard. Its fit (ROMs as constants, index adder pruned) is not the chip area |

There is no `P_HALF_ROUND`: the half step **is** `S>>3`, truncated like the others; `S1` is a load (5.2, 8.1).

### 4.1 Defaults per variant

| Parameter | 5205 | 5218 | 6258 | 6295 | 6585 |
|---|---|---|---|---|---|
| `P_MODE` | `M_PIN` `[READ]` | `M_PIN` `[READ]` | `M_PIN` `[READ]` | `M4` `[READ]` | `M4` `[READ]` |
| `P_MODE3_MAP` | `HIGH` `[READ]` | `HIGH` `[ASSUMED]` | `LOW` `[READ]` | n/a | n/a |
| `P_MODE3_SHIFT` | `-1` `[ASSUMED]` | `-1` | `-1` | n/a | n/a |
| `P_SIGNED` | `0` `[READ]` | `0` `[COMPUTED]` | `0` `[COMPUTED]` | `0` `[UNKNOWN]` | `0` `[UNKNOWN]` |
| `P_OVF` | `WRAP` `[READ]` | `MSB_INJECT` `[INTERPRETATION]` | `MSB_INJECT` `[COMPUTED]` | `SAT` in the shell `[NO MANUFACTURER SOURCE]` (core: `WRAP` `[UNKNOWN]`) | `MSB_INJECT` `[INTERPRETATION]` |
| `P_NCH` / `P_CH_INIT` | `1` / `0` | `1` / `0` | `1` / `1` | `4` / `1` | `1` / `0` |
| `W_ACC` / `W_SUM` | `13` / `15` | `13` / `15` | `13` / `15` | `12` / `14` | `12` / `14` |
| `P_NSTEP`, `P_STEP_TBL`, `P_IDX_DELTA` | identical on all variants | same | same | same | same |

`M_PIN` on three variants: `[READ]` they have the `4B/3B` pin (docs/11 section 2.1 for the 5205); `[94]` p. 54: none on
the 6585; pp. 71-73: the 6295 is "4 bits only". One table for the family: `[MEASURED]` docs/06, both references give the
same 49 values and jump law, 49 vectors out of 49; `[READ]` `[87]` p. 46 (6295 data compatible with those analysed by
MSM5218 or MSM6258), `[94]` p. 420 (5218 data compatible with the MSM5205RS), `[87]` p. 115 and `[94]` p. 438 (ADPCM
block of 5218 and 6258 identical); on 5218, 6295, 6585 a motivated, unmeasured extension (docs/06).

## 5. THE COMPUTATION OF `qn`

### 5.1 The manufacturer's formula, and the forced interpretation of the sign

`[READ]` `[87]` p. 11, verbatim (the step symbol is the Greek delta in the volume, `D` here):

```
qn = (Ln + 1/2) Dn = (-1 x B3)(4 Dn B2 + 2 Dn B1 + Dn B0 + 1/2 Dn)
X^n = X^n-1 + qn
Dn+1 = Dn x M(Ln)
```

`[INTERPRETATION]` `(-1 x B3)` reads `(-1)^B3`: literally, `B3 = 0` gives `qn = 0` and the predictor never rises.
Evidence: `[READ]` `[94]` p. 46 ("DA converter SN ratio improvement method"), a run of `0000` makes the output centre
rise and a run of `1000` makes it fall; `[87]` p. 139 / `[94]` p. 467, *"Sign bit = 1: waveform descending; 0:
ascending"*. It is the only non-literal thing in the core, commented beside its RTL line. `[READ]` `[87]` p. 11, Note:
*"The 1/2 element in quantization `qn = (Ln + 1/2)Dn` serves as a means of linear equalization for changed polarity"*:
the half step is always added, `0000` included. Print fixes the four terms and weights, not the order of truncation
(internal widths and precision are `[NOT PRESENT]`): the measurement filled that gap (5.2).

### 5.2 THE SAMPLE LAW, MEASURED: four terms, each truncated on its own

#### 5.2.1 The law, in final form

`[MEASURED]` docs/06, at the pins of two independent references used as black boxes (1284 runs on the 5205 reference,
1300 on the 6258 reference), confirmed against print by docs/07:

```
   S    = P_STEP_TBL[idx]                                  table value in force, 11 bits
   q    = B2*S + B1*(S>>1) + B0*(S>>2) + (S>>3)            magnitude of the sample: FOUR terms
   X^n  = X^(n-1) + (B3 ? -q : +q)                         sum into the predictor, 12 bits
   i'   = clamp( i + P_IDX_DELTA[{B2,B1,B0}], 0, 48 )      index of the NEXT sample
   S'   = P_STEP_TBL[i']
```

**Each term is truncated on its own**: the shifts come before the sum; there is no final truncation.

#### 5.2.2 Why `S` and not `D`: `S = 4D`, and `D` does not exist as a signal

`[READ]` `[87]` p. 11: `qn = 4 Dn B2 + 2 Dn B1 + Dn B0 + Dn/2`. With `S = 4D`: `4D = S`, `2D = S>>1`, `D = S>>2`,
`D/2 = S>>3`: the measured law is the printed formula with each term truncated where it falls. The table holds `S`
(`s_cur`); an intermediate `D = S>>2` loses the two low bits of `S`. `[COMPUTED]` the two forms agree on all 16 codes only
when `S` is a multiple of 4: twelve of the 49 values are (`16, 28, 60, 80, 88, 408, 544, 724, 796, 876, 1060, 1552`), so
they differ on at least one code in 37 steps out of 49. Example, `S = 17` (index 1), code `0100`: measured law
`17 + (17>>3) = 19`, intermediate-`D` form `4*(17>>2) + ((17>>2)>>1) = 16 + 2 = 18`. Gap 0 does not tolerate that unit.

#### 5.2.3 Why "per term" and not a single truncation, and how it was established

`[MEASURED]` docs/06, analysis R: a family of rules declared whole before the run, from `[87]` p. 11 alone:

| Rule tried | Steps reproduced out of 49 | `S` unique and increasing |
|---|---|---|
| single truncation, `floor((2L+1)*S / 2**b)`, `b` = 1, 2, 3, 4 | 12, 18, 26, **32** | no |
| per term, shifts `a`, `a+1`, `a+2`, `a+3` with `a = 0` | **49** | yes, interval of width 0 on every step |
| per term, `a = 1` and `a = 2` | 49 | yes, but `S` not unique (total widths 49 and 147) |

Only "per term" with `a = 0` reproduces all steps and fixes `S` unambiguously. The per-term form is known from general
ADPCM literature: hence the family was declared beforehand, general knowledge only generated hypotheses, and the
measurement alone decided (49 against at most 32).

#### 5.2.4 The closed form with a single truncation, and why it is not the law

The natural reading `acc = D * (2m+1)` (`acc` holding `2 * qn`, one final `>>1`, magnitudes `D/2, 1.5D ... 7.5D`) gives at
most 32 steps out of 49: so no `P_HALF_ROUND`, `acc` = magnitude of `q`, no final shift (it would halve every sample),
`S1` a load. Still valid: whole-bit contributions, none fractional; the half step never a division, always present (`I6`).

#### 5.2.5 `[COMPUTED]` check, to redo by hand before simulating

Index `0`, `S = 16`, 4 bits: `0000` -> `16>>3 = 2` (the 5 mV gate step); `0001` -> `4 + 2 = 6`; `0111` ->
`16 + 8 + 4 + 2 = 30`; `1111` -> `-30`. 3 bits (`base = -1`), zero magnitude: `16>>2 = 4`, exactly twice (`I3`).

### 5.3 SCALING PER MODE: where the factor 2 applies, and why a mask is not enough

`[READ]` `[94]` p. 46 (5205) and p. 429 (5218), printed twice independently, short version `[87]` p. 193:

> *"Since an offset of about 5 mV can be obtained for respection 2 samples of data, it is recommended that about 100
> samples of data be entered to shift the waveform center about 250 mV. For 3-bit data, an offset of about 5 mV can be
> obtained for each data. Therefore, about 50 samples of data is required to be entered to shift the waveform center
> about 250 mV."*

The idle line is labelled `1/2 VDD (2.5V)`, so `VDD = 5 V`. `[COMPUTED]` `2.5 mV` per sample at 4 bits, `5.0 mV` at 3
bits: **exactly 2:1**. A mask on one bit cannot give it: with `B2 = B1 = B0 = 0` the jump is only the half-step term
`S>>3`, the same in both modes for the same `S`, while print gives twice as much; and the step is at its minimum in both
cases (`[READ]` `[87]` p. 9, *"Dn is enlarged when the differential dn is large, and reduced when dn is small"*;
`[MEASURED]` docs/06, jump `-1` for magnitude `0`, bottom hold at `0`). Hence **`q_min(3 bit) = 2 * q_min(4 bit)`**,
applied to the **shifts**, not to a final multiplier:

```
   mode3  = (P_MODE == M3) ? 1'b1 : (P_MODE == M_PIN) ? mode3_i : 1'b0
   base   = mode3 ? P_MODE3_SHIFT : 0            with P_MODE3_SHIFT = -1
   q      = m[2]*sh(0+base) + m[1]*sh(1+base) + m[0]*sh(2+base) + sh(3+base)
   sh(k)  = s_cur >> k    for k = 0, 1, 2, 3
   sh(-1) = s_cur << 1                           (exists only if the 3-bit mode is synthesised)
```

One point of the RTL, the second-operand selection: with `M4`/`M3` the shifts are rewiring (zero LUT, zero delay); with
`M_PIN` one more mux way (one to two LUT levels, 8.2) plus the 2-LUT translation mux, the whole live-mode cost. It equals
doubling the step with the same table (`sh(k-1)` is `sh(k)` doubled): no second table (ladders on `S = 16` in 2.2).
`[COMPUTED]` it is exact bit for bit only where the shift cuts nothing: with `S = 21`, `21>>3 = 2` at 4 bits and
`21>>2 = 5` at 3 bits (ratio `2.5`). Not a defect: the printed datum is at the minimum step (`S = 16`, exact), where `I3`
checks it; the 3-bit mode stays `[ASSUMED]`, this ratio being its only manufacturer constraint.

## 6. SUM INTO THE PREDICTOR AND OVERFLOW

### 6.1 The predictor: width, sign, value at reset

| Variant | Width | Signed? | Origin |
|---|---|---|---|
| MSM5205 | 12 `[READ]` | unsigned | `[87]` p. 30: *"when all 12 PCM bits become '1' any further exceeding analog input would cause a data overflow which is catched and re-routed as the MSB in case of MSM5218. MSM5205 returns to 'all bits zero' when a data overflow sets in."*: 12 bits, unsigned ("all bits one" is full scale), wrapping. The only line on the internal register (`[87]` p. 11, *"Xn is set to 12 bits"*, speaks of the input sample) |
| MSM5218 | 12 `[COMPUTED]` | unsigned | `[READ]` `[94]` p. 437 Figure 17 Note 1 = `[87]` p. 176: *"The 12-bit output is in regular straight binary code"*, i.e. the serial output to the DAC; the same width inside is a computation |
| MSM6258 / 6258V | 12 `[COMPUTED]` | unsigned | from `[READ]` `[87]` p. 115: *"The ADPCM analysis and synthesis block is identical to the popular OKI MSM5218, that is, the bit overflow protection is included in the interest of improved reproduction quality."* |
| MSM6295 | 12 `[COMPUTED]` | `[UNKNOWN]` | only the DAC: `[READ]` `[94]` p. 65, the "4-Channel Voice Synthesis Circuit" drives 12 wires to the D/A. `P_SIGNED = 0` |
| MSM6585 | 12 `[COMPUTED]` | `[UNKNOWN]` | only the DAC: `[READ]` `[94]` p. 59, *"The output amplitude from the DA converter is max. (4095/4096) x VDD"*, a 12-bit full scale. `P_SIGNED = 0` |

The width is read on one variant, computed on four, and is not a parameter; the sign is (`P_SIGNED`). `[MEASURED]`
(5205 measurement notes, item V11): the 5205 reference uses a signed predictor saturating at `+2047 / -2048`, while
`[87]` p. 30 says the chip returns to zero: an established divergence; `P_SIGNED = 0`, `P_OVF = WRAP` follow the data
book, and gap 0 is not sought near the extremes. `[UNKNOWN]` the predictor at reset, on every variant: `P_RST_PRED =
12'd2048`, `[COMPUTED]` from the idle output `1/2 VDD` on the 5205 (`[READ]` `[87]` p. 199, the sine figures start
there), the 6295 (`[87]` p. 51), the 6585 (`[94]` p. 58) and the 5 mV figure (`1/2 VDD (2.5V)`, `[94]` p. 46): code
`2048` with 12 unsigned bits, tagged as a computation in the RTL. Not to be confused: `[READ]` `[94]` p. 458, the 6258
in standby has `DAOUT` at GND, and p. 462, *"Changing AC from the 'H' to 'L' level gradually increases the level until
it reaches 1/2 VDD"*: the muted output stage, in the surrounding logic; the predictor stays at `2048`.

### 6.2 The sum, and the three overflow laws

Sum on `W_SUM` signed bits (15 with the 3-bit mode, 14 on 6295 and 6585). `acc` is the positive magnitude of `q`; the
sign `lc_r[3]` is used at one point, micro-step `S5`:

```
qn_mag  = acc                                         width W_ACC: NO shift
op_b    = {{(W_SUM-W_ACC){lc_r[3]}}, (lc_r[3] ? ~acc : acc)}   extended with lc_r[3], NOT with zero
cin     = lc_r[3]                                     two's complement: ~acc + 1
pred_ext= P_SIGNED ? sign_extend(pred) : zero_extend(pred)
sum     = pred_ext + op_b + cin                       W_SUM signed bits
```

The 3-bit factor 2 is on the shifts (5.3), never here; `~acc` with carry-in adds no level. `[CORRECTION, second review
item N2]` `op_b` is extended with `lc_r[3]`, not zero: with `pred = 0`, `acc = 2`, `lc_r[3] = 1`, zero extension gives
`op_b = 15'h1FFD`, `sum = 8190` instead of `-2` (the upward detector fires on an underflow, the downward one never);
sign extension gives `op_b = 15'h7FFD`, `sum = 15'h7FFE = -2`. Invisible with `WRAP` (5205), fatal with protection.

| `P_SIGNED` | domain of `pred` | `up` (overflows upwards) | `down` (overflows downwards) |
|---|---|---|---|
| `0` | `0 .. 4095` | `sum > 4095`, i.e. `sum[W_SUM-1] == 0 && sum[W_SUM-2:12] != 0` | `sum < 0`, i.e. `sum[W_SUM-1] == 1` |
| `1` | `-2048 .. 2047` | `sum > 2047` | `sum < -2048` |

| `P_OVF` | new `pred`, no overflow | if `up` | if `down` | Cost |
|---|---|---|---|---|
| `WRAP` | `sum[11:0]` | `sum[11:0]` | `sum[11:0]` | zero: high bits discarded, no detector |
| `SAT` | `sum[11:0]` | `12'hFFF` (`12'h7FF` if `P_SIGNED=1`) | `12'h000` (`12'h800`) | 12 LUT of mux + two detectors |
| `MSB_INJECT` | `sum[11:0]` | `{1'b1, sum[10:0]}` | `{1'b0, sum[10:0]}` | 1 LUT on bit 11 + two detectors |

One name in the whole project: `P_OVF` (`P_OVF_LAW`, `RM_OVF`, `PROT_LAW` are the same parameter, not reintroduced).
`SAT` is never a core default (`dflt_ovf`): it is the form of a reference, not a printed law. **`WRAP` is the 5205,
`[READ]`**: `[87]` p. 30 (above); `[94]` p. 45, *"the D/A output will wrap around: from the most positive rail (+5V) to
the most negative rail (0.0V)"*; `[87]` p. 29, *"+5 -> 0.0 -> +5"*: with 12 unsigned bits, `mod 4096`.

**`MSB_INJECT`, `[INTERPRETATION]`**, is the literal reading of the only mechanism sentence in print, `[87]` p. 30,
*"catched and re-routed as the MSB in case of MSM5218"*: upwards `{1'b1, sum[10:0]}`, so `4096 + x` becomes
`2048 + (x mod 2048)` (not a saturation). The 5218 protects: `[READ]` `[94]` p. 430, *"The MSM5205 is not equipped with
an overflow protection unit in the internal operation circuit even though the MSM5218 is."* "Saturate", "saturation",
"clip", "limit" appear neither in the 19 pages of the 5218 chapter of `[94]` nor elsewhere. The lower half
`{1'b0, sum[10:0]}` is our mirror, `[ASSUMED]`. **6585**: `[READ]` `[94]` p. 54, "Overflow protection": "Included",
mechanism `[NOT PRESENT]`, default `MSB_INJECT`.

**The 6295: `[UNKNOWN]` in print, `SAT` in the shell.** `[READ]` its chapter (28 pages, both editions) never says
"overflow", "protection", "saturation"; `[87]` p. 46 (data compatible with 5218/6258) is a stream-format compatibility,
not identical overflow behaviour (using it would be `[ASSUMED]`). The core keeps `WRAP`, the only law printed
unambiguously, and free. The `rmMSM6295` shell passes `P_OVF = SAT` (author's choice of 2026-11-17,
`[NO MANUFACTURER SOURCE]`): the behaviour of the two black-box references (bench `ovf6295`, docs/14 section 5.3.6: 0
wraps on real phrases of a commercial arcade program), while with `WRAP` phrase `0x19` of that program wrapped 53 times
from one extreme to the other (distorted snare on the target board). Only the shell changes: `rmOKIADPCM_pkg.sv`, the
core and the 5205 (`WRAP` `[READ]`) do not, because the host core that embeds the 5205 has a copy of them.

## 7. THE STEP MACHINE

### 7.1 Form, and how many entries the table really has

`[READ]` `[87]` p. 10: *"Dn+1 = Dn x M(Ln)"* "(where M(Ln) is the Ln function format)", *"The quantization width is thus
determined according to the previously accumulated data."*; p. 11: *"the ADPCM code also serves as the data for
calculating the quantization width to be set next"*. **Form: index + ROM**, `idx <- clamp(idx + delta(m))`,
`S <- P_STEP_TBL[idx]`: a product by a fractional `M` would need a multiplier (`DSP = 0` violated); a 6-bit address is
exactly the 6 inputs of a Cyclone V ALUT, so the ROM is 11 LUT at one level (11.1); and the table is a datum, an array.

#### THE NUMBER OF ENTRIES IS 49, `[MEASURED]`

docs/06, probe climb B, on both references: 49 entries, identical, declared before the run as the climb's outcome with
an expected interval `[2, 32]`, and the measurement fell outside it. The probe repeats `[4, 0]` (`+2`, `-1`: `+1` net),
measuring at each step the vector of the 8 increments of codes `8..15`: it changes up to step 47, then stays still
(plateau); one more `+8` reaches the top with a new vector, another leaves it still: 48 vectors plus the top = 49. The
count rests on the plateau, a behaviour of those implementations (entries beyond it would not be seen); the
independent confirmation is docs/07, three printed amplitudes at three points of the table (`I9`).

#### Why the five pointer bits do not limit the table to 32 entries

`[READ]` `[94]` p. 479: *"'L' level should be entered for initial pointers P0 through P4. If 'H' level is entered, the
amplitude of the waveform for reproduction will be changed."* The five bits choose the starting state among 32, not the
table length. `[INTERPRETATION]` the command reaches `0..31`, and `32..48` only by walking the table (resting on an
`[ASSUMED]` never proven, docs/12 section 1.12.5: "initial pointer" = "step index"); the 6258 surrounding logic writes
`idx_initial = {1'b0, ptr[4:0]}`, no limitation (`ptr <= 31 < 49`). The 49 is printed in neither volume
(`docs/00-sources.md` section 9) but comes from a measurement reproducible from the log, confirmed indirectly by docs/07;
where measurement and deduction contradict, the measurement wins.

### 7.2 `P_STEP_TBL` - the step table, with its 49 numbers

```
   localparam int P_NSTEP   = 49;
   localparam int P_STEP_W  = 11;
   localparam int IXW       = $clog2(P_NSTEP);            //  = 6

   localparam logic [P_STEP_W-1:0] P_STEP_TBL [P_NSTEP] = '{
        11'd16,  11'd17,  11'd19,  11'd21,  11'd23,  11'd25,  11'd28,        // i =  0 ..  6
        11'd31,  11'd34,  11'd37,  11'd41,  11'd45,  11'd50,  11'd55,        // i =  7 .. 13
        11'd60,  11'd66,  11'd73,  11'd80,  11'd88,  11'd97,  11'd107,       // i = 14 .. 20
        11'd118, 11'd130, 11'd143, 11'd157, 11'd173, 11'd190, 11'd209,       // i = 21 .. 27
        11'd230, 11'd253, 11'd279, 11'd307, 11'd337, 11'd371, 11'd408,       // i = 28 .. 34
        11'd449, 11'd494, 11'd544, 11'd598, 11'd658, 11'd724, 11'd796,       // i = 35 .. 41
        11'd876, 11'd963, 11'd1060, 11'd1166, 11'd1282, 11'd1411, 11'd1552   // i = 42 .. 48
   };
```

#### THE MARK TO CARRY IN THE SOURCE, beside the 539 bits - full text, not to be summarised

> `[MEASURED]` 49 entries, extracted at the pins of two independent references used as black boxes, with the md5 of
> the increments coinciding between the two. The number of entries rests on the plateau at the top, which is a
> behaviour of those implementations, not a line of the manufacturer.
> CONFIRMED against the printed data by docs/07: the three amplitudes printed by the manufacturer (`1.5 Vpp`,
> `0.85 Vpp`, `2.6 Vpp`, `[87]` p. 199 figures 36/37/38) are reproduced at `-0.6 %`, `-1.2 %` and `+1.6 %` on a
> declared tolerance of `+-10 %`, with an exact 6-sample periodicity.
> The FORM of the law comes from a family of rules declared BEFORE the run, derived from the printed formula alone
> (`[87]` p. 11), with the declared help of general knowledge about ADPCM as a generator of hypotheses and the
> measurement as the only discriminant: 49 steps out of 49 for the "per term" form against at most 32 out of 49 for the
> whole single-truncation family.
> The number of entries fell outside an expected interval declared before the run (`[2, 32]`): it was not written to
> please the expectation.
> Method authorised by the author on 2026-09-29: *"a black box: only the output is analysed, never the code, as done
> with the 68000"*.

The mark sits in the source, unshortened, not as a cross-reference: it makes the provenance of the 539 bits defensible.

#### The point the PRINTED DATA deliver, and that agrees

`[COMPUTED]` (5.3, `docs/00-sources.md` section 9.3): 1 unit = `5 / 4096 = 1.2207 mV`; with `0000` the jump is `S>>3`;
`2.5 mV / 1.2207 mV = 2.05` -> `S>>3 = 2` -> `S = 16` (`D = 4` units), equal to the measured `P_STEP_TBL[0]`. Two
`[ASSUMED]` remain: the step stays at the minimum during a run of `0000` (now supported by the measured jump `-1` and
bottom hold at `0`); the 12-bit predictor -> 10-bit DAC link is a pure truncation (not stated). The printed numbers are
"about": an order of magnitude. `[MEASURED]` on both references (item V9 of the 5205 measurement notes, and the 6258
notes): +2 units per sample, 4.883 mV every 2 samples, 244.1 mV in 100 samples.

#### Width constraints, verified

`[COMPUTED]` `max = 1552 < 2048`: `P_STEP_W = 11`; magnitudes `2910` / `5820` fit `W_ACC = 13`. `2910` exceeds the
12-bit predictor range, normal in adaptive ADPCM (a large code on a large step overflows): the law of 6.2 decides, and
there is no constraint that the product never overflow.

#### Sources that remain valid as future confirmation

Early OKI patents, data books before 1987, standalone datasheets, die photographs and silicon measurement remain valid
as future confirmation, not as a precondition (that of docs/14 section 5.7.1 is satisfied). Gap 0 against those
references is no proof of correctness of the table (the proof is section 12, plus docs/07), and the comparison holds only
far from the extremes, where they saturate and the real 5205 wraps (5205 measurement notes, item V11).

### 7.3 `P_IDX_DELTA` - the function `M(Ln)`, with its 8 numbers

```
   localparam logic signed [IXW:0] P_IDX_DELTA [8] = '{
        -7'sd1,  -7'sd1,  -7'sd1,  -7'sd1,
        +7'sd2,  +7'sd4,  +7'sd6,  +7'sd8
   };
```

| `m` = `B2 B1 B0` | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|---|
| index jump | `-1` | `-1` | `-1` | `-1` | `+2` | `+4` | `+6` | `+8` |

Eight signed entries of `IXW+1 = 7` bits, indexed by the magnitude only (56 bits, 3 address bits, 7 LUT at one level).
`[MEASURED]` docs/06: identical on the two references, **independent of the sign** (342 and 350 comparisons, 0
discrepancies); `[87]` p. 10 writes `M(Ln)` sign included, but 16 entries indexed by `{sgn, m}` would be two identical
copies. `[READ]` `[87]` p. 9, *"Dn is enlarged when the differential dn is large, and reduced when dn is small"*:
magnitudes `0..3` give `-1`, `4..7` give `+2 .. +8`, so measurement and the only printed constraint on `M` agree. The
current step is used, then updated (`[READ]` `[87]` p. 9, *"encoded by the quantization width Dn at the present point
of time (the nth point of time)"*; p. 11: `qn` uses `Dn`, the update yields `Dn+1`): `q` uses `s_cur`, `S7` loads the
next value; not a parameter. The own 7-bit adder of `S6` (about 3 ALM), not a second index table, keeps the step
machine out of the critical cone. The jump is followed by the hold (7.4).

### 7.4 The hold of the index at the two ends

```
   idx_sum  = {1'b0, idx} + P_IDX_DELTA[m]                    IXW+1 = 7 signed bits
   idx_next = P_IDX_CLAMP ? ( idx_sum < 0             ? '0
                            : idx_sum > P_NSTEP-1     ? IXW'(P_NSTEP-1)
                                                      : idx_sum[IXW-1:0] )
                          : idx_sum[IXW-1:0];
```

| End | Tag | From where |
|---|---|---|
| top, index `48` | `[MEASURED]` | climb B: beyond step 48 the increment vector no longer changes, on both references |
| bottom, index `0` | `[COMPUTED]` | not probed directly: the minimum measured step is `S = 16` and a run of `0000` gives `+2` per sample, constant over 100 samples; a wrapping index would jump to the top and break that constancy |

`[COMPUTED]` about 2 LUT; 49 is not a power of 2, so the high comparison is a real 7-bit comparator (one LUT more), not
traded: the measurement decides the entries, ALMs are the tolerant axis. The hold acts on the index before the ROM
read; `S` itself is never limited.

## 8. THE SHAPE OF THE COMPUTATION - several clocks on one adder

### 8.1 The micro-step sequence - nine states on one adder

A whole sample-clock period separates capture and output (5205 measurement notes): `96000000 / 8000 = 12000` cycles at
8 kHz, so several clocks on one shared `W_SUM`-bit adder are admissible, give gap 0 on the values, and with timing first
they are the way. The sequence below is the one of the current RTL (`rtl/rmOKIADPCM_core.sv`), redone from the timing
report of the 5205 measurement project: the first form had seven micro-steps and three levels of multiplexer in the
clock of the adder; the two levers of 8.2 (register the second operand, write the predictor one step later) were both
applied, and the sequencer went from eight to **nine states on a 4-bit `st`** - two clocks more per sample on a period
of thousands. The RTL speaks of nine micro-steps; counted from the load clock they are `S_SH` to `S_WR`. **No sample
changes**: `(2S) >> k = floor(S / 2^(k-1))` term by term, so the pre-shifted step gives the same four terms as before.

Conventions: `lc_r[3]` is the sign, `m = lc_r[2:0]` the magnitude; `s_cur` resets to `P_STEP_TBL[P_RST_IDX] = 16`;
`sh_q` is the step pre-shifted once by the mode (`s_cur` in 4-bit mode, `s_cur << 1` in 3-bit mode), so the four terms
are `sh_q >> 3`, `>> 2`, `>> 1`, `>> 0` in **both** modes and the mode pin leaves the cone of the adder; `acc` is
`W_ACC` bits; the adder is `W_SUM` bits; `ovf()` is the `P_OVF` law (6.2).

| State | `st` | What happens in this clock | Registers written |
|---|---|---|---|
| `S_IDLE` | `0` | waits for `ld_stb`; on `ld_stb`: `lc_r <= lc(ln_i)`, `mode3_r <= mode3`, `ch_r <= ch_i`, `acc <= 0` (the clearing of `acc` does not go through the adder) | `lc_r`, `ch_r`, `acc`, `st <= S_SH` |
| `S_SH` | `1` | pre-shift of the step: `sh_q <= sh_pre`; index offset: `dlt_q <= P_IDX_DELTA[m]`; selects the term `k = 3` (`kq <= 3`, `gq <= 1`: the half step is always on) | `sh_q`, `dlt_q`, `kq`, `gq` |
| `S_T1` | `2` | second operand registered: `opb_q <= sh_q >> 3`; selects `k = 2` with `gq <= m[0]` | `opb_q`, `kq`, `gq` |
| `S_A1` | `3` | `acc <= 0 + opb_q` (the half step enters); `opb_q <= m[0] ? sh_q >> 2 : 0` (a term that is off clears the register, not a way of the mux); selects `k = 1`, `gq <= m[1]` | `acc`, `opb_q`, `kq`, `gq` |
| `S_A2` | `4` | `acc <= acc + opb_q`; `opb_q <= m[1] ? sh_q >> 1 : 0`; selects `k = 0`, `gq <= m[2]` | `acc`, `opb_q`, `kq`, `gq` |
| `S_A3` | `5` | `acc <= acc + opb_q`; `opb_q <= m[2] ? sh_q : 0`; index sum on its **own 7-bit adder**: `ixs_q <= idx[ch_r] + dlt_q` | `acc`, `opb_q`, `ixs_q` |
| `S_A4` | `6` | `acc <= acc + opb_q`: `acc` now holds `q`; the clamp is a step of its own: `idx[ch_r] <= clamp(ixs_q, 0, 48)`; `s5_q <= 1` marks the next step | `acc`, `idx`, `s5_q` |
| `S_SUM` | `7` | sum into the predictor on the shared adder, operands selected by the register `s5_q`: `acc <= pred[ch_r] + (lc_r[3] ? -acc : +acc)` | `acc`, `s5_q <= 0` |
| `S_WR` | `8` | `pred[ch_r] <= ovf(acc)` (the overflow law applied between registers); `s_cur[ch_r] <= P_STEP_TBL[idx[ch_r]]` from the registered ROM read | `pred`, `s_cur`, `st <= S_IDLE` |

**Binding notes.** (1) `acc` is the **only** destination register of the shared adder: the fitter packs it in the same
ALMs as the adder, and the long route to `pred` leaves the clock of the adder. (2) The second operand reaches the adder
from the register `opb_q`; its four-way selection (`kq`) sits in one LUT level; a term that is off is realised by
clearing `opb_q` (`gq`), a control input, not a data way. (3) `S_SUM` has no shift: the magnitude is `acc`; the sign
is applied as `~acc` with carry-in `lc_r[3]`. (4) The table holds `S`; `D` does not exist as a signal (an intermediate
`D` is wrong on 37 steps out of 49). (5) The steps are never skipped when a bit is zero: fixed duration. (6) The index
has its own 7-bit adder (about 3 ALM); its offset (`dlt_q`), its sum (`ixs_q`) and its clamp live in three different
clocks. (7) `S_WR` reads the step ROM from the register `idx`, updated in `S_A4`, through a registered read: the chain
`offset -> adder -> clamp -> step ROM -> s_cur` never sits in one clock. (8) `S` in `S_SH` comes from `s_cur`, loaded in
`S_WR` of the previous sample (16 after reset). (9) `out_stb` is independent of the sequencer (`pcm_r[ch] <= pred[ch]`
in any state); `busy_o` is high from `S_SH` to `S_WR`, eight clocks after the load clock; `pred` is written at the end
of the eighth clock after `ld_stb`. (10) `ch_r` exists only with `P_NCH > 1`. (11) `ch_init_stb` is independent of the
sequencer, acts on `pred[ch_i]` and `idx[ch_i]`, never on `acc`, `lc_r`, `st`, and exists only with `P_CH_INIT = 1`.
(12) The pipeline registers `sh_q`, `opb_q`, `kq`, `gq`, `s5_q`, `dlt_q`, `ixs_q` and the clamp flags are **not** in the
save-state map: they are transients inside the computation of a sample, reloaded in `S_SH`..`S_SUM` before being read;
the save-state image is taken and put back with the machine still (`st = S_IDLE`). The map changed by one bit against the
seven-step form: `st` from 3 to 4 bits.

`[COMPUTED]` check by hand, index `0`, `S = 16`, 4-bit mode: `0000` gives `S_A1 = 16 >> 3 = 2`, `S_A2..S_A4` add `0`,
`q = 2`; `0111` gives `2`, `+ 16 >> 2 = 4` -> 6, `+ 16 >> 1 = 8` -> 14, `+ 16 = 30`. 3-bit mode, zero magnitude, `HIGH`:
`sh_q = 32`, `S_A1 = 32 >> 3 = 4`, ratio `4 / 2 = 2` exact (`I3` by construction); identical with `LOW`. This is the only
sequence of the project; the seven-step and six-step descriptions of earlier revisions are superseded.

**On the 6295** the decoding window of the turn (`DEC`) is **11 clocks**: the load strobe, the nine clocks of the
sequencer and one of margin; `pred` is written at clock 8 of the window and `out_stb` falls at clock 10; the whole turn
is `4 x (11 + 9 + 1) + 1 = 85` clocks (`rtl/rmOKI_6295_voice.sv`, docs/12 section 2.13.1).

### 8.2 The count of the critical path

> Both levers named at the end of this section were applied in the timing rework of 2026-09-29 (section 8.1): the second operand is registered (`opb_q`) and the predictor is written one step later from `acc`. The count below is kept as the record of why; the measured paths are in `rtl/rmOKIADPCM_core.sv`.

Logic levels before the carry chain; a Cyclone V ALM is a fracturable 6-input LUT (up to 6 inputs = one level).

| Path | From | To | Combinational logic levels | Carry chain |
|---|---|---|---|---|
| **P1 (the longest)** | `pred`, `acc`, `lc_r`, `st` | `pred` | 1 or 2 (second-operand mux) + 1 (overflow mux, only if `P_OVF != WRAP`) | `W_SUM` = 15 bits (14 on 6295, 6585) |
| P2 | `acc`, `s_cur`, `st`, `lc_r` | `acc` | 1 or 2 (the same mux) | `W_ACC` = 13 bits |
| P3 | `idx`, `lc_r` | `idx` | 1 (offset ROM, 3 address bits) + 1 (hold) | `IXW+1` = 7 bits |
| P4 | `idx` | `s_cur` | 1 (step ROM, 6 address bits, one LUT per bit) | none |
| P5 | `pred` | `pcm_r` | 0 | none |

| `P_MODE` | Mux ways | Width | LUT levels |
|---|---|---|---|
| `M4` or `M3` (constant `base`) | 4 shifts + zero = 5 | 11 bits (`M4`) / 12 bits (`M3`) | 1 |
| `M_PIN` (`base` from the pin) | `s_cur<<1`, `s_cur`, `>>1`, `>>2`, `>>3` + zero = 6 | 12 bits | 2 |

`[COMPUTED]` with `M_PIN` each output bit picks among 5 distinct bits of `s_cur` plus zero: 8 inputs for a 6-input ALUT.
**P1 is the longest cone**: the 15-bit chain takes `ceil(15/2) = 8` ALM in one cluster; the worst case, `M_PIN` with
`P_OVF != WRAP` (5218, 6258), is 3 levels plus the chain, about `3 x 0.7 + 1.4 = 3.5 ns` on a `10.417 ns` period with
the four `[ASSUMED]` of docs/13 section 4.8.4 (`0.7 ns` per level, `1.4 ns` per 14-15-bit chain, `0.10 ns` uncertainty,
`0.60 ns` setup plus delay), always quoted with them and not the acceptance criterion: the STA on the comparison project
is, on `acc`/`pred`/`lc_r` -> mux -> adder -> overflow mux -> `pred` (no overflow level with `WRAP`: 5205, 6295 core).
**Two levers, already chosen, in this order**, only if the STA margin is not above that of the reference (the
constraint is `slack >= 0` and above the reference): (1) split `S5`, the overflow correction in an eighth micro-step
(12 flip-flops, one level less; `st` stays 3 bits only by merging `S7`, else 4); (2) register the second operand, one
more micro-step every two (12 flip-flops, first level removed). Nothing else, and not `P_D_REG` (`1` keeps the ROM out
of the cone); the clock margin (8.3) makes both free in time; `P_STEP_W = 11` is the minimum for `1552`.

### 8.3 How many clocks remain as margin

`[COMPUTED]`, `clk = 96 MHz`, cycles per sample = `96000000 / fs`:

| Variant | `fosc` | Divider | `fs` | `clk` cycles per sample | Micro-steps used | Margin | Occupancy |
|---|---|---|---|---|---|---|---|
| MSM5205 | 384 kHz | /96 | 4 kHz | 24000 | 9 | 23991 | 0.038 % |
| MSM5205 | 384 kHz | /64 | 6 kHz | 16000 | 9 | 15991 | 0.056 % |
| MSM5205 | 384 kHz | /48 | 8 kHz | 12000 | 9 | 11991 | 0.075 % |
| MSM5205 | 768 kHz | /48 | 16 kHz | 6000 | 9 | 5991 | 0.15 % |
| MSM5218 | 384 kHz | /48 | 8 kHz | 12000 | 9 | 11991 | 0.075 % |
| MSM6258 | 8 MHz | /512 | 15.6 kHz | 6154 | 9 | 6145 | 0.146 % |
| MSM6295 | 4.224 MHz | 33 x 4 | 32 kHz | 3000 | 36 (9 x 4 channels) | 2964 | **1.2 %** |
| MSM6585 | 640 kHz | /20 | 32 kHz | 3000 | 9 | 2991 | 0.3 % |

The 6295 is the tightest case; its full turn is `11` (the core window: load, nine micro-steps, one of margin) `+ 9` (attenuator, Horner scheme on its own 14-bit adder)
`+ 1` (mix) `= 21` clocks per channel, times four, plus one of limiting and output = 85 clocks, 2.8 % (the 48 extra
clocks are in the voice module, section 14). The budget constrains no variant: with both levers of 8.2 applied (9 micro-steps per
channel, 36 on the 6295) the core occupies 1.2 %. With `fosc = 384 kHz`, `T = 2.6042 us` and `96000000 / 384000 =
250` cycles per `fosc` period (the gate-bench ratio); with `fosc = 640 kHz` (6585), `150`.

### 8.4 Where the surrounding logic puts `ld_stb` and `out_stb` (so as not to get the boundary wrong)

Not decided by the core; they explain why `pred` and `pcm_r` are two registers.

| Variant | `ld_stb` (capture) | `out_stb` (output) | Origin |
|---|---|---|---|
| MSM5205 | 15.6 us after the FALLING edge of the sample clock (`15.625 us = 6 x 2.6042 us = 6 T`) | 5.2 us after a FALLING edge (`5.2083 us = 2 T`); latency 1 period | `[READ]` `[87]` p. 30 Fig. 4 = `[94]` p. 48 Fig. 7, identical in the two editions |
| MSM5218 | 19 T from the RISING edge, printed `49.5 usec (19 x 1/384 kHz)` (`19 x 2.6042 = 49.479 us`) | 5 T from the RISING edge, printed `13 usec (5 x 1/384 kHz)`; latency 1 period in synthesis only, 2 in analysis+synthesis | `[READ]` `[94]` p. 426 Figure 3 = `[87]` p. 38; `[94]` p. 431 Figure 11 |
| MSM6258 | `t = P6258_CAP_T`, default `DIV/2` (FALLING edge of `VCK`), every `VCK` period | `t = P6258_OUT_T`, default `0` (RISING edge of `VCK`): latency one whole period | `[ASSUMED]` motivated by `[COMPUTED]`, below |
| MSM6295 | decode turn from `t = P6295_DEC_T0`, default 30 `fosc` periods; no capture per sample (the nibble comes from the ROM fetch) | no second parameter: output registered in the last micro-step of the channel turn | `[ASSUMED]` motivated by `[COMPUTED]`, below |
| MSM6585 | `tVCK/8` after the RISING edge (proportional to `fs`) | latency 1 period, as the 5205 | `[READ]` `[94]` p. 57 TIMING CHART and p. 54 |

`P6258_CAP_T = DIV/2`: the byte write ends within `tVM + tMH + tWMH = 240 + about 8 = 248` `fosc` periods from the
rising edge of `VCK` (`[READ]` `[87]` p. 133), and `DIV/2` is at least 256 (`512/768/1024` -> `256/384/512`).
`P6258_OUT_T = 0`: the first `MCK` at the second rising edge, output valid from the third (`[READ]` `[87]` p. 136).
`P6295_DEC_T0 = P6295_SLOT_OFS[3] + P6295_ROM_LAT + 1 = 30`, right after the last ROM fetch (elaboration constraint
`>=`). None of the three changes the sample values, only the cycle comparison on the address pins. `[OPEN]` on the 5205:
are the 15.6 us fixed or proportional? `[REFUTED]`: neither volume says fixed, neither says `tVCK/8`; at 8 kHz both give
`15.625` (`125/8`, `6 x 1/384 kHz`), they separate at 4 kHz (31.25 against 15.6 us) and 6 kHz, and the dividers 96, 64,
48 are divisible by 8 (`tVCK/8` = 12, 8, 6 `fosc` periods): both are a tap on the same chain, parametrised in the
surrounding logic (`P_CAP_LAW`: fixed 6 T or `tVCK/8`); at 8 kHz, the frequency the first variant needs, nothing is
blocked; same for the 5.2 us (`2 T` or `tVCK/24`). `[MEASURED]` (5205 measurement notes, items V2 to V6, clock shape):
the 5205 reference diverges from the data book on all times (*"no reference edge is compatible with all the timing
items"*): times, clock shape, reset and wrap come from the data book, and gap 0 holds only on per-sample values far
from the extremes.

## 9. RESET

`rst` is synchronous, active high, from the surrounding logic; the five reset machines differ and are not a core
parameter. The reset pin (`RESET` on 5205, 5218, 6585; `AC` on the 6258; `RESET` active low on the 6295) never enters the
core: docs/11 section 1.1 puts two flip-flops in cascade on every asynchronous input, read at the second stage
(`[COMPUTED]` 2 flip-flops per variant, in the save state; `SPECIFICATION.md` section 6.2 rule 9; docs/13 section
4.10.2 counts the synchroniser of pin 2 on 5205 and 6585). For reference (`[READ]`):

| Variant | Pin | Minimum width | Internal release |
|---|---|---|---|
| MSM5205 | active high | > 2 periods of the sample clock | at the 1st FALLING edge after the falling edge of the pin; re-activates at the 2nd FALLING edge after its rising edge |
| MSM5218 | active high | >= 1 period ("at least one VCK time", `[94]` p. 424) | sampled by a periodic latch pulse 3 T after every RISING edge (`[94]` p. 426 Note 1, p. 428 Figure 7; `3 T = 7.8125 us`, printed `7.8 usec (3 x 1/384 kHz)`); analysis restarts on the H->L edge of the internal reset. `[NOT PRESENT]`: re-activation after the pin rises (in Figure 7 RESET never rises) |
| MSM6258 | level on `AC` | `tACP >= 2.0 us` (`[87]` p. 134) | `[NOT PRESENT]`: no diagram with edges counted on the sample clock; described only as a level |
| MSM6295 | active LOW | `tREL >= 100 ns`, `tRC` (RESET -> CS) `>= 250 ns` | `[NOT PRESENT]`: internal reset duration and register contents on exit |
| MSM6585 | active high | `2 x tVCK` (`[94]` p. 57; p. 61, `MIN250usec` against `125usec` at 8 kHz, `250 = 2 x 125`) | one whole period between release and the first capture |

| Register | Value at reset | Tag |
|---|---|---|
| `pred` | `P_RST_PRED` = `12'd2048` with `P_SIGNED = 0` (`12'd0` if `1`); also loaded by `ch_init_stb` | `[COMPUTED]` from `1/2 VDD` read on three variants (6.1) |
| `idx` | `P_RST_IDX` = `0` | two tags, below |
| `s_cur` | `P_STEP_TBL[P_RST_IDX]` = 16, a constant | `[MEASURED]` docs/06 and `[COMPUTED]` from the 5 mV (7.2), in agreement |
| `pcm_r` | `P_RST_PRED` | declared choice: after a reset the output is the idle level |
| `acc`, `lc_r`, `ch_r`, `st` | zero | not a choice: a reset during a computation must not leave the sequencer halfway |

`P_RST_IDX`: `[MEASURED]` docs/06, 0 after reset on the 5205 reference (0 after a first zero code on the 6258 one);
`[UNKNOWN]` on silicon, measured on the reset, where that reference is DIVERGENT (items V5, V6). Harmless: the three
manufacturer sine waves start with small codes and reach the minimum index in a few samples, and the steady state is the
same from other indices (docs/07); `[94]` p. 479 calls `P0..P4` "initial pointers", all at `L`. `P_RST_FREEZE`: `0`
clears, `1` freezes (`pred`, `idx`, `s_cur`, `acc` kept, sequencer to `S0`), `[UNKNOWN]` (step behaviour with `RESET`
high is `[NOT IN THE VOLUMES]`); `1` is cheaper but not the default, the output after reset not being the idle level
read on three variants. `ch_init_stb` is not a reset: it touches only `pred[ch_i]`, `idx[ch_i]` (same starting values),
for the 6295 phrase start (`P6295_PHRASE_RESET`, `[ASSUMED]`, no page on it) and the 6258 re-centring.

## 10. SAVE STATE, inside from day one

All the registers of section 3 are saved, `acc`, `lc_r`, `ch_r`, `st` included: a save arriving in any `clk` cycle
may fall inside `S1..S7` (occupancy 0.029 % to 0.93 %), and "almost always" correct is not admitted. The only exception
of the project, the constants decoded from the frequency pins (`T_END`, `T_FALL`, `T_CAP`, `T_OUT`, `7 x 4 = 28` bits),
is in the surrounding logic and rebuilds itself (docs/11 section 7.1).

### 10.1 The three rules that hold for the whole chip

1. The flip-flop count (area) and the save-state width are distinct numbers; in the core they coincide.
2. Every flip-flop of the module enters the save state, with the one exception above.
3. `SSW_NUC`, `SS_WORDS_NUC` are derived; fields are packed from bit 0 up in the order below, none split across two
   words (leftover bits at zero), later registers at the end: a save state reloaded with another order is silently wrong.

### 10.2 The inventory of the core

```
   SSW_NUC       = P_NCH * (12 + IXW + (P_D_REG ? P_STEP_W : 0) + 12)
                   + W_ACC + 4 + CHW + 3
   SS_WORDS_NUC  = number of 32-bit words occupied after packing
```

Trap: `SS_WORDS` is not always `(SSW + 31) / 32`. `[COMPUTED]` one channel: `pred` bits 0..11, `idx` 12..17, `s_cur`
18..28; `pcm_r` does not fit the 3 bits left and starts at bit 32 (29..31 at zero). `SS_WORDS_NUC` is a `localparam`
function walking the fields, never a division; `SSW_NUC` counts the useful bits.

| Field | Bits | Per channel | Note |
|---|---|---|---|
| `pred` | 12 | yes | predictor |
| `idx` | `IXW` = 6 | yes | index into the 49-entry table |
| `s_cur` | `P_STEP_W` = 11 | yes | with `P_D_REG = 1`; holds `S`, not `D` |
| `pcm_r` | 12 | yes | output register |
| `acc` | `W_ACC` = 13 (12 on 6295, 6585) | no | any width 16 found elsewhere is superseded |
| `lc_r` | 4 | no | captured nibble, holding the sign: no `sgn` field exists or is added |
| `ch_r` | `CHW` | no | only with `P_NCH > 1` |
| `st` | 4 | no | nine states, `S_IDLE..S_WR` |

`[COMPUTED]` **`SSW_NUC` = 61** on MSM5205, MSM5218, MSM6258 (`P_NCH = 1`, `W_ACC = 13`, `CHW = 0`):
`1 * (12 + 6 + 11 + 12) + 13 + 4 + 0 + 3 = 41 + 20 = 61`; **60** on the MSM6585 (`W_ACC = 12`); **185** on the MSM6295
(`P_NCH = 4`, `W_ACC = 12`, `CHW = 2`): `4 * 41 + 12 + 4 + 2 + 3 = 164 + 21 = 185`. These are the core part of the chip
totals (`75` on the 5205, `74` on the 6585, `136` on the 5218, `115`/`163` on the 6258 CPU, `500` on the 6258
stand-alone, `530` on the 6295) of `SPECIFICATION.md` section 3.6, the only inventory of the project.

### 10.3 The write side: no shadow register

The shell brings `ss_di[31:0]` (its `ss_wdata`, wires only) and `ss_wsel[SS_WORDS_NUC-1:0]`, one-hot from `ss_addr` and
`ss_we`; each register takes a fixed slice of `ss_di` (its position in its word, known at compile time) enabled by
`ss_wsel[word]`. `ss_do` goes out flat; the only `unique case (ss_addr)` of the chip is in the shell, over
`{surrounding logic, core}`; there is no `ss_ld`. `[COMPUTED]` zero extra flip-flops (a shadow register would add 61 on
the 5205, against 82 registers in the reference): the write is the 2:1 mux per bit already foreseen, absorbed in the LUT
feeding the register when it has free inputs (it has, for `pred`, `pcm_r`, `s_cur`, `idx`), outside the adder path and
active with the machine stopped (`st == S0`), so not in the critical cone. Mandatory check: the slack must not change
between `P_SS = 0` and `P_SS = 1`. `s_cur` (`= P_STEP_TBL[idx]`) is saved anyway: 11 bits against a reload micro-step
and one more state; with `P_D_REG = 0` the field does not exist.

## 11. SYNTHESIS CONSTRAINTS - the two axes that must be right IMMEDIATELY

Timing and M10K = 0 are designed before writing the RTL and measured at every round; ALMs are tolerant.

### 11.1 M10K = 0 - how it is guaranteed, not how it is hoped for

On another chip of this project 2 M10K per instance appeared because the `.qsf` settings and the source attributes were
missing. In the `.qsf`, from day one, and in the RTL an explicit attribute on every array (an array without one is a
choice of the fitter, not a design):

```
set_global_assignment -name AUTO_SHIFT_REGISTER_RECOGNITION OFF
set_global_assignment -name AUTO_RAM_RECOGNITION OFF
set_global_assignment -name AUTO_ROM_RECOGNITION OFF

(* romstyle = "logic" *)   on P_STEP_TBL      <-- 539 bits: the most important line of the core
(* romstyle = "logic" *)   on P_IDX_DELTA
(* ramstyle = "logic" *)   on the per-channel banks pred[], idx[], s_cur[], pcm_r[] when P_NCH > 1
```

**One step ROM, never replicated**: 539 bits is above the threshold where Quartus starts to prefer a memory block, so
`romstyle = "logic"` is the constraint, not a precaution; four copies would be `4 x 539 = 2156` bits, but the ROM is read
at one address per clock, in `S7` of the channel in turn. Nothing in the core can become an M10K even before the
attributes: the step ROM is 5 % of an M10K (10240 bits) and its 6-bit address is exactly an ALUT, so 11 LUT at one
level, up to 11 ALM (no lower count: packing two 6-input functions per ALM is not guaranteed; the threshold for one LUT
per bit is 64 entries, not 32); the offset ROM (56 bits, 3 address bits) is 7 LUT; the save state adds no memory; the
6295 per-channel banks (4 entries) are four groups of explicit registers with a 4:1 read mux and a one-hot write
enable, not an addressed array (same cells, one mux level, different M10K risk), and where an array stays
`ramstyle = "logic"` is mandatory. No shift register is in the core: the 12-bit one of the data books (`[READ]` `[87]`
p. 176 / `[94]` p. 437 Figure 18: serial output MSB first, one bit per `SOCK` pulse) is in the 5218/6258 serial stage,
where a tapless 12-bit shift register becomes an `ALTSHIFT_TAPS` that takes an M10K: `AUTO_SHIFT_REGISTER_RECOGNITION
OFF` and the attribute go on two modules (`rmOKI_ser.sv`, `rmOKI_6258_mem.sv`). Check at every round: the M10K column of
the core entity in the fitter report is 0, not "about zero".

### 11.2 DSP = 0 - structural, not entrusted to an option

No `*` operator in any `generate` branch: sums and constant shifts (`<<1`, `>>1`, `>>2`, `>>3`, i.e. rewiring), index
plus ROM for `Dn+1 = Dn x M(Ln)` (7.1), a Horner-scheme 6295 attenuator outside (14). `multstyle = "logic"` and
`AUTO_DSP_RECOGNITION OFF` are only a second line of defence: a constraint must not rest on a `.qsf` line the project
lists as to be confirmed on the Quartus in use. Check: DSP Blocks = 0, no `lpm_mult` or `altmult` in synthesis.

### 11.3 What must not be synthesised when a parameter is off

Compiling a variant does not synthesise the logic of the others, and the ceiling is measured per variant:

| Parameter at the value shown | What is not synthesised |
|---|---|
| `P_MODE = M4` | the 3-bit translation, the `s_cur << 1` way, the `lc` mux: the second-operand mux is 5 ways, one level |
| `P_MODE = M4` or `M3` (not `M_PIN`) | input `mode3_i` and the 2-LUT translation mux; `base` is a constant |
| `P_OVF = WRAP` | the two detectors and the overflow mux: one level less in the critical cone |
| `P_NCH = 1` | `ch_i`, `ch_r`, `pcm_ch_o`, the 4:1 read muxes of the banks, the per-channel enable decode |
| `P_CH_INIT = 0` | `ch_init_stb`, the OR on the load enable, the channel decode |
| `P_SS = 0` | the `ss_*` ports and the 2-way muxes at each state flip-flop input |
| `P_D_REG = 0` | the 11 flip-flops of `s_cur` per channel (the ROM goes in series with the adder: not the default) |
| `P_TBL_SRC = TBL_FLAT` (bench only) | the step ROM (a constant), the offset ROM, the index adder, the hold, and `idx` itself |

The default fit (measured table) is the number compared with the ceiling; a `TBL_FLAT` fit is not, and is annotated so
in the log. `[COMPUTED]` the "table" part: 11 LUT (step ROM), 7 LUT (offset ROM), a 7-bit adder (about 3 ALM), the hold
(about 2 ALM, one more because 49 is not a power of 2), 11 + 6 flip-flops per channel: about 20-22 ALM over the
datapath. `TBL_FLAT` is kept from hardware by an elaboration guard (a vector with a negative range when
`P_TBL_SRC != TBL_MEAS` and the bench has not defined its own symbol), a `$fatal` in `initial` and the matching `.qsf`
line: deterministic and free, where a sentence in a document is realised by nothing.

## 12. INVARIANTS OF THE CORE - verifiable WITHOUT a reference

Verified before any comparison with a reference (the 5205 reference was validated and partly rejected): a bench that
does not reproduce them is itself wrong. `I9` is already passed (docs/07) and stays as a re-check, green at every run.
`[COMPUTED]` 1 predictor unit = `5 / 4096 = 1.2207 mV` (VDD = 5 V); 1 LSB of the 10-bit DAC = `5 / 1024 = 4.8828 mV`.

### I1 - The 5 mV invariant, 4-bit mode

With `pred` at mid-scale, `idx` at the minimum and `ln_i = 4'b0000` repeated, `pred` grows by exactly `+2` units per
sample (`[COMPUTED]` `S = 16`, `q = S>>3 = 2`). The index stays at 0 by itself (`[MEASURED]` `P_IDX_DELTA[0] = -1`,
bottom hold at 0): nothing is forced in the bench. After 100 samples: `+200` units = `244.14 mV`; target `[READ]` `[94]`
p. 46, "about 250 mV" for 100 samples: agrees. `[MEASURED]` on both references (item V9 of the 5205 measurement notes,
and the 6258 notes): `+2` units per sample, `4.883 mV` every 2 samples, `244.1 mV` in 100 samples. CONFORMING.

### I2 - The direction of the sign

`ln_i = 4'b0000` repeated: `pred` rises; `4'b1000` repeated: it falls by exactly `-2` per sample (`[READ]` `[94]`
p. 46, `[87]` p. 139). `[MEASURED]` (5205 measurement notes, item V8) the reference gives `+2` and `-2`; docs/06: on the
5205 the two signs are exactly symmetric, 343 comparisons, 0 discrepancies. CONFORMING. It also proves the
interpretation of 5.1: a literal `(-1 x B3)` leaves `pred` still with `0000`, and I1 and I2 both fail (first check, two
runs). The sign acts only in `S5`, as `~acc` with carry-in `lc_r[3]`; there is no sign register.

### I3 - The 2:1 ratio between the two modes

Same `P_STEP_TBL`, `ln_i` all zero: `P_MODE = M4` gives `q = 16>>3 = 2` per sample, 100 samples -> `+200` units ->
`244.14 mV`; `P_MODE = M3` gives `q = 16>>2 = 4`, 50 samples -> `+200` units -> `244.14 mV`. Target: `[READ]` `[94]`
p. 46 and, independently, p. 429 (3 bits: "about 5 mV ... for each data", "about 50 samples" for 250 mV): agrees. The
ratio is exactly 2 by construction at the minimum step (nothing cut on `S = 16`); a one-bit mask cannot meet it. Run by
compiling `P_MODE = M3` against `M4` (why `M3` exists; `G2` of docs/14 is the same check). `[MEASURED]` not verifiable on
a reference (no `4B/3B` input, items V10, G8): the 3-bit mode stays `[ASSUMED]` on this printed ratio alone.

### I4 - The wrap of the MSM5205

With `P_VARIANT = 0` (`P_SIGNED = 0`, `P_OVF = WRAP`): `pred = 12'hFFF`, `ln_i = 4'b0000`, `idx = 0` -> `q = 2`,
`sum = 4097` -> `pred = 12'h001` (`4097 mod 4096 = 1`); `pred = 12'h000`, `ln_i = 4'b1000`, `idx = 0` -> `sum = -2` ->
`pred = 12'hFFE`. Target: `[READ]` `[87]` p. 30 and `[94]` p. 45 (6.2). `[MEASURED]` (5205 measurement notes, item V11;
docs/06): the references do not wrap, they saturate. DIVERGENT, intentionally: the page is followed, and the comparison
with the references is legitimate only far from the extremes.

### I5 - Module off = module on with neutral parameters

The bench validation invariant, verified before reporting any other number (if it fails, the bench is corrected and
nothing else is reported): a core with `TBL_FLAT` (flat table at `P_STEP_MIN = 16`, zero offsets) and one with the real
offsets but a flat table give the same `pcm_o`, sample by sample, bit by bit, on any stream (with a flat table `idx`
does not influence `s_cur`); zero offsets with the real table equal a flat table at `P_STEP_TBL[P_RST_IDX] = 16` (the
index never leaves `P_RST_IDX`). `TBL_FLAT` is bench-only (11.3).

### I6 - The half step is always there

For every `ln_i` the magnitude of `q` contains `sh(3 + base)`, added without condition in `S1`: with zero magnitude
`q = S>>3`, at least 2 on every entry (`16>>3 = 2`, `1552>>3 = 194`), never zero; and `q` is monotonic in the
magnitude. Forgetting the term gives `q = 0` for `0000` and breaks `I1`, `I2`, `I3`. Target: `[READ]` `[87]` p. 11,
Note (5.1). With per-term truncation the result is a multiple of nothing (`S = 16`, `0000` gives 2, even): what holds is
that the half-step term is never conditioned.

### I7 - Determinism and fixed duration

`busy_o` rises the cycle after `ld_stb` and falls after exactly 7 `clk` cycles for every `ln_i`. No state register
changes outside `S1..S7`, `out_stb`, `ch_init_stb` and `ss_wsel`; two runs with the same input give the same trace on all
pins (also invariant I1 of the 5205 reference bench, which held, and of the docs/06 extraction bench).

### I8 - Equality between variants at equal core configuration

`[READ]` `[87]` p. 46, `[94]` p. 420, `[87]` p. 115, `[94]` p. 438 (compatible data, identical ADPCM block of 5218 and
6258): two variants compiled with the same `P_MODE`, `P_SIGNED` and `P_OVF` produce the same `pcm_o` on the same nibble
stream, whatever their surrounding logic; otherwise a difference has entered the core. `[MEASURED]` docs/06 extracted
the same 49 values and jump law from references of two variants (5205, 6258), in two different languages.

### I9 - The three sine waves of the manufacturer - **ALREADY PASSED**

`[READ]` `[87]` p. 199, Q6/A6: *"What is the best way to form a sinewave with MSM5205? - By input of the following data
values. ... The data used is 4-bit data (in hexadecimal notation)."* Idle level `1/2 VDD`. `[READ]` `[94]` p. 481 prints
a shorter first preamble, `0,3,3,7,F,7,F,4,C,4,C`; the repeated group is identical in the two editions. `[COMPUTED]`
6-sample group: `8000 / 6 = 1333 Hz` at 8 kHz, `667 Hz` at 4 kHz; expected peak-to-peak in predictor units
`1.5 V / 1.2207 mV = 1228.8`, `0.85 V -> 696.3`, `2.6 V -> 2129.9`. **Outcome: CONFORMING on all three** (docs/07),
with the 49-step table, the per-term law and the index law of this file:

| Amplitude | Preamble | Repeated group | Expected | Obtained | Deviation | 6-sample periodicity |
|---|---|---|---|---|---|---|
| 1.5 Vp-p (Fig. 36) | `0,0,0,3,3,3,7,F,7,F,4,C,4,C` | `4,0,9,C,8,1` | 1228.8 | 1221 | -0.6 % | exact |
| 0.85 Vp-p (Fig. 37) | `0,0,0,B,B,B,7,F,7,F,4,C,0,0` | `4,0,9,C,8,1` | 696.3 | 688 | -1.2 % | exact |
| 2.6 Vp-p (Fig. 38) | `0,0,0,0,7,F,7,F,7,F,4,C,0,0` | `4,0,9,C,8,1` | 2129.9 | 2164 | +1.6 % | exact |

Tolerance `+-10 %` (two-digit printed values): maximum deviation 1.6 %; samples `n` and `n+6` coincide bit for bit over
the steady state. It proves the model right as a whole, no entry walked by the sequences grossly wrong, at three points
of the table (the second uses the low part, the third reaches `+-1082` units from the centre); it does not prove every
entry (three constraints, 49 numbers), the 3-bit mode, or the index at reset (computed with `0`; other initial indices
give the same steady state, which is why the gate passes). In the bench: 240 samples per sine, under a tenth of a
second, green at every run; the third sine leaves the band where the references are comparable (they saturate), so it is
a green gate, not a gap measurement. A flat table gives the three the same amplitude: `I9` is not a datapath invariant.

## 13. CLOSED LIST OF THE `[UNKNOWN]` OF THIS SECTION

Eleven items: four closed, seven open; none blocks the RTL.

### 13.1 The four items CLOSED

| # | What was not known | How it closed | Where the datum is |
|---|---|---|---|
| 1 | The step table values: entries, numbers, minimum, maximum | `[MEASURED]` docs/06: 49 entries, 16 to 1552, identical on two independent references; confirmed against print by docs/07 | 7.2; `P_NSTEP = 49`, `P_STEP_W = 11` |
| 2 | The function `M(Ln)` | `[MEASURED]` docs/06: `-1 -1 -1 -1 +2 +4 +6 +8` for `m = 0..7`, independent of the sign (342 and 350 comparisons, 0 discrepancies); direction agrees with `[87]` p. 9 | 7.3; 8-entry `P_IDX_DELTA` |
| 3 | Saturation or wrap of the index, and where | top hold `[MEASURED]` (index 48, plateau of climb B), bottom hold `[COMPUTED]` (index 0); `P_IDX_CLAMP = 1` | 7.4 |
| 4 | Truncation or rounding of the half step | no longer applies: each term is truncated on its own and the half step is `S>>3`; there is no `P_HALF_ROUND` | 5.2, 4 |

The search in print stays closed, negative, not to be redone (`docs/00-sources.md` section 9.2, 1337 pages as images).

### 13.2 The seven OPEN items

| # | What is not known | Why | Parameter | How it will close |
|---|---|---|---|---|
| 5 | The weights of the 3-bit mode (`4D, 2D` from the 5205, `2D, D` from the 6258 names) and how much it scales | the 3-bit formula is printed nowhere and no reference has the `4B/3B` input (items V10, G8) | `P_MODE3_MAP` per variant, `P_MODE3_SHIFT = -1` `[ASSUMED]`; zero cost in `generate` | the second step on silicon: `4, 20, 36, 52` against `4, 12, 20, 28` (2.2), `5D` against `3D`. Meanwhile the only manufacturer constraint is the 2:1 at the minimum, met exactly (5.3) |
| 6 | The overflow protection mechanism of 5218, 6258, 6585 | declared on three variants, never described; "saturate/saturation/clip/limit" never appear; only *"catched and re-routed as the MSB"* (`[87]` p. 30) | `P_OVF`, default `MSB_INJECT` on those three | silicon: drive the predictor to full scale; back to zero, hold, or upper half are three outcomes visible in one run |
| 7 | The lower behaviour of the protection | `[87]` p. 30 describes only the upward overflow | mirror `{1'b0, sum[10:0]}`, `[ASSUMED]`, inside `MSB_INJECT` | as row 6, with code `1000` |
| 8 | The overflow of the 6295, stated on none of the 28 pages of both editions | not in the data book | core default (`dflt_ovf`) `WRAP` (the only law printed unambiguously, free, one level less in the cone); the `rmMSM6295` shell passes `SAT`, author's choice, `[NO MANUFACTURER SOURCE]` (6.2). `SAT` is never a core default | measurement at the pins of a 6295, far from the extremes |
| 9 | The sign of the predictor of 6295 and 6585 | only the 12-bit DAC and its bus are declared; the width is no longer unknown (12, not a parameter, 6.1) | `P_SIGNED`, default `0` | measurement, or a standalone datasheet (for the 6585 `FEDL6585-03` exists and did not close it) |
| 10 | The predictor value at reset on every variant; the index at reset on silicon | not in the data book; the index measurement is made on the reset, where the reference is DIVERGENT (items V5, V6) | `P_RST_PRED` (`12'd2048`, `[COMPUTED]` from `1/2 VDD`), `P_RST_IDX` (`0`, `[MEASURED]` on the reference / `[UNKNOWN]` on silicon) | first sample after a reset with a known stream; harmless meanwhile (docs/07: the steady state does not depend on the initial index) |
| 11 | Whether the step clears or freezes while reset is high | `[NOT IN THE VOLUMES]` | `P_RST_FREEZE`, default `0` (clears) | a short reset mid-phrase: does the step restart from the minimum or from the previous value? |

The channel state at a 6295 phrase start (`[NOT PRESENT]`) is decided by `P6295_PHRASE_RESET` (default
`CENTRO_E_INDICE`, `[ASSUMED]`) and realised with `ch_init_stb` (about 4 LUT on the 6295, 1 on the 6258, zero
flip-flops). With the declared defaults the core compiles, plays and meets all nine invariants, `I9` included.

## 14. WHAT THE CORE DOES NOT CONTAIN (and where it is)

So that nothing enters by mistake, and the measurement boundary stays that of the 58.8 ALM ceiling.

| Not in the core | Where it is | Note |
|---|---|---|
| Sample-clock generator, divider counter, selection `/96 /64 /48` (5205, 5218), `/1024 /768 /512` (6258), `33 x n` (6295), `/160 /80 /40 /20` (6585) | parent, outside the module | what the measurement boundary keeps out (section 1) |
| Two-register synchronisation of the asynchronous pins, reset included | surrounding logic | docs/11 section 1.1; `rst` arrives synchronous |
| Map of the `S1/S2` pins | surrounding logic per variant. Trap (`[READ]`): the 6585 map is not the 5205 one, the two mixed combinations are swapped | the core does not see `S1/S2` |
| Reset machines (five), capture and output instants (8.4) and the fixed/proportional choice | surrounding logic per variant | the core receives `rst`, `ld_stb`, `out_stb`, `ch_init_stb` |
| Nibble order: `D0-D3` = sample n on the 6258, `D4-D7` = sample n on the 6295 | surrounding logic | `[READ]`; check: `[COMPUTED]` `[94]` p. 481, the packed sine gives bytes `(3 0)`, `(7 3)`, `(7 F)`, `(4 F)`; `[MEASURED]` docs/06: on the 6258 byte 0 serves samples 0 and 1, low nibble first, as `[94]` p. 467 |
| Nibbles per `VCK` period on the 6258 | surrounding logic | one per `VCK` period: `fs = fVCK`, two samples per byte, a byte every two `VCK` periods (one per `MCK` period). `[READ]` `[94]` p. 461 (`MCK = fs/2`), `[COMPUTED]`, `[MEASURED]` (6258 measurement notes, item G2): one data request every 2.000 samples at all dividers. A factor 2 on the pitch |
| DAC, 12 -> 10-bit truncation, staircase, output impedances, mute and ramp to `1/2 VDD` | surrounding logic | `[READ]` `[94]` p. 462 (6258: *"gradually increases"* to `1/2 VDD`). The core always outputs 12 bits; with a 10-bit DAC (5205, 5218, 6258) the host uses `snd[11:2]`; no `dac10` port (truncating inside would lose gap 0, compared on 12 bits) |
| Sum of the 4 channels, attenuator, limiting of the 6295 | 6295 voice module (`rmOKI_6295_voice.sv`) | the core exposes `pcm_ch_o` and does not sum (14.1) |
| 6585 low-pass filter, `-40 dB/oct` | outside the chip boundary | only a graph (`[READ]` `[94]` p. 60, no value on the curve), no order or structure: `P6585_LPF = OFF`, `AOUT` is not a port. Not reproducible bit-exact, and not pretended to be |
| CPU bus, command and status registers, flags, pause, per-voice start, 8 channels of the 6258 stand-alone, `A0..A18` | surrounding logic of the 6258 | internal RAM `16 x 13 = 208` bits, `[READ]` `[94]` p. 473: *"Write addresses in all the thirteen bits D0 through D12"*; `13 <= 20`, one MLAB (32 x 20), `M10K = 0` holds; fallback `ramstyle = "logic"` (208 flip-flops, 16-way mux). `cnt_lo` (8 bits) is a separate counter, not RAM content: a 21-bit word would not fit an MLAB and would bring in an M10K |
| 12-bit serial-output shift register (5218, 6258) and `SOCK` | surrounding logic. `[READ]` `[87]` p. 129 / `[94]` p. 465: MSB first. `[MEASURED]` `3.9 us` is the `SOCK` period, `fSOCK = fosc/16 = 256 kHz` at `fosc = 4.096 MHz`; `[COMPUTED]` `12 x 3.9 = 46.9 us`, inside the 125 us of an 8 kHz sample | needs `AUTO_SHIFT_REGISTER_RECOGNITION OFF` (11.1) and the attribute on two modules (`rmOKI_ser.sv`: `adsi_sr`, `daso_sr`; `rmOKI_6258_mem.sv`: `sfr`) |
| Encoder (analysis branch of 5218 and 6258) | separate section. The quantiser decision rule is `[NOT PRESENT]` (how the 4 bits arise from `dn/Dn`, truncation or rounding, saturation, output with `dn = 0`); no reference exists for the 5218: verified only by internal consistency (round trip), not by gap | this core reconstructs, it does not encode; `[READ]` `[87]` p. 9: analysis *"contains within itself"* the whole decoder, so the core is reusable in the encoder unchanged |

### 14.1 The boundary with the 6295, in detail - why it touches the timing of the core

The 6295 voice module has its own 14-bit adder (`[COMPUTED]` about 7 ALM, the tolerant axis): sharing the core adder
would put two muxes on its 15-bit inputs, one level in `P1`, the longest cone. The turn per channel is `11 + 9 + 1 = 21`
clocks (core, attenuator, mix); four channels plus one of limiting and output make 85 per sample, 2.8 % of 3000. The
attenuator is a Horner scheme (`att_acc <= (att_acc >>> 1) + term`, 9 micro-steps): no product, `DSP = 0` structural,
a 14-bit accumulator (no 21-bit word). It works re-centred: `x = pred - 2048` (12 signed bits) is its only input and
`+2048` returns after the limiting, both an inversion of bit 11 (`x = {~pred[11], pred[10:0]}`), zero cells. `[READ]`
`[94]` p. 76 = `[87]` p. 49: at 0 dB and -24 dB the idle level stays `1/2 VDD`; without re-centring, attenuation code
`8h` would move silence from `2048` to `2048 * 16 / 256 = 128`, half a scale of DC. `[UNKNOWN]`: the four-channel sum
law and its extremes (`[NOT PRESENT]` in all 28 pages) and the linear attenuator coefficients (from the decibels alone
they come out to 1.2 %, which gap 0 does not tolerate): `P6295_MIX_LAW = 0`, `CLIP_HI/LO = +2047/-2048` on the centred
value, `P6295_ATT_NUM[16]`, `P6295_ATT_SHIFT = 8`. Neither touches the core.

## 15. CLEAN ROOM - what entered this file

- No line of code, no structure, no number from the source of a third-party implementation: the output is observed,
  never the code. The pin measurement is authorised by the author's decision of 2026-09-29 (section 0), the method of
  the 68000 CPU and the FM core, each against a black-box reference; so the 539 bits of the step table and the 56 of the
  offset table may sit in `rtl/`, and `TBL_MEAS` is the release default (the precondition of docs/14 section 5.7.1 is
  satisfied). Supporting it, to quote with the table: (a) docs/07 confirms it against print on three amplitudes; (b) the
  form of the law comes from a family declared before the run from the printed formula alone, the measurement being the
  only discriminant (49 out of 49 against at most 32); (c) the number of entries fell outside the interval declared before
  (`[2, 32]`). Gap 0 against those references is no proof of correctness (the proof is section 12 and docs/07), and the
  comparison holds only far from the extremes, where they saturate and the real 5205 wraps (item V11).
- The other `[MEASURED]` data are pin readings from the 5205 and 6258 measurement notes (dividers, sign direction,
  minimum step `+2`, one data request every 2 samples on the 6258) and the divergences (clock shape, capture and output
  instants, reset, saturation instead of wrap, special sample after the 6258 START): what not to copy. Where a reference
  diverges from the data book, the data book holds.
- **Declaration of coincidence, also for the release text.** The development notes record an unintended exposure to the
  depth and width of two internal tables of a VHDL reference; `P_NSTEP = 49` coincides with one of them. The verifiable
  defence: the 49 comes out of climb B of docs/06, reproducible from the log and the bench, declared as that probe's
  outcome before the run with only `[2, 32]` expected, and confirmed independently by docs/07: it would have been
  written the same had it been different. `P0..P4` choose the starting state, not the length (7.1); any statement
  elsewhere that "the 49 must be treated as nonexistent" or that the table has at most 32 entries is superseded.
- General ADPCM knowledge served only as a generator of hypotheses for the rule family of docs/06 analysis R, declared
  whole before the run; the measurement alone chose. No value from memory of emulators, no analogy between chips.
