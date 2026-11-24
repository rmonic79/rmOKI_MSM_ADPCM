# 11 - Specification of the timing wrapper and of the reset: MSM5205, MSM5218, MSM6585

> Section 2 of the writing specification: the three variants **without a bus towards the CPU**. Self-contained:
> every number is written out with its source page, and the RTL writer needs no PDF.
> - **Sources** (outside version control, provenance only): `[87]` = `1987_OKI_Voice_Synthesis_LSI_Data_Book.pdf`,
>   214 pages, Oki Electric Industry Co.; `[94]` = `1994_OKI_Voice_Synthesis_ICs.pdf`, 1123 pages, OKI
>   Semiconductor; `[6585-04]` = OKI datasheet `FEDL6585-03`, 16 pages, 25 August 2004. "page" = **PDF page,
>   counted from 1**; the printed page number is the PDF page minus 5 in both volumes.
> - **Tags:** `[READ]` printed on the page given · `[COMPUTED]` calculated, formula alongside · `[ASSUMED]` declared
>   choice, argument alongside · `[MEASURED]` measured at the pins of a black-box reference · `[UNKNOWN]` not known,
>   with the parametric form that keeps the RTL unblocked · `[INTERPRETATION]` our reading of a printed fact the
>   manufacturer does not state, used **once** (section 2.7, overflow law of 5218 and 6585).
> - **References:** `docs/00-sources.md`, `docs/06-step-table.md`, `docs/07-sine-gate.md`, `docs/10-core.md`,
>   `docs/12-bus-and-commands.md`, `docs/13-parametric-structure.md`, `docs/14-verification.md`,
>   `docs/SPECIFICATION.md`; the author's measurement notes, reading notes and arbitration record by description.
> - **Framing decisions of the author:** (1) constraint order **timing** (slack `>= 0` at 96 MHz **and above the
>   reference**), **M10K = 0**, **gap 0**, **DSP = 0**, then the **ALMs, which are tolerant** (150 ALM against a
>   reference of 96 is acceptable, 500 is not): slack or M10K are **never** traded to trim cells. (2) "A black box
>   is analysed only at its outputs, never through its code, as done with the 68000": pin measurement of a
>   reference is the **authorised method**, and `[MEASURED]` stays distinct from `[READ]`.

## 0. Boundary, conventions, what this section decides

### 0.1 The module boundary - non-negotiable, it is the boundary on which the ceiling is measured

`[READ]` project constraints: the **58.8 ALM** ceiling of the first black-box reference is measured with the
sample-clock generator in the **parent** (8-bit counter, enable at count 249) reaching the module as **one enable**,
a **constant** divider selection, one output unconnected and pruned. Hence: (1) **no** oscillator generator inside:
the module gets `clk` (96 MHz) and `cen` (high **one `clk` cycle per oscillator period**); (2) it **only divides the
enable**: counters advance **only when `cen` is high**, no other or derived clock, no `always @(posedge other)`; (3)
`[COMPUTED]` the **parent** divides 96 MHz by **250** (384 kHz), **150** (640 kHz), **125** (768 kHz), all integers;
(4) the module is **independent of fosc**: rates (4, 6, 8, 16, 32 kHz) follow from `cen`; it knows only **dividers**.

### 0.2 A single time grid: the oscillator period

`T` = one oscillator period = **one `cen` pulse**; every time is an integer number of `T` or is `[UNKNOWN]` and
parametrised. `[COMPUTED]` `T` = **2.604166 µs** at 384 kHz, **1.5625 µs** at 640 kHz.

### 0.3 Edge names, and the overline

The pin is printed **`VCK` with an overline**. `[ASSUMED]` The module drives it **exactly as the trace is drawn**:
every dimension (15.6 µs, 5.2 µs, 7.8 µs, 13 µs, 19 T, 22 T, `tVCK/8`, `tH`, `tW(RST)`) is measured on the drawn
edges, and an active-low reading would invert pin and dimensions together, changing nothing observable. **rise** =
low-to-high edge of the drawn trace, **fall** = the opposite, `t` = `cen` pulses **since the last rise**, 0..`DIV-1`.

### 0.4 What this section decides and what it does not

| Decided here | Elsewhere |
|---|---|
| `VCK` generation and waveform; capture and output change instants, for every divider | step table, `M(Ln)`, sample reconstruction, overflow behaviour |
| the reset machine of each variant, state by state | the 3-bit mode weights |
| pins versus compile parameters; the 5218 analyser interface (timing and format) | CPU bus (6258, 6295); the numeric quantiser rule (here interface and parameter only) |
| 6585 filter inside or outside the boundary | the 6295 channel sum |
| wrapper registers with **order** and **packing into 32-bit words** (section 7.1) | **core** inventory (SPECIFICATION section 3.6), host protocol (docs/13 section 4.10.1) |

### 0.5 Which RTL files come from this section

`[READ]` SPECIFICATION section 1.3 (the twelve files of `rtl/`). This section specifies these files and no others;
the **core** (`rtl/rmOKIADPCM_core.sv`) only receives from it two strobes, the reset level and the nibble (1.5):

| File | What of this section goes in it | Variants |
|---|---|---|
| `rtl/rmOKIADPCM_tick.sv` | phase counter on `cen`, **registered** `VCK` (1.2), capture and output instants (2.3, 2.4, 3.3, 4.3, 4.4), pin synchroniser (1.1), **the three reset machines**, three and not a parameter (2.5, 3.4, 4.5) | 5205, 5218, 6585 |
| `rtl/rmOKI_ser.sv` | 5218 serial paths: two 12-bit shift registers, `SOCK`, `SCON` overlined (3.6, 3.7); **carries the attribute against memories** (7.2, [ARBITRATION V4]) | 5218, shared with 6258 |
| `rtl/rmOKIADPCM_enc.sv` | interface of the analysis quantiser and its three rule parameters (3.6) | 5218, shared with 6258 |
| `rtl/rmMSM5205.sv`, `rtl/rmMSM5218.sv`, `rtl/rmMSM6585.sv` | shells: ports = chip pinout (2.1, 3.1, 4.1), **one output `snd[11:0]`** (1.5) | one per variant |
| `rtl/rmOKIADPCM_ss.svh` | savestate map, field by field and **word by word** (7.1) | all |
| `rtl/rmOKIADPCM_pkg.sv` | **derived** `localparam`s: dividers, pin maps, `T_END`, `T_FALL`, `T_CAP`, `T_OUT`, `SSW`, `SS_WORDS` (1.3, 2.2, 2.4, 3.3, 4.2, 4.3, 7.1) | all |

## 1. Part common to the three variants

### 1.1 Contract of the system signals

| Signal | Dir. | Width | Meaning |
|---|---|---|---|
| `clk` | in | 1 | 96 MHz, the only clock of the module |
| `cen` | in | 1 | high **one `clk` cycle** per oscillator period; the only enable |
| `rst` | in | 1 | FPGA reset, **synchronous**, active high; sets every register to its declared initial value |
| `res_pin` (alias `reset_i`) | in | 1 | the **chip RESET pin**, active high, not the FPGA reset; **unified name** (SPECIFICATION section 1.4) |

`rst` and `res_pin` are **two ports**; the bench ties them only because the first black-box reference has one reset
port. **Power-up rule:** every wrapper register has an explicit initial value set by `rst` (a neutral change leaving
registers without reset broke a commercial arcade program on the target board with simulation unchanged). **The
reset pin IS SYNCHRONISED [ARBITRATION B11]**, being asynchronous like `sick`:

```
res_q1 <= res_pin ; res_q2 <= res_q1      every clk cycle, NOT on cen
res_pin_s = res_q2                        the only pin value the three reset machines read
```

Sections 2.5, 3.4, 4.5 read **`res_pin_s`**, never the pin; both bits are saved (section 7.1, rule 2). It is the
two-register rule for asynchronous inputs (SPECIFICATION section 6.2 rule 9 omitted `RESET` by oversight; docs/13
section 4.10.2 counts "pin synchroniser 2"). `[COMPUTED]` **It moves no event**: 2 `clk` cycles = **20.83 ns** against
250 / 150 / 125 per `T` (384 / 640 / 768 kHz), at most 2 / 125 = **1.6 %**; the `cen` seeing the edge is the same
unless the pin toggles in the last two `clk` cycles before it, where no "right" edge exists. Cost **2 flip-flops per variant**, no
sample changes (window of invariant C9). **`cen` is not a clock** (never clocks, never derives one, never in
`always @(posedge cen)`), nor is `sick`, which is sampled and edge-detected (section 3.6).

### 1.2 The phase counter and the generation of `VCK`

```
t          counter on cen, 0 .. T_END, then back to 0                     initial value 0
t_next     = (t == T_END) ? 0 : t + 1      the value t takes at the next cen
T_END      = DIV - 1        constant selected by the selection pins, registered
T_FALL     = DIV / 2        constant selected by the selection pins, registered
vck        1-bit REGISTER, initial value 1, it is the VCK pin
           vck <= (t_next < T_FALL)        load law, on cen
vck_rise   = cen && (t == T_END)           the cen on which the pin RISES (t goes to 0)
vck_fall   = cen && (t == T_FALL - 1)      the cen on which the pin FALLS (t goes to T_FALL)
```

**`vck` is a REGISTER [ARBITRATION B10]**: `[READ]` SPECIFICATION section 6.2 rule 13, "the output always comes
from a register", and `VCK` is an output pin. `[COMPUTED]` Loading `t_next` gives **the same edges** as the
combinational `vck = (t < T_FALL)` on the **same** `clk` edge (the `cen` taking `t` from `T_END` to 0 loads 1, from
`T_FALL - 1` to `T_FALL` loads 0): every dimension stays, cost **1 flip-flop**, saved. `vck <= (t < T_FALL)` would
shift the trace by **one `T`**: the error not to make. Likewise `vck_rise`/`vck_fall` sit on the `cen` that
**brings** `t` to 0 / `T_FALL` (`cen && (t == 0)` would be one `T` late); no reset machine uses them (they compare
`t`). **`VCK` is a 50 % square wave, high `DIV/2` periods `T`, low `DIV/2`** (invariant C2), not a one-cycle pulse:

| Variant | Dividers (`DIV/2`) | Provenance of the 50 % | Tag |
|---|---|---|---|
| MSM5205 | 96, 64, 48 (48, 32, 24) | `[87]` p. 30 Figure 4, `[94]` p. 43 Figure 7: about 50 %; no `tVH`/`tVL` table in either edition | `[READ]` drawing, `[UNKNOWN]` number |
| MSM5218 | 96, 64, 48 (48, 32, 24) | `[94]` p. 426 Figure 3, `[87]` p. 38: drawn at 50 %; no `tVH`/`tVL` in the table | `[READ]` drawing, `[UNKNOWN]` number |
| MSM6585 | 160, 80, 40, 20 (80, 40, 20, 10) | **proven**: `[94]` p. 57, `tH` "Data hold time" Min = **`tVCK/2`**, drawn **from the rise of `VCK` to the fall of the same pulse** | `[READ]` + `[COMPUTED]` |

`[COMPUTED]` All dividers are even, so 50 % is exact. **The reference is not followed**: `[MEASURED]` (measurement
notes, "VCK shape") the first black-box reference emits a **1-cycle high pulse at 96 MHz** per sample, strobes in
the same cycle: **DIVERGENT**. Waveform, times, reset and wrap come from the **data book**; a bench needing the pulse
makes `vck_pulse = vck_rise` in the **bench wrapper**.

### 1.3 Why the divider selection is registered

`T_END`, `T_FALL` and the instant constants depend on the selection **pins**: decoded once into **registers**, `t`
compared against them. (a) **Slack**: the longest wrapper path is a 7- or 8-bit equality compare plus 2-3 enable
levels, `[ASSUMED, structural]` far below the 10.42 ns period (the reason, not a measurement). (b) **No function needs
a change on the fly**: no page describes `S1`/`S2` changing in playback, and the ceiling context has a constant
selection. `[ASSUMED]` a change takes effect at the next rise of `VCK`.

### 1.4 How much time the core has between capture and output - the datum that decides the shape of the core

`[COMPUTED]` Capture to output of the same sample (next period): divider - capture `t` + output `t` (e.g. 48 - 30 +
26 = 44 T), times 250 `clk` cycles per `T` at 384 kHz or 150 at 640 kHz:

| Variant | Dividers | Capture `t` | Output `t` | Interval | `clk` cycles at 96 MHz |
|---|---|---|---|---|---|
| MSM5205 | 48 / 64 / 96 | 30 / 38 / 54 | 26 / 34 / 50 | **44 / 60 / 92 T** | **11000** / 15000 / 23000 |
| MSM5218 | 48 / 64 / 96 | 19 | 5 | **34 / 50 / 82 T** | **8500** / 12500 / 20500 |
| MSM6585 | 20 / 40 / 80 / 160 | 2 / 5 / 10 / 20 | 10 / 20 / 40 / 80 | **28 / 55 / 110 / 220 T** | **4200** / 8250 / 16500 / 33000 |

**Tightest case: 4200 cycles** (6585, divider 20): a **sequential multi-clock core on a single adder** is admissible
everywhere (the cycle gate on the first black-box reference found 12000 cycles at 8 kHz). `[COMPUTED]` [ARBITRATION
B1]: **seven** micro-steps (`S1..S7`, `S0` idle), one per `clk`, so **7 cycles** from `ld_stb` to the end of `S7`,
**0.17 %** of 4200, a margin of **600 times**: the wrapper **never** waits for the core, and `out_stb` **never**
falls inside `S1..S7` of its sample. On the 5205 `out_stb` precedes the capture by 4 `T` (section 2.3) and emits the
**previous** period's sample, with the 5205 intervals above.

### 1.5 Interface between wrapper and core - unified names, and where the output register sits

The wrapper computes nothing. `[READ]` SPECIFICATION section 1.4: **unified names** prevail, old names are aliases.

| Unified name | Alias | Direction | Width | Meaning |
|---|---|---|---|---|
| `ld_stb` | `smp_stb` | wrapper → core | 1 | **one-`clk`** pulse, aligned with `cen`, at the capture instant of the nibble of a valid period |
| `ln_i[3:0]` | `smp_nib` | wrapper → core | 4 | the captured nibble; **not a wrapper register**: the core registers it in `lc_r` on `ld_stb` |
| `mode3_i` | `mode3` | wrapper → core | 1 | 1 = 3-bit mode, from pin `4B/3B` (overline on `3B`); only on **5205, 5218** |
| `core_rst` | `core_init` | wrapper → core | 1 | **level**: internal reset active; the core holds predictor and step at reset values (section 2.6) |
| `out_stb` | same | wrapper → core | 1 | one-`clk` pulse at the instant the output must change |
| `pcm_o[11:0]` | `core_pcm` | core → wrapper | 12 | the reconstructed sample: the output of the **core** register `pcm_r` |
| `snd[11:0]`, `snd_sample` | output of 2.7, 3.7, 4.6 | shell → host | 12 + 1 | **the only** shell output: 12 bits, straight binary, **silence at 2048**, with its strobe |
| `res_pin` | `reset_i` | host → wrapper | 1 | chip reset pin, read **after** the two-stage synchroniser (section 1.1) |
| `sel[1:0]` | `{s1, s2}` | host → wrapper | 2 | frequency pins, **`sel[1]` = `S1`**, **`sel[0]` = `S2`** on every variant |
| `ss_addr`, `ss_wdata`, `ss_we`, `ss_rdata` | - | host ↔ shell | 32 + ... | savestate in 32-bit words (section 7.1) |
| `ss_di`, `ss_do`, `ss_wsel` | - | shell ↔ core | - | savestate inside the core; **`ss_ld` is suppressed** ([ARBITRATION B4]) |

**Name trap [ARBITRATION B4]:** `pcm_o` once named a wrapper output register; unified, it is the **core output**. The
one physical register is **`pcm_r`, 12 bits, in the CORE**, copying `pred` when `out_stb` is high (`[READ]` docs/10
sections 3 and 8.4; [ARBITRATION B1] note 9: "`out_stb` is independent of the sequencer"). The wrapper generates
`out_stb` and keeps no copy; the shell takes `pcm_r` to the pin as `snd[11:0]`; sample (12) and nibble (4) bits are
counted **once, in the core**. **The 3-bit mode goes through a parameter [ARBITRATION B9]:**

```
P_MODE  in { M4, M3, M_PIN }      default M_PIN on 5205 and 5218, M4 on the 6585
mode3 = (P_MODE == M3) ? 1 : (P_MODE == M_PIN) ? mode3_i : 0        derived
base  = mode3 ? P_MODE3_SHIFT : 0        with P_MODE3_SHIFT = -1     derived
```

On the 6585 (no pin, section 4.1) `P_MODE` = `M4` and `mode3_i` is not a port. `M3`, used by no variant in hardware,
compiles the 3-bit core for gate G2 / invariant I3 (**2:1** ratio), which a two-value enum could not; **no** final
shift, the 3-bit mode is all in `base`. **No `dac10` port [ARBITRATION C11]**: with a **10-bit** DAC (5205, 5218)
the **host** uses `snd[11:2]`, never the module (`[MEASURED]` the two low bits move at the reference pins, so
truncating would lose gap 0; one width for all shells); the 6585 DAC is **12-bit** (`[READ]` `[94]` p. 54). **Rest
value**: with `core_rst` active on `out_stb`, `pcm_r` takes `P_OUT_RST` (section 2.6), a core rule; the wrapper has
**no** output mux. **Absent core ports**: `ch_i`, `ch_r` (`P_NCH` = 1) and `ch_init_stb` (`P_CH_INIT` derived, 1 only
on 6258 and 6295, where a phrase start or START recentres the channel, [ARBITRATION B6]).

## 2. MSM5205 - timing wrapper and reset

### 2.1 Pins

| Pin | No. (DIP18) | Dir. | Width | Provenance |
|---|---|---|---|---|
| `s1`, `s2` | 1, 2 | in | 1 + 1 | `[READ]` `[94]` p. 55 pinout; `[94]` p. 45 Figure 1 |
| `b43_n` (`4B/3B`, overline on `3B`) | 3 | in | 1 | `[READ]` `[94]` p. 55 |
| `d[3:0]` (`D0`..`D3`) | 4, 5, 6, 7 | in | 4 | `[READ]` `[94]` p. 55; `D0` = `d[0]` |
| `vck_o` | 14 | out | 1 | `[READ]` `[94]` p. 55; outputs the sample rate |
| `reset_i` | 15 | in | 1 | `[READ]` `[94]` p. 55, active high |
| `snd[11:0]` | internal (chip: `DAOUT`, pin 10) | out | 12 | section 2.7; the register is `pcm_r`, in the core (section 1.5) |

Not in the module: `XT` (16), `XT` overlined (17), oscillator outside; `T1` (12), `T2` (13), factory test; `NC` (8,
11); `VSS` (9), `VDD` (18); `DAOUT` (10), analog, driven by the 12-bit word the module emits.

### 2.2 Dividers: selection from the pins

`[READ]` `[87]` p. 29 Figure 1 and `[94]` p. 45 Figure 1, cell by cell:

| `S1` | `S2` | Sample rate | Divider |
|---|---|---|---|
| L | L | 4 kHz (384 kHz / 96) | **96** |
| L | H | 6 kHz (384 kHz / 64) | **64** |
| H | L | 8 kHz (384 kHz / 48) | **48** |
| H | H | **Prohibited** | - |

`[READ]` `[94]` p. 45 note `*1`: "A 384kHz oscillator can be used to select 4kHz, 6kHz or 8kHz. **A 768kHz
oscillator can be used to select 8kHz, 12kHz or 16kHz.**" Dividers stay 96, 64, 48; the parent's `cen` changes.
`[UNKNOWN]` HH ("Prohibited" is not a behaviour): `P_SEL_HH` = `STOP` (counter, `VCK`, capture and output still) or
`DIV_MIN` (smallest divider), **default `STOP`**: `[MEASURED]` (item V1) the first black-box reference's sample clock
**is still** with `sel` = 11, so gap 0 at no cost; a forbidden corner, never to be filled. Item V1 also gives the bench
mapping `sel = {s1, s2}` (96 / 64 / 48 ticks for `sel` = 00 / 01 / 10, as the table).

### 2.3 Capture and output change instants: the two printed numbers

`[READ]` `[87]` p. 30 Figure 4 (printed page 25, "TIME CHART"; the points cited are of this page) and `[94]` p. 43
Figure 7, same times in both:

- **`15.6 µsec`** from a **fall** of `VCK` to the first arrow of "[IC INTERNAL] D0~D3 DATA CAPTURE TIMING":
  **capture 15.6 µs after a fall**, `[COMPUTED]` 5.99 → **6 T**. **Two tags [ARBITRATION D4]**: 15.6 µs is `[READ]`,
  its place `[COMPUTED]`: window rise to rise, **125 µs** at 8 kHz; **fall** at **62.5 µs**, mid-window (`[READ]`
  point 5); **capture** at **78.1 µs**, **62.5 %** of the window, 15.6 / 125 = **1/8** of the period. Whether the
  dimension is fixed or proportional is not printed (refuted in the critique of the readings), so any reading of it
  is a computation.
- **`5.2 µsec`** from the **next fall** to the start of `PCM1` on `DA OUT`: **output change 5.2 µs after a fall**,
  `[COMPUTED]` 1.997 → **2 T** (both within 2 per thousand, `T` = 2.604166 µs).
- **Input-to-output delay: 1 period** (`[READ]` point 8: `ADPCM1`, window between the 5th and 6th rise, captured
  after the 5th fall; `PCM1` out after the 6th fall with `ADPCM2` at the input). **The output change PRECEDES the
  capture by 4 T** in the same half period (point 7; `[COMPUTED]` 15.6 - 5.2 = 10.4 µs).
- **Data window** (`[READ]` point 5): **a whole period, rise to rise**; no setup or hold is printed for the 5205
  (`[UNKNOWN]` as numbers), but the datum is valid over the whole window.

### 2.4 The open point: FIXED or PROPORTIONAL offset

`[UNKNOWN]`: neither edition says whether 15.6 and 5.2 µs are **a fixed count of oscillator periods** or **a fraction
of the sample period**, nor at which rate the figure is drawn. `[COMPUTED]` They coincide at 8 kHz and separate
below (columns "fixed / proportional" of the table below). Two separate parameters (the dimensions are not linked),
constants computed at elaboration and registered:

```
P5205_CAP_LAW, P5205_OUT_LAW  in { FIXED, PROP }   default FIXED   offsets of capture / output change from the fall
P5205_CAP_T = 6, P5205_OUT_T = 2 (with FIXED);  P5205_CAP_DEN = 8, P5205_OUT_DEN = 24 (with PROP: DIV/DEN)
T_CAP = T_FALL + (P5205_CAP_LAW == FIXED ? P5205_CAP_T : DIV / P5205_CAP_DEN)
T_OUT = T_FALL + (P5205_OUT_LAW == FIXED ? P5205_OUT_T : DIV / P5205_OUT_DEN)
```

Default (FIXED) values in the last two columns - **the table the code is written from**:

| `S1`,`S2` | Divider | `T_END` | `T_FALL` | Capture: fixed / `tVCK/8` | Output: fixed / `tVCK/24` | `T_OUT` | `T_CAP` |
|---|---|---|---|---|---|---|---|
| L,L | 96 (4 kHz) | 95 | 48 | 6 T / 12 T | 2 T / 4 T | **50** | **54** |
| L,H | 64 (6 kHz) | 63 | 32 | 6 T / 8 T | 2 T / **2.667 T, not an integer** | **34** | **38** |
| H,L | 48 (8 kHz) | 47 | 24 | 6 T / 6 T | 2 T / 2 T | **26** | **30** |
| H,H | - | `P_SEL_HH` = `STOP`: counter stopped | | | | | |

**Why FIXED** (`[ASSUMED]`): (1) the sibling 5218, same 384 kHz oscillator, prints **all** its instants as integer
oscillator periods (`[READ]` `[94]` p. 426: `7.8 µsec (3 × 1/384 kHz)`, `13 µsec (5 × ...)`, `49.5 µsec (19 × ...)`,
`57.3 µsec (22 × ...)`); (2) the proportional 5.2 µs is **not realisable** at 6 kHz; (3) at 8 kHz, the only comparison
rate, the laws coincide. **To fill**: silicon at 4 or 6 kHz, fall of `VCK` → `DAOUT` change (2 T = 5.2 µs if fixed,
4 T = 10.4 µs at 4 kHz if proportional); not blocking (no reference at 4, 6 kHz). `[MEASURED]` The reference cannot
settle it (item V12: no mid-period edge) and is **DIVERGENT** on items V2, V3 (it reads at one edge, one tick after
its pulse, and changes the output **at the same edge**; the data book puts the output 4 T **before** the capture).

### 2.5 The reset machine of the MSM5205

`[READ]` `[87]` p. 30 Figure 4, `[94]` p. 43 Figure 7, `[94]` p. 48 Figure 8 ("MSM5205 Reset Timing", "THE FOLLOWING
TIMING SHOWS HOW TO APPLY THE RESET") agree on every edge (pixels in the reading notes for the MSM5205):

| # | Fact | Tag |
|---|---|---|
| R1 | `RESET` is an **active-high input** | `[READ]` `[94]` p. 44 |
| R2 | Minimum width **more than 2 periods of `VCK`**: "OVER TWICE AS To." (1987), "At least twice To" (1994), dashed line on a rise to the fall of the pin | `[READ]` `[87]` p. 30, `[94]` p. 43, 48 |
| R3 | **Internal reset falls at the FIRST fall of `VCK` after the fall of the pin** | `[READ]`: pin falls in the low phase after the 3rd fall, before the 4th rise; internal reset falls on the 4th fall. 1994 pixels: pin 888 between fall 856 and rise 915; internal reset 974 = fall 974 |
| R4 | **Internal reset rises at the SECOND fall after the rise of the pin**; the first has no effect | `[READ]` 1994 pixels: pin up at 1738 with rise 1736; fall 1795 **no effect**; internal reset up at 1911, the next fall |
| R5 | First datum from the **first rise after the internal reset falls**; first arrow after the **next** fall; **no arrow after the fall on which the internal reset fell** | `[READ]` `[87]` p. 30 points 5, 6 |
| R6 | **Last** arrow after the **first fall after the pin rises**, with no data left; **no arrow after the internal reset rises** | `[READ]` `[87]` p. 30 point 6 |
| R7 | Output **ends on the rise of the internal reset** | `[READ]` `[87]` p. 30 point 7; 1994: dashed line from that rise to the end of `PCMn+1` on `DAOUT` |

**State machine.** Registers: `irst` (internal reset, initial 1), `rst_pend` (initial 0), `win_ok` (valid window,
initial 0), `pin_d` (previous **synchronised** pin, initial 0), 1 bit each, plus `res_q1`, `res_q2` (initial 0). The
pin read is always `res_pin_s` [ARBITRATION B11].

| Instant | Condition | Action |
|---|---|---|
| every `clk` cycle | - | `res_q1 <= res_pin` ; `res_q2 <= res_q1` |
| every `cen` | - | `pin_d <= res_pin_s` |
| every `cen` | `res_pin_s` high and `pin_d` low (rise of the pin) | `rst_pend <= 1` |
| `t == 0` (rise of `VCK`) | always | `win_ok <= ~irst` |
| `t == T_FALL` (fall of `VCK`) | `irst` high **and** `res_pin_s` low | `irst <= 0` (**R3**) |
| `t == T_FALL` | `irst` low **and** `rst_pend` high | `rst_pend <= 0` (first fall after the rise, no effect, **R4**) |
| `t == T_FALL` | `irst` low **and** `rst_pend` low **and** `res_pin_s` high | `irst <= 1` (**second** fall, **R4**); the core takes `pcm_r` to the rest value (**R7**) |
| `t == T_CAP` | `win_ok` high **and** `irst` low | `ld_stb` = 1, the nibble `d[3:0]` goes on the wire `ln_i` (**R5**, **R6**) |
| `t == T_OUT` | `irst` low | `out_stb` = 1: the **core** copies `pred` into `pcm_r` |

Nibble and sample are **not** wrapper registers (`ln_i` is a wire registered by the core in `lc_r`; `pcm_r` is in the
core): the wrapper emits only the two strobes and `core_rst`. **Check against the figure** (to prove on the bench
before any number): (1) the pin falls in the low phase of period 3; at the fall of period 4 `irst` → 0; `win_ok` was
set at rise 4 with `irst` = 1 → **no capture in period 4** ✔ (R5); (2) rise 5: `win_ok` = 1, capture in period 5,
window `ADPCM1` ✔; (3) the pin rises with a rise: `rst_pend` = 1; at that fall `rst_pend` → 0, `irst` stays 0: that
capture **happens** ✔ (R6); (4) next rise: `win_ok` = 1; at the next fall `irst` → 1: that capture **does not
happen** (`~irst`) ✔ (R6); (5) there `T_OUT` (= `T_FALL` + 2) is **after** `T_FALL`: the output is suppressed, the
last value shown is the previous `T_OUT`'s, `PCMn+1` ✔ (R7). All seven facts reproduced. `[MEASURED]` **Reset is not
comparable with the reference** (items V5, V6): on release it always captures within one period, the data book not
before `T` + 6 T; on reassertion it leaves the trajectory **before** the second pulse and, reset still high, changes
2 or 3 times to small odd values (1 or 3) never produced in a normal run: **DIVERGENT** on both.

### 2.6 What the reset clears - `[UNKNOWN]`, and how it is parametrised

`[READ]` `[87]` p. 30, `[94]` p. 43-48: no page gives predictor and step at reset (critique of the readings agrees).

| `[UNKNOWN]` | Parametric form | Default and argument | How it will be filled |
|---|---|---|---|
| Predictor at reset | **`P_RST_PRED`** [11:0] (alias `P_X_RST`) | **2048**, **`[COMPUTED]`**: 4096 / 2 from the **read** rest level. `[READ]` `[94]` p. 46 ("DA converter SN ratio improvement method"): rest line **`1/2 VDD (2.5V)`**; `[87]` p. 199 Figures 36-38: the three test sine waves start at `½ VDD`; `[94]` p. 58: the 6585 ("upversion product of the MSM5205") outputs **`1/2 VDD`** at rest; [ARBITRATION B5]: `[94]` p. 76 = `[87]` p. 49, at 0 dB and -24 dB the rest stays `1/2 VDD`, **only the amplitude** changes. Three concordant chips | silicon: `DAOUT` level with reset high |
| Step at reset | **`P_RST_IDX`** (alias `P_IDX_RST`), **0..48** (49 entries) | **0**, **two tags** ([ARBITRATION C2], [ARBITRATION D2]): **`[MEASURED]` on the first black-box reference** (index 0, `S` = 16), **NOT confirmed on the chip** (reset is where it is **DIVERGENT**, items V5, V6), **`[UNKNOWN]` for silicon**. Harmless: `[MEASURED]` docs/07, the manufacturer sine waves start with null or small codes that bring the index to the minimum in **a few samples**. Support: `[READ]` `[94]` p. 479 (6258): "'L' level should be entered for initial pointers P0 through P4. If 'H' level is entered, the amplitude of the waveform for reproduction will be changed" (all L = index 0), but "initial pointer = step index" is `[ASSUMED]` (docs/12 section 1.12.5): it supports, it does not prove | table measured (docs/06, docs/07), index at reset **not**: first sample after a reset on silicon |
| Predictor and step during internal reset | **`P_RST_FREEZE`**: **0** = clear to reset values, **1** = freeze (alias `P_RST_HOLD` in { `HOLD_RESET` = 0, `FREEZE` }) | **0**: `[READ]` `[94]` p. 58, the 6585 circuit "**is initialized**" at the high **level** of the pin, not on the edge | silicon: release reset after a run, check whether the first sample restarts from the centre |
| `pcm_r` (core) during internal reset | `P_OUT_RST` in { `MIDSCALE`, `HOLD_LAST` } | **`MIDSCALE`** (= `P_RST_PRED`): the figure says only that the trace **ends** (R7); the 6585 prints `1/2 VDD`, and the 5205 is its predecessor | silicon |

Four constants and two selectors: nothing blocks. Also for 5218 (3.4) and 6585 (4.5): (1) `P_RST_IDX` is **0..48**,
not 0..31 ([ARBITRATION B12]; 49 entries `[MEASURED]`, docs/06, two black-box references, matching md5 of the
increments, confirmed by docs/07); (2) `acc`, `lc_r`, `st` are **always** cleared, `P_RST_FREEZE` touching **only**
predictor and index (SPECIFICATION section 3.2); (3) the rest value **2048** is the same constant as the silence.

### 2.7 Output

`[READ]` `[94]` p. 55: pin 10 `DAOUT`, "Analog signal output pin"; p. 54 and p. 10: **10-bit** DAC. `[READ]` `[87]`
p. 30, "DISTINCTION BETWEEN MSM 5218 AND MSM5205": "when **all 12 PCM bits** become '1' any further exceeding analog
input would cause a data overflow which is catched and re-routed as the MSB in case of MSM5218. **MSM5205 returns to
'all bits zero'** when a data overflow sets in." So the internal value is **12-bit**, **unsigned** ("all bits one" =
full scale), **wrapping modulo 4096** on the 5205. The wrapper carries 12 bits untouched (`pcm_r` → `snd[11:0]`); the
10-bit reduction and the DAC are **outside** (host: `snd[11:2]`; `[MEASURED]` the two low bits **move** at the
reference pins). **Predictor: 12-bit on ALL variants, NOT a parameter** ([ARBITRATION C7], [ARBITRATION D5]):
`P6295_PRED_W` is **suppressed**, no free `P_PRED_W`. Overflow law: **`P_OVF` in { `WRAP`, `SAT`, `MSB_INJECT` }**,
one name, one value per variant, no global default ([ARBITRATION C8]):

| Variant | Predictor 12: tag and source | `P_OVF` | Tag and source |
|---|---|---|---|
| MSM5205 | **`[READ]`** `[87]` p. 30 "all 12 PCM bits", the **only** sentence of the family on the internal value | **`WRAP`** | `[READ]` `[87]` p. 30, "returns to 'all bits zero'", modulo 4096 |
| MSM5218 | **`[COMPUTED]`**: `[READ]` `[94]` p. 437 Note 1, 12-bit serial output ("The 12-bit output is in regular straight binary code"), p. 420, 12-bit shift register; the predictor feeds them | **`MSB_INJECT`** | `[INTERPRETATION]`: `[87]` p. 30, the excess "is catched and **re-routed as the MSB**"; printed, but **how** silicon does it is not |
| MSM6585 | **`[COMPUTED]`**: `[READ]` `[94]` p. 54 "DA Converter: 12-bit", p. 59 "(4095/4096) x VDD", p. 55 DAC bus marked 12 | **`MSB_INJECT`** | `[INTERPRETATION]`: `[READ]` `[94]` p. 54 "Overflow preventing circuit" **"Included"** (5205: "Not included"), **what it does is not printed**; the only law described in the family is taken and declared |

`SAT` **is the default nowhere**: "saturate" is not the manufacturer's word, and an unwritten saturation copies a
reference's shape (forbidden, SPECIFICATION section 6.3 points 17, 18). `[COMPUTED]` `WRAP` synthesises **no
corrector**, one level less in the core cone. **The 5205 has NO shift register** ([ARBITRATION D6], area trap of
docs/14 G18): no `SOCK` or `MSB/SO` pin, and `[READ]` docs/10 section 11.1: "there is no shift register in the
core... it is in the serial output stage of the 5218 and of the 6258". The chain is **12-bit predictor → 10-bit
DAC**; a shift register would add **12 flip-flops and an `altshift_taps`** where the only area ceiling and `M10K = 0`
apply.

## 3. MSM5218 - timing wrapper, reset, and analyser side

### 3.1 Pins

`[READ]` `[94]` p. 421 "(Top View) 24 Lead Plastic DIP" and p. 423-424 "PIN DESCRIPTION":

| Pin | No. | Dir. | Width | Function (manufacturer's text, abridged) |
|---|---|---|---|---|
| `vck_o` | 1 | out | 1 | outputs the sampling frequency selected by S1, S2 |
| `d[3:0]` (`D0`..`D3`) | 2-5 | **in/out** | 4 | ADPCM data I/O; "For 3-bit ADPCM data, D0 input is not used." |
| `ana_syn_n` (`ANA/SYN`, overline on `SYN`) | 6 | in | 1 | analyse/synthesise selector, port direction: "When high, data I/O are outputs and simultaneous analysis and synthesis occur. When low, data I/O are inputs and no analysis occurs." |
| `b43_n` (`4B/3B`, overline on `3B`) | 7 | in | 1 | 3- or 4-bit ADPCM, "**High = 4-bit**" |
| `s1`, `s2` | 8, 9 | in | 1 + 1 | sampling frequency per figure 1 |
| `sick` | 10 | in | 1 | "Clock input for clocking in serial PCM data from an external ADC into the internal 12-bit shift register." |
| `adsi` | 11 | in | 1 | "Serial PCM data." |
| `scon_n` (`SCON` overlined) | 13 | out | 1 | "Output which signals the start of conversion." |
| `sock_o` | 14 | out | 1 | with DAS = H, a 192 kHz signal synchronised with the serial PCM on MSB/SO: "Each bit of the 12-bit PCM data will be valid before the positive edge of this 192 kHz signal." |
| `das` | 15 | in | 1 | analog output (DAS = L) or serial PCM output (DAS = H) |
| `msb_so_n` (`MSB/SO`, overline on `SO`) | 19 | out | 1 | DAS = L: "MSB of the data in the internal 10-bit DAC"; DAS = H: serial PCM data clocked out |
| `bin_toc_n` (`BIN/TOC`, overline on `TOC`) | 20 | in | 1 | "Specifies whether the input serial PCM data is in binary or 2's complement form." |
| `reset_i` | 21 | in | 1 | active high, initialises the internal circuitry; "must be held true for at least one VCK time" |

Outside: `T1` (16), `T2` (17) ("During normal operation, T1 is grounded and T2 is left open"), analog `DAOUT` (18),
`XT` (22, 23), `VSS` (12), `VDD` (24). **`d[3:0]`**: no tri-states, `d_i`, `d_o`, `d_oe` (= `ana_syn_n`); pad outside.

### 3.2 Dividers: identical to those of the 5205

`[READ]` `[94]` p. 425 Figure 1 is **the table of section 2.2**, cell by cell (96 / 64 / 48, HH **Prohibited**), noted
"The 384 kHz resonator must be used with 4kHz, 6kHz, 8kHz. Other oscillator frequencies are possible and will
proportionately modify the sampling rate." `[READ]` Unresolved discrepancy: p. 421 prints `fosc` = **386 ~ 768 kHz**
(digits 3-8-6 checked at 3 magnifications), p. 424, 425, 431, 432, 435 say **384 kHz**; `[COMPUTED]` 768 = 2 × 384
(2 × 386 = 772): only 384 fits. No effect on the module. `P_SEL_HH` as section 2.2, `STOP` (no reference here).

### 3.3 The time grid of the 5218 - all integer numbers of `T`, and the manufacturer says so

`[READ]` `[94]` p. 426 **Figure 3** = `[87]` p. 38 Figure 3, identical numbers (125 / 7.8 / 13 / 12 pulses / 57.3 /
22 / 13 / 5 / 26 / 192 kHz / 49.5 / 19). All dimensions start from a **rise** of `VCK`:

| Event | Printed dimension | `t` | Tag |
|---|---|---|---|
| Period of `VCK` at 8 kHz | `125 µsec`, rise to rise | - | `[READ]` |
| RESET latch pulse (sampling of the pin) | `7.8 µsec (3 × 1/384 kHz)` | **3** | `[READ]` |
| Fall of `SCON` overlined (start of conversion of the external ADC) | `13 µsec (5 × 1/384 kHz)` | **5** | `[READ]` |
| Update of `DAOUT` | `13 µsec (5 × 1/384 kHz)` | **5** | `[READ]` |
| Start of the `SOCK` train (12 pulses at 192 kHz) | `26 µsec` | **10** | `[READ]`; "10 ×" `[COMPUTED]`: 26 / 2.604166 = 9.98 |
| **Capture of the input ADPCM datum** (synthesis only) | `49.5 µsec (19 × 1/384 kHz)` | **19** | `[READ]` |
| **Output ADPCM datum valid** on `D0`-`D3` (analysis) | `57.3 µsec (22 × 1/384 kHz)` | **22** | `[READ]` |
| `SOCK` frequency; `SICK` pulses per period | `192 kHz`; `12 pulses` | period 2 T | `[READ]` |

`[COMPUTED]` 3 T = 7.8125, 5 T = 13.02, 19 T = 49.479, 22 T = 57.292, 10 T = 26.04: all agree. **Fixed versus
proportional is NOT open here**: the factors are printed **in oscillator periods**, an explicit statement of **fixed
counts** (`[READ]`), so the constants **do not depend on the divider**:

| `S1`,`S2` | Divider | `T_END` | `T_FALL` | reset latch | `SCON` | output | `SOCK` | capture | output datum |
|---|---|---|---|---|---|---|---|---|---|
| L,L | 96 | 95 | 48 | 3 | 5 | 5 | 10 | 19 | 22 |
| L,H | 64 | 63 | 32 | 3 | 5 | 5 | 10 | 19 | 22 |
| H,L | 48 | 47 | 24 | 3 | 5 | 5 | 10 | 19 | 22 |

`[COMPUTED]` The last event, end of the `SOCK` train at `t` = 10 + 24 - 1 = **33** < 47: nothing overflows. **The duty
carries no timing on the 5218** (all events refer to the rise; `T_FALL` = `DIV/2` only shapes the pin). `[READ]`
Latency: **synthesis only**, `D1` taken at 19 T, `Q1` out at 5 T of the **2nd** period → **1 period**; **analysis
with simultaneous synthesis**, `PCM1` on `ADSI` in the 1st, code `D1` at 22 T of the 2nd, `Q1` at 5 T of the 3rd →
**2 periods**.

### 3.4 The reset machine of the MSM5218 - different from the 5205, not a parameter

`[READ]` `[94]` p. 424, pin 21: "**To be effective, must be held true for at least one VCK time.**" (one period, not
two). `[READ]` `[94]` p. 426 Note 1 = `[87]` p. 38 note 1: "The state of the RESET input is strobed into the internal
reset latch by the reset latch timing pulse. **Analysis begins on the H to L transition of internal reset.**"
`[READ]` `[94]` p. 428 **Figure 7** "MSM5218 Reset Timing (fsample = 8kHz)": `125 µsec` between rises, `7.8 µsec
(3 × 1/384 kHz)` from the rise to the latch pulse; `RESET (I)` **falls with a rise of `VCK`**, `Internal reset`
**falls at the latch pulse**, 3 T later; one latch arrow **every period**, at 3 T (**periodic**). Note: "The reset
signal is latched within the LSI by the reset latch timing. Analysis is commenced by switching the external reset
signal from H to L before this timing. Switching is probably best achieved by the leading edge of the VCK signal."
The same page prints the 5205 Figure 6 ("At least twice To") above it: **two machines, not a parameter**.

**State machine.** Registers: `rst_lat` (**reset latch**, initial 1), `irst` (**internal reset** read by the
datapath, initial 1), plus `res_q1`, `res_q2` (initial 0). The pin read is `res_pin_s` [ARBITRATION B11].

| Instant | Condition | Action |
|---|---|---|
| every `clk` cycle | - | `res_q1 <= res_pin` ; `res_q2 <= res_q1` |
| `t == 3` (latch pulse, **every** period) | `res_pin_s` low | `rst_lat <= 0`; with `LATCH_SYM` at the same instant `irst <= 0` |
| `t == 3` | `res_pin_s` high | `rst_lat <= 1`; with `LATCH_SYM` at the same instant `irst <= 1` |
| every `cen`, **only** with `P5218_RST_REASSERT` = `PIN_DIRECT` | `res_pin_s` high | `irst <= 1` at once, without the latch |
| `t == 19` | `irst` low and `ana_syn_n` low | `ld_stb` = 1, the nibble `d_i[3:0]` goes on the wire `ln_i` |
| `t == 22` | `irst` low and `ana_syn_n` high | the analyser code goes to `d_o[3:0]` and to the synthesis core |
| `t == 5` | `irst` low | `out_stb` = 1 (core: `pred` → `pcm_r`); low pulse on `scon_n`, `P5218_SCON_W` wide |
| `t == 3` with `irst` going 0 → 1 | - | the core takes `pcm_r` to the rest value (`P_OUT_RST`) |

The pin is sampled **at no other instant** (except `PIN_DIRECT`); the latch is periodic, so no edge detector is
needed, unlike the 5205. **Two registers**: Note 1 names "the internal reset **latch**" and "**internal reset**";
with `LATCH_SYM` they carry the same value and merge (`[COMPUTED]` real cost **1 flip-flop**), with `PIN_DIRECT`
they differ. The map reserves **both** in every configuration (section 7.1 rule 4; arbitration rule 1: "the
flip-flop count and the savestate width are two distinct numbers").

| `[UNKNOWN]` | Parametric form | Default and argument | How it will be filled |
|---|---|---|---|
| **Reassertion** after the pin returns high (in Figure 7 the pin **never rises again**; no page prints a reassertion dimension) | `P5218_RST_REASSERT` in { `LATCH_SYM`, `PIN_DIRECT` } | **`LATCH_SYM`**: the internal reset follows the latch **in both directions**, rising at the first latch pulse that sees the pin high. The printed mechanism is a **latch**, symmetric by construction; `PIN_DIRECT` would need two mechanisms no page describes | silicon: raise the pin, time when the output stops relative to the rise of `VCK` |
| Predictor and step at reset | `P_RST_PRED`, `P_RST_IDX`, `P_RST_FREEZE`, `P_OUT_RST` (aliases `P_X_RST`, `P_IDX_RST`, `P_RST_HOLD`) | as section 2.6; `[READ]` reading notes: the chapter **does not say what the reset clears** (predictor, step, shift register) | as section 2.6 |
| Low pulse width of `SCON` overlined | `P5218_SCON_W`, integer, in `T` | **1**: `[READ]` `[94]` p. 437 Figure 18, a **narrow** low pulse in the high phase of `VCK`, never dimensioned | silicon, or irrelevant (external ADC) |

### 3.5 Shift register at reset: what the reset of the analysis register clears

`[UNKNOWN]` (reading notes: the chapter does not give it): `P5218_SR_RST` [11:0], default **0**, the only value that
invents no sample. Irrelevant in normal use, since the 12 `SICK` pulses rewrite the register before first use.

### 3.6 Analyser side: interface, and the rule that is NOT published

The 5218 alone **encodes**: `[READ]` `[94]` p. 420, "an analysis stage where serial PCM data is compressed to 3- or
4-bit parallel ADPCM data. In addition, a synthesis stage synthesizes PCM data from ADPCM data." `[READ]` p. 422:
`fSICK` max **500 kHz**; p. 426 Note 2: "Up to 12 bits of PCM data may be strobed into the device by SICK. **If more
than 12 SICK pulses occur in a given VCK cycle, only the last 12 are regarded as valid.** The cycle of SICK pulses
must be completed before the next SCON- pulse."; Figure 3: valid PCM on `ADSI` in the **first half** of the period,
where the 12 `SICK` pulses fall. `[COMPUTED]` **"Only the last 12 count" is a 12-stage shift register without a
counter**: free, and written that way. **FPGA rule:** `sick` is **asynchronous**: two registers in the `clk` domain,
edge detection, **never** a clock; `adsi` is sampled at the detected edge.

| `[UNKNOWN]` | Parametric form | Default and argument | How it will be filled |
|---|---|---|---|
| Edge of `SICK` | `P5218_SICK_EDGE` in { `RISING`, `FALLING` } | **`RISING`**: for the twin serial output, `[READ]` p. 423 "valid **before the positive edge**"; only symmetry for the input | silicon, or ADC side |
| Bit order on `ADSI` | `P5218_ADSI_ORDER` in { `MSB_FIRST`, `LSB_FIRST` } | **`MSB_FIRST`**: `[READ]` p. 437 Figure 18, the chip's serial output goes "M" first, "LSB" last | silicon |
| Polarity of `BIN/TOC` overlined | `P5218_BINTOC_POL` in { `H_IS_BIN`, `H_IS_TOC` } | **`H_IS_BIN`**: `[READ]` p. 423 does **not say which**; the overline is on `TOC`, and OKI ties the **non**-overlined name to high (`4B/3B`: "High = 4-bit"; `ANA/SYN`: "When high ... analysis occurs"); `[READ]` p. 437 Note 1: the chip's own output is "regular straight binary code" | a reading of minutes: `[87]` p. 32-37, 39, 40, never opened as images |
| How `BIN/TOC` changes the datum | - | `[COMPUTED]` offset binary and two's complement differ **only in the MSB**: `x_int = tc_mode ? {~sr[11], sr[10:0]} : sr[11:0]`, one XOR | not a gap |
| `D0` output in analysis, 3-bit mode | `P5218_D0_OUT_3B` in { `ZERO`, `COPY_B1` } (a third option, high impedance, was considered and not realised) | **`ZERO`**: p. 423 speaks only of the "**D0 input**" | silicon |
| Which bit leaves the code in 3-bit mode | to the core as `mode3` | `[READ]` reading notes: the chapter does not say **how** 3 bits map into the formula. 5205: `[READ]` `[94]` p. 44 "D0 input is not used and should be connected to ground" → `{B3, B2, B1, 0}`; 6258: low bits (data-book notes) | silicon |

**The quantiser decision rule is `[UNKNOWN]`, the real gap of the 5218.** Critique of the readings: "the encoder
quantisation rule: how the 4 bits arise from `dn/Δn` - truncation or rounding, and in which direction; saturation when
`|dn| >= 8Δ`; what is emitted with `dn = 0`" is not in the volumes (`[87]` p. 9-11 print only the division), and **no
reference exists for the 5218**: the choices are declared. **Interface** (the wrapper exposes, the core implements):

```
ana_x      [11:0]  PCM sample, offset binary, centre at P_RST_PRED (2048)
ana_xhat   [11:0]  current predictor, from the synthesis core (one only, shared)
ana_delta          current step, from the synthesis core (one only, shared)
ana_code   [3:0]   code produced
ana_stb            pulse: compute, one period before t == 22
```

`[COMPUTED]` **One predictor and one step for the chip**: `[87]` p. 9-11 print `dn = Xn - X^(n-1)` (the prediction is
the **reconstructed** value); a separate one would drift from the decoder, while `[READ]` `[94]` p. 420 declares the
data "compatible with Oki's synthesis LSI MSM5205RS". `[COMPUTED]` With simultaneous synthesis the code made at `t` =
22 is **consumed at once**: synthesis only spans 34 T capture-to-output (divider 48), analysis 31 T code-to-output,
so consumption follows production: **`P5218_ANA_SYNTH_T`**, default **22**.

| `[UNKNOWN]` of the rule | Parametric form | Default and argument | How it will be filled |
|---|---|---|---|
| Magnitude decision (`\|dn\|/Δ` → 3-bit magnitude) | `P5218_Q_RULE` in { `FLOOR`, `ROUND_HALF_UP` } | **`FLOOR`**, saturated at 7, from the **printed formula**: `qn = ±(4·D·B2 + 2·D·B1 + D·B0 + D/2)` gives levels `(m + 1/2)·D`, `m` = 0..7, **midpoints** of `[m·D, (m+1)·D)`; nearest level ⇔ **`m` = integer part of `\|dn\|/D`**, of which the half step always added is the exact counterpart | silicon: known PCM ramps, read the nibbles |
| Saturation when `\|dn\| >= 8·D` | `P5218_Q_SAT` in { `CLIP7`, `WRAP` } | **`CLIP7`**: `[READ]` `[94]` p. 430, the 5218 **has** an "overflow protection unit"; wrapping would flip the code sign, the defect it prevents | as above |
| Code for `dn = 0` | `P5218_Q_ZERO` in { `CODE_0000`, `CODE_1000` } | **`CODE_0000`**: `[READ]` p. 433 Figure 13 "VOICE ANALYSIS TIMING CHART", `0000` is the **first code after reset**; `[READ]` p. 429, `0000` moves the centre **up**, `1000` down: `0000` is the "smallest positive" | as above |

"**The data book is not enough**" for the 5218 (critique of the readings): these rows are `[ASSUMED]` with argument,
tagged so in RTL comments too. **Unified names** (SPECIFICATION section 3.2) **`P_Q_RULE`**, **`P_Q_SAT`**,
**`P_Q_ZERO`**: one quantiser serves 5218 **and** 6258 in `rtl/rmOKIADPCM_enc.sv`; `P5218_Q_*` are aliases. **Analyser
savestate**: `dn` **13** bits (signed difference of 12-bit values), `q_code` **4** (valid until the next period),
`q_st` **3**: **20 bits**, only with `P_ENC_EN` = 1. **The 3-bit mode stays open** (`[MEASURED]` items V10, G8: **no
reference has the `4B/3B` pin**): `P_MODE3_SHIFT` = **-1** `[ASSUMED]` (every operand one shift higher) and
`P_MODE3_MAP` = **`HIGH`** on 5205, 5218 (`{B3, B2, B1, 0}`, `[READ]` `[94]` p. 44), `LOW` on the 6258 ([ARBITRATION
B9], arbitration section 6). The **only green constraint**, the **2:1** ratio of minimum 3-bit to 4-bit step
(`[READ]`, critique of the readings), holds **exactly** on `S[0]` = 16 (`[COMPUTED]` 16 >> 3 = **2**, 16 >> 2 =
**4**); a silicon measurement of the **second** step, separating `5D` from `3D`, will close it.

### 3.7 Outputs of the 5218: two, mutually exclusive

`[READ]` `[94]` p. 420: the synthesis stage feeds a **"10-bit DAC"** → `DAOUT` and a **"12-bit Shift Register"** →
`SOCK` and, through a switch driven by `DAS`, `MSB/SO`; p. 427 Figure 5: "**10-bit synthesis**", "**12-bit
synthesis**"; p. 437 Figure 17 Note 1: "**The 12-bit output is in regular straight binary code.**"; Figure 18:
`MSB/SO` emits "M" first, "LSB" last, `SOCK` starting **after** the `SCON` pulse (`[COMPUTED]` 12 hexagons, as "12-bit
PCM data" of p. 423). `[COMPUTED]` `SOCK` = 192 kHz = 384/2 → **one period = 2 T**; 12 pulses = **24 T** = 62.5 µs,
half a period at 8 kHz, inside the period. With `DAS` = H and `t` from the rise of `VCK` (each bit thus **valid
before the positive edge** of `SOCK`, p. 423):

```
bit k (k = 0..11) on msb_so_n at t = 10 + 2k        bit 0 = MSB of the 12-bit sample
sock_o low at t = 10 + 2k, high at t = 11 + 2k      last rising edge at t = 33
outside t in [10, 33]: sock_o = P5218_SOCK_IDLE
```

| `[UNKNOWN]` | Parametric form | Default and argument | How it will be filled |
|---|---|---|---|
| `SOCK` phase in the pair of `T` | `P5218_SOCK_PHASE` in { `LOW_FIRST`, `HIGH_FIRST` } | **`LOW_FIRST`**, the only one matching "valid **before** the positive edge" and Figure 18 | silicon |
| `SOCK` rest level | `P5218_SOCK_IDLE` in { 0, 1 } | **0**: `[READ]` Figure 18, flat and low before the train | silicon |
| `MSB/SO` inverted (overline on `SO`) | `P5218_SO_INV` in { 0, 1 } | **0**: inverted would not be "regular straight binary" | silicon |
| `MSB/SO` with `DAS` = L | - | not a gap: "MSB of the data in the internal 10-bit DAC"; `[COMPUTED]` bit 9 of the 10-bit word = **bit 11** of the predictor: `msb_so_n = snd[11]` | - |

One output `snd[11:0]` ([ARBITRATION C11]) drives the 10-bit DAC (the **host** drops 2 bits, `snd[11:2]`, **never the
module**) and feeds the serial shift register; `DAOUT` is analog, outside; the register is `pcm_r` in the core.
`[COMPUTED]` **On the 5218 the width 12 is a computation** ([ARBITRATION D5]): the printed 12-bit sentences concern
serial output and shift register, which the predictor feeds.

## 4. MSM6585 - timing wrapper, reset, and the filter

### 4.1 Pins

`[READ]` `[94]` p. 55 "(Top View) 18 Lead plastic DIP" (6585 beside 5205) and p. 58 PIN DESCRIPTION:

| Pin | No. | Dir. | Width | Function (manufacturer's text) |
|---|---|---|---|---|
| `s1`, `s2` | 1, 2 | in | 1 + 1 | "The sampling frequencies of 32k, 16k, 8k, and 4kHz can be selected by combinations." |
| `d[3:0]` (`D0`..`D3`) | 4-7 | in | 4 | "Input pin for ADPCM data." |
| `vck_o` | 14 | out | 1 | outputs the selected sampling frequency; "The voice synthesis starts or stops by synchronizing with VCK." |
| `res_pin` (alias `reset_i`) | 15 | in | 1 | "Reset pin. The voice synthesis circuit is initialized by synchronizing with VCK. If this pin is set to a high level, the D0 to D3 data inputs are disabled by synchronizing with VCK. The AOUT and DAO pins output 1/2 VDD and become the state of no voice." |
| `snd[11:0]` | internal (chip: `DAO`, pin 11) | out | 12 | section 4.6; register `pcm_r` in the core (section 1.5) |

**No 3/4-bit pin**: `[READ]` p. 55, `T3` replaces the 5205 `4B/3B` (pin 3); p. 54, "ADPCM bit length": **4-bit**. So
**`P_MODE` = `M4`** ([ARBITRATION B9]): `mode3` = 0 **by parameter, not by hand wiring**, no `mode3_i`, no 3-bit
logic, including the `s_cur << 1` shift of the core's second-operand mux (section 6). Outside: `T3` (3, high or open,
pull-up), `T4` (8, open), `T1`, `T2` (12, 13, low or open, pull-downs), `GND`, `VDD`, `XT` (16, 17), analog `AOUT`
(10) and `DAO` (11).

### 4.2 Dividers: a map DIFFERENT from the 5205 - trap number one of the parametric design

`[READ]` `[94]` p. 59 (`fSAM`, `fCUT`), p. 57 (`tVCK`), p. 56: `fOSC` = **640** kHz, one number, no min or max.
`[COMPUTED]` divider = 640 000 / `fSAM` (**not printed**):

| `S1` | `S2` | `fSAM` | `fCUT` | `tVCK` | Divider | `T_END` | `T_FALL` |
|---|---|---|---|---|---|---|---|
| L | L | 4 kHz | 1.6 kHz | 250 µs | **160** | 159 | 80 |
| H | L | 8 kHz | 3.2 kHz | 125 µs | **80** | 79 | 40 |
| L | H | 16 kHz | 6.4 kHz | 62.5 µs | **40** | 39 | 20 |
| H | H | 32 kHz | 12.8 kHz | 31.25 µs | **20** | 19 | 10 |

`[COMPUTED]` `tVCK` = 1/`fSAM` (one sample per period); index = 2·`S2` + `S1` (**`S1` is the low bit**). **Warning,
to write in the code:** `S1` = L, `S2` = H is divider **64** on 5205/5218 and **40** here: the maps **do not
coincide** and are never shared between `generate` branches. `HH` is **not forbidden** (highest rate), so **no
`P_SEL_HH`** on the 6585. `t` is **8 bits** (0..159), 7 on 5205 and 5218.

### 4.3 Capture instant: `tVCK/8` from the RISE, and the non-integer number at 32 kHz

`[READ]` `[94]` p. 57 TIMING CHART: row "**IC internal D3 ~ D0 selection timings**", one up arrow per period, placed
at **`tVCK/8`** **from the rising edge**. `[READ]` p. 54 "D3 to D0 input timing" in "DEFFERENCES BETWEEN MSM6585 AND
MSM5205" (misspelt as printed): on the same `VCK`, 6585 arrows **up, on rises**, capture **just after the rise**;
5205 arrows **down, on falls**, capture **just after the fall**, about half a period in; windows drop from the
**rises** in both: **same window, offset capture**. `[READ]` p. 57: "When the MSM5205 and data are commonly used, note
that the D3 to D0 selection timings of the MSM6585 and MSM5205 are different."

**Route A (default): round, within the published contract.** `[READ]` p. 57: `tS` "Data setup time" Max **3 µs** and
`tH` "Data hold time" Min **`tVCK/2`**, both from the same rise. `[COMPUTED]` `tS` = **1.92 T**, `tH` at 32 kHz =
15.625 µs = **10 T**: **2 T** (3.125 µs) and **3 T** (4.6875 µs) both **respect the specification and capture the
same value**. `T_CAP` = `DIV / P6585_CAP_DEN` (8), rounded by `P6585_CAP_RND` in { `FLOOR`, `CEIL` }, default
**`FLOOR`** (2 at divider 20): closest to `tVCK/8` within `tS`, a free truncated shift. **Route B**: `P_CEN_MULT` in
{ 1, 2 }, default 1; with 2, `cen` at **2 × fosc** = 1.28 MHz (`[COMPUTED]` 96 MHz / **75**) and every constant
doubles, making 2.5 exact:

| Divider | `fSAM` | `tVCK/8` in `T` | Route A `T_CAP` (`FLOOR`) | Route B (`P_CEN_MULT` = 2): `T_END`, `T_FALL`, `T_CAP` |
|---|---|---|---|---|
| 160 | 4 kHz | **20** | 20 | 319, 160, 40 |
| 80 | 8 kHz | **10** | 10 | 159, 80, 20 |
| 40 | 16 kHz | **5** | 5 | 79, 40, 10 |
| 20 | 32 kHz | **2.5, not an integer** | **2** | 39, 20, **5, exact** |

Route B costs one bit on `t` (9) and twice the enable pulses; the default stays **1** (A violates no printed datum,
changes no sample, costs less); B keeps the exact pin time one constant away. `[UNKNOWN]` whether silicon at 32 kHz
captures at 2 T, 3 T or on both 640 kHz edges (critique of the readings): to measure; not blocking (`tS`/`tH`).

### 4.4 Output change instant - `[UNKNOWN]`, and why it does not block

`[READ]` p. 57, row `AOUT, DAO(O)`: flat without voice, moving **one period after the first capture**, stopping after
the last arrow; a long dashed line to it falls on a **fall** of `VCK`. No capture-to-output count or dimension
(reading notes); `[COMPUTED]` first capture in the period at x = 791, output moving in the one at x = 897 → **1
period**, as on the 5205. **`P6585_OUT_T`**, default **`T_FALL`** (80, 40, 20, 10), the only instant drawn. **Not
blocking**: samples depend only on the nibbles, and **no reference exists** for the 6585. To measure: rise → `DAO`.

### 4.5 The reset machine of the MSM6585

`[READ]` `[94]` p. 57: `tW(RST)` "RESET input pulse width" Min **2 × `tVCK`**, no Typ, no Max; p. 61 "Centronics
Timing Chart" at 8 kHz: reset **"MIN250µsec"**, `VCK` **"125µsec"** (`[COMPUTED]` 250 = 2 × 125, confirmed); p. 58
(section 4.1): **active high**, synchronised with `VCK`, rest at **mid-scale**. `[COMPUTED]` p. 57 chart pixels at
300 dpi (reading notes; not to scale, they only identify edges):

| Observation | Value in px |
|---|---|
| rises of `VCK` | 374, 479, 581, 686, 791, 897, 1002, 1106, 1210, 1315, 1419 (period ≈ 104.5) |
| reset pin **falls** / **rises** | 688, **on a rise** (686) / 1209, **on a rise** (1210) |
| capture arrows | 828.5 · 929.5 · 1031 · 1130.5 · 1232.5 · 1333.5, one per period, in the high phase |
| **first** arrow, first window | 828.5, in the period from **791**, the rise **after** the reset fell: **a whole period** after release; `ADPCM1` = 791 to 897, one window = one period |
| after the pin rises (1210) | **two** arrows: 1232.5 (`ADPCM N+1`, window 1210 to 1315) and 1333.5 (input at rest), **then none** |

**State machine.** Registers: `irst` (initial 1), `win_ok` (initial 0), `dis_pend` (initial 0), 1 bit each, plus
`res_q1`, `res_q2` (initial 0); everything at the **rise** of `VCK`. Pin read: `res_pin_s` [ARBITRATION B11]
(`[COMPUTED]` 2 cycles of 150 per `T` at 640 kHz, **1.3 %**).

| Instant | Condition | Action |
|---|---|---|
| every `clk` cycle | - | `res_q1 <= res_pin` ; `res_q2 <= res_q1` |
| `t == 0` | always | `win_ok <= ~irst` (the **previous** `irst`: the synchronisation period) |
| `t == 0` | `res_pin_s` low | `irst <= 0`, `dis_pend <= 0` |
| `t == 0` | `res_pin_s` high and `irst` low and `dis_pend` low | `dis_pend <= 1` (see `P6585_DIS_DLY`) |
| `t == 0` | `res_pin_s` high and `dis_pend` high | `irst <= 1`; the core takes `pcm_r` to `P_OUT_RST` |
| `t == T_CAP` | `win_ok` high and `irst` low | `ld_stb` = 1, the nibble `d[3:0]` goes on the wire `ln_i` |
| `t == P6585_OUT_T` | `irst` low | `out_stb` = 1: the **core** copies `pred` into `pcm_r` |

**Check:** (1) pin falls **on** rise 686: `win_ok` = 0, no capture in 686-791 ✔, `irst` → 0; (2) rise 791: `win_ok`
= 1, **first capture**, window `ADPCM1`, one period after release ✔; (3) pin rises **on** 1210: `win_ok` = 1, `ADPCM
N+1` captured (1232.5) ✔, `dis_pend` = 1; (4) rise 1315: `win_ok` = 1, **one more capture** (1333.5) ✔, `irst` → 1,
output to rest; (5) rise 1419: `win_ok` = 0, **arrows stop** ✔. All six observations reproduced. **Asymmetry,
declared**: release takes **one** period, disable **two**, as drawn; if the row were an internal pulse running one
extra period, the delay would be 1 and 1 with **the same samples** (input at rest). Hence `P6585_DIS_DLY` in { 1, 2 },
default **2**; with 1 `dis_pend` disappears. To measure: periods from the pin rise to the last `DAO` step.

`[UNKNOWN]` predictor, step and output at reset: section 2.6, with **one difference in our favour**: the rest output
**is printed** (`[READ]` p. 58 "1/2 VDD", `[COMPUTED]` **2048**), so `P_OUT_RST` = `MIDSCALE` is **`[READ]`** here,
the strongest argument for the 5205 (`[READ]` `[94]` p. 42: "For a new circuit design, it is recommended to use the
MSM6585 ... The MSM5205 has a 10-bit DA converter ... the MSM6585 has a 12-bit DA converter"). Overflow circuit
**"Included"** but **not described** (p. 54): **`P_OVF` = `MSB_INJECT`**, **`[INTERPRETATION]`** ([ARBITRATION C8],
section 2.7); `SAT` as default is **forbidden**.

### 4.6 Outputs of the 6585, and the low-pass filter: **it is OUTSIDE the module boundary**

`[READ]` `[94]` p. 59: "The **DAO** is direct output pin from the internal DA converter. The **AOUT** is a pin to
output a voice after which the DAO output passed a built-in LPF."; DAC "max. **(4095/4096) × VDD**" (`[COMPUTED]` a
**12-bit** full scale), a stair step at the sampling frequency, DAO impedance 10 kΩ to 40 kΩ. p. 55: **4-bit LATCH**
→ **ADPCM Synthesizer** → bus **12** → **12-bit DAC** → node, one branch via **LPF** and op-amp with feedback to
**AOUT**, one **directly** to **DAO**. p. 54: "Low pass filter: **Included (-40dB/oct)**"; p. 59: **0.01 µF** on
`AOUT` "Even when the DAO pin is used"; p. 60: cut-off "varies in proportion to the sampling frequency", 8 kHz graph
flat to a little above 3 kHz, minimum a little above 6 kHz at about -65 dB, ripples to about -52 dB towards 20 kHz,
**no value on the curve**; p. 56: `RAOUT` Min **50 kΩ**.

**Decision: the filter is OUTSIDE the boundary. The module emits the 12-bit `DAO` word; `AOUT` is not an output.**
Reasons, by strength: (1) **analog**: LPF plus op-amp with feedback, an **external 0.01 µF capacitor** and a 50 kΩ
minimum load have **no RTL counterpart**; (2) **not reproducible**: only a graph, a slope (-40 dB/octave) and `fCUT`
1.6 / 3.2 / 6.4 / 12.8 kHz (`[COMPUTED]` `fCUT` = `fSAM`/2.5), no order, structure, coefficient, pole or zero
("**it cannot be reproduced bit-exact from a graph**", critique of the readings); (3) it would break **DSP = 0**
(multiplications) and risk **M10K = 0** (coefficients, delay lines); (4) **the digital boundary is the 12-bit bus**
(p. 55): DAC, node, LPF, amplifier, `DAO`, `AOUT` are analog. In the code `P6585_LPF in { OFF }`, fixed, there **to
make the decision readable**, with this comment in full: *the internal low-pass filter of the MSM6585 is analog, is
specified only as a graph in `[94]` p. 60, and is outside the module boundary. If anyone wants it, it goes in a
separate module, outside the chip, declared **not bit-exact**, and outside the area count and the gap.* `AOUT` is not
a port; `fCUT` = `fSAM`/2.5 stays as the filter's only number, **an analog specification**. **Shell output**
([ARBITRATION C7], [ARBITRATION C11]): `snd[11:0]`, straight binary, silence **2048**, with `snd_sample`; the DAC is
**12-bit**, the host drops **nothing**; the predictor width stays `[COMPUTED]` (section 2.7).

## 5. Complete table of the compile parameters introduced by this section

None selects a **variant** (`P_VARIANT`, section 6): they qualify the wrapper **within** a variant.

| Name | Type | Allowed values | Default | Effect in silicon, and what is NOT synthesised when off |
|---|---|---|---|---|
| `P_CEN_MULT` | integer | 1, 2 | **1** | `cen` pulses per oscillator period; 2 doubles every constant and adds a bit to `t` |
| `P_SEL_HH` | enum | `STOP`, `DIV_MIN` | **`STOP`** | HH on 5205, 5218: `STOP` freezes the phase counter (one AND); `DIV_MIN` adds a fourth decoder entry. **Not on the 6585** |
| `P5205_CAP_LAW` | enum | `FIXED`, `PROP` | **`FIXED`** | `T_CAP` = `T_FALL` + `P5205_CAP_T` or + `DIV/P5205_CAP_DEN`, at elaboration: **no division in silicon** |
| `P5205_OUT_LAW` | enum | `FIXED`, `PROP` | **`FIXED`** | same for the output change; `PROP` with divider 64 (2.667) must be **refused** at elaboration, never silently rounded |
| `P5205_CAP_T`, `P5205_OUT_T` | integer | 1..15 | **6**, **2** | only with `FIXED` |
| `P5205_CAP_DEN`, `P5205_OUT_DEN` | integer | power of 2 (`CAP_DEN`); - | **8**, **24** | only with `PROP` |
| `P6585_CAP_DEN` | integer | - | **8** | `T_CAP` = divider / `P6585_CAP_DEN`, rounded |
| `P6585_CAP_RND` | enum | `FLOOR`, `CEIL` | **`FLOOR`** | rounding at divider 20 only; elaboration constant, zero logic |
| `P6585_OUT_T` | integer | 0..`T_END` | **`T_FALL`** | output change instant on the 6585 |
| `P6585_DIS_DLY` | integer | 1, 2 | **2** | periods from pin rise to input disable; with 1 `dis_pend` **is not synthesised** |
| `P6585_LPF` | enum | `OFF` | **`OFF`** | no filter in the module: no logic, no DSP, no M10K |
| `P_RST_PRED` (was `P_X_RST`) | 12 bits | 0..4095 | **2048** `[COMPUTED]` | predictor at reset; a constant, also the output silence |
| `P_RST_IDX` (was `P_IDX_RST`) | integer | **0..48** | **0** | step index at reset; 49 entries `[MEASURED]` ([ARBITRATION B12]); `[MEASURED]` on the reference, `[UNKNOWN]` on the chip |
| `P_RST_FREEZE` (was `P_RST_HOLD`) | bit | 0 = clear, 1 = freeze | **0** (= `HOLD_RESET`) | 0 forces predictor and step to reset values during internal reset; 1 freezes them (an enable instead of a mux); `acc`, `lc_r`, `st` **always** cleared |
| `P_OUT_RST` | enum | `MIDSCALE`, `HOLD_LAST` | **`MIDSCALE`** | `HOLD_LAST` removes the output-register multiplexer |
| `P5218_RST_REASSERT` | enum | `LATCH_SYM`, `PIN_DIRECT` | **`LATCH_SYM`** | reassertion at the `t` = 3 latch pulse, no edge detector; `PIN_DIRECT` needs one more register |
| `P5218_SCON_W` | integer | 1..4 | **1** | low pulse width of `SCON` overlined, in `T` |
| `P5218_SICK_EDGE` | enum | `RISING`, `FALLING` | **`RISING`** | useful edge of the input serial clock; only the polarity changes |
| `P5218_ADSI_ORDER` | enum | `MSB_FIRST`, `LSB_FIRST` | **`MSB_FIRST`** | shift direction of the 12-bit input register |
| `P5218_BINTOC_POL` | enum | `H_IS_BIN`, `H_IS_TOC` | **`H_IS_BIN`** | pin level selecting binary; an XOR, zero area |
| `P5218_SR_RST` | 12 bits | 0..4095 | **0** | input shift register after reset |
| `P5218_ANA_SYNTH_T` | integer | 0..`T_END` | **22** | instant at which synthesis consumes the analyser code |
| `P_Q_RULE` (alias `P5218_Q_RULE`) | enum | `FLOOR`, `ROUND_HALF_UP` | **`FLOOR`** | quantiser decision; `ROUND_HALF_UP` adds an adder |
| `P_Q_SAT` (alias `P5218_Q_SAT`) | enum | `CLIP7`, `WRAP` | **`CLIP7`** | `WRAP` removes the 3-bit saturator |
| `P_Q_ZERO` (alias `P5218_Q_ZERO`) | enum | `CODE_0000`, `CODE_1000` | **`CODE_0000`** | code for null difference |
| `P5218_SOCK_PHASE` | enum | `LOW_FIRST`, `HIGH_FIRST` | **`LOW_FIRST`** | `SOCK` phase in the pair of `T` |
| `P5218_SOCK_IDLE`, `P5218_SO_INV` | bit | 0, 1 | **0**, **0** | `SOCK` rest level outside the train; inversion of the serial output |
| `P5218_D0_OUT_3B` | enum | `ZERO`, `COPY_B1` | **`ZERO`** | `D0` output in 3-bit mode |
| `P5218_SOCK_DIV` | integer | - | **2** `[READ]` | output serial clock divider, 192 kHz = `fosc / 2`; **not** the 6258 one (16) |
| `P_MODE` | enum | `M4`, `M3`, `M_PIN` | **`M_PIN`** 5205, 5218; **`M4`** 6585 | [ARBITRATION B9]; `M3` only compiles the 3-bit core for gate G2 / invariant I3 |
| `P_MODE3_SHIFT` | integer | - | **-1** `[ASSUMED]` | `base = mode3 ? P_MODE3_SHIFT : 0`; the **2:1** ratio holds by construction |
| `P_MODE3_MAP` | enum | `HIGH`, `LOW` | **`HIGH`** 5205, 5218 | which three code bits are used; `LOW` is the 6258's |
| `P_OVF` | enum | `WRAP`, `SAT`, `MSB_INJECT` | **`WRAP`** 5205 `[READ]`; **`MSB_INJECT`** 5218, 6585 `[INTERPRETATION]` | [ARBITRATION C8]; `SAT` **is the default nowhere** |
| `P_SS` | bit | 0, 1 | **1** | savestate; 0 removes the write multiplexers. **Mandatory**: same slack with 0 and 1 (section 7.4) |

**Parameters of other sections needed here:**

| Name | Value on 5205 / 5218 / 6585 | What it is |
|---|---|---|
| `P_NSTEP` | **49** | step table entries, `[MEASURED]` (docs/06, two black-box references), confirmed by docs/07 |
| `P_STEP_W`, `IXW` | **11**, **6** | entry width (`[COMPUTED]` maximum **1552**) and index width (`$clog2(49)`) |
| `P_D_REG` | **1** | register `s_cur` (11 bits) exists and **holds `S` = 4 times the elementary step** ([ARBITRATION C15]); an intermediate `D` gets **45 of 49** steps wrong |
| `W_ACC` | **13** / **13** / **12** | core accumulator width, **derived**: 13 where the 3-bit mode exists ([ARBITRATION C14]) |
| `P_NCH`, `P_CH_INIT` | **1**, **0** | one channel (`ch_i`, `ch_r` absent); no `ch_init_stb` (1 only on 6258, 6295) |
| `P_ENC_EN`, `P_SER_EN` | **0** / **1** / **0** | analysis branch and serial paths **only** on the 5218 |
| `P_TBL_SRC` | **`TBL_MEAS`** | measured step table, release default; provenance **decided** ([ARBITRATION CR1], section 9) |

**Rule on the defaults:** they give what the **data book** describes, not what the reference does; where they diverge
(`VCK` shape, instants, reset, wrap: six DIVERGENT items of twelve in the measurement notes) the data book wins.

## 6. How the three wrappers coexist in one source

`[READ]` project constraints (the author): variants are chosen by **constant parameters inside `generate`**, so one
compile **does not synthesise** the others; no run-time selection. `P_VARIANT` = `MSM5205, MSM5218, MSM6258, MSM6295,
MSM6585`, **no default**; branches `g_tc5205`, `g_tc5218`, `g_tc6585`. **Must NOT be synthesised** (fitter criterion):

| Compiling | Must not appear |
|---|---|
| MSM5205 | 12-bit input and output shift registers, `SOCK` generator, `SCON` overlined, quantiser, bidirectional port, reset latch at `t` = 3, 8-bit `t`, 6585 divider map |
| MSM5218 | the two-fall 5205 reset machine, 8-bit `t`, 6585 divider map, `dis_pend` |
| MSM6585 | the analyser side, the 3-bit logic (no pin, `P_MODE` = `M4`) **including the `s_cur << 1` shift of the core's second-operand mux**, the 5205 and 5218 reset machines, `P_SEL_HH`, the 96/64/48 constants, the thirteenth bit of `acc` (`W_ACC` = 12) |

**The ceiling is measured per variant**, not on the sum. **`P_MODE` = `M3` is not a variant** ([ARBITRATION B9]): a
never-released **test compile** of the core for gate G2 / invariant I3 (one of the six green invariants). **The
3-bit mode costs one logic level** ([ARBITRATION B1]): `[COMPUTED]` with constant `P_MODE` the second-operand mux has
**5 ways** (four shifts, zero), **one** LUT level; with `M_PIN` (5205, 5218) **6 ways** on 12 bits (`s_cur << 1`,
`s_cur`, `>> 1`, `>> 2`, `>> 3`, zero), **two** levels (8 inputs, an ALUT has 6; docs/10 section 8.2 counted one).
On this longest cone the [ARBITRATION B1] levers (split `S5` into an eighth micro-step, then register the second
operand) are chosen **in that order**. **Divider maps** of sections 2.2 and 4.2 are never shared (trap number one).

## 7. Wrapper registers, savestate, area, M10K, DSP, slack

### 7.1 Register inventory - it is also the savestate list

`[READ]` project constraints, constraint 6: **savestate from day one**. No state may stay out, or after a restore the
sampling phase is wrong and the first sample comes out at the wrong instant.

#### 7.1.1 The single inventory [ARBITRATION B4]

Written in `rtl/rmOKIADPCM_ss.svh`. **Four rules:** (1) **two distinct numbers**: the **flip-flop** count (area,
synchronisers included) and the **savestate width**; (2) **EVERY flip-flop is saved except ONE group**, the
pin-decoded `T_END`, `T_FALL`, `T_CAP`, `T_OUT`, `[COMPUTED]` 7 x 4 = **28 bits**, which rebuild themselves; (3)
**`SSW` and `SS_WORDS` are DERIVED `localparam`s**: fields packed **from bit 0 up** in table order, **no field split
across words**, leftover bits zero, `ss_addr` = `$clog2(SS_WORDS)` bits, later registers **at the end**; (4) **the
map is the MAXIMUM configuration's and never changes with a parameter**: an unsynthesised field stays **reserved**
(write enables nothing, read returns zero), e.g. `rst_lat` with `LATCH_SYM` and `sick_cnt` (unused, since "only the
last 12 count" is free, but kept so as not to shift what follows). *A savestate reloaded with another order is
silently wrong.*

**CORE** (authority SPECIFICATION section 3.6; a change there changes the packing here):

| Field | Bits | What it is |
|---|---|---|
| `pred` | **12** | the predictor |
| `idx` | `IXW` = **6** | step index, 0..48 (**49** entries) |
| `s_cur` | `P_STEP_W` = **11** | step in force; **holds `S` = 4 × the elementary step** ([ARBITRATION C15]); `D` is not a signal |
| `pcm_r` | **12** | the output register, in the **core** (section 1.5) |
| `acc` | `W_ACC` = **13** (5205, 5218), **12** (6585) | accumulator of the shared adder |
| `lc_r` | **4** | captured nibble, **sign in `lc_r[3]`**: no `sgn` register ([ARBITRATION C4]) |
| `st` | **4** | sequencer state, `S_IDLE..S_WR` (**nine** states since the timing rework of 2026-09-29, `docs/10` section 8.1, [ARBITRATION B1]) |
| **Core total** | **61** (5205, 5218), **60** (6585) | `[COMPUTED]` 12+6+11+12+13+4+3 = 61; 60 with `W_ACC` = 12 |

**WRAPPER** (`[COMPUTED]`, field by field):

| Variant / MSM5218 group | Fields | Bits |
|---|---|---|
| **MSM5205** | `t` 7, `vck` 1, `win_ok` 1, `irst` 1, `rst_pend` 1, `pin_d` 1, `res_q1`/`res_q2` 2 | **14** |
| **MSM6585** | `t` 8, `vck` 1, `win_ok` 1, `irst` 1, `dis_pend` 1, `res_q1`/`res_q2` 2 | **14** |
| **MSM5218** timing and reset | `t` 7, `vck` 1, `irst` 1, `rst_lat` 1, `res_q1`/`res_q2` 2 | **12** |
| **MSM5218** serial PCM input (`P_SER_EN` = 1) | `sr_in` 12, `sick_sync` 2, `sick_d` 1, `sick_cnt` 4 (reserved, rule 4) | **19** |
| **MSM5218** serial PCM output (`P_SER_EN` = 1) | `sr_out` 12, `sock_div` 1, `sock` 1, `sock_bit` 4, `scon` 1 | **19** |
| **MSM5218** quantiser (`P_ENC_EN` = 1) | `dn` 13, `q_code` 4, `q_st` 3 (section 3.6) | **20** |
| **MSM5218** analysis with synthesis | `ana_syn` 1, `d_out_nib` 4 | **5** |
| **MSM5218** total | the five groups | **75** |

| Variant | Core | Wrapper | **`SSW`** | **`SS_WORDS`** | `ss_addr` |
|---|---|---|---|---|---|
| **MSM5205** | 61 | 14 | **75** | **3** | 2 bits |
| **MSM6585** | 60 | 14 | **74** | **3** | 2 bits |
| **MSM5218** (`P_ENC_EN` = 1, `P_SER_EN` = 1) | 61 | 75 | **136** | **5** | 3 bits |

**Implemented values.** The inventory that counts is the one in `rtl/rmOKIADPCM_ss.svh`; the public bench
prints its derived totals at every run (`make test` in `sim/`): MSM5205 **76** bits in **3** words, MSM6585
**75** in **3**, MSM5218 **133** in **5**. They differ by one to three bits from the totals computed above:
fields were added or widened at implementation.

With `P_CEN_MULT` = 2 on the 6585, `t` has 9 bits, `SSW` = **75**, still **3** words (derived). Not in the wrapper:
nibble (`lc_r`) and sample (`pcm_r`), counted once in the core; `sgn`, which does not exist; the 28 constant bits.

#### 7.1.2 The map, word by word - this is the order

**Core first, wrapper after** (`{wrapper, core}` read from bit 0); a field that does not fit whole starts the next
word; leftover bits are **reserved, read as zero**. `[COMPUTED]` Bits used: 5205, 29 + 32 + 14 = **75**; 6585,
29 + 31 + 14 = **74**; 5218, 29 + 32 + 31 + 32 + 12 = **136**, as in section 7.1.1.

| Variant | Word | Fields, `[msb:lsb]` in the 32-bit word |
|---|---|---|
| **MSM5205** (`SSW` 75, 3 words) | 0 | `pred` [11:0], `idx` [17:12], `s_cur` [28:18], reserved [31:29] (`pcm_r` does not fit) |
| | 1 | `pcm_r` [11:0], `acc` [24:12], `lc_r` [28:25], `st` [31:29] |
| | 2 | `t` [6:0], `vck` [7], `win_ok` [8], `irst` [9], `rst_pend` [10], `pin_d` [11], `res_q1`, `res_q2` [13:12], reserved [31:14] |
| **MSM6585** (`SSW` 74, 3 words) | 0 | `pred` [11:0], `idx` [17:12], `s_cur` [28:18], reserved [31:29] |
| | 1 | `pcm_r` [11:0], `acc` [23:12] (12 bits), `lc_r` [27:24], `st` [30:28], reserved [31] |
| | 2 | `t` [7:0] (**9** bits with `P_CEN_MULT` = 2, following fields shift by one), `vck` [8], `win_ok` [9], `irst` [10], `dis_pend` [11], `res_q1`, `res_q2` [13:12], reserved [31:14] |
| **MSM5218** (`SSW` 136, 5 words) | 0 | `pred` [11:0], `idx` [17:12], `s_cur` [28:18], reserved [31:29] |
| | 1 | `pcm_r` [11:0], `acc` [24:12], `lc_r` [28:25], `st` [31:29] |
| | 2 | `t` [6:0], `vck` [7], `irst` [8], `rst_lat` [9], `res_q1`, `res_q2` [11:10], `sr_in` [23:12], `sick_sync` [25:24], `sick_d` [26], `sick_cnt` [30:27] (reserved, rule 4), reserved [31] (`sr_out` does not fit) |
| | 3 | `sr_out` [11:0], `sock_div` [12], `sock` [13], `sock_bit` [17:14], `scon` [18], `dn` [31:19] |
| | 4 | `q_code` [3:0], `q_st` [6:4], `ana_syn` [7], `d_out_nib` [11:8], reserved [31:12] |

#### 7.1.3 The write side: NO shadow register

The shell brings **`ss_di[31:0]` = `ss_wdata`** (wires) and one-hot **`ss_wsel[SS_WORDS-1:0]`** from `ss_addr`,
`ss_we`; **each register loads from a fixed slice** of `ss_di` (its place in its one word, section 7.1.2) when
`ss_wsel[word]` is set. **`ss_ld` is suppressed.** The core exports `ss_do` **flat**; **the only** `unique case
(ss_addr)` is in the **shell**, on `{wrapper, core}`. `[COMPUTED]` **Zero extra flip-flops** (a 2:1 mux per bit plus
the read network); a shadow register would add **+75 flip-flops** on the 5205, whose reference has **82** registers in
all, for a function that never runs in real time. Writes only **with the machine stopped** (`st` = `S0`), outside the
critical cone. **Mandatory**: `P_SS` = 0 and 1 give the **same slack** (section 7.4).

### 7.2 M10K = 0: the `.qsf` lines and the two attributes, from day one

`[READ]` project constraints: **M10K = 0** must be right from the start (another chip of the project got **2 M10K per
instance** without these lines). The 5218 shift registers (`sr_in`, `sr_out`) are what Quartus recognition turns into
memory. In the `.qsf`, and in the RTL **on the MODULE holding the registers** ([ARBITRATION V4]):

```
set_global_assignment -name AUTO_SHIFT_REGISTER_RECOGNITION OFF
set_global_assignment -name AUTO_RAM_RECOGNITION OFF
set_global_assignment -name AUTO_ROM_RECOGNITION OFF
```

| Where | What | Attribute |
|---|---|---|
| `rtl/rmOKI_ser.sv` | `sr_in`, `sr_out` of the 5218 (`adsi_sr`, `daso_sr` in the 6258: **same module**) | `(* ramstyle = "logic" *)` on both |
| `rtl/rmOKIADPCM_core.sv` | the **step table**: `[COMPUTED]` 49 × 11 = **539 bits**, above the memory-block threshold | `(* romstyle = "logic" *)` |

**One step ROM, never replicated** ([ARBITRATION V5]): moot here (`P_NCH` = 1), but the file is shared with the
6295, where per-channel copies would make **4 × 539 = 2156 bits**; the seven-micro-step table makes access **one per
clock** (`S7` of the channel in turn). Both places: the global line covers later code without the attribute, the
attribute covers another `.qsf`. The measure is the fitter report.

### 7.3 DSP = 0

No multiplication; `DIV/2`, `DIV/8`, `DIV/24` are **elaboration-constant divisions** (section 1.3): zero DSP.

### 7.4 Slack: how the wrapper is built so that it is not the critical path

`[READ]` project constraints: slack at 96 MHz `>= 0` **and above the reference**, designed in advance. (1) Pin
constants are **registered**; (2) longest path `t` → 7- or 8-bit equality → at most 3 enable levels → register,
`[ASSUMED, structural]` far inside 10.42 ns, **not a measurement** (the STA report measures); (3) `cen` is an
**enable**: no derived clock, no extra domain; (4) `sick`, `reset_i` pass through registers in cascade; (5) **no
output is combinational in `t`** (`snd[11:0]` from `pcm_r`, `vck` from its register, [ARBITRATION B10]); (6) **the
savestate does not touch the slack** ([ARBITRATION B4]; **mandatory check** `P_SS` = 0 versus 1); (7) **the critical
path is in the core** (`P1`, [ARBITRATION B1]), one level longer on 5205 and 5218 (`M_PIN`, section 6); levers in
order: split `S5` (overflow correction in an eighth micro-step), then register the second operand; **`P_D_REG` is not
touched**. **The only slack number** ([ARBITRATION D8]): the **+5.5 ns** of docs/13 section 4.8.4 is **neither an
estimate nor an acceptance criterion** but a structural computation on **four `[ASSUMED]`** (0.7 ns per logic level,
1.4 ns for the 14-bit carry chain, 0.10 ns uncertainty, 0.60 ns setup plus register delay), always cited with them,
never as "5.5 ns of margin". The criterion is the **STA on the comparison project**.

### 7.5 ALM: what to expect, said honestly

`[READ]` project constraints: the first black-box reference of the 5205 is **58.8 ALM**, **6.0** in timing
generation, 52.8 in the decoder. `[ASSUMED, structural]`: our 5205 wrapper has **14 state bits** plus 28 constant bits
and does three things the reference does **not** (`[MEASURED]`): 50 % waveform, 4 T between output change and capture,
the two-fall reset machine. So **more than 6.0 ALM is expected**, buying data-book conformance (constraint 3); the
**savestate**, absent there, adds `[COMPUTED]` a 2:1 mux on each of the 75 bits, **zero flip-flops**. Open pointer:
**which output the host core that embeds the reference leaves unconnected** (section 11). Module comment rule:
**slack or M10K are never traded to trim wrapper cells**, and the reset machine is not simplified for ALMs.

## 8. Invariants of the wrapper - to be satisfied BEFORE looking at any number

`[READ]` project rule: a wrong bench is worse than none. These hold **by construction**, checked before any sample.

| # | Invariant | Why it holds by construction |
|---|---|---|
| C1 | Exactly `DIV` `cen` pulses between consecutive rises of `VCK`, every divider of every variant | definition of `t` |
| C2 | `VCK` high `DIV/2` and low `DIV/2` `cen` pulses, every divider | section 1.2; dividers are even |
| C3 | **Exactly one** capture and **one** output change per valid period | equality-compare pulses within a period |
| C4 | 5205: output change **precedes** capture by 4 T, all dividers | `T_OUT` = `T_FALL` + 2, `T_CAP` = `T_FALL` + 6 by default |
| C5 | 5218: events at `t` = 3, 5, 10..33, 19, 22 **whatever the divider** | section 3.3 |
| C6 | 5218: exactly **12** `SOCK` rising edges per period, ending by `t` = 33 | section 3.7 |
| C7 | 5218: with more than 12 `SICK` pulses the register holds the **last 12** | 12-stage shift register (section 3.6) |
| C8 | 6585: capture inside the **high** phase of `VCK`, all four dividers | `T_CAP` = `DIV/8` <= `DIV/2` = `T_FALL` |
| C9 | 5205 reset: pin fall to first capture between `T` + `T_CAP` and 2·`T` + `T_CAP` `cen` pulses, by phase | section 2.5, points 1-2 |
| C10 | 5205 reset: no capture in the period of release nor in the period of reassertion | section 2.5, `cap_en` = `win_ok` and `~irst` |
| C11 | 6585 reset: **a whole period** from release to first capture; **two** captures after the pin rises | section 4.5, points 1-2, 3-5 |
| C12 | **Switch-off**: one variant's fitter report holds no entity of the others; with `P6585_DIS_DLY` = 1, `P_OUT_RST` = `HOLD_LAST`, `P_Q_SAT` = `WRAP`, `P_SS` = 0 the register count drops by the expected amount | `generate` really switches off (section 6) |
| C13 | **Identity**: `P_CEN_MULT` = 2 with doubled constants gives the **identical** sample sequence | only the grid resolution changes |
| C14 | **Registered `vck` = combinational `vck`**, `clk` by `clk`, every divider and variant | loaded from `t_next` (section 1.2); a one-`T` offset means `t` was used |
| C15 | **The synchroniser moves no event**: identical samples with and without it, unless the pin toggles in the last two `clk` cycles before a `cen` | `[COMPUTED]` 2 cycles against 125, 150, 250 per `T`; equal parameters, only the synchroniser moved |
| C16 | **Savestate round trip**: save anywhere, clear, reload, **identical** following samples | every flip-flop saved except the 28 constant bits (section 7.1); a failure means a missing field |
| C17 | **The core finishes in time**: at least **4200** `clk` cycles from `ld_stb` to its `out_stb`, against the **9** clocks of the sequencer (eight after the load clock) | section 1.4; `busy_o` high on `out_stb` means wrong instant order or an unlisted divider |

C13 comes **before** any gap number (if it fails the bench is wrong and the run counts for nothing); C14, C15, C16
come **before area and slack**: they are where registered `vck`, pin synchroniser and savestate map can fail silently.

## 9. Closed list of the `[UNKNOWN]` data of this section

**Sixteen**, all parametrised; **none blocks the RTL**. **No longer `[UNKNOWN]`**: (a) **the step table**, 49 entries
`[MEASURED]` (docs/06, two black-box references, matching md5 of the increments), **confirmed** by docs/07
(manufacturer amplitudes at -0.6 %, -1.2 %, +1.6 % against +-10 %, periodicity of **6 samples, exact**): 16 17 19 21
23 25 28 31 34 37 41 45 50 55 60 66 73 80 88 97 107 118 130 143 157 173 190 209 230 253 279 307 337 371 408 449 494
544 598 658 724 796 876 963 1060 1166 1282 1411 1552, index law for magnitude 0..7 **-1 -1 -1 -1 +2 +4 +6 +8**, clamped
at 0 and 48; (b) **its provenance** ([ARBITRATION CR1]), decided by the author (black-box pin measurement is the
**authorised** method, also used for the project's other cores): the 539 bits **may sit in `rtl/`**, `P_TBL_SRC` =
`TBL_MEAS` by default. *Gap 0 against those references is **not** a proof of correctness: the proof is the green
gates and docs/07.*

| # | What is not known | Why | Parameter | Default | How it will be filled |
|---|---|---|---|---|---|
| 1 | 5205: 15.6 µs fixed (6 T) or `tVCK/8` | not printed; identical at 8 kHz | `P5205_CAP_LAW` | `FIXED` | silicon at 4 or 6 kHz |
| 2 | 5205: 5.2 µs fixed (2 T) or `tVCK/24` | as above | `P5205_OUT_LAW` | `FIXED` | as above |
| 3 | 5205, 5218: `VCK` duty in numbers | no `tVH`/`tVL` table | `T_FALL` = `DIV/2` | `DIV/2` | silicon; no timing role on the 5218 |
| 4 | 5205, 5218: `S1` = `S2` = H | only "Prohibited" | `P_SEL_HH` | `STOP` | not needed: forbidden corner |
| 5 | All: predictor at reset | not printed; rest `1/2 VDD` read on **three** chips | `P_RST_PRED` (was `P_X_RST`) | 2048 `[COMPUTED]` | output level with reset high |
| 6 | All: step at reset **on silicon** | not printed; **two tags** ([ARBITRATION C2], [ARBITRATION D2]): `[MEASURED]` index 0, step 16, on the first black-box reference, **not confirmed on the chip** (**DIVERGENT** on reset, items V5, V6) | `P_RST_IDX` (was `P_IDX_RST`), **0..48** | 0 | first sample after a reset on silicon; harmless (docs/07) |
| 7 | All: predictor and step held or frozen during reset | not printed | `P_RST_FREEZE` (was `P_RST_HOLD`) | **0** = clear | silicon |
| 8 | 5205: output during reset | the trace just ends | `P_OUT_RST` | `MIDSCALE` | silicon; **read** on the 6585 |
| 9 | 5218: reassertion after the pin rises | in Figure 7 the pin never rises | `P5218_RST_REASSERT` | `LATCH_SYM` | silicon |
| 10 | 5218: useful `SICK` edge | not printed for the input | `P5218_SICK_EDGE` | `RISING` | silicon |
| 11 | 5218: bit order on `ADSI` | not printed for the input | `P5218_ADSI_ORDER` | `MSB_FIRST` | silicon |
| 12 | 5218: `BIN/TOC` polarity | "binary or 2's complement", not which | `P5218_BINTOC_POL` | `H_IS_BIN` | **a reading**: `[87]` p. 32-37, 39, 40 |
| 13 | 5218: quantiser rule | `[87]` p. 9-11 print only the division; **no 5218 reference** | `P_Q_RULE`, `P_Q_SAT`, `P_Q_ZERO` | `FLOOR`, `CLIP7`, `CODE_0000` | silicon, known PCM ramps |
| 14 | 5218: `SOCK` phase and rest, `MSB/SO` inversion, `D0` at 3 bits | not printed | `P5218_SOCK_PHASE`, `P5218_SOCK_IDLE`, `P5218_SO_INV`, `P5218_D0_OUT_3B` | `LOW_FIRST`, 0, 0, `ZERO` | silicon |
| 15 | 6585: capture at 32 kHz (2 T, 3 T, both edges), output instant | `tVCK/8` = 2.5 T; output not dimensioned | `P6585_CAP_RND`, `P_CEN_MULT`, `P6585_OUT_T`, `P6585_DIS_DLY` | `FLOOR`, 1, `T_FALL`, 2 | silicon; no choice changes samples |
| 16 | 5205, 5218: **3-bit formula** and bit map | printed for no variant; **no reference has `4B/3B`** (items V10, G8) | `P_MODE3_SHIFT` **-1** `[ASSUMED]`, `P_MODE3_MAP` **`HIGH`** | -1, `HIGH` | silicon **second** step (`5D` versus `3D`); **2:1** exact on `S` = 16 |

**Rule, RTL comments included: no gap is filled with general ADPCM knowledge.** `[COMPUTED]` No default changes the
sample sequence except **5** and **6** (first samples after a reset, recovered in a few samples per docs/07) and
**16** (3-bit mode only, which no reference produces); the others move only **the instant** within the period.

## 10. What this section does NOT cover

- Step table, values, `M(Ln)`: not here, no longer `[UNKNOWN]`; printed on no page (`[READ]` docs/00-sources.md
  section 9, critique of the readings) but **measured** (section 9). No "green limit of 32 entries": the 6258 bits
  `P0`-`P4` (`[READ]` `[94]` p. 479) are **initial pointers** choosing the start state among 32, **not** the table
  length ([ARBITRATION B13]); initial index `{1'b0, ptr[4:0]}`, 32..48 unreachable from that command (identification
  `[ASSUMED]`, docs/12 section 1.12.5).
- Core: reconstruction, half step, 3-bit weights, wrap, overflow protection, 3/4-bit step scaling (`[READ]` critique of
  the readings: `Δmin` at 3 bits is **twice** that at 4 bits, a scaling, not a mask: `base`, `P_MODE3_SHIFT` = -1).
- Bus variants: CPU bus, commands, 6258 RAM (**16 × 13 = 208 bits**, [ARBITRATION C3]; `[READ]` `[94]` p. 473: "Write
  addresses in all the **thirteen bits D0 through D12**"; the 21 bits read elsewhere are **13 + 8**, `cnt_lo` being
  separate; `[COMPUTED]` 13 <= 20 fits **one MLAB**, 32 × 20, while 21 bits would go to **M10K**), 6295 channels and
  attenuator. Host savestate protocol: docs/13 section 4.10.1. The 6585 filter: outside the boundary (section 4.6).

## 11. Deliverability verdict of this section

**Writable as it is**, from the repository alone:

| What is needed to write the wrapper RTL | Where | Status |
|---|---|---|
| dividers and constants (`T_END`, `T_FALL`, `T_CAP`, `T_OUT`), every variant and divider; `VCK` and its register ([ARBITRATION B10]); the two strobes and their instants | 2.2, 2.4, 3.3, 4.2, 4.3; 1.2; 2.3, 2.4, 3.3, 4.3, 4.4 | **complete** |
| the **three** reset machines, edge by edge, checked against their figures; synchronisation of `res_pin`, `sick` ([ARBITRATION B11]); unified names and core boundary | 2.5, 3.4, 4.5; 1.1, 3.6; 1.5 | **complete** |
| savestate inventory, **order**, word packing, write side ([ARBITRATION B4]); `M10K = 0`, `DSP = 0` ([ARBITRATION V4], [ARBITRATION V5]) | 7.1.1, 7.1.2, 7.1.3; 7.2, 7.3 | **complete** |
| parameters; the **sixteen** `[UNKNOWN]`; invariants C1..C17 | 5; 9; 8 | **complete** |

**Left out, blocking no line:** (1) **which output the host core that embeds the reference leaves unconnected**, which
fixes what the **58.8 ALM** compare with (section 7.5) and is **not in this repository**; (2) **the 6585 filter**,
outside the boundary (section 4.6), analog and not reproducible bit-exact. **In one line: for the timing wrapper and
the reset of MSM5205, MSM5218 and MSM6585, nothing is missing to start writing the RTL.**
