# 12 - Specification: bus, registers and commands - MSM6258 / MSM6258V and MSM6295

> **What this file is.** The specification of the **bus boundary** of the two bus-interface variants. Every number has
> its source page; where a datum is unknown it is marked `[UNKNOWN]` with **the parametric form** that lets the RTL be
> written anyway. **No datum comes from a third-party implementation.** Sources (manufacturer OKI, read as page
> images, outside version control): `[87]` = `1987_OKI_Voice_Synthesis_LSI_Data_Book.pdf` (214 pages), `[94]` =
> `1994_OKI_Voice_Synthesis_ICs.pdf` (1123 pages); **"p. N" = PDF page from 1**, printed page = PDF page **minus 5**.
> Repository documents referred to: `docs/00-sources.md`, `docs/06-step-table.md`, `docs/07-sine-gate.md`,
> `docs/10-core.md`, `docs/13-parametric-structure.md`, `docs/14-verification.md`, `SPECIFICATION.md`. Decisions of
> the arbitration record are marked **`[ARBITRATION ..]`** (B2-B8, B10-B13, C3, C7-C9, C11, C13, D7, V1-V8).
>
> **Three corrections to read BEFORE writing a line of RTL:** (1) **the 6258 consumes ONE nibble per `VCK` period**:
> `fs = fVCK`, one byte every two `VCK` periods = one per `MCK` period (section 1.7.2, **B3**); getting it wrong is a
> **factor 2 on pitch**. (2) **The 6295 works RECENTRED**: `x = pred - 2048` enters the attenuator, `+2048` returns
> **after** the limiting (section 2.9.3, **B5**); otherwise code `8h` moves silence from 2048 to **128**. (3) **The
> step table has 49 measured entries**: the 5 command bits choose the **starting point**, not the **length**
> (sections 1.4.2, 1.4.3, **B12**, **B13**).

## Tags used throughout the file

| Tag | Meaning |
|---|---|
| `[READ]` | printed in the data book, on the page image; the page is given |
| `[COMPUTED]` | computed from printed values, **formula next to the number** |
| `[ASSUMED]` | our declared choice. **Not a datum**, never cited as one |
| `[MEASURED]` | measured at the pins on the bench (only where indicated) |
| `[UNKNOWN]` | not known; followed by the parametric form and how it will be filled |
| `[MISPRINT]` | the volume contradicts itself; which reading is used is stated |
| `[INTERPRETATION]` | **our** non-literal reading of a printed sentence: weaker than `[COMPUTED]`, stronger than `[ASSUMED]` |
| `[NOT PRESENT]` | searched on every page read and **absent**: the datum cannot be had from paper |

---

## 0. MODULE BOUNDARY - what is inside and what is outside

### 0.1 The clock and the enable

The clock generator lives in the **parent**. The module runs on `clk` = 96 MHz and receives **an enable one cycle wide
per oscillator period of the chip** (`cen_osc`); everything advances on `cen_osc` except the sampling of the CPU bus
(sections 1.6, 2.10), asynchronous to fosc and sampled at 96 MHz. `[COMPUTED]` 96 MHz cycles per fosc period:

| Variant | Declared fosc | 96 MHz cycles per period | Integer? |
|---|---|---|---|
| MSM6258 | 4.000 MHz | **24.000** | **yes** |
| MSM6258 | 4.096 MHz | **23.4375** | **no** |
| MSM6258 | 8.000 MHz | **12.000** | yes |
| MSM6295 | 1.056 MHz | **90.909...** | **no** |
| MSM6295 | 1.000 MHz | **96.000** | yes |
| MSM6295 | 4.224 MHz | **22.727...** | **no** |

Non-integer ratios need a fractional divider (accumulator): it **lives in the parent**, which also decides whether
`cen_osc` is uniform or variable-pitch. The module contains no divider from 96 MHz.

### 0.2 What is NOT in the module

| Not inside | Why |
|---|---|
| Divider 96 MHz -> fosc | section 0.1: in the parent, as in the measurement boundary of the 5205 |
| DAC (10 bits on the 6258, 12 on the 6295) | analog: the module emits the **numeric value** |
| Internal 8-bit ADC of the 6258 | analog: the recording path enters serially or as a numeric input (section 1.9) |
| Oscillator (`XT`, `XT` overlined) | analog: the module receives `cen_osc` |
| External ROM of the 6295, external memory of the 6258 | the module emits addresses and receives data |
| Smoothing low-pass filter | external on both (`[94]` p. 464: "add a low pass filter") |

### 0.3 The module towards a differential bench - a boundary note, not a structural one

`[MEASURED]` The 6258 black-box reference (outside the repo) has ports `addr` (1 in), `datin` (8 in), `datout` (8 out),
`datwr` (1 in), `drq` (1 out), `clkdiv` (2 in), `sft` (1 in), `sndout` (12 out), `sysclk`, `sys_ce`, `sndclk`,
`snd_ce`, `rstn`: **no `CS`, no `RD`**, and `drq`, `sft` are documented by **no admitted source** (pin behaviour in
Appendix B.1). Our 6258 exposes the **real chip's** ports (section 1.1); the comparison uses an **adapter written in
the bench** (`P6258_BENCH_ADAPTER`, PART 4), never bent ports.

---

# PART 1 - MSM6258 / MSM6258V

`[READ]` `[94]` p. 458 (stand-alone), p. 461 (CPU interface): **two versions with different terminal lists**, not two
run-time modes.

| Version | Who supplies the data | Part numbers | Where it is used |
|---|---|---|---|
| **CPU interface** ("MPU I/F", `MSM6258V`) | the CPU, one byte at a time, paced by `MCK` | `MSM6258VRS` | X68000 |
| **stand-alone** | the chip: drives DRAM/SRAM/EPROM, 8 channels with flags | `MSM6258GS`, `MSM6258JS`, `MSM6258GS-F2K`, `MSM6258GSK` | OKI equipment |

`[READ]` p. 461: pin **`MPU`** = "H" selects the CPU interface (internal pull-down, "be sure to apply a 'H' level"):
same silicon. **For us it is the compile-time parameter `P6258_SA`** (PART 4): the stand-alone part carries hundreds
of state bits (section 1.13) that with `P6258_SA = 0` **must not be synthesised**. `[READ]` `[87]` p. 146: ST.SP,
REC/PLAY, VDS, TDS, TRS1, TRS2, PAUSE "Must Be Grounded for MSM6258VRS".

## 1.1 Functional pinout

`[PAGE NOT READ]` The pin-number list (`[94]` p. 438-443) was not transcribed; the RTL does not need it. `[READ]` `[87]`
p. 141: **68-pin QUAD PLCC** (MSM6258JS).

### 1.1.1 CPU version - complete list of terminals

`[READ]` `[94]` p. 461-463 ("2. CPU Interface Version"). "Our name" = suggested RTL port; `_n` = active low.

| Pin | I/O | Our name | Function, as printed / what it does |
|---|---|---|---|
| `VDD`, `VSS1`, `VSS2` | - | - | supply, digital and analog ground. Not in RTL |
| `MPU` | I | - | "H" = CPU interface. **The parameter `P6258_SA`, not a port** |
| `AC` | I | `ac` | All Clear, **active HIGH**: initial state (section 1.8) |
| `XT` / `XT` (overlined) | I / O | - | 4-8 MHz oscillator. Outside the boundary |
| `SAM1`, `SAM2` | I | `sam[1:0]` | sampling frequency selection (section 1.7) |
| `4B/3B` (3B overlined) | I | `bit4_n3` | "H" = 4-bit ADPCM, "L" = 3-bit. **A pin, not a parameter** |
| `D0`~`D7` | I/O | `d_i[7:0]`, `d_o[7:0]`, `d_oe` | data bus: three separate ports, never an `inout` inside the module |
| `CS` (overlined) | I | `cs_n` | chip select |
| `RD` (overlined) | I | `rd_n` | read |
| `WR` (overlined) | I | `wr_n` | write: ADPCM data and commands are written "**at the rising edge of WR**" (p. 461) |
| `D/C` (C overlined) | I | `dc` | "H" = **ADPCM data**; "L" = **command** (write) or **status** (read) (p. 462) |
| `VCK` | O | `vck` | the selected sampling frequency; "**While the level of AC is set to 'L', a sampling frequency is always output**" (p. 461) |
| `MCK` | O | `mck` | "signal for synchronization with CPU": during recording and playing "**1/2 of the sampling frequency**" (p. 461) |
| `RECM` | O | `recm` | "H" during recording (p. 462) |
| `PLAYM` | O | `playm` | "H" during playback (p. 462) |
| `OVF` | O | `ovf` | "H" above **80% of the dynamic range** in record/play; "H" **in every other mode** (p. 463) |
| `DAOUT` | O | (numeric `snd[11:0]`) | voice output (section 1.10) |
| `IAD/EAD` (EAD overlined) | I | `iad_ead` | "H" = **internal** ADC; "L" = external ADC |
| `VI(SICK)` | I | `sick` | internal ADC: analog input `VI`; external ADC: **serial clock** `SICK` |
| `VR(ADSI)` | I | `adsi` | internal ADC: reference `VR`; external ADC: **serial data** `ADSI` |
| `SOCK` | O | `sock` | serial output clock towards an external DAC |
| `DASO` | O | `daso` | serial output data (PCM before DA conversion) |
| `TDS`, `TRS1`, `TRS2` | I | - | test pins, grounded in operation (`[87]` p. 146) |
| `VDS`, `ST·SP`, `REC/PLAY`, `PAUSE` | I | - | stand-alone only; **grounded** in the CPU version (`[94]` p. 463, `[87]` p. 146) |

`[COMPUTED]` 3 supplies + `MPU` + `AC` + 2 `XT` + 2 `SAM` + `4B/3B` + 8 data + 4 control + 2 clocks + 3 monitors +
`DAOUT` + `IAD/EAD` + 2 analog/serial + `SOCK`, `DASO` + 3 test + 4 grounded = **43** of 68 pins; the rest are the 19
address pins and the memory pins of the stand-alone version.

### 1.1.2 Stand-alone version - the additional terminals

`[READ]` `[94]` p. 458-460, only what is added or changed:

| Pin | I/O | Our name | Function, as printed |
|---|---|---|---|
| `REC/PLAY` (PLAY overlined) | I | `rec_play` | "H" = recording; "Do not change the input level of this pin during recording or playing" |
| `ST·SP` | I | `stsp` | start/stop pulse, **internal pull-down**, "a chatter prevention circuit" |
| `PAUSE` | I | `pause` | one pulse suspends, another resumes; pull-down |
| `FRST` | I | `frst` | "H" clears the selected channel flag, **standby only**; pull-down |
| `VDS` | I | `vds` | "H" enables the "Voice Triggered Starting Circuit" |
| `CA1`~`CA3` | I | `ca[2:0]` | channel 0..7, **`CA1` = LSB** (section 1.11) |
| `OVF(FST)` | O | `ovf_fst` | **dual**: in standby the **selected channel flag**; in record/play the 80% overflow pulses |
| `RECM` | O | `recm` | **three** levels: "L" play/standby, "H" recording, **2 Hz clock** during voice detection and pause |
| `D/SRAM` (SRAM overlined) | I | `dram_n_sram` | "H" = DRAM, "L" = SRAM |
| `RAMS1`, `RAMS2` | I | `rams[1:0]` | connected memory size (section 1.12) |
| `A0`~`A18` | O | `a[18:0]` | addresses **and** chip selects; in standby addresses "L", chip selects "H" |
| `RAS(OE)` (overlined) | O | `ras_oe_n` | `RAS` with DRAM, `OE` with SRAM; in standby `OE` = "H" |
| `CAS` (overlined) | O | `cas_n` | monitor only: "**Do not directly connect this terminal to CAS pin on DRAM**", use the chip selects (A8-A18) |
| `WE` (overlined) | O | `we_n` | "H" in play and standby |
| `D0`~`D7` | I/O | as above | "One byte consists of **two nibbles**... `D0` to `D7` output or input a pair of ADPCM nibbles **during every sampling period, which is VCK**" (p. 459) |

**`[ARBITRATION B3]`** That p. 459 sentence stays `[READ]` but does **not** mean one byte per `VCK` period: since
`fs = fVCK` the chip consumes **one nibble per `VCK` period**, one byte every two (section 1.7.2).

## 1.2 Selecting the object on the bus

`[READ]` `[87]` p. 139 point 1 = `[94]` p. 479 Table 5, cell by cell:

| `CS` | `D/C` | `RD` | `WR` | Operation |
|---|---|---|---|---|
| L | H | L | H | **output** of ADPCM data (recording) |
| L | H | H | L | **input** of ADPCM data (playback) |
| L | L | L | H | **output** of status |
| L | L | H | L | **input** of command |
| H | X | X | X | bus in high impedance, use inhibited |

**The whole register map**: **one address bit** (`D/C`), direction from `RD`/`WR`, four registers. `[MISPRINT]` `[87]`
p. 139 point 5 (status read) prints `WR = L` against this table: **the table is used** (`RD = L`, `WR = H`).

## 1.3 The four registers, bit by bit

### 1.3.1 COMMAND register - write with `D/C` = L

`[READ]` `[87]` p. 139 point 3 = `[94]` p. 480 Table 6; condition `CS = L, D/C = L, RD = H, WR = L`:

| bit | `D0` | `D1` | `D2` | `D3` | `D4` | `D5` | `D6` | `D7` |
|---|---|---|---|---|---|---|---|---|
| field | **SP** | **PLAY ST** | **REC ST** | `P4` | `P3` | `P2` | `P1` | `P0` |

`SP` = stop recording/playing, `PLAY ST` = start playing, `REC ST` = start recording, `P0`..`P4` = "Setting of initial
pointers (Always enter 'L'.)" (`[87]`: "Normaly set to 'L'"). `[87]` p. 139: "**Do not input SP command during
PAUSE.**" **Pointers in reversed bit order** (both volumes): `ptr[4:0] = {d[3], d[4], d[5], d[6], d[7]}`. `[READ]`
`[94]` p. 479: "**Entering 'H' level makes each of these commands valid**": **active-high pulses**, valid at the write.
`[UNKNOWN]` **two** command bits high in one write: `P6258_CMD_PRIORITY` (PART 4).

### 1.3.2 STATUS register - read with `D/C` = L. **The two editions DO NOT agree**

| Edition | `D0` | `D1` | `D2` | `D3` | `D4` | `D5` | `D6` | `D7` |
|---|---|---|---|---|---|---|---|---|
| `[87]` p. 139 point 5 | `P0` | `P1` | `P2` | `P3` | `P4` | `XX` | **VOICE** | **REC/PLAY** |
| `[94]` p. 480 Table 7 | X | X | X | X | X | X | X | **REC/PLAY** |

`VOICE`: "L = mute / H = voice present"; `REC/PLAY`: "H" recording, "L" playback; `[87]` makes the pointers readable
back. `[94]`: "in standby mode ... `D0` ~ `D6`: 'L' level / `D7`: 'H' level". A **content** discrepancy, not a
misprint: `P6258_STATUS_MAP` (three values). **`[ARBITRATION V7]`** default **94** (status = `D7` + `D0`-`D6` "L");
`[MEASURED]` the reference reads **0x80** at idle (Appendix B.1) = the 1994 map. `[COMPUTED]` map 94 drops the pointer
read-back and `VOICE`: **6 bits and a mux fewer**, no memory or slack risk (`rd_n` drives only the buffer enable,
section 1.6.1 point 5). **The 1987 map is NOT implemented by default** (six registers, a mux, a divergence from the
measurement). `[94]` p. 449: "**Status reading may be performed anywhere**" (not bound to the `MCK` window).

### 1.3.3 ADPCM data port - `D/C` = H, written (playback) and read (recording)

`[READ]` `[87]` p. 139 point 2 = `[94]` p. 467 Table 2:

| bus | `D0` | `D1` | `D2` | `D3` | `D4` | `D5` | `D6` | `D7` |
|---|---|---|---|---|---|---|---|---|
| **4 bit** | `B0n` | `B1n` | `B2n` | `B3n` | `B0n+1` | `B1n+1` | `B2n+1` | `B3n+1` |
| **3 bit** | `*` | `B0n` | `B1n` | `B2n` | `*` | `B0n+1` | `B1n+1` | `B2n+1` |

4 bit: `B3` sign, `B2` MSB, `B1` 2SB, `B0` LSB; 3 bit: `B2` sign, `B1` MSB, `B0` LSB; sign 1 = waveform **descending**,
0 = **ascending**; `*` = pulled down externally (about 100 k-ohms). `[94]` p. 467: "data **`D0` through `D3` precedes**
data `D4` through `D7`"; for the 6295 "**connection must be changed to exchange `D0`-`D3` with `D4`-`D7`**". **Rule**:
6258 lower-index sample in the **low** nibble, 6295 in the **high** nibble (section 2.7), printed twice independently.
**`[ARBITRATION B3]`** `nib_sel` (row A8, section 1.13.1) toggles **every** `VCK` period (0 = the first nibble in time,
`D0`-`D3`); a new byte is taken every two periods = once per `MCK` period (section 1.5.3). **Never two samples in one
`VCK` period.** `[87]` p. 132: the `SAS1A`/`AW101` tools write the **opposite** order (test files only). `[READ]` `[94]`
p. 481, test data: "`0,3,3,7,F,7,F,4,C,4,C,4,0,9,C,8,1` repetitions of `4,0,9,C,8,1`" gives a 1.5 Vpp sine on a M5205
and "**must be nibble swapped for the 6258**"; example `D7~D0 : (30)HEX ; (73)HEX ; (7F)HEX ; (4F)HEX`: **a bench
sequence needing no reference**. `[UNKNOWN]` the nibble consumed in the **first** period after start (`[READ]` for
direction, `[ASSUMED]` for first-byte alignment): `P6258_FIRST_NIBBLE`.

## 1.4 `P0`-`P4`: the "initial pointers" - the link between the command and the step machine

The **only printed link between a writable register and the quantisation step machine**, the main gap of the project
(`docs/00-sources.md` section 9).

### 1.4.1 Everything the volumes say, verbatim

Four occurrences in 61 pages:
1. `[READ]` `[87]` p. 139: "P0 to P4: set the initialization pointers. (Normaly set to 'L')"
2. `[READ]` `[87]` p. 139, **status** legend: "P0 to P4: set initialization pointers"
3. `[READ]` `[94]` p. 479: "These are commands for start of recording, start of reproduction, stop of
   recording/reproduction, and setting of initial pointers. / Entering 'H' level makes each of these commands valid.
   / **However, 'L' level should be entered for initial pointers P0 through P4. If 'H' level is entered, the
   amplitude of the waveform for reproduction will be changed.**"
4. `[READ]` `[94]` p. 480 Table 6: "P0 ~ P4 ..... Setting of initial pointers (Always enter 'L'.)"

### 1.4.2 What follows, and what does not

**`[ARBITRATION B12/B13/D7]`** "32 starting points" does **not** imply "32 table entries": a 5-bit pointer can address
**part** of a longer table, as the measurement shows.

| Statement | Tag |
|---|---|
| **5 bits** = 32 states, **writable** (command `D3`..`D7`), per `[87]` alone **readable back** (status `D0`..`D4`) | `[READ]`, `[COMPUTED]` |
| Declared effect: **amplitude of the waveform in playback**; normal value **all zero** | `[READ]` `[94]` p. 479, both volumes |
| "table", "index", "step", "quantization" **never appear next to P0-P4**; no value tied to any combination | `[READ]` (absence) / `[UNKNOWN]` |
| The step table has **49 entries** (section 1.4.3) | `[MEASURED]` `docs/06-step-table.md` at the pins of **two** independent black-box references (identical md5 of the increments), **confirmed against paper** by `docs/07-sine-gate.md` (three manufacturer amplitudes at **-0.6 %**, **-1.2 %**, **+1.6 %** vs **+-10 %** tolerance, period **exactly 6 samples**) |
| **49** rests on the **plateau** at the top (increments stop changing at step 47) | `[MEASURED]`, a behaviour **of those implementations**: stated, not hidden |
| `P0`-`P4` choose **the starting state among 32**, not the **length** | `[READ]` p. 479: *"initial pointers"* |
| The 5 bits **do not contradict** the 49 | `[INTERPRETATION]`, on the `[ASSUMED]` that `P0`-`P4` **are** the step index (section 1.12.5) |
| Indices **32..48 unreachable by the command** | `[COMPUTED]` `ptr <= 31 < 49` |

**Provenance** (`[ARBITRATION CR1]`, the author's decision: a black box is analysed at its output, never its code, as
for the 68000): pin measurement is the authorised method (also used for the 68000 CPU and the FM core). The **form**
of the law comes from a **rule family declared before the run** from the printed formula; the measurement only picked
the winner (**49/49 steps** for the "per term" form, **at most 32/49** for the single-truncation family).

### 1.4.3 How the RTL is written so that this `[UNKNOWN]` does not block

The pointer is the **initial index of the step machine**; the table is an external parameter. **`[ARBITRATION B12]`**
definitive names and values of SPECIFICATION section 0.3 (`rtl/rmOKIADPCM_steps.svh`):

```systemverilog
    // --- interface towards the step machine, one for all variants ---
    // P_STEP_N    number of entries of the step table   2..64, default 49  [MEASURED] docs/06
    // P_STEP_W    width of one entry, in bits           11                 [COMPUTED] from the maximum 1552
    // IXW         width of the index                    6                  [COMPUTED] $clog2(49) = 6
    // P_STEP_TBL  the 49 entries, in units of S (S = 4D)                   [MEASURED] docs/06
    // P_IDX_DELTA index offset for magnitude B2B1B0 = 0..7                 [MEASURED] docs/06
    // P_RST_IDX   index after reset                     0                  [MEASURED] on the reference,
    //                                                                      [UNKNOWN] on silicon
    //  P_STEP_TBL = '{  16,  17,  19,  21,  23,  25,  28,  31,  34,  37,
    //                   41,  45,  50,  55,  60,  66,  73,  80,  88,  97,
    //                  107, 118, 130, 143, 157, 173, 190, 209, 230, 253,
    //                  279, 307, 337, 371, 408, 449, 494, 544, 598, 658,
    //                  724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552 };   // 49 entries
    //  P_IDX_DELTA = '{ -1, -1, -1, -1, +2, +4, +6, +8 };   // held at 0 and at 48, independent of the sign
    // the command pointer enters here, and ONLY here:
    //   initial_idx = P6258_PTR_TO_INDEX(ptr[4:0])
```

`[COMPUTED]` `P_STEP_W = 11` (2048 > 1552 > 1024), `IXW = 6` (64 > 49 > 32), `P_STEP_N` range `2..64`. **Definitive
names** (`[ARBITRATION B12/C8]`; older notes may use the earlier ones, never the RTL): `P_STEP_TBL` (was `P_STEP_TAB`),
`P_IDX_DELTA[8]` (was `P_STEP_UP[16]`), `P_RST_IDX` (was `P_STEP_RESET`), `P_OVF` enum `WRAP`/`SAT`/`MSB_INJECT` (was
`P_OVF_LAW`), `idx` 6 bits (was `step_idx`, 5), `s_cur` 11 bits per channel (new), and the unified names of
`docs/13-parametric-structure.md` section 4.4: **`P6258_SA`** (default 0; was `P6258_STANDALONE`) and **`P_SER_EN`**
(default 1; was `P6258_SERIAL`). `P6258_PTR_TO_INDEX` has three forms, chosen by `P6258_PTR_LAW`:

| Value | Law | When |
|---|---|---|
| `0` = `DIRECT` | `initial_idx = {1'b0, ptr[4:0]}`, zero extension at the **top**, **no limiting** | default. `[ARBITRATION B13]`: `ptr <= 31 < 49`; `[COMPUTED]` cost **zero, a wire**; indices 32..48 unreachable |
| `1` = `ZERO` | `initial_idx = P_RST_IDX` (= 0); pointer **stored and readable but inert** | before the law is known: with `ptr = 0` (normal use) identical by construction |
| `2` = `TABLE` | `initial_idx = P6258_PTR_MAP[ptr]`, 32-entry parametric table | when a measurement gives the law |

**Invariant / first gate**: with `ptr = 0` the three laws agree, so **the 6258 is complete even with the law
unknown**. **Filled by**: amplitude after start for the 32 combinations at constant nibble (distinct amplitudes =
entries; correspondence = `P6258_PTR_MAP`). **Never by analogy with another chip.**

## 1.5 Bus timing - CPU version

`[READ]` `[87]` p. 133, `[94]` p. 448-449; `VDD = 4.5 - 5.5 V`, `Ta = -40 - +85 °C`, **`fosc = 4.096 MHz`,
`fs = 8.0 kHz`**. The editions agree **except four values** (column "1994"). `[COMPUTED]` `fosc cycles = t x 4.096 MHz`,
`96 MHz cycles = t x 96 MHz`.

| # | Parameter (printed text) | Note | Symbol | Min | Typ | Max | U | 1994 | fosc cycles | 96 MHz cycles |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | VCK high period | 1 | `tVH` | - | 1/fs x 0.5 = 62.5 | - | µs | = | **256** | 6000 |
| 2 | VCK low period | 1 | `tVL` | - | 1/fs x 0.5 = 62.5 | - | µs | = | **256** | 6000 |
| 3 | MCK high period | 2 | `tMH` | - | **39.1** | - | µs | = | **160** | 3754 |
| 4 | MCK low period | 3 | `tML` | - | **210.9** | - | µs | = | **864** | 20246 |
| 5 | VCK raise to MCK raise time | 2 | `tVM` | - | **19.5** | - | µs | = | **80** | 1872 |
| 6 | Set-up to MCK fall, ADPCM data **read** | 2 | `tRMS` | **15** | - | - | µs | = | 61.4 | 1440 |
| 7 | Hold from MCK fall, **read** | 2 | `tRMH` | **55** | - | - | µs | = | 225.3 | 5280 |
| 8 | Set-up to MCK fall, **write** | 2 | `tWMS` | **70** | - | - | µs | = | 286.7 | 6720 |
| 9 | Hold from MCK fall, **write** | 2 | `tWMH` | **2** | - | - | µs | = | 8.2 | 192 |
| 10 | `RD` pulse width | | `tRR` | **250** | - | - | ns | = | - | **24** |
| 11 | `D/C` set-up to `RD` fall | | `tDCR` | **50** | - | - | ns | = | - | **4.8** |
| 12 | `D/C` hold from `RD` rise | | `tRDC` | **100** | - | - | ns | = | - | **9.6** |
| 13 | `CS` set-up / hold to `RD` | | `tCR` | **50** | - | - | ns | **0** | - | 4.8 -> 0 |
| 14 | Data stabilization after `RD` fall | | `tDRE` | - | - | **200** | ns | = | - | **19.2** |
| 15 | Data floating after `RD` rise | | `tDRF` | 10 | - | 200 | ns | = | - | 1 ... 19.2 |
| 16 | `WR` pulse width | | `tWW` | **250** | - | - | ns | = | - | **24** |
| 17 | `D/C` set-up to `WR` fall | | `tDCW` | **50** | - | - | ns | = | - | 4.8 |
| 18 | `D/C` hold from `WR` rise | | `tWDC` | **100** | - | - | ns | = | - | 9.6 |
| 19 | `CS` set-up / hold to `WR` | | `tCW` | **50** | - | - | ns | **0** | - | 4.8 -> 0 |
| 20 | Data set-up to `WR` **rise** | | `tDWS` | **100** | - | - | ns | = | - | 9.6 |
| 21 | Data hold from `WR` **rise** | | `tDWH` | **150** | - | - | ns | **30** | - | 14.4 -> 2.9 |
| 22 | From `AC` fall to START command | 2 | `tAS` | **16** | - | - | **ms** | = | 65536 | 1536000 |
| 23 | START command set-up to `VCK` rise | 2 | `tWVS` | **4** | - | **120** | µs | = | 16.4 ... 491.5 | 384 ... 11520 |
| 24 | STOP command hold to `VCK` rise | 2 | `tWVP` | **4** | - | **120** | µs | = | 16.4 ... 491.5 | 384 ... 11520 |
| 25 | From `VCK` fall to `RECM` rise | | `tVRR` | 0 | - | **2** | µs | = | 8.2 | 192 |
| 26 | From `VCK` fall to `RECM` fall | | `tVRF` | 0 | - | **2** | µs | = | 8.2 | 192 |
| 27 | From `AC` fall to `DAOUT` = 1/2 VDD | 2 | `tDAS` | - | **15.6** | - | **ms** | = | 63898 | - |
| 28 | From START command to `PLAYM` rise | | `tWPR` | 0 | - | **4** | µs | = | 16.4 | 384 |
| 29 | From STOP command to `PLAYM` fall | 2 | `tWPF` | 0 | - | **2** | µs | = | 8.2 | 192 |
| 30 | From STOP command to START command | 1 | `tSPT` | **260** | - | - | µs | = | 1064.9 | 24960 |
| 31 | Clock duty on `XT` | | `fDUTY` | 40 | 50 | 60 | % | **1994 only** | - | - |

Notes (1987 / 1994): 1 = proportional to fs ("Raising fs extends the time"); 2 = proportional to fosc ("Raising fosc
shortens the time"); 3 = "two times the sampling period minus tMH".

### 1.5.1 The four values that change between editions

| Symbol | 1987 | 1994 | What is done |
|---|---|---|---|
| `tCR` | 50 ns min | **0 ns** | **driver requirements**: the RTL must **tolerate** them; worst case (0 ns) taken |
| `tCW` | 50 ns min | **0 ns** | same |
| `tDWH` | 150 ns min | **30 ns** | same: 2.9 cycles, data may vanish **3 cycles** after the `WR` rise (section 1.6) |
| `fDUTY` | absent | 40/50/60 % | outside the boundary (section 0.1) |

**`[CORRECTED in 1.1]` `tCW` = 0 on the 6258: `CS` may rise together with `WR`.** The table above asks to tolerate the
worst case (0 ns), but the RTL read `cs_n` in the first sample with `wr_n` high: a CPU that releases `CS` and `WR` in
the same clock lost the write (`[MEASURED]` START command lost with `cs_n` held for 0 edges, taken from 1 upwards). Now
the level of `cs_n` in the **last sample in which `wr_n` was low** counts (`cs_q3`, in the place of `rd_q3`, which was
not used: same flip-flop, same save-state field), as on the 6295 (section 2.10). The instant of the command is
unchanged; data and `D/C` are sampled in the same clock as before (the data has to hold for 3 edges).

### 1.5.2 Consistency of the numbers - checks that hold

`[COMPUTED]`, to be RTL asserts: (1) `tMH + tML` = **250.0 µs** = **two sampling periods** at 8 kHz, i.e. `MCK = fs/2`
(`[94]` p. 461); 160 + 864 = **1024** = 2 x 512 fosc periods. (2) `tVH + tVL` = 125.0 µs half and half: **`VCK` at
50%** (also `[94]` p. 492: 128 µs high in 256.4 µs at 3.9 kHz). (3) `tVM + tMH` = 58.6 µs < `tVH` = 62.5 µs: **the
`MCK` fall lies inside high `VCK`**. (4) `tSPT` = 260 µs = **2.08 sampling periods**: about two samples between STOP
and START. **Point 3 is a trap**: `[87]` p. 135 draws the `MCK` fall across the `VCK` fall, `[94]` p. 451-452 inside
the low phase; **neither is to scale - the numbers are used**, counted in fosc periods from the `VCK` rise (section
1.7.3).

### 1.5.3 Transfer windows: when the CPU may read and write ADPCM data

`[READ]` `[87]` p. 135, `[94]` p. 449-450; reference edge **the `MCK` fall**:

```
   read (recording):  [ MCK_fall - tRMS , MCK_fall + tRMH ] = [ -15 µs , +55 µs ] = 70 µs = 287 fosc periods
   write (playback):  [ MCK_fall - tWMS , MCK_fall + tWMH ] = [ -70 µs , +2 µs ]  = 72 µs = 295 fosc periods
```

`[94]`: "**Status reading may be performed anywhere**", "**Command write may be performed anywhere**". **The windows
are a contract towards the CPU, not a filter**: the chip takes the data at the `WR` rise whenever it comes (outside
the window it consumes a byte twice or skips one). **No acceptance condition in RTL**: only `MCK` with the right timing.
`[UNKNOWN]` underrun / overrun: `P6258_STARVE_LAW`.

## 1.6 Wait states: there are none

`[READ]` (absence, 61 pages, both editions): **no `WAIT` / `READY` / `BUSY` pin**; the transfer is "**synchronized to
MCK**" (`[94]` p. 480), and in the 80C85A schematics (`[87]` p. 151, `[94]` p. 493) `MCK`, `RECM`, `PLAYM` drive the
**interrupt inputs** `RST5.5`, `RST6.5`, `RST7.5`: an interrupt, not a handshake. **Rule**: no wait port, no stall; the
read data is the output register.

### 1.6.1 How the bus is sampled at 96 MHz - the part that decides the slack

The bus is **asynchronous** to `cen_osc`. Five mandatory rules:
1. **Two register stages** on `cs_n`, `rd_n`, `wr_n` at 96 MHz without `cen`; a third for the edge:
   `wr_rise = wr_q2 & ~wr_q3`.
   Since 1.1 a third register on `cs_n` (`cs_q3`) gives the level of `CS` with `WR` still low: the write counts with
   `wr_rise && !cs_q3` (section 1.5.1), no longer with `!cs_q2`.
2. **Data and `D/C` are sampled, not synchronised**: `if (wr_rise && !cs_q2) data <= d_i;` with `d_i` unsynchronised,
   legal because the data is stable `tDWS` = 100 ns (9.6 cycles) before the `WR` rise and `tDWH` = 30 ns (2.9 cycles)
   after (`[COMPUTED]` section 1.5).
3. **Never an asynchronous latch, never `always @(posedge wr_n)`**: one clock.
4. **No combinational logic between bus and state machine**: the decoded command is registered and read at the next
   `cen_osc`; the bus path never crosses the ADPCM core.
5. **`d_o` comes from a register**, updated **continuously** with the object selected by `dc`; `rd_n` drives **only**
   `d_oe` (`tDRE` = 19.2 cycles of margin). `[COMPUTED]` no combinational path from a bus input to an output pin; cost
   8 register bits (row B4).

`[UNKNOWN]` a `WR` rise with `CS` **high** ("Use of data bus is inhibited"); `[ASSUMED]` ignored: `P6258_CS_GATES_WR` = 1.

## 1.7 Clock generation and division

### 1.7.1 The sampling frequencies

`[READ]` `[94]` p. 466 Table 1, in dividers (the RTL form):

| `SAM1` | `SAM2` | divider | fs at 4.096 MHz `[READ]` `[94]` p. 459, 463 | fs at 4.000 MHz `[COMPUTED]` |
|---|---|---|---|---|
| L | L | **fosc / 1024** | 4.0 kHz | 3906.25 Hz |
| H | L | **fosc / 768** | 5.3 kHz | 5208.33 Hz |
| L | H | **fosc / 512** | 8.0 kHz | 7812.5 Hz |
| H | H | **inhibited** | - | - |

`[COMPUTED]` 4096000/1024 = 4000.0, /768 = 5333.3, /512 = 8000.0 Hz: hold. fosc range 4-8 MHz (`[94]` p. 466); at
8 MHz up to "**fs = 15.6 kHz**" (`[87]` p. 152; `[COMPUTED]` 8000000/512 = 15625). `[ASSUMED]`: `[87]` p. 147-152 calls
the pins **`S1`/`S2`**; same fs, but no volume says they are the same pins (one 2-bit input either way). **Bit order**:
`sam[0] = SAM1`, `sam[1] = SAM2`; `divider = sam == 2'b00 ? 1024 : sam == 2'b01 ? 768 : sam == 2'b10 ? 512 :
INHIBITED`. `[UNKNOWN]` `SAM1 = SAM2 = H`: `P6258_SAM_HH`, default 0 = `VCK` stopped (`[MEASURED]` on the 5205
black-box reference for its own inhibited code, `[ASSUMED]` here; the 6258 reference: Appendix B.1).

### 1.7.2 `VCK`

| Fact | Tag | Page |
|---|---|---|
| `VCK` outputs the selected sampling frequency; **always runs while `AC` is low**, standby included | `[READ]` | `[94]` p. 460, 461 |
| `VCK` at **50%** | `[READ]` + `[COMPUTED]` | `[87]` p. 133, `[94]` p. 492 |
| Before START `VCK` **already runs**, `MCK` is **low and still** | `[READ]` | `[87]` p. 136, `[94]` p. 451-452 |
| **ONE nibble (= ONE sample) per `VCK` period**; one **byte** every **two** periods = **one per `MCK` period** | `[READ]` (`fs = fVCK`, `MCK = fs/2`) + `[COMPUTED]` + `[MEASURED]` | `[94]` p. 461; Appendix B.1 |

**`[ARBITRATION B3]`** 2 samples per byte (`[READ]` Table 2) and 1 sample per `VCK` period (`fs = fVCK`) give 2 periods
per byte; the `MCK` period (250.0 µs = 1024 fosc periods) is two `VCK` periods: the **only** reading consistent with
both printed sentences. `[MEASURED]` one data request every **2.000** samples at all dividers. Two nibbles per period
would **halve every sound and raise it an octave**: the first check if the chip "plays fast". **Counter** on `cen_osc`
to `divider-1` (**10 bits**). **`[ARBITRATION B10]` `vck` is a REGISTER** (row A6) loaded with `vck <= (count <
divider/2)`: an output pin (also on 5205, 5218, 6585) always comes from a register (section 6.1 rule 1); it enters the
savestate. **`[ARBITRATION B2]` The two instants:**

| Instant | Parameter | Default | What it does | Tag |
|---|---|---|---|---|
| **nibble capture** | `P6258_CAP_T` | **`DIV/2`** = `VCK` **fall** | `ld_stb` to the core in **every** `VCK` period | `[ASSUMED]` |
| **sample output** | `P6258_OUT_T` | **0** = `VCK` **rise** | `out_stb`: `pcm_r <= pred`, **one full period of latency** | `[ASSUMED]` |

`[COMPUTED]` the CPU write is guaranteed within `tVM + tMH + tWMH` = 80 + 160 + 8.2 = **248.2** fosc periods of the
`VCK` rise carrying `MCK` (`[87]` p. 133); `DIV/2` = **256 / 384 / 512** > 248.2 at every divider: no race. Capture at
the fall + output at the next rise = one period, as the start figures show (`[87]` p. 136, section 1.7.4). **Neither
changes the sample values**, only the cycle comparison (not the gap 0 on values). `[UNKNOWN]` which phase is "high" on
the pin (overlined trace in some figures): `P6258_VCK_POL` = 0 (high in the first half).

### 1.7.3 `MCK` - the secondary clock at half the sampling frequency

| Fact | Tag | Page |
|---|---|---|
| `MCK` = **fs / 2**, CPU version only; period = **2 `VCK` periods** | `[READ]` + `[COMPUTED]` | `[94]` p. 461; `[87]` p. 135 |
| **Rises** `tVM` = 80 fosc periods after a `VCK` rise (count 0, the "even" rise, section 1.7.4); **falls** `tMH` = 160 later, at count 240; low for the rest of the 2 periods | `[READ]` + `[COMPUTED]` | `[87]` p. 133 |
| **Low and still** in standby | `[READ]` | `[87]` p. 136, `[94]` p. 451-452 |

`tVM`, `tMH` are "proportionate to fosc": **fosc-period counts**, not rescaled with fs; parametric (`P6258_TVM` = 80,
`P6258_TMH` = 160) because they are table typ values. `[COMPUTED]` at 8 kHz the fall is at 240 of 512, **inside high
`VCK`** (against the drawings). **`[ARBITRATION B3]`** one byte per `MCK` period, `ld_stb` in both `VCK` periods,
`nib_sel` picks the nibble: the core runs **7 micro-steps per `VCK` period** (SPECIFICATION section 0.2), **not 14**.

### 1.7.4 The phase: the instant of the first pulse after start

`[READ]` `[87]` p. 136, `[94]` p. 451-452; "1st" = the `VCK` rise closing `tWVS`:

| Fact | Playback | Recording |
|---|---|---|
| START captured on the `WR` rise with `D/C` = L; `tWVS` = 4...120 µs to the **next `VCK` rise** | yes | yes |
| **First `MCK` pulse** (first data transfer) | **2nd** `VCK` rise | **4th** `VCK` rise |
| Valid output (`DAOUT`) | from about the **3rd** rise | from the **4th**, with the first `MCK` |
| `PLAYM` rises `tWPR` = 0...4 µs **after the START line**, before the `VCK` rise | yes | - |
| `RECM` rises after the **fall** of the first `VCK` pulse after START, within `tVRR` = 0...2 µs | - | yes |

`P6258_MCK_PHASE_PLAY` = **2**, `P6258_MCK_PHASE_REC` = **4** (`[READ]`; `[ASSUMED]` valid at every fs, figures at
8 kHz). `[MISPRINT]` the `[94]` p. 451 recording figure draws **`D1`** for START against Table 6 (`REC ST` = **`D2`**,
as `[87]` p. 136): **`D2`**. `[MISPRINT]` that figure's monitor is **`FECM`** in `[87]` and **`PLAYM`** in `[94]` (with
`tVRR` renamed `tWPR`): per the terminal list, **`RECM`**.

### 1.7.5 Stop

`[READ]` `[87]` p. 136, `[94]` p. 451-452, p. 480:

| Fact |
|---|
| STOP = `D0` (`SP`) high, `D/C` = L, captured on the `WR` rise; `tWVP` = 4...120 µs to the next `VCK` rise |
| After STOP **`MCK` emits no pulses** until the next START sequence |
| Recording: `RECM` falls within `tVRF` = 0...2 µs of the next `VCK` fall; playback: `PLAYM` falls within `tWPF` = 0...2 µs of the STOP line |
| "**`DAOUT` retains the level** at which recording or playing has been terminated, and its level is changed to 1/2 VDD **as soon as a start command is entered**" |
| STOP to new START: `tSPT >= 260` µs = `[COMPUTED]` 2.08 sampling periods at 8 kHz |

**Rule**: the predictor **holds** at stop and returns to the **centre** at start; the centre is `[UNKNOWN]`:
`P6258_CENTER` = `12'h800`, `[ASSUMED]` ("1/2 VDD" is analog). **`[ARBITRATION B6]`** via the core port
**`ch_init_stb`** (+ `ch_i`, constant on the 6258): `pred <= P_RST_PRED` (= `P6258_CENTER`), `idx <= P_RST_IDX`;
`[COMPUTED]` **about 1 LUT, zero flip-flops** (same constant as reset); only with `P_CH_INIT = 1` (1 on 6258 and 6295,
0 elsewhere); the same port implements `P6295_PHRASE_RESET` (section 2.11). The only printed return of the predictor
to a known value: a bench gate.

## 1.8 Reset - `AC`

| Fact | Tag | Page |
|---|---|---|
| `AC` **active HIGH**: initial state; `DAOUT` to **GND**; "**the flag for each channel is reset**" (channels 1-7); "**oscillation is stopped** if SRAM has been selected" | `[READ]` | `[94]` p. 458 |
| Minimum pulse **`tACP` = 2.0 µs** | `[READ]` | `[87]` p. 134 |
| Internal power-on reset; an external one is recommended | `[READ]` | `[94]` p. 458, 461 |
| CPU version: `AC` fall to START **`tAS` >= 16 ms**; to `DAOUT` = 1/2 VDD **`tDAS` = 15.6 ms** typ | `[READ]` | `[87]` p. 133 |
| Stand-alone: VSS to 1/2 VDD on `DAOUT`, **`tDAR` = 16 ms** typ | `[READ]` | `[87]` p. 134 |
| `AC` "H" to "L" "**gradually increases** the level until it reaches 1/2 VDD" | `[READ]` | `[94]` p. 462 |
| **`VCK` runs anyway** while `AC` is low | `[READ]` | `[94]` p. 461 |

`[READ]` (absence): **no reset diagram with edges counted on `VCK`** (unlike 5205/5218); reset is **only a level on
`AC`**. (1) **Simpler than the 5205/5218 machine**: no release synchronised to a `VCK` edge, no reactivation at the
second fall. **Do not copy the 5205 machine here.** (2) `tDAS`, `tDAR` are **analog output ramps** (outside the
boundary); `tAS` is a driver constraint; `[COMPUTED]` 16 ms = 65536 fosc periods suggests a 16-bit counter:
`[ASSUMED]`, not in RTL. (3) **State after reset** `[UNKNOWN]` except flags and output; the **step after reset is
printed for no variant** (`docs/00-sources.md` section 4): `P_RST_IDX`, `P6258_CENTER`. **Double tag**
(`[ARBITRATION C2/D2]`): `P_RST_IDX = 0` is `[MEASURED]` **on the 5205 black-box reference** - exactly the item where
that reference is declared **DIVERGENT** (items V5, V6 of its gate) - and **`[UNKNOWN]` on silicon**; harmless, since
`docs/07-sine-gate.md` shows the manufacturer sine waves start with codes that drive the index to the minimum within a
few samples. `[READ]` `[87]` p. 132, `[94]` p. 467: with SRAM in standby the oscillator stops and needs **20-30 ms** at
restart: outside the boundary, `P6258_OSC_WARMUP` = **0**.

## 1.9 Recording path

The stand-alone 6258 is a **recorder-player**, not a decoder; the path is documented and written.

### 1.9.1 The two sources of the sample

`[READ]` `[87]` p. 129:

| Mode | `IAD/EAD` = H (internal) | `IAD/EAD` = L (external) |
|---|---|---|
| `VI(SICK)` | `VI` = analog input | **`SICK`** = serial input clock |
| `VR(ADSI)` | `VR` = reference voltage | **`ADSI`** = serial input data |

### 1.9.2 Internal ADC: 8 bits, and it is outside our boundary

| Fact | Tag | Page |
|---|---|---|
| "On chip analog I/O circuits: **8-bit ADC and 10-bit DAC**" | `[READ]` | `[87]` p. 116 |
| ADC "of the **load comparison type**, which uses a capacitor"; `VI` connected "for **8 µs** each time the sampling frequency is given (**125 µs for 8 kHz** sampling)" | `[READ]` | `[94]` p. 464 |
| Capacitor **100-200 pF**; input impedance 10 kΩ to tens of MΩ; `VI` swings around **1/2 VR**, maximum `VR`, recommended 1/2 VR to VR | `[READ]` | `[94]` p. 464 |
| Input filter cut-off "**0.8 x 1/2 to 1/2** of the sampling frequency" (`[87]`: `fc = fs/2 x 0.85`) | `[READ]` | `[94]` p. 464, `[87]` p. 152 |

**No ADC in RTL**: a **numeric sample input** with enable, width `P6258_PCM_IN_W` = **12** (the serial path width;
`[87]` p. 115: external accuracy "**between 8 to 12 bits**"). `[UNKNOWN]` how 8 bits become 12: `P6258_ADC8_ALIGN` = 0
(left-aligned, zero LSBs: the external-path rule applied here, `[ASSUMED]`).

### 1.9.3 Serial input path: `ADSI` + `SICK`

`[READ]` `[87]` p. 129: **straight binary** PCM on `ADSI`, clock on `SICK`, each bit shifted in "**at the raising
edge**"; "In case **less than 12 bits are provided, the remaining lower order bits (LSB) must be clocked in as
zeros**." `[94]` p. 465: "Read data from `ADSI` **at the rise of `SICK`**."

| Element (`[87]` p. 129 / `[94]` p. 465 Figure 2-1) | Value |
|---|---|
| Cells on `ADSI` / `SICK` pulses | **12** (`MSB, 2SB, ..., 11SB, LSB`) / 12 |
| Minimum `SICK` period (1st to 2nd rising edge) | **> 2.0 µs** |
| 12th `SICK` rise to capture | **> 2.0 µs** |
| Capture of the word | **rising edge of `VCK`** ("DATA LATCHED INTO MSM6258" / "Reading of PCM data by LSI") |

**RTL**: **12-bit** shift register, MSB first, on the `SICK` rise; to the analysis register on the `VCK` rise; `SICK`
gets two synchroniser stages + edge detector (section 1.6.1). **Area trap**: the exact construct Quartus turns into
`altshift_taps` (possibly an M10K) with `AUTO_SHIFT_REGISTER_RECOGNITION` on (PART 5).

### 1.9.4 Serial output path: `DASO` + `SOCK`

`[READ]` `[87]` p. 129: each PCM bit on `DASO` is "**valid upon the falling edge**" of `SOCK`; `[94]` p. 465: "The
data from `DASO` **changes at the rise** of `SOCK`." Compatible; the review of the readings closes it by majority:
**changes on the rise, valid on the fall**.

| Dimension (`[87]` p. 129, "fosc = 4.096 MHz") | Printed | `[COMPUTED]` fosc periods |
|---|---|---|
| `VCK` rise to the **first falling edge** of `SOCK` | **7.8 µs** | 31.95 -> **32** |
| First falling edge to the first rise of `SOCK` | **3.9 µs** | 15.97 -> **16** |

`[MEASURED]`/`[COMPUTED]` 3.9 µs is the **period**: **`SOCK` = fosc/16 = 256 kHz** at 4.096 MHz (closed, not to be
re-opened); 12 x 16 = 192 fosc periods = 46.9 µs < 512 (125 µs) per sample at 8 kHz. **RTL**: /16 divider on
`cen_osc` (4 bits), 12-bit output shift register, 4-bit bit counter, first falling edge at 32 fosc periods:
`P6258_SOCK_DIV` = 16, `P6258_SOCK_START` = 32. `[READ]` external 12-bit AD and DA may be fitted (`[94]` p. 465), and
the internal 10-bit DAC is then "**disabled**" (`[87]` p. 115). `[UNKNOWN]` **analysis latency**: `P6258_ANA_LATENCY` =
1 `VCK` period (`[ASSUMED]` by analogy with the 5205 synthesis latency, `[READ]` 1 period). `[UNKNOWN]` the **quantiser
decision rule** (thresholds, rounding, saturation), published for no variant (`docs/00-sources.md` section 4): a core
matter, and the reason **the recording path is not completable at 100% against the data book**.

### 1.9.5 Voice-triggered start (`VDS`) - stand-alone only

`[READ]` `[94]` p. 472: with `VDS` = "H" voice is detected when "**the difference between the input amplitude for the
(n-1)-th sampling and that for the n-th sampling reaches a certain value**, and **if the number of occurrences reaches
a certain value**"; saving begins "**64-128 mseconds (fosc = 4.096 MHz, and fs = 8.0 kHz)**" later. p. 480 point 7:
with the CPU interface it "**cannot** be performed" internally (a `generate` gone with `P6258_SA = 0`). `[UNKNOWN]`
value and count: `P6258_VDS_DELTA`, `P6258_VDS_COUNT`, `P6258_VDS_LAG` (`[COMPUTED]` 512...1024 `VCK` periods at
8 kHz, `[UNKNOWN]` within the interval). p. 469: with `VDS` = H and flag "H", recording "can become **0.12 second
shorter**".

## 1.10 The output

| Fact | Tag | Page |
|---|---|---|
| `DAOUT` maximum **1023/1024 x VDD** -> 2^10 steps -> **internal 10-bit DAC**; staircase synchronous with fs; impedance **12-22 kΩ**, external low-pass needed | `[READ]` + `[COMPUTED]` | `[94]` p. 464 |
| `DAOUT` **sounds during recording too** (external mute needed) | `[READ]` | `[94]` p. 462 |
| In standby `DAOUT` to GND, "**pop noise is eliminated internally**" | `[READ]` | `[94]` p. 458 |
| Holds the level at stop, goes to 1/2 VDD at the next start | `[READ]` | `[94]` p. 480 |
| **Predictor** 12 bits; the serial paths carry 12 bits | `[READ]` | `[87]` p. 115, p. 129 |

**`[ARBITRATION C11]`** **one** output `snd[11:0]`, **12 bits**, natural binary, **silence at 2048**, on every shell; no
DAC-width parameter, no `dac10` port. Where the chip has a 10-bit DAC (5205, 5218, 6258) **the host uses `snd[11:2]`**.
Reasons: `[MEASURED]` the low 2 bits move on the 5205 reference's pins; truncating inside would lose the gap 0 (12-bit
comparison) and give a unified port per-variant widths; `docs/14-verification.md` G18: the 10 bits belong to the
converter.

`[UNKNOWN]` the overflow law (signed or unsigned). 5205: 12 bits **unsigned**, wraps modulo 4096 (`[87]` p. 30: "when
all 12 PCM bits become '1' ... returns to 'all bits zero'"); its reference **saturates signed** (`[MEASURED]` item V11:
divergent). 6258: "the bit overflow protection is **included**" (`[87]` p. 115), undescribed; the only mechanism
sentence is "**catched and re-routed as the MSB**" (`[87]` p. 30), **not a saturation**; "saturate" never appears.
**`[ARBITRATION C8]`** one name, one value per variant:

```systemverilog
    typedef enum { WRAP, SAT, MSB_INJECT } ovf_e;     // the parameter is called P_OVF
```

| Variant | `P_OVF` | Tag and basis |
|---|---|---|
| MSM5205 | **`WRAP`** | `[READ]` `[87]` p. 30 |
| MSM5218, **MSM6258**, MSM6585 | **`MSB_INJECT`** | `[INTERPRETATION]` of "catched and re-routed as the MSB". **Not a saturation** |
| MSM6295 | **`WRAP`** | `[UNKNOWN]`: *overflow*, *protection*, *saturation* appear in none of the 28 pages (section 2.9.4) |

**`SAT` exists and is the default nowhere** (a reference's form, from another variant: forbidden as default).
`[COMPUTED]` `WRAP` synthesises no corrector and saves a cone level (priority 1, timing). A core law, declared here
because the output port depends on it.

## 1.11 Stand-alone: channels, flags, pause

Sections 1.11 and 1.12 are entirely inside `generate if (P6258_SA)`.

### 1.11.1 The 8 channels

`[READ]` `[94]` p. 469 Table 3 (**`CA1` = LSB**):

| Channel | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|---|
| `CA1` | L | H | L | H | L | H | L | H |
| `CA2` | L | L | H | H | L | L | H | H |
| `CA3` | L | L | L | L | H | H | H | H |

`[READ]` `[94]` p. 468: each channel has a flag (FST); from the initial state "**channel 1 through channel 7 must be
used in that order**"; the external RAM is divided "in **2 K-bit steps**". Channel 0 (`[94]` p. 468, `[87]` p. 132):
"**FST is always set to the 'H' level**", data from the initial address, `A0`-`A18` "**initialized to all '0'**" and
counting up from START (`RAMS1 = L, RAMS2 = H, D/SRAM = L`); "`VDS` (voice detector) input goes to L".

### 1.11.2 The channel flag `FST`

`[READ]` `[94]` p. 469 Table 4, `[87]` p. 130:

| | `FST` = L | `FST` = H |
|---|---|---|
| **Recording** | **variable** time, ends with an `ST·SP` pulse. **Power-on state** | as long as the **previous recording**, **ends by itself**; `ST·SP` **ignored** |
| **Playback** | **inhibited**. Power-on state | possible |

`[MISPRINT]` `[94]` box "d" says "Recording is possible": it is **playback** (`[87]` p. 130). A recording overrunning
another recorded channel resets that flag (L), so it can no longer play (`[87]` p. 130). `FRST` = "H" clears the
selected flag, **standby only**, `tFRP` = 2.0 µs min (`[94]` p. 459). The flag is on `OVF(FST)` **in standby**, the 80%
overflow pulses in record/play (`[94]` p. 458): **one pin, two functions**, a mode-driven mux.

### 1.11.3 `ST·SP` and `PAUSE`

`[READ]` `tACP` = `tSTP` = `tPAP` = `tFRP` = **2.0 µs** min (`[87]` p. 134); internal pull-downs; `ST·SP` has "a
**chatter prevention circuit**" (`[94]` p. 459), `[UNKNOWN]` duration: `P6258_CHATTER` = **0** fosc periods (digital
inputs do not bounce). `[READ]` `[94]` p. 470 (Figure 7-10), `[87]` p. 131:

| Case | Behaviour |
|---|---|
| **Two** `PAUSE` pulses after start | first suspends, second resumes |
| **One** `PAUSE` pulse, then STOP | "**Preference of stop**": standby |
| `PAUSE` **in standby** (before START or after STOP) | **ignored** ("Invalid") |
| Second `ST·SP` pulse in recording with `FST` = H | **ignored** ("Invalid") |
| `RECM` during pause | **2 Hz clock** (`[94]` p. 458) |

`[UNKNOWN]` `SP` during pause ("Do not input SP command during PAUSE", CPU version too): `P6258_SP_IN_PAUSE` = 0
(ignored). **2 Hz of `RECM`**: `[COMPUTED]` from fosc 2048000 periods per period = **21 bits**; **in cascade on the
`VCK` divider** 4000 periods at 8 kHz = **12 bits** (9 saved) but scaling with fs (2000 at 4 kHz); `[UNKNOWN]` which:
`P6258_2HZ_SOURCE` ∈ {0 = from `VCK`, 12 bits; 1 = from fosc, 21 bits}, default 0.

## 1.12 Stand-alone: the external memory and the internal address RAM

The **only internal memory map** the volumes print, and **the part that puts M10K = 0 at risk**.

### 1.12.1 Memory selection

`[READ]` `[94]` p. 459 ("Madk ROM" in the volume is a misprint):

| `D/SRAM` | `RAMS1` | `RAMS2` | Connectable memory |
|---|---|---|---|
| H | L | L | 64K x 1 bit (64K DRAM) / 64K x 4 bit (256K DRAM) |
| H | H | L | 256K x 1 bit (256K DRAM) / 256K x 4 bit (1M DRAM) |
| H | L | H | 1M x 1 bit (1M DRAM) |
| H | H | H | **inhibited** |
| L | L | L | 64K SRAM, 64K ROM |
| L | H | L | 256K SRAM, 256K ROM |
| L | L | H | SRAM, EPROM, Mask ROM: "**Address pins `A0` through `A18` output binary data**" |
| L | H | H | **internal RAM access mode** (section 1.12.4) |

`[READ]` `[94]` p. 460, `[87]` p. 143:

| Memory type | Maximum | Address pins | Chip select pins |
|---|---|---|---|
| DRAM 64K x 1 / 64K x 4 | 11 sets | `A0` ~ `A7` | `A8` ~ `A18` |
| DRAM 256K x 1 / 256K x 4 | 8 sets | `A0` ~ `A8` | `A9` ~ `A16` |
| DRAM 1M x 1 | 2 sets | `A0` ~ `A9` | `A10` ~ `A11` |
| SRAM/ROM 8K x 8 (64K) | 6 | `A0` ~ `A12` | `A13` ~ `A18` |
| SRAM/ROM 32K x 8 (256K) | 4 | `A0` ~ `A14` | `A15` ~ `A18` |

A set is six or eight x1 DRAMs, or two x4 DRAMs; with binary output all of `A0`-`A18` are addresses. `[READ]` `[94]`
p. 475-476: "**RAS only refresh**"; DRAM up to **16 Mbit**; SRAM **1 Mbit** directly, **4 Mbit** with binary output
and an external decoder; data on **8 lines** at 4 bits, **6** at 3 bits (x1 DRAM count a multiple of 8 or 6).

### 1.12.2 Timing towards the memory

`[READ]` `[87]` p. 143-144 = `[94]` p. 476-477; "UNIT: MICROSEC."; fosc = 4.0 MHz, fs = 7.8 kHz.

| Diagram | Dimensions (µs) |
|---|---|
| **DRAM** (`[87]` DIAGRAM 3 / `[94]` Figure 17): `VCK`, `A8` (or `A9`), `RAS`, `A0~A7` (or `A0~A8`), `WE`, state band | `VCK` **64** / **64** (`[COMPUTED]` 128 µs = 1/7.8125 kHz); `RAS` pulses **4, 4, 24, 8**; `A8` (chip select) **4** after its fall, **2** between two near references; `A0~A7` cells `Rn`, `Rn+1`, `Rn+2`, `ROW` (**8**), `COLUMN` (**12**), `Rn+3`, "**Change of refresh address**"; `WE` low **8** (recording); internal read at **4** (playback); band "**Refresh**" / "**Data read/write**" / "**Refresh**"; (`[94]` only) **16** on the right |
| **High level** (`[87]` DIAGRAM 2 / `[94]` Figure 16) | `VCK` **64** / **64**; two chip selects held "H"; the third pulses low with **50** and **4** |
| **SRAM** (`[87]` DIAGRAM 5 / `[94]` Figure 19): `VCK`, `A0~A12` (or `A0~A14`), `WE`, internal read, `OE` | `VCK` **64** / **64**; `VCK` rise to address change **60**, to `WE` fall **48** (recording); `WE` low **8**; to internal read **52**; `OE` "H" recording, "L" playback |

`[COMPUTED]` x 4 for fosc periods: `VCK` 256 + 256 = 512 (fs = fosc/512, the `L,H` divider); address at **240**, `WE`
low **192**-**224**, read at **208**: `P6258_MEM_ADDR_AT` = 240, `P6258_MEM_WE_AT` = 192, `P6258_MEM_WE_W` = 32,
`P6258_MEM_RD_AT` = 208. **`[ARBITRATION B8]` The DRAM branch is DECLARED NOT WRITTEN:**

| `P6258_MEM` | State | Synthesised |
|---|---|---|
| **`NONE`** (default) | specified | no memory machine: the CPU version (what the X68000 needs) |
| **`SRAM_ROM`** | specified, complete | address at 240, `WE` low from 192 for 32, read at 208 |
| **`DRAM`** | **DECLARED NOT WRITTEN** | nothing: an **elaboration guard** refuses it |

The DRAM **dimensions** are printed, but **not the instant of each edge inside the `VCK` period**, nor **how many
refreshes per period** (`[READ]` absence, both editions): a machine built on them would be invented. It blocks nothing
(defaults `NONE`, `P6258_SA` = 0); the guard is **elaborative** (the build does not start instead of starting wrong),
`[COMPUTED]` **zero cells**; writable once a diagram gives the instants or a stand-alone reference is measured:

```systemverilog
    localparam int G_DRAM = (P6258_MEM == DRAM) ? -1 : 1;              // negative array size = elaboration error
    logic il_ramo_DRAM_del_6258_non_e_scritto [G_DRAM];               // see docs/12 section 1.12.2
    initial if (P6258_MEM == DRAM) $fatal(1, "P6258_MEM = DRAM is not specified: see docs/12 section 1.12.2");
```

`[READ]` `[94]` p. 477-478: playing a ROM with binary output, stop on `ST·SP` "**within 50 µs after**" `A14` (256K:
`A15`; 512K: `A16`) goes "H", **`tSPS` = 0~50 µs**; `[MISPRINT]` Figure 20 draws **`A13`**. A driver constraint.

### 1.12.3 Recording time

`[READ]` `[94]` p. 464: `time (sec) = 1.024 x RAM capacity (K-bit) / (fs (kHz) x bit length (3 or 4))`; two 256K
DRAMs, 4 kHz, 4 bits -> **32.7 seconds**. `[87]` p. 152 TIME TABLE (@4.096 MHz, 4-bit ADPCM):

| `S1` | `S2` | fs | bit-rate | SRAM | DRAM x1 | DRAM x4 | EPROM |
|---|---|---|---|---|---|---|---|
| L | L | 4.0 kHz | 16.0 kb/s | 23 s | 128 s | 64 s | 40 s |
| H | L | 5.3 kHz | 21.2 kb/s | 18 s | 97 s | 48 s | 30 s |
| L | H | 8.0 kHz | 32.0 kb/s | 12 s | 64 s | 32 s | 20 s |
| H | H | invalid | - | - | - | - | - |

`[COMPUTED]` the bit-rates hold (5.333 x 4 = 21.33 ≈ 21.2). Bench sizing only.

### 1.12.4 The internal address RAM - map and chain

Entered with `D/SRAM = L, RAMS1 = H, RAMS2 = H`. `[READ]` `[94]` p. 473, "10.1 Procedure for Writing Start/Stop
Addresses": `RAMS1` = H, `D/SRAM` = L, `RAMS2` = H, `REC/PLAY` = L gives direct access; select the channel on `CA1-3`;
**`D4`** = L = **start address write mode**; "Enter address data to **`D0`**, read clock signals (**18**) to **`D1`**,
and write signal to **`D5`**"; **`D4`** = H = **stop address write mode**, repeat; then the channel flag is set "H".
`[READ]` p. 474 Figure 14: `CA3, CA2, CA1, D4` -> `A3..A0` of the Internal RAM, `D5` -> its write; RAM outputs
`D12`..`D0`, with `D11..D0` (13 lines) into a **13-bit UP Counter**; `D0` (DATA) and `D1` (phi) feed an **18-bit S/P
SFR** whose MSB goes back into the RAM; an **8-bit UP Counter** and the 13-bit one feed a **Multi Plexer** driving
`A18`..`A0`.

**RAM address `A3..A0 = CA3, CA2, CA1, D4`** -> **16 words**: word `2c` = channel `c` start, `2c+1` = end, 13 bits each
(channels 0..7). `[READ]` p. 473: "the internal addresses are total **21-bit**: the low-order 8-bit and `D0` through
`D12`. However, the external addresses are **19-bit**: `A0` through `A18`" (with SRAM/ROM `D11`, `D12` unused);
"Write addresses in all the **thirteen bits `D0` through `D12`**"; `D12`, `D11` -> none, `D10` -> `A18` ... `D0` ->
`A8`. So: **13 high bits** loaded from the RAM and incremented by the 13-bit counter, **8 low bits** in the 8-bit
counter inside the block; 19 of the 21 bits go out. `[COMPUTED]` 2^8 x 8 = **2048 bits = 2 K-bit** per high step =
the "2 K-bit steps" of p. 468: **why the counter is 13 + 8**.

**`[ARBITRATION C3/V1]` The 21 bits are NOT a RAM word: they are 13 + 8** (the row that protects `M10K = 0`):

| Object | Bits | What it is |
|---|---|---|
| `iram_addr`, the internal RAM | **16 x 13 = 208** | start and end address of 8 channels |
| `cnt_lo` | **8** | a **separate counter** (row D4, section 1.13.4) inside the 256-byte block, **not RAM content** |
| full internal address | 13 + 8 = **21** | 21 bits of **address**, not of **word** |

`[COMPUTED]` a Cyclone V MLAB is **32 x 20**: `16 x 13` fits **one**; a 21-bit word would need two, or an **M10K**.
Zero cost (`cnt_lo` exists anyway); **208** bits, not 336. `[COMPUTED]` **printed discrepancy**: "thirteen bits"
against **18** clock pulses (Figure 13, point (4)) and an "**18-bit S/P SFR**"; no explanation (`[NOT PRESENT]`).
**RTL**: 18-bit shift register, 13 bits used: `P6258_SFR_W` = 18, `P6258_SFR_USED` = 13. Figure 13 driver constraints:
"**more than 10 µsec**" before the first pulse, after the 18th and after a `D4` change; "**more than 4 µsec**" between
pulses 13-14, 15-16 and between groups. `[READ]` p. 479: "**more than seven words can be recorded**" under
microcomputer control; the external SRAM "cannot be reproduced unless MSM6258 itself is backed up": **persistent chip
state**, in the savestate (PART 6).

### 1.12.5 The 5 bits from the internal RAM to the ADPCM block - the most interesting finding of this section

`[READ]` `[87]` p. 117 (stand-alone block diagram, in the reading notes): the RAM is labelled **`RAM (13 x 16b / 5 x
8b)`**, with **5 bits going to the ADPCM block**.

| Reading | Tag |
|---|---|
| Two parts: **13 bits x 16 words** and **5 bits x 8 words** | `[READ]` (label) |
| 13 x 16 = start/end of 8 channels (section 1.12.4); 5 x 8 = **five bits per channel** to the ADPCM block | `[COMPUTED]` + `[READ]` |
| `P0`-`P4` are also five bits that "change the amplitude of the waveform in playback" | `[COMPUTED]` on the number |
| That they are the same register | **`[ASSUMED]`**, no page says it |

If true, the "initial pointers" are a **stored per-channel value** (the starting step index of that recording): the
only hypothesis explaining both 5-bit fields and the amplitude sentence, hence the first to test. **Until measured:
`P6258_PTR_LAW` (section 1.4.3) and `P6258_PTR_PER_CHANNEL` (PART 4, default 0 = one global register).**
**`[ARBITRATION D7]`**: 49 entries = `[MEASURED]` (`docs/06-step-table.md`, `docs/07-sine-gate.md`); 5 bits not
contradicting 49 = `[INTERPRETATION]`; `P0`-`P4` = step index = `[ASSUMED]`. Earlier statements in `docs/10-core.md`
sections 7.1 and 13, `docs/14-verification.md` G14 and `docs/13-parametric-structure.md` section 4.6.1 ("the 49 must
be treated as non-existent") are superseded by `docs/06-step-table.md` plus `docs/07-sine-gate.md`.

## 1.13 INVENTORY OF THE INTERNAL STATE OF THE 6258 - bit by bit, and where it goes

`M10K = 0` is **primary** and the 6258 is the only variant with an **internal memory**. `REG` = ALM flip-flops
(M10K = 0 guaranteed); `MLAB` = ALM LUTRAM via `ramstyle = "MLAB"` (M10K = 0 guaranteed, uses memory ALMs); `M10K` =
**FORBIDDEN**, in no row. An MLAB is not an M10K; the risk is the fitter choosing M10K, hence an **explicit** attribute
on every array (PART 5): a sibling project got **2 M10K per instance** without one.

### 1.13.1 Group A - core and timing, present in ALL variants

**`[ARBITRATION B4]`** split into **A-core** (the core's inventory, identical on 5205, 5218, 6258 with `P_NCH = 1`)
and **A-boundary** of the 6258:

| # | State | Bits | Purpose | Where |
|---|---|---|---|---|
| N1 | `pred` | **12** | predictor `X(n)` (`[87]` p. 115; section 2.9.1 for the other variants) | `REG` |
| N2 | `idx` | **6** | step-table index, `IXW` = `$clog2(49)` | `REG` |
| N3 | `s_cur` | **11** | step in force, units of `S` (`S = 4D`), loaded in the last micro-step of the **previous** sample (`P_D_REG = 1`) | `REG` |
| N4 | `pcm_r` | **12** | output register: one-period delay (section 1.7.2, `P6258_OUT_T`) | `REG` |
| N5 | `acc` | **13** | accumulator, `W_ACC` = 13 where the 3-bit mode exists (5205, 5218, 6258) | `REG` |
| N6 | `lc_r` | **4** | captured nibble `Ln` = `{sgn, m[2], m[1], m[0]}`, **sign inside** (no separate `sgn`) | `REG` |
| N7 | `st` | **4** | sequencer state, nine states `S_IDLE..S_WR` (`docs/10` section 8.1) | `REG` |
| | **A-core subtotal** | **61** | | |
| A5 | `fs_cnt` | **10** | fs divider, counts to 1023 (section 1.7.1) | `REG` |
| A6 | `vck` | **1** | `VCK` level, **a register** (`[ARBITRATION B10]`) | `REG` |
| A7 | `mck`, `mck_half` | **2** | `MCK` level and "even `VCK` rise" (section 1.7.3) | `REG` |
| A8 | `nib_sel` | **1** | nibble being consumed, toggles every `VCK` period (section 1.3.3) | `REG` |
| A9 | `mode` | **2** | standby / recording / playback / pause | `REG` |
| A10 | `mck_phase_cnt` | **3** | `VCK` rises after START, up to 4 (section 1.7.4) | `REG` |
| | **A-boundary subtotal** | **19** | | |

### 1.13.2 Group B - CPU bus, present in the 6258 (both versions) and in the 6295

| # | State | Bits | Purpose | Where |
|---|---|---|---|---|
| B1 | synchronisers `cs_n`, `rd_n`, `wr_n` | **6** | 2 stages each at 96 MHz (section 1.6.1) | `REG` |
| B2 | `wr_q3`, `cs_q3` | **2** | third stage: edge of `WR`; level of `CS` with `WR` still low (since 1.1, section 1.5.1; `rd_q3`, unused, before) | `REG` |
| B3 | `d_in_lat` | **8** | data captured on the `WR` rise | `REG` |
| B4 | `d_out` | **8** | output register, updated continuously (section 1.6.1 point 5) | `REG` |
| B5 | `cmd_sp`, `cmd_play`, `cmd_rec` | **3** | command bits as one-cycle-delayed pulses | `REG` |
| B6 | `ptr` | **5** | pointers `P0`-`P4` (section 1.4) | `REG` |
| B7 | `st_voice`, `st_recplay` | **2** | 1987 status bits; **not synthesised with map 94** (`[ARBITRATION V7]`) | `REG` |
| B8 | synchroniser `ac` | **2** | two stages; the reset machine reads the **second**, never the pin (`[ARBITRATION B11]`) | `REG` |
| B9 | `dc_lat` | **1** | `D/C` captured with the edge | `REG` |
| | **Subtotal B** | **37** with the 1987 map, **35** with the default (map 94) | | |

### 1.13.3 Group C - serial paths of the 6258 (`P_SER_EN`)

| # | State | Bits | Purpose | Where |
|---|---|---|---|---|
| C1 | `adsi_sr` | **12** | input shift register, MSB first (section 1.9.3). **Memory-inference risk** | `REG`, `AUTO_SHIFT_REGISTER_RECOGNITION OFF` |
| C2 | synchroniser `sick` + edge | **3** | `SICK` is asynchronous | `REG` |
| C3 | `pcm_in` | **12** | analysis word, transferred on the `VCK` rise | `REG` |
| C4 | `daso_sr` | **12** | output shift register (section 1.9.4). **Same risk** | `REG`, same |
| C5 | `sock_div` | **4** | /16 divider for `SOCK` | `REG` |
| C6 | `sock` | **1** | `SOCK` level | `REG` |
| C7 | `sock_bit` | **4** | counter of the 12 bits | `REG` |
| | **Subtotal C** | **48** | | |

### 1.13.4 Group D - stand-alone only (`P6258_SA = 1`)

| # | State | Bits | Purpose | Where |
|---|---|---|---|---|
| D1 | `iram_addr[16][13]` | **208** | internal RAM, start/end of 8 channels (section 1.12.4) | **`MLAB`** (section 1.13.6) |
| D2 | `iram_ptr[8][5]` | **40** | 5 bits per channel to the ADPCM block (section 1.12.5); only with `P6258_PTR_PER_CHANNEL = 1` | `REG` |
| D3 | `cnt_hi` | **13** | high address counter, loaded from D1 | `REG` |
| D4 | `cnt_lo` | **8** | low address counter (256 bytes = 2 K-bit per step) | `REG` |
| D5 | `sfr` | **18** | serial/parallel shift register of the address write (section 1.12.4). **Third inference risk** | `REG`, `AUTO_SHIFT_REGISTER_RECOGNITION OFF` |
| D6 | `sfr_cnt` | **5** | counter of the 18 pulses | `REG` |
| D7 | `fst[8]` | **8** | channel flags (section 1.11.2) | `REG` |
| D8 | `ca_lat` | **3** | channel captured at start | `REG` |
| D9 | `a_out` | **19** | address output register (for slack) | `REG` |
| D10 | synchronisers + edge of `stsp`, `pause`, `frst` | **9** | three asynchronous pulse inputs, 3 stages each | `REG` |
| D11 | `pause_state` | **1** | suspended / running (section 1.11.3) | `REG` |
| D12 | `hz2_cnt` | **12** | 2 Hz generator for `RECM`, **in cascade on `VCK`** (21 bits from fosc) | `REG` |
| D13 | `hz2` | **1** | 2 Hz level | `REG` |
| D14 | `vds_cnt` | **8** | voice-detector occurrence counter (`[UNKNOWN]`, section 1.9.5) | `REG` |
| D15 | `vds_prev` | **12** | previous sample for the n / n-1 difference (`[94]` p. 472) | `REG` |
| D16 | `vds_lag` | **10** | 64-128 ms = 512...1024 `VCK` periods | `REG` |
| D17 | `refresh_addr` | **10** | DRAM "RAS only refresh" address; only with `P6258_MEM = DRAM` | `REG` |
| D18 | `mem_fsm` | **4** | memory cycle machine (refresh / read-write / refresh) | `REG` |
| D19 | `rec_len[8]` | **0** | recorded duration is **not separate state**: it is the end address in D1 | - |
| | **Subtotal D** | **389** | `[ARBITRATION B4]` | |

`[COMPUTED]` 208 + 40 + 13 + 8 + 18 + 5 + 8 + 3 + 19 + 9 + 1 + 12 + 1 + 8 + 12 + 10 + 10 + 4 + 0 = **389** (a
hand-written 418 was once wrong here: totals **must be derived `localparam`s**, section 6.2). In the compiled
configuration (`SRAM_ROM`, `P6258_PTR_PER_CHANNEL = 0`) D2 (40), D17 (10) and 2 bits of `mem_fsm` drop:
**389 - 40 - 10 - 2 = 337**.

### 1.13.5 The totals

**`[ARBITRATION B4]`**, sums of sections 1.13.1-1.13.4:

| Configuration | A-core | A-boundary | B | C | D | **State bits** | Savestate words |
|---|---|---|---|---|---|---|---|
| **6258 CPU without serial paths** (`P_SER_EN = 0`) | 61 | 19 | 35 | - | - | **115** | **4** |
| **6258 CPU with serial paths** (`P_SER_EN = 1`) | 61 | 19 | 35 | 48 | - | **163** | **6** |
| **6258 stand-alone** (`SRAM_ROM`, `P6258_PTR_PER_CHANNEL = 0`, `P_SER_EN = 1`) | 61 | 19 | 35 | 48 | 337 | **500** | **26** |
| 6258 stand-alone with **all** group-D rows | 61 | 19 | 35 | 48 | 389 | **552** | - (**does not compile**: `DRAM` refused) |

`[COMPUTED]` 26 words, not 500/32: the RAM takes **16 words** (13 bits used each, no field split, word-addressed), the
other 292 bits **10**. An earlier "about 340 bits" estimate missed the 2 Hz generator, voice detector, refresh counter,
output registers and synchronisers. **Two numbers never confused** (`[ARBITRATION B4]` rule 1): **flip-flop count**
(area) and **savestate width**; here equal, because the 6258/6295 hold **no constants decoded from frequency pins**
(the project's only exception, 28 bits, is on 5205/5218/6585): **every listed flip-flop enters the savestate**.

### 1.13.6 The three decisions, and the reason for each

**Decision 1 - `iram_addr` (D1, 208 bits): MLAB.** (1) One word per access: the active channel's word is read **once
at start** (loads `cnt_hi`) and compared at block end - a real 16 x 13 RAM. (2) In registers it costs 208 flip-flops +
a **16-way mux on 13 bits**, 4 LUT levels of combinational depth that slack forbids. (3) **One 32 x 20 MLAB** holds it
with registered read: **zero combinational depth**, not an M10K. (4) The extra read cycle is harmless (a full
sampling period, >= 512 fosc periods, separates capture and output). Attribute `ramstyle = "MLAB"` (+ `no_rw_check`),
never none. **`[ARBITRATION V1]` Fallback chosen now**: if the fitter rejects the form, **`ramstyle = "logic"`** (208
flip-flops + 16-way mux, `M10K = 0` by construction): accepted, because ALMs are the tolerant axis and `M10K = 0` is
not. **Check**: *Resource Utilization by Entity*, **M10K = 0** for that entity, or come back here before trimming
cells.

**Decision 2 - `iram_ptr` (D2, 40 bits): registers**, `ramstyle = "logic"` explicit (an MLAB wasted on 40 bits; the
8-way mux is off the critical path).

**Decision 3 - shift registers C1 (12), C4 (12), D5 (18): registers, `AUTO_SHIFT_REGISTER_RECOGNITION OFF`**: the
typical `altshift_taps` construct; 42 flip-flops cost nothing. **This cost 2 M10K per instance on the sibling project.**
**`[ARBITRATION V4]` Two modules**: `adsi_sr`, `daso_sr` in **`rmOKI_ser.sv`**, `sfr` in **`rmOKI_6258_mem.sv`**;
`(* altera_attribute = "-name AUTO_SHIFT_REGISTER_RECOGNITION OFF" *)` on **both** (one line would miss the largest).

### 1.13.7 Check table: where NOTHING must end up

| Array / construct | Bits | Mandatory attribute | Without it |
|---|---|---|---|
| `iram_addr` **16 x 13** | **208** | `ramstyle = "MLAB"` (+ `no_rw_check`); **declared fallback** `ramstyle = "logic"` | possible M10K: **constraint broken**. `[ARBITRATION C3/V1]`: 16 x **13**, not 16 x 21 (21 bits do not fit a 32 x 20 MLAB) |
| `iram_ptr` 8 x 5 | 40 | `ramstyle = "logic"` | MLAB: no break, but waste |
| `adsi_sr` 12 **and** `daso_sr` 12, in **`rmOKI_ser.sv`** | 24 | `AUTO_SHIFT_REGISTER_RECOGNITION OFF` **on `rmOKI_ser.sv`** | `altshift_taps` -> possible M10K |
| `sfr` 18, in **`rmOKI_6258_mem.sv`** | 18 | the same **also on `rmOKI_6258_mem.sv`** | `[ARBITRATION V4]`: a **second** module |
| `d_out` 8, `a_out` 19 | 27 | none (single registers) | - |
| step table `P_STEP_TBL` | **49 x 11 = 539** | **`romstyle = "logic"`**, **one copy**, never replicated per channel | **the most dangerous array of the project**: 539 bits of constants exceed the threshold where the fitter prefers a memory block |
| the four per-channel groups of the 6295 (`cur_addr` 18, `end_addr` 18, `byte_buf` 8, `att` 4, `busy` 1, `nib_sel` 1, `start_dly` 7 = 57 x 4) | **228** | **four explicit register groups**, 4:1 read mux, one-hot write enable; as arrays **`ramstyle = "logic"` mandatory** | `[ARBITRATION V2/C13]`: **larger** than the 6258 RAM |

**The last two rows come first.** **`[ARBITRATION V5]`** the step table is a **constant `case`** or a `romstyle =
"logic"` array, **never a RAM, never replicated** (4 x 539 = 2156 bits on the 6295, the fastest way to an M10K): one
access per clock suffices (`s_cur <= P_STEP_TBL[idx]` belongs to the channel in turn, section 2.13.1).
**`[ARBITRATION V2]`** the 228 per-channel bits obey **no array without an attribute** too.

---

# PART 2 - MSM6295

`[READ]` `[94]` p. 64, `[87]` p. 41: "**4-CHANNEL MIXING ADPCM VOICE SYNTEHSIS LSI**" (sic; 1987 lacks "MIXING"): a
**sample player containing a decoder**, reading its own samples from an external ROM. `[87]` p. 41 carries a diagonal
"**Preliminary**" stamp (1994 does not): one element in the discrepancies of section 2.12, never alone a reason to
change a 1987 number.

## 2.1 Identity of the chip - the rating-plate numbers

| Fact, as printed | Tag | Page |
|---|---|---|
| "Number of bits/sample: **4**": **no 3-bit mode, no `4B/3B` pin** | `[READ]` | `[94]` p. 64, `[87]` p. 41 |
| "**18 address lines** for external ROM"; "External memory capacity **2Mbit**"; "maximum external ROM size is **256K bytes**" | `[READ]` | `[94]` p. 64, `[87]` p. 41 |
| "Built-in DA converter: **12-bit**", "**A-class** (voltage type)"; block diagram bus synthesis -> DAC dimensioned **12** | `[READ]` | `[94]` p. 64-65, `[87]` p. 41, p. 51 |
| "Number of words: **127 maximum**"; "Vocalization time: **60 sec maximum** (@8 kHz, straight)"; "**Oki straight ADPCM algorithm**" | `[READ]` | `[94]` p. 64, `[87]` p. 41 |
| `DAo` "turns approx. **1/2 VDD** (when no sound is output) right after power supply is on", amplitude "**max. VDD p.p.**" | `[READ]` | `[87]` p. 51 |
| Supply "**5 V**" (1994) / "**3 V or 5 V**" (1987); packages **QFP44**, **DIP42** (1994) / "44 pin plastic flat package" (1987) | `[READ]` | `[94]` p. 64-66, `[87]` p. 41-42 |

`[COMPUTED]` 2^18 = 262144 bytes / 4000 bytes/s = **65.5 s**, consistent with "60 sec" minus the address section.

## 2.2 Functional pinout

`[PAGE NOT READ]` Pin numbers (`[94]` p. 65-66, `[87]` p. 42) not transcribed; not needed.

| Pin | I/O | Our name | Function, as printed / what it does | Tag |
|---|---|---|---|---|
| `XT` / `XT` (overlined) | I / O | - | oscillator, **outside the boundary** (`cen_osc`) | `[READ]` |
| `RESET` (overlined) | I | `reset_n` | **active LOW**; "All functions are suspended during reset" | `[READ]` `[94]` p. 70 |
| `CS` (overlined) | I | `cs_n` | chip select | `[READ]` |
| `WR` (overlined) | I | `wr_n` | write, captured **on the rise** | `[READ]` |
| `RD` (overlined) | I | `rd_n` | reads the busy state of channels 1~4 on `I0~I3`; "**A high level indicates busy.**" | `[READ]` `[94]` p. 70 |
| `I0` ~ `I7` | I / (I/O) | `i_i[7:0]`, `i_o[3:0]`, `i_oe` | **8 input bits** (commands), **4 output bits** (busy) | `[READ]` |
| `A0` ~ `A17` | **O** | `a[17:0]` | "Address outputs" to the external voice ROM | `[READ]` |
| `D0` ~ `D7` | **I** | `d[7:0]` | "Voice data inputs" from the external ROM | `[READ]` |
| `SS` | I | `ss` | "Sampling frequency select input" | `[READ]` `[94]` p. 70 |
| `DAO` | O | (numeric `snd[11:0]`) | analog voice output | `[READ]` |
| `VDD`, `VSS` | - | - | supply (1987: `GND`) | `[READ]` |

`[MISPRINT]` the I/O column marks `A0~A17` "**I**" (`[94]` p. 70, `[87]` p. 43) against "Address **outputs**" and the
"**(O)**" of the block diagram and Timing Chart: **outputs**. `[COMPUTED]` 2 + 1 + 1 + 1 + 1 + 8 + 18 + 8 + 1 + 1 + 1 + 1
= **44** = QFP44: **the list is complete** (the DIP42 has two fewer, `[UNKNOWN]` which). Only `I0`~`I3` drive on read:
**8 inputs + 4 outputs + one `oe`**, no 8-bit bidirectional bus (`[COMPUTED]` 4 bits and a mux saved).

## 2.3 The exact byte sequence to start a voice

### 2.3.1 The format, as printed

`[READ]` `[94]` p. 71, `[87]` p. 44, identical:

```
             I7        I6      I5      I4      I3      I2      I1      I0
  1st byte |  1  |----------------- Phrase selection data -----------------|
  2nd byte |------- Channel specification -------|------ Reduction specification ------|
```

`[94]` p. 71: latched "**when `WR` goes high while `CS` is low (L)**"; `I7` of the first byte "**always 1**", `I0`~`I6`
select **127 phrases** (`0000001`~`1111111`), used for the `A3`~`A9` address outputs that locate the start and stop
addresses in the ROM.

### 2.3.2 The sequence, step by step - this is what is written in RTL

| Step | CPU | Chip | Tag |
|---|---|---|---|
| 1 | `CS` low, `I7 = 1`, `I6..I0` = phrase 1..127, `WR` pulse | **latch of the 1st byte**; nothing starts | `[READ]` `[94]` p. 71 |
| 2 | wait between the two `WR` **rises**: **>= 500 ns** (1994) / "7500 ns" (1987) | - | `[READ]` `[94]` p. 75 / `[87]` p. 48 |
| 3 | `CS` low, `I7..I4` = channel (one-hot), `I3..I0` = attenuation, `WR` pulse | **latch of the 2nd byte: the voice starts here** ("does not start till the second byte is fully latched") | `[READ]` `[94]` p. 75, `[87]` p. 48 |
| 4 | - | the channel's `BUSY` rises **15 x n** clocks after the 2nd-byte write | `[READ]` `[94]` p. 78 |
| 5 | - | the voice **comes out** **48 x n** clocks after the 2nd-byte write | `[READ]` `[94]` p. 78 |

`n = 4` with `SS` = "H", `5` with `SS` = "L" (section 2.8). Phrases may be selected on channels 1 to 4 in sequence, and
"**playback can be started from any channel, 1 to 4 ... in any order**" (`[94]` p. 75-76, `[87]` p. 48). `[READ]` note
`*1`: "**75** `TCYC` (max.)" between phrases (1994) / "**15** Tcyc" (1987); `[COMPUTED]` 75 / 1056000 = **71.0 µs** =
"Approx. 71 µs" (`[94]` p. 76) and the 1987 figure's **63.5 µs** at 1.18 MHz = **74.9 Tcyc ≈ 75**: 1987 contradicts its
own note; **75** = 15 x 5, **the `BUSY` rise delay**. `[COMPUTED]` 48 x 5 = **240** clocks = **227.3 µs** = "Approx.
227 µs" (`[94]` p. 75); the 1987 "216 µs" fits neither 48 x n nor 33 x n: 1994 is used (`[ASSUMED]` fosc = 1.056 MHz,
`SS` = "L", the frequency note being on p. 76).

### 2.3.3 Channel selection in the start

`[READ]` `[94]` p. 72, `[87]` p. 44: **one-hot, channel 1 = `I4`**, 2 = `I5`, 3 = `I6`, 4 = `I7`. "**It is not possible
to specify multiple channels at the same time**" (e.g. 1 and 3). `[UNKNOWN]` several bits or none:
`P6295_MULTI_START` ∈ {0 = lowest index, 1 = all, 2 = none}, default **0**.

## 2.4 How a voice is stopped

`[READ]` `[94]` p. 73, `[87]` p. 45 (`X` = don't care):

| Channel stopped | `I7` | `I6` | `I5` | `I4` | `I3` | `I2` | `I1` | `I0` |
|---|---|---|---|---|---|---|---|---|
| 1 | 0 | 0 | 0 | 0 | **1** | X | X | X |
| 2 | 0 | 0 | 0 | **1** | 0 | X | X | X |
| 3 | 0 | 0 | **1** | 0 | 0 | X | X | X |
| 4 | 0 | **1** | 0 | 0 | 0 | X | X | X |

`[94]` p. 73: `I7 = 0` with `I3~I6` naming the channels; "**Channel suspension occurs even if multiple channels are
selected**" (all 1 = channels 1~4 together). p. 77: "**1 byte data**", "**suspended right after the rising edge of
`WR`**".

| # | Fact | Tag |
|---|---|---|
| 1 | **Stop is ONE byte**, `I7 = 0`, captured on the **`WR` rise** with `CS` low | `[READ]` |
| 2 | `I3` = channel 1 ... `I6` = channel 4; **several at once**; `I2..I0` don't care | `[READ]` |
| 3 | Stop `WR` rise to the end of the waveform: "**Approx. 156 µs**" (1.056 MHz, `SS` = 'L') | `[READ]` `[94]` p. 77 |
| 4 | 33 x 5 = 165 clocks = **156.25 µs** = **one sampling period**: playback "stops **all the next sample**" | `[COMPUTED]` |
| 5 | After the stop `DAO` is flat at "1/2 VDD" ("No sound") | `[READ]` |

### 2.4.1 The trap of the two formats - it must be written in the decoder, or the chip goes wrong

| `I7` | Command | Byte | Fields |
|---|---|---|---|
| **1** | start, 1st byte | 1 of 2 | `I6..I0` = phrase 1..127 |
| - | start, 2nd byte | 2 of 2 | `I7..I4` = one-hot channel (ch1 = `I4`), `I3..I0` = attenuation |
| **0** | stop | 1 only | `I6..I3` = channel mask (ch1 = `I3`), `I2..I0` don't care |

**The 2nd start byte has `I7` free** (1 for channel 4): "`I7 = 0` => stop" holds **only for a first byte**. `[COMPUTED]`
(not said in words): a stateless decoder **breaks the start of channels 1, 2 and 3**. **RTL**, two states:

```
    state WAIT_1st: on WR rise with CS low:
        i_i[7] == 1  ->  latch the phrase, go to WAIT_2nd
        i_i[7] == 0  ->  immediate STOP of the channels in i_i[6:3], stay in WAIT_1st
    state WAIT_2nd: on WR rise with CS low:
        latch channel (i_i[7:4]) and attenuation (i_i[3:0]), START, back to WAIT_1st
```

`[UNKNOWN]` a new "first byte" inside `WAIT_2nd`, and whether `RESET` returns to `WAIT_1st` (likely, not printed):
`P6295_SECOND_BYTE_LAW`, `P6295_RESET_CLEARS_SEQ`. `[UNKNOWN]` **starting a channel already playing or starting**
(`[NOT PRESENT]`, both editions): `P6295_RESTART_ACTIVE` ∈ {0 = reload, 1 = ignore}, default **1**.

`[NO MANUFACTURER SOURCE]` Searched before choosing: `[87]` and `[94]` in full (6295/6585/6258 chapters as images):
nothing beyond the stop -> start sequence and the 15 x n / 48 x n delays; Oki patents (Google Patents, J-PlatPat): none
on this synthesiser; no public die photo; no third-party measurement (the documentation of the second reference below
marks the case "not verified" and states "ignore" as its choice); the 16-page datasheet on mirror sites was not
readable (HTTP 403). Family hint: on the 6258 a command during an operation is "invalid" (`[87]` p. 130, `[94]`
p. 469-470). `[MEASURED]` **the two black-box references disagree** (pins, `docs/14-verification.md` section 5.3.6):
the **first ignores** a start on a sounding channel (commercial arcade program, command 67: correlation 0.988 with
"reject if busy or start pending"); the **second reloads** (a second start of another phrase starts in 330 instants of
330) but loses it in some windows of the first start's table read. Four starts of the **same** phrase cannot tell them
apart, and that program only issues three stops + four starts of the same phrase and volume (672 starts), so there both
sound the same. Default chosen by the author (1 = as the first, 0 = as the second). With 1 the start is refused while
`busy || start_pend || start_dly != 0` (2nd byte to end of phrase); with 0 a start during the same channel's table read
supersedes it (`tab_state = 7`) and the table is re-read: never a voice from a wrong address (the defect once seen on
command 67, `docs/14-verification.md` section 5.3.5). Changes only if the real chip is measured.

## 2.5 Reading the busy status

`[READ]` `[94]` p. 77: with `CS` and `RD` low "the busy state of channels 1~4 is output on `I0~I3`. **'H' is output
during synthesized playback**"; p. 70: "**A high level indicates busy**"; `[87]` p. 43: busy is output while `RD` is
'L'. So busy = **"H"**, **4 bits** on `I0`~`I3`, read with `CS` **and** `RD` low; **which bit is which channel** is
`[UNKNOWN]` on paper (suggested, not said): `P6295_BUSY_BIT0_IS_CH1` = **1**; Appendix B.2 measures bit 0 = channel 1
on the reference.

## 2.6 Per-channel volume - levels, attenuations, and coefficients

### 2.6.1 The table, as printed

`[READ]` `[94]` p. 72 ("REDUCTION SELECTION"), `[87]` p. 45 ("REDUCTION SPECIFICATION"), identical; code on `I3..I0`:

| Level | 0 dB | -3.2 dB | -6.0 dB | -9.2 dB | -12.0 dB | -14.5 dB | -18.0 dB | -20.5 dB | -24.0 dB |
|---|---|---|---|---|---|---|---|---|---|
| Code | `0h` | `1h` | `2h` | `3h` | `4h` | `5h` | `6h` | `7h` | `8h` |

"**9 levels** from about 0 dB to -24 dB with the steps of about -3 dB" (`[94]`) = "**8 levels** from about -3 dB" (`[87]`):
the same table, counted with and without 0 dB. Amplitude figures (`[94]` p. 76 = `[87]` p. 49): rest "1/2 VDD" at both;
"**MAX. VDD p-p**" at 0 dB, "**MAX. 1/16 VDD p-p**" at -24 dB. `[COMPUTED]` 10^(-24/20) = 0.0631 vs 1/16 = 0.0625
(-24.08 dB): **1/16 is the only printed linear coefficient**. Codes **`9h`-`Fh`** are absent. `[MISPRINT]` p. 76 says
"`D0 - D3`": the bits are `I0~I3`.

### 2.6.2 The steps are not uniform - and that says something

`[COMPUTED]` steps **3.2 / 2.8 / 3.2 / 2.8 / 2.5 / 3.5 / 2.5 / 3.5 dB** ("about -3 dB"); coefficients over **256**:

| Code | printed dB | 10^(dB/20) | x 256 | nearest integer | dB of the integer | error |
|---|---|---|---|---|---|---|
| `0h` | 0.0 | 1.00000 | 256.00 | **256** | 0.000 | 0.000 |
| `1h` | -3.2 | 0.69183 | 177.11 | **177** | -3.206 | 0.006 |
| `2h` | -6.0 | 0.50119 | 128.30 | **128** | -6.021 | 0.021 |
| `3h` | -9.2 | 0.34674 | 88.76 | **89** | -9.177 | 0.023 |
| `4h` | -12.0 | 0.25119 | 64.30 | **64** | -12.041 | 0.041 |
| `5h` | -14.5 | 0.18836 | 48.22 | **48** | -14.540 | 0.040 |
| `6h` | -18.0 | 0.12589 | 32.23 | **32** | -18.062 | 0.062 |
| `7h` | -20.5 | 0.09441 | 24.17 | **24** | -20.561 | 0.061 |
| `8h` | -24.0 | 0.06310 | 16.15 | **16** | -24.082 | 0.082 |

Even codes = **256, 128, 64, 32, 16** = exact **right shifts**, with 1/16 printed: a strong `[COMPUTED]`. Odd codes 177,
89, 48, 24 are not powers of two nor in constant ratio (0.691; 0.695; 48/64 = 24/32 = 0.750): `[ASSUMED]` (our rounding
of a dB value printed to 0.1 dB, about **±1.2%**, which **gap 0 does not tolerate**); the law differs among odd codes:
**no extrapolation**.

### 2.6.3 The parametric form of the attenuator

```systemverilog
    // 16 integer coefficients over 2^8 = 256, indexed DIRECTLY by the 4-bit code
    parameter int P6295_ATT_SHIFT    = 8;
    parameter int P6295_ATT_NUM[16]  = '{256, 177, 128,  89,  64,  48,  32,  24,  16,
                                          16,  16,  16,  16,  16,  16,  16};
    parameter int P6295_ATT_CODE_HI  = 0;   // what codes 9h..Fh do: realised by the 7 trailing entries
    parameter bit P6295_ATT_ROUND    = 0;   // 0 = arithmetic truncation, 1 = round up
```

**16 entries, not 9** (`[ARBITRATION B7]`): direct 4-bit index, so the unprinted `9h`-`Fh` cost **zero logic**, the
trailing **16** realising `P6295_ATT_CODE_HI = 0` ("like `8h`") as data. The coefficient bits **drive the Horner scheme**:
**no wired-shift `case`, no product** (`[ARBITRATION C9]`); new numbers fill **one line**; `SHIFT = 8` makes even codes
exact (12 or 16 only rescale). `P6295_ATT_CODE_HI` ∈ {0 = like `8h`, 1 = mute, 2 = code modulo 9, 3 = 16-entry index},
`[UNKNOWN]`. `P6295_ATT_ROUND` (`[ARBITRATION B5]`): values are **signed** (section 2.9.3), shifts **arithmetic**: **0**
= truncation **towards minus infinity**, **1** = **round up**, both **zero cost** (carry-in); `[UNKNOWN]` which, closed by
a case where they differ by 1. **`DSP = 0` is STRUCTURAL**: no `*` anywhere, no `P6295_ATT_STYLE`; `multstyle =
"logic"`, `AUTO_DSP_RECOGNITION OFF` are a second line of defence. **The scheme**, on the voice module's **own 14-bit
adder** (`[ARBITRATION B7/V3]`):

```
    input:   x = pred - 2048                        12 bits SIGNED  (section 2.9.3)
        k = 0     LOAD:  att_acc <= (NUM[0] ? x : 0) + P6295_ATT_ROUND
        k = 1..8  SUM:   att_acc <= (att_acc >>> 1) + (NUM[k] ? x : 0) + P6295_ATT_ROUND
    output:  att_acc = x * NUM / 256                14 bits SIGNED,  |att_acc| <= |x|      (NUM = P6295_ATT_NUM[code])
```

`[CORRECTION, review item N3]` **`k = 0` is a LOAD**: otherwise the previous channel's residue stays in `att_acc` (error
up to `+-8` on every sample). **Bit order LOW to HIGH** (`k` increasing); `[COMPUTED]` check with `ROUND = 0`:

| Code | `NUM` | What happens | final `att_acc` | Expected |
|---|---|---|---|---|
| `0h` | 256 = `1_0000_0000` | `k` = 0..7 add 0 and halve; `k` = 8 adds `x` | **`x`** | `x`: **identical** at 0 dB |
| `2h` | 128 = `0_1000_0000` | `k` = 7 adds `x`; `k` = 8 halves | **`x/2`** | -6.0 dB |
| `8h` | 16 = `0_0001_0000` | `k` = 4 adds `x`; four halvings | **`x/16`** | -24.08 dB (printed) |
| `1h` | 177 = `0_1011_0001` | bits 0, 4, 5, 7 | **`x (1 + 16 + 32 + 128) / 256 = 177x/256`** | -3.206 dB |

**`[CORRECTION OF INDEX, declared]`** The arbitration wording (item `B7`) runs "from the **high** bit" (`NUM[8-k]`),
which would give `x / 256` for `0h`; the decision is unchanged, only the index direction. With `ROUND = 1` code `0h`
gives `x + 1` (invariant `A17` uses `ROUND = 0`). **Width**: `|att_acc| <= 2|x| <= 4096`, so **14 signed bits** (as the
mix): no 21-bit word, also protecting `M10K = 0`. **Filled by**: one channel, the same phrase with the nine codes,
sample ratios at the same instant: integers over 256 if the denominator is right, else the least common multiple of the
nine ratios gives it. No reference needed.

## 2.7 The external ROM: voice table, structure, samples

### 2.7.1 How the phrase number becomes an address

`[READ]` `[94]` p. 71, `[87]` p. 44:

| Phrase | `A17`~`A10` | `A9` | `A8` | `A7` | `A6` | `A5` | `A4` | `A3` | `A2` | `A1` | `A0` |
|---|---|---|---|---|---|---|---|---|---|---|---|
| (input bit) | - | `I6` | `I5` | `I4` | `I3` | `I2` | `I1` | `I0` | - | - | - |
| **Not valid** | 0...0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| Phrase 1 | 0...0 | 0 | 0 | 0 | 0 | 0 | 0 | 1 | 0 | 0 | 0 |
| Phrase 2 | 0...0 | 0 | 0 | 0 | 0 | 0 | 1 | 0 | 0 | 0 | 0 |
| Phrase 3 | 0...0 | 0 | 0 | 0 | 0 | 0 | 1 | 1 | 0 | 0 | 0 |
| Phrase 127 | 0...0 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 0 | 0 | 0 |

"Phrases cannot be specified with all inputs = '0'": **no phrase 0**. `[COMPUTED]` **entry address = P x 8** (1 ->
`0x0008`; 127 -> `0x3F8`, up to `0x3FF`), matching `[94]` p. 74 ("**00008h to 0000Fh**", "up to **003FFh**"). **RTL**:
`table_addr = {8'h00, phrase[6:0], 3'b000}`, a concatenation, zero cells.

### 2.7.2 The entry in ROM: 8 bytes

`[READ]` `[94]` p. 73, `[87]` p. 46: "**One phrase start and end address consists of 8 bytes. The first 3 bytes show
start address while the last 3 bytes show stop address. The other 2 bytes are empty.**" Offsets +0..+5 = `SA1`, `SA2`,
`SA3`, `EA1`, `EA2`, `EA3`; +6, +7 **EMPTY** (**at the end**, both editions).

| | `D7` | `D6` | `D5` | `D4` | `D3` | `D2` | `D1` | `D0` |
|---|---|---|---|---|---|---|---|---|
| `SA1` / `EA1` | 0 | 0 | 0 | 0 | 0 | 0 | **`A17`** | **`A16`** |
| `SA2` / `EA2` | `A15` | `A14` | `A13` | `A12` | `A11` | `A10` | `A9` | `A8` |
| `SA3` / `EA3` | `A7` | `A6` | `A5` | `A4` | `A3` | `A2` | `A1` | `A0` |

**18-bit, big-endian over 3 bytes**, top 6 bits zero. `[UNKNOWN]` **end address inclusive or exclusive**
(`[NOT PRESENT]`): `P6295_EA_INCLUSIVE` = **1**; audible (2 samples per voice), measured with a short voice.
**`[ARBITRATION B6]`** a phrase is a **unit** with its own start and end, startable on any channel in any order
(`[94]` p. 76); `[COMPUTED]` continuing the previous phrase's predictor and index would make **the same phrase sound
different at every replay**: hence `CENTRO_E_INDICE` (section 2.11), `[ASSUMED]`. `[UNKNOWN]` what drops `BUSY` at the
end: an "**Address Compare**" block exists (`[94]` p. 65) but is tied to `BUSY` by no page: `P6295_END_STOPS_BUSY` =
**1**.

**`[CORRECTED in 1.1]` A phrase that ends at the last byte of the ROM (`0x3FFFF`).** The end test is
`cur_addr > end_addr` on 18 bits: after the byte at `0x3FFFF` the address wrapped to 0 and the test never fired
(`[MEASURED]` phrase `0x3FFF0`-`0x3FFFF`: 527,000 nibbles decoded in 527,000 samples, busy still 1). Now, once the byte
at `0x3FFFF` is read, the address stays there and bit 0 of the end address is cleared (`0x3FFFE`), so the test fires as
for any other end (`[MEASURED]` 32 nibbles, then busy 0). No register is added. The pointer increment is **one**, on the
address in use (`ra_inc = {1'b0, rom_addr} + 1`), shared by the four channel pointers and the table pointer; its carry
is "last byte of the ROM".

### 2.7.3 The samples in ROM

`[READ]` `[94]` p. 74: 2 samples per byte; "**Data arrangement proceeds from higher rank bits (`D4~D7`) to lower rank
bits (`D0~D3`)**"; data must end on the low nibble, so "always store an **even number of samples**"; produced by the
"Speech Development Tool AR76-202". `D7..D4` = `SIGN`, `MSB`, `2SB`, `LSB` of **the FIRST sample in time**, `D3..D0` of
**the SECOND** (`[87]` p. 46: `SING`). **THE OPPOSITE OF THE 6258** (section 1.3.3; `[94]` p. 467): **`P_NIB_HI_FIRST` =
1 on the 6295, 0 on the 6258** (the parameter-contract spelling, in the package). `[87]` p. 46 only: "**Sound source
data is compatible with the data which is analyzed by MSM5218 or MSM6258**" (also analyser data): the only manufacturer
link between the cores, a **stream-format** compatibility; **identical overflow behaviour does NOT follow** (section
2.9).

### 2.7.4 The ROM map

`[READ]` `[94]` p. 74, `[87]` p. 47: `0x00000`-`0x00007` **Empty**; from `0x00008` the **Address data section** (to
`0x003FF` with 127 entries); then up to `0x3FFFF` the **ADPCM speech data section**; with one phrase "the rest is used
as the ADPCM data section": **the table is not fixed-length**. `[COMPUTED]` 262144 bytes = **256 Kbyte = 2 Mbit**. **For
the RTL**: 6 bytes read at `phrase x 8`, then samples from `SA` to `EA`; **no boundary check, no wired map**.

## 2.8 Timing towards the ROM and inside the sampling period

### 2.8.1 The three numbers that govern everything

`[READ]` `[94]` p. 78: "**1 sample rate : 33 x n clock number    `SS` = H : n = 4 / `SS` = L : n = 5**"

| Quantity | Value | `SS` = "H" (n = 4) | `SS` = "L" (n = 5) | Tag |
|---|---|---|---|---|
| sampling period | `33 x n` | **132** clocks | **165** clocks | `[READ]` |
| 2nd-byte write -> voice output | `48 x n` | **192** | **240** | `[READ]` |
| 2nd-byte write -> `BUSY` rise | `15 x n` | **60** | **75** | `[READ]` |

| `[COMPUTED]` check | Computation | Result |
|---|---|---|
| 1.056 MHz, `SS` = H | 1056000 / 132 = **8000.0 Hz** | holds with "8 kHz" |
| 1.056 MHz, `SS` = L | 1056000 / 165 = **6400.0 Hz** | **not** the "6.5 kHz" of 1994; **the "6.4 kHz" of 1987** |
| 4.224 MHz, `SS` = H | 4224000 / 132 = **32000.0 Hz** | holds with "32 kHz" |
| 4.224 MHz, `SS` = L | 4224000 / 165 = **25600.0 Hz** | holds with "25.6 kHz" |
| 1987 clocks 1.18 / 4.13 MHz | 1180000/132 = 8939 Hz; 4130000/132 = 31288 Hz | **not** the 8 / 32 kHz of their own table |

**Divider `33 x n`**; clean clocks = 1994 (**1.056**, **4.224 MHz**); "6.5 kHz" is computed **6.4 kHz** (`[COMPUTED]`).
Printed `SS` tables (`SS` = H / L): 1.056 MHz 8 / **6.5** kHz, 4.224 MHz 32 / 25.6 kHz (`[94]` p. 70); **1.18 MHz**
8 / **6.4** kHz, **4.13 MHz** 32 / 25.6 kHz (`[87]` p. 43). `[COMPUTED]` one byte per channel every **264** (H) / **330**
(L) clocks: **2 ROM reads per sample** on average with 4 channels.

### 2.8.2 The bus towards the ROM: no strobe, only an access time

| # | Fact | Tag | Page |
|---|---|---|---|
| 1 | The **only** ROM timing datum: `tAD` "Address stable (`A0`-`A17`) to data input of `D0`-`D7`", **max `5 x tCYC + 90 ns`** | `[READ]` | `[94]` p. 68 |
| 2 | Timing Chart: `tAD` from the `A0~A17` crossing to the `D0~D7` crossing; **no strobe** (no `OE`, `CE` or read pulse) | `[READ]` | `[94]` p. 69 |
| 3 | Application circuit: ROM `OE` **grounded**, `CE` decoded from `A16`/`A17`: **always enabled** | `[READ]` | `[94]` p. 79 |
| 4 | `tAD` = **1090 ns** at `tCYC` = 200 ns; **4826 ns** at 1.056 MHz (947 ns) | `[COMPUTED]` | from 1 |

`[COMPUTED]` the chip **presents the address and reads the data 5 clocks later**: `a[17:0] <= address` at clock k,
`data_read <= d[7:0]` at k+5, both registered; `P6295_ROM_LAT` = **5** `cen_osc` periods (`[ASSUMED]` the exact
latency, not a margin).

**`[CHOICE, 1.1]` A slow host ROM (`rom_ok`).** `rom_ok` is not a pin: the real chip only has `tAD`. If `rom_ok` is still
low when the `P6295_ROM_LAT` periods are over, **the time of the chip stands still** until it rises: sample counter,
slots, sample boundaries, `BUSY` delay, start of the turn (`cen_i = cen & ~rom_wait`). No slot is skipped and no old
byte is used again; the sound slows down for the length of the wait. With `rom_ok` high within `P6295_ROM_LAT` periods
nothing changes, and with `rom_ok` tied to 1 the logic is pruned. Before 1.1 (`[MEASURED]`) a wait of 3 periods across
the slot of another channel made that channel skip its read and decode the same byte twice. In 1.1: 1,056 runs (waits of
1, 3, 12 and 140 periods at each of the 132 positions of the sample), nibbles always in order on both channels.

### 2.8.3 When, inside the sampling period, it reads - `[UNKNOWN]`

`[READ]` (absence, 28 pages): **neither the read instant inside the period nor the channel order is printed**; no ROM
diagram beyond `tAD`. Parametric form, in clocks from the period start:

```
    parameter int P6295_SLOT_OFS[4] = '{0, 8, 16, 24};   // fetch start instant, per channel
    parameter int P6295_ROM_LAT     = 5;                 // section 2.8.2
    parameter int P6295_SLOT_ORDER  = 0;                 // 0 = fixed 1,2,3,4 ; 1 = rotating
```

`[COMPUTED]` 6 clocks per fetch, 24 for four, of 132 / 165: **all fit one period**; pitch 8 leaves 2 clocks of margin,
integer at both `n`. **`[ASSUMED]`**, declared so in an RTL comment. If wrong nothing is audible (the byte is needed
**within** the period); only the cycle comparison on `A0~A17` changes; filled from the reference's address pins with 4
channels active. **`[ARBITRATION B2/B7]` Decided: the decoding instant.**

```systemverilog
    parameter int P6295_DEC_T0 = 30;   // fosc periods from the start of the sampling period
    // ELABORATION constraint:  P6295_DEC_T0 >= P6295_SLOT_OFS[3] + P6295_ROM_LAT + 1   // 24 + 5 + 1 = 30
```

`[ASSUMED]` **30** is the first legal instant; `[COMPUTED]` **no decode reads `byte_buf[ch]` in the cycle it is
written**: the fetch (`cen_osc`) / turn (`clk`) race **cannot exist**. `snd_out` is written in the turn's **last**
cycle (section 2.13.1): the output instant is **derived**, and the sample values do not change.

**`[CORRECTED in 1.1]` The exact instant of the start of the turn.** Up to 1.0 the turn started with the `cen` that
*brings* the counter to 30, one fosc period **before** the clock that writes `byte_buf` of the last slot (24 + 5 + 1:
the byte is written with the `cen` that *closes* period 30). Channel 4 reaches its decode 63 `clk` cycles after the
start of the turn: with up to 63 `clk` cycles per fosc period it found the byte already written, from 64 upwards it
read the previous byte. `[MEASURED]` (256-byte phrase on channel 4): at 1, 21, 38, 39, 45, 46, 48 and 63 cycles per
period the 256 high nibbles are in order; at 64, 65, 96 and 97 they come from the previous byte 255 times out of 256;
low nibbles and channel 1 always in order. Now the turn starts with the `cen` that **closes** period `P6295_DEC_T0`,
the same clock that writes `byte_buf` of the last slot: every decode finds the byte just read at any `clk` / fosc
ratio (256 of 256 at every ratio). The elaboration constraint is unchanged. The output is updated one fosc period
later than in 1.0; the sequence of sample values is the same.

### 2.8.4 Start and stop under the sample - the two figures

`[READ]` `[94]` p. 78, "5. Start and Stop of 1 Channel" (`Sample rate`, `Voice`, `WR`, `Busy(internally)`; one "Stop",
two "Start" pulses):

| Printed dimension | From | To |
|---|---|---|
| "1 Sample" | tick before the Stop pulse | `Voice` stops, `Busy` falls to "L" |
| "No voice" | that line | `Voice` resumes |
| "More than 1 sample rate" | `WR` rise of the **Stop** | rise of the **1st** Start `WR` |
| "48 x n clock number" | rise of the **2nd** Start `WR` | `Voice` resumes |
| "15 x n clock number" | rise of the **2nd** Start `WR` | `Busy` rise (L->H) |

Text ("Start and Stop of **Signal** Channel", sic): restart "**more than one sample rate**" after the stop write;
"**voice playback stops all the next sample** and `BUSY` becomes 'L'"; voice "after **48 x n** clock from the second
byte write", `BUSY` "'H' after **15 x n** clock internally". "Start and Stop in Plural Channels": "**max 2 sample rate +
15 n clock number**" to "**The voice of start channel begins from here**"; text: "**stops at every sample**", voice
"after a maximum **2 samples = 15 x n clocks**", "`BUSY` becomes 'H' during the 48 x n clock time". `[MISPRINT]` "+"
(figure) vs "=" (text): `[COMPUTED]` "=" is impossible (264/330 vs 60/75 clocks): **"+" is used**. **Rule for the RTL**:
(1) **stop is sample-aligned**: the channel stops **at the next sample** (`[READ]` twice); (2) **start is
sample-aligned**: `[COMPUTED]` 48 = 33 + 15, so `BUSY` rises `15 x n` after the start and the voice starts at the next
sample boundary - one mechanism for all three dimensions; (3) "more than 1 sample rate" is a **driver** constraint.
`[UNKNOWN]` output during the `48 x n`: `P6295_PRE_SILENCE` = 0 (rest level, the centre).

## 2.9 Width of the predictor and of the converter, and the summing law of the 4 channels

### 2.9.1 What is printed, and what is not

| Fact | Tag | Page |
|---|---|---|
| **12-bit DAC**; synthesis-to-DAC bus dimensioned **12** | `[READ]` | `[94]` p. 64-65, `[87]` p. 41, p. 51 |
| At 0 dB **one channel alone** reaches "MAX. VDD p-p" = **full scale** | `[READ]` | `[94]` p. 76, `[87]` p. 49, p. 51 |
| Predictor **12 bits on ALL variants**, **not a parameter** (no `P6295_PRED_W`, `[ARBITRATION C7]`) | `[COMPUTED]` on 6295 and 6585 | `[READ]` on the 5205 (`[87]` p. 30); `[COMPUTED]` on the 5218 (Note 1, serial output) and 6258 ("the block is identical to the MSM5218"); on the 6295 the 12 is the DAC and its bus, the stream 5218/6258-compatible (section 2.7.3) |
| **Summing law of the 4 channels** | **`[UNKNOWN]`** | `[NOT PRESENT]`, 28 pages |
| **Overflow behaviour** | **`[UNKNOWN]`** | "overflow", "protection", "saturation" absent from all 28 pages |

### 2.9.2 What can be concluded without inventing

`[COMPUTED]` one channel at 0 dB is full scale, so four do not fit 12 bits: the law **cannot be a bare full sum**; it is
**a limiting or a division**. Which, and its bounds, stays `[UNKNOWN]`.

### 2.9.3 The chain from the predictor to the output - `[ARBITRATION B5]`

An unsigned attenuator resting at 2048 does not fit a **signed** mix (`+2047 / -2048`): `[COMPUTED]` code `8h` would
turn silence into `2048 x 16 / 256 = `**128**, half-scale DC from a **mute** channel. **The 6295 works RECENTRED**:
`x = pred - 2048` is **the only** attenuator input, `+2048` returns **after** the limiting, everything between is
**signed**:

| # | Operation | Form | Width | Cost |
|---|---|---|---|---|
| 1 | **recentring** | `x = {~pred[11], pred[10:0]}` = `pred - 2048` | **12 bits SIGNED**, `[-2048, +2047]` | **zero cells** |
| 2 | attenuation | 9-step Horner on the voice's 14-bit adder (section 2.6.3) | **14-bit signed**; `x * NUM / 256`, `|result| <= |x|` | one adder, **no product** |
| 3 | accumulation | `mix_acc <= mix_acc + att_acc`, four times, **same adder** | `P6295_MIX_W` = **14 signed**: `[-8192, +8188]` exactly | - |
| 4 | mix law | `P6295_MIX_LAW`, **only at the end** | 14 bits signed | last stage |
| 5 | **limiting** | `P6295_MIX_CLIP_HI = +2047` / `_LO = -2048` **on the CENTRED value**, **BEFORE** the return | **12 bits signed** | two comparisons |
| 6 | **return to natural binary** | `snd = {~mix_clip[11], mix_clip[10:0]}` = `+2048` | **12 bits unsigned**, silence **2048** | **zero cells** |

**Binding**: the centre is subtracted **once** and restored **once**; `MIX_W = 14` is the **recentred** accumulation,
`+2047 / -2048` the **centred** bounds; limiting **before** `+2048`, so the return cannot overflow; `pred - 2048` is
exactly the 12-bit two's complement range. `[READ]` **basis**: `[94]` p. 76 = `[87]` p. 49 show the rest at **1/2 VDD**
at both 0 dB and -24 dB: **the rest does NOT move with attenuation**, which forces the recentring.

```systemverilog
    parameter int P6295_MIX_W       = 14;      // [COMPUTED] 12 + log2(4), on the CENTRED value
    parameter int P6295_OUT_W       = 12;      // [READ] 12-bit DAC
    parameter int P6295_MIX_LAW     = 0;       // [UNKNOWN]
    //   0 = full sum at MIX_W, then LIMITED  ("limiting")    1 = full sum, then >>> 2  ("division")
    //   2 = full sum, then >>> 2, then limited               3 = full sum, then truncated to OUT_W  (wrap)
    parameter int P6295_MIX_CLIP_HI =  2047;   // [UNKNOWN] bounds of the CENTRED value
    parameter int P6295_MIX_CLIP_LO = -2048;
```

The law acts only at the end, so changing it re-synthesises only the last stage. **One multi-cycle adder**,
`[ARBITRATION V3]` **the voice module's own** (`rmOKI_6295_voice.sv`, 14 bits): 4 cycles in a huge budget (section
2.13.1), no adder tree (depth is what slack forbids; same conclusion as for the 5205 core); the core's adder would need
two muxes on its 15-bit inputs, **one more level in the longest cone**; `[COMPUTED]` **about 7 ALMs** (tolerant axis).
**Invariant**: one channel, attenuation `0h`: laws 0, 2, 3 agree, law 1 gives **one quarter**. **`[ARBITRATION B5]`
probe**, because at `0h` a wrong recentring is invisible: *a **mute** channel at attenuation **`8h`** gives `snd =
2048`, **not 128*** (gates in `docs/14-verification.md`, invariant **A18**). **Filled by**: two channels, same phrase and
attenuation (double = law 0 or 3, same = law 1), then two at full scale (stops = 0 or 2, wraps = 3): two runs.

**`[CHOICE, 1.1]` The mix before the limit: `snd_mix`.** What the real chip does when the sum of the voices exceeds 12 bits
is `[UNKNOWN]` (this section); with the default law the sum is limited to +2047 / -2048, and in real use two or more voices
overlapping reach that limit (`[MEASURED]` by a user on a game: about 2 % of the output samples at full scale, all of them
with two or more voices active, none with one voice). The shell therefore also gives `snd_mix[13:0]`, signed, 0 at rest: the
value of the mix law **before** the limit, held like `snd` and updated in the same clock. `snd` is always the limited and
recentred value of `snd_mix`; a host mixer with more headroom than the 12-bit DAC takes `snd_mix`. One 14-bit register,
appended to the save-state map (561 bits, still 21 words: earlier save states load, and `snd_mix` is right from the next
sample). `[MEASURED]` (`make test_edge`, point 5): `snd` equal to the limit of `snd_mix` at every clock; with one voice at
full scale `snd_mix` stays within 12 bits, with four it goes from -8192 to +8188.

### 2.9.4 Predictor overflow - `[UNKNOWN]`, and where NOT to take it from

`[READ]` (absence): nothing on 6295 overflow; the `[87]` p. 46 compatibility with 5218/6258 (chips **with** protection)
is a stream format, not a saturation behaviour (`[ASSUMED]` if used). `[MEASURED]` item V11 of the 5205 reference gate:
that reference **saturates signed** at +2047 / -2048 while the real 5205 **wraps** (`[87]` p. 30): **reference and
silicon disagree there**; nothing is extrapolated. **`[ARBITRATION C8]`**: `P_OVF` (section 1.10), **6295 = `WRAP`**,
`[UNKNOWN]`; a signed-saturation default is rejected (a reference's form, another variant, not the manufacturer's
word); `[COMPUTED]` `WRAP` adds no corrector. `SAT` is **the default nowhere**. **Top of the list to measure**: push the
predictor to the extremes with a constant nibble.

## 2.10 Bus timing of the 6295

`[READ]` `[94]` p. 68 ("AC Characteristics"), `VDD = 4.5~5.5 V`, `VSS = 0 V`, `Ta = -40 ~ +85 °C`; last column
`[COMPUTED]` `n = t x 96 MHz`:

| Parameter (printed text) | Symbol | Min | Typ | Max | U | 96 MHz cycles |
|---|---|---|---|---|---|---|
| Clock cycle | `tCYC` | **200** | - | - | ns | **19.2** (fosc max 5 MHz) |
| Clock duty cycle | `fDUTY` | 40 | 50 | 60 | % | - |
| `RESET` pulse width | `tREL` | **100** | - | - | ns | **9.6** |
| `CS` pulse width | `tCSL` | **250** | - | - | ns | **24** |
| `WR` pulse width | `tWRL` | **200** | - | - | ns | **19.2** |
| `RD` pulse width | `tRDL` | **300** | - | - | ns | **28.8** |
| `RESET` fall to `CS` fall | `tRC` | **250** | - | - | ns | **24** |
| `CS` fall to `WR` fall | `tCWL` | **50** | - | - | ns | **4.8** |
| `WR` raise to `CS` raise | `tCWH` | **0** | - | - | ns | **0** |
| Data set-up of `I0`-`I7` to the `WR` **rise** | `tSI` | **80** | - | - | ns | **7.7** |
| Data hold of `I0`-`I7` from the `WR` **rise** | `tHI` | **80** | - | - | ns | **7.7** |
| `RD` fall to stable output of `I0`-`I3` | `tRIZO` | - | - | **120** | ns | **11.5** |
| `RD` raise to flow status output of `I0`-`I3` | `tRIOZ` | **0** | - | **120** | ns | 0 ... 11.5 |
| `CS` fall to `RD` fall | `tCRL` | **20** | - | - | ns | **1.9** |
| `RD` raise to `CS` raise | `tCRH` | **0** | - | - | ns | **0** |
| **Address stable (`A0`-`A17`) to data input of `D0`-`D7`** | **`tAD`** | - | - | **5 x tCYC + 90** | ns | section 2.8.2 |

(A mark on the "120" of `tRIZO` refers to no note: probably scan dirt.) `[MISPRINT]` the table gives `tRC` from the
`RESET` **fall**, the p. 69 drawing from its **rise**; `RESET` being active low, **the drawing is used** (a driver
constraint anyway). `[READ]` p. 69: `WR` and `RD` lie **inside one low `CS` pulse** (signals `XT`, `RESET`, `CS`,
`WR`, `I0~I7`, `RD`, `I0~I3`, `A0~A17`, `D0~D7`). **No wait states**: busy is read on request, never blocking.
**Sampling as in section 1.6.1**: `tSI` = `tHI` = 7.7 cycles (tighter than the 6258's 100 ns, still ample); `I0~I3`
from a register, `rd_n` drives only `i_oe` (11.5 cycles of margin).

**`[CORRECTED in 1.1]` `tCWH` = 0: `CS` may rise together with `WR`.** Up to 1.0 the RTL wanted `cs_n` still low in the
first sample with `wr_n` high: a CPU that releases `CS` and `WR` in the same clock lost the write (`[MEASURED]` always
lost, first and second byte of the command). Now the write counts if `cs_n` was low in the **last sample in which
`wr_n` was low** (`cs_q3`: `cs_q[1]` of one clock before, as `wr_q3` is of `wr_q[1]`). `cs_q3` takes the place of the
third stage of `rd_n`, which was not used: same flip-flops, same save-state map. The instant at which the command is
taken is unchanged: the data is sampled two `clk` cycles after the first sample with `wr_n` high, so it has to hold for
3 `clk` edges (`[MEASURED]`); `tHI` = 80 ns guarantees it with `clk` from 37.5 MHz upwards.

## 2.11 Reset of the 6295

| Fact | Tag | Page |
|---|---|---|
| `RESET` **active low**; "**All functions are suspended during reset**"; `tREL` >= 100 ns; `tRC` >= 250 ns to the first `CS` | `[READ]` | `[94]` p. 68, 70 |
| A "**No sound**" dimension runs from the `RESET` fall to the start of the waveform | `[READ]` | `[94]` p. 75 |
| `DAO` rests at **1/2 VDD** "right after power supply is on" | `[READ]` | `[87]` p. 51, `[94]` p. 75 |
| **Internal reset duration, register contents on exit** | **`[UNKNOWN]`** | `[NOT PRESENT]`; `P6295_RESET_CYCLES` = **0** |
| **Channel state at the start of a PHRASE** | **`[UNKNOWN]`** | `[NOT PRESENT]`; `P6295_PHRASE_RESET` below |

**`[ARBITRATION B6]`**

```systemverilog
    typedef enum { PROSEGUE, CENTRO, CENTRO_E_INDICE } phrase_reset_e;
    parameter phrase_reset_e P6295_PHRASE_RESET = CENTRO_E_INDICE;    // [ASSUMED]
```

| Value | At the start of a phrase |
|---|---|
| `PROSEGUE` (continue) | nothing: predictor and index of the previous phrase |
| `CENTRO` (centre) | `pred[ch] <= P_RST_PRED` (**2048**) |
| **`CENTRO_E_INDICE`** (centre and index, default) | `pred[ch] <= P_RST_PRED` **and** `idx[ch] <= P_RST_IDX` (= 0), so `s_cur[ch] <= P_STEP_TBL[0]` = **16** |

`[ASSUMED]`, not `[READ]`: a phrase is a numbered unit (section 2.7); `[COMPUTED]` with `PROSEGUE` it would sound
different at every replay; closed with **two phrases in a row on one channel**. Built with **`ch_init_stb`** (+ `ch_i`)
loading the **reset constants**: `[COMPUTED]` **about 4 LUTs, zero flip-flops**; only with `P_CH_INIT = 1`; the same
port as `P6258_CENTER` (section 1.7.5). **Reset in RTL**: busy bits cleared, predictors to the centre, indices to
**`P_RST_IDX`**, `s_cur` to `P_STEP_TBL[P_RST_IDX]` = **16**, bus machine to `WAIT_1st`; no internal wait.
**`[ARBITRATION B11]` `RESET` is SYNCHRONISED**: two flip-flops in the `clk` domain (no `cen_osc`), the reset machine
reads the **second stage, never the pin**; `[COMPUTED]` 2 flip-flops, no sample changes; in the savestate. Same for
`AC` (row B8): *two registers on **every** asynchronous input*.

## 2.12 Discrepancies between the editions of the 6295 - closed table

All read as images on **both** editions.

| Item | `[87]` (1987) | `[94]` (1994) | Which is used, and why |
|---|---|---|---|
| Stamp on the first page | "**Preliminary**" | absent | context, not a datum |
| Reference clock | 1.18 and 4.13 MHz | **1.056 and 4.224 MHz** | **1994**: `[COMPUTED]` only these hold exactly with `33 x n` |
| fs with `SS` = "L" at the low clock | **6.4 kHz** | 6.5 kHz | **1987**: `[COMPUTED]` 1056000/165 = 6400.0 |
| Interval between the two bytes | "7500 ns" | "**>= 500 ns**" | **1994**: the 1987 first digit is `[UNCERTAIN]` |
| Start after the 2nd byte | "Approx 216 µsec" | "**Approx. 227 µs**" | **1994**: 48 x 5 = 240 clocks = 227.3 µs |
| Note `*1`, interval between phrases | "15 Tcyc (max.)" | "**75 TCYC (max.)**" | **75**: the 1987 **figure** (63.5 µs at 1.18 MHz = 74.9 Tcyc) agrees |
| Interval between channels, figure | "63.5 µ" | "Approx. 71 µs" | same Tcyc, other clock |
| Count of volume levels | "8 levels from about -3 dB" | "9 levels from about 0 dB" | **same table** |
| Supply | "3 V or 5 V" | "5 V" | not our concern |
| Packages | only 44-pin flat | QFP44 **and** DIP42 | not our concern |
| Second register in the block diagram | "4-channel **Word Compressing** Register" | "4-Channel **Word Specifying** Register" | 1994 (makes sense) |
| Control pins in the block diagram | "**RE** WR RESET CS" | "**RD** WR RESET CS" | **`RD`** |
| Ground | "GND" | "VSS" | irrelevant |
| Output pin name | "DAo" / "DA0" | "**DAO**" | `DAO` |
| Nibble bit | "SING" | "**SIGN**" | 1987 misprint |
| Data compatibility with 5218/6258 | **declared** (p. 46) | not repeated | **exists** and holds |
| Development tool | not named | "Speech Development Tool AR76-202" | not our concern |
| Page 78, long dimension | - | figure "**+**" vs text "**=**" | **"+"** (section 2.8.4) |

## 2.13 Inventory of the internal state of the 6295

Same rule as section 1.13; **four** of everything. **`[ARBITRATION B4]` Total 530**, the sum of the rows.

**E-core - 185 bits** (`P_NCH = 4`, `W_ACC = 12`: no 3-bit mode on the 6295):

| # | State | Bits | Purpose | Where |
|---|---|---|---|---|
| N1 | `pred[4]` | **4 x 12 = 48** | predictor per channel, **12 bits, not parametric** | `REG` |
| N2 | `idx[4]` | **4 x 6 = 24** | step index per channel | `REG` |
| N3 | `s_cur[4]` | **4 x 11 = 44** | step in force per channel | `REG` |
| N4 | `pcm_r[4]` | **4 x 12 = 48** | channel sample, written by the turn's output pulse | `REG` |
| N5 | `acc` | **12** | accumulator, **shared** (one channel at a time) | `REG` |
| N6 | `lc_r` | **4** | nibble in process, **sign inside** | `REG` |
| N7 | `ch_r` | **2** | channel in turn | `REG` |
| N8 | `st` | **3** | micro-step, eight states | `REG` |
| | **E-core subtotal** | **185** | | |

**E-boundary - 345 bits:**

| # | State | Bits | Purpose | Where |
|---|---|---|---|---|
| E3 | `cur_addr[4]` | **4 x 18 = 72** | current ROM address per channel | `REG` |
| E4 | `end_addr[4]` | **4 x 18 = 72** | end address per channel (from `EA1`-`EA3`) | `REG` |
| E5 | `byte_buf[4]` | **4 x 8 = 32** | ROM byte per channel (2 samples) | `REG` |
| E6 | `nib_sel[4]` | **4 x 1 = 4** | nibble being consumed | `REG` |
| E7 | `att[4]` | **4 x 4 = 16** | attenuation code per channel | `REG` |
| E8 | `busy[4]` | **4** | busy, on `I0~I3` | `REG` |
| E9 | `start_dly[4]` | **4 x 7 = 28** | `15 x n` / `48 x n` start delay (max 75 -> 7 bits) | `REG` |
| | *(E3-E9: **57 bits per channel**, x 4 = **228**, the group of section 1.13.7)* | **228** | | |
| E10 | `mix_acc` | **14** | sum of the 4 channels, **signed** | `REG` |
| E10b | `att_acc` | **14** | Horner accumulator, **signed** | `REG` |
| E10c | `att_cnt` | **4** | counts the 9 Horner steps | `REG` |
| E10d | `turn_ph`, `turn_ch` | **2 + 2** | turn phase (`DEC`/`ATT`/`MIX`/`OUT`), channel in turn | `REG` |
| E11 | `snd_out` | **12** | output after mix law, limiting and return | `REG` |
| | *(turn, attenuator and mix)* | **48** | | |
| E12 | `smp_cnt` | **8** | sampling period counter (max 165) | `REG` |
| E12b | `irst` | **1** | internal reset in progress | `REG` |
| | *(timing)* | **9** | | |
| E13 | `slot_fsm` | **4** | ROM read slot machine (section 2.8.3) | `REG` |
| E14 | `rom_lat_cnt` | **3** | counts the 5 clocks of `tAD` | `REG` |
| E15 | `a_out` | **18** | address output register | `REG` |
| E16 | `fetch_ch` | **2** | channel reading | `REG` |
| | *(ROM fetch)* | **27** | | |
| E17 | `tab_state` | **3** | 6-byte voice-table read state | `REG` |
| E18 | `phrase_lat` | **7** | phrase number from the 1st byte | `REG` |
| E19 | `seq_state` | **1** | `WAIT_1st` / `WAIT_2nd` (section 2.4.1) | `REG` |
| | *(voice table and commands)* | **11** | | |
| E20 | synchronisers `cs_n`, `rd_n`, `wr_n` (2 stages) | **6** | section 1.6.1 point 1 | `REG` |
| E20b | `wr_q3`, `cs_q3` | **2** | third stage: edge of `WR`; level of `CS` with `WR` still low (since 1.1, section 2.10; `rd_q3`, unused, before) | `REG` |
| E20c | `i_lat` | **8** | byte captured on the `WR` rise | `REG` |
| E20d | `d_out` | **4** | the four busy bits on `I0~I3` | `REG` |
| E20e | synchroniser `reset_n` | **2** | `[ARBITRATION B11]` | `REG` |
| | *(bus)* | **22** | | |
| | **E-boundary subtotal** | **345** | | |
| | **TOTAL 6295** | **530** | 185 + 345 | |

`[COMPUTED]` **530 bits = 17 savestate words** (no field split), `ss_addr` **5 bits**.

### 2.13.1 The decisions for the 6295, and **THE STATE TABLE** - `[ARBITRATION B7]`

Which adder, and the order and overlap of decodings, attenuations, accumulations and fetches, so nothing is invented.

#### Who does what, and with which adder

| Block | Where | Adder | Grid |
|---|---|---|---|
| ADPCM decoding | `rmOKIADPCM_core.sv` | **the core's shared one**, 14 bits (`P_MODE = M4`) | `clk`, **11** clocks per channel (load, nine micro-steps, one of margin) |
| attenuator and mix | `rmOKI_6295_voice.sv` | **an OWN 14-bit adder** | `clk`, **9 + 1** micro-steps per channel |
| ROM fetch | `rmOKI_6295_voice.sv` | none (counters) | **`cen_osc`**, `P6295_SLOT_OFS[4]` = 0, 8, 16, 24 |
| bus and voice table | `rmOKI_6295_voice.sv` | none | `clk` / `cen_osc` |

#### The turn, cycle by cycle

> **Current RTL (timing rework of 2026-09-29).** The sequencer of `rtl/rmOKIADPCM_core.sv` has **nine states on a 4-bit
> `st`** (`S_IDLE`, `S_SH`, `S_T1`, `S_A1`..`S_A4`, `S_SUM`, `S_WR`): the second operand and the index sum are registered,
> the predictor is written one step later from `acc`, and no sample changes (`docs/10` section 8.1). On the 6295 the
> `DEC` window is **11 clocks** and the turn `4 x (11 + 9 + 1) + 1 = 85` clocks. Where this section says seven
> micro-steps, `S0..S7`, a 3-bit `st`, `DEC` of 7 or 8 clocks or a turn of 69 or 73 clocks, read the values above.

Starts at `P6295_DEC_T0` = **30** fosc periods (section 2.8.3), on **`clk`**, no internal overlap:

| Phase | `clk` cycles | What it does | Registers written |
|---|---|---|---|
| `DEC(ch)` | **11** | `ld_stb` with `ch_i = ch`, the nine states `S_SH..S_WR` of the core (`docs/10` section 8.1) and one clock of margin; `out_stb` at clock 10: `pcm_r[ch] <= pred[ch]` | `pred[ch]`, `idx[ch]`, `s_cur[ch]`, `pcm_r[ch]`, `acc`, `lc_r`, `st` |
| `ATT(ch)` | **9** | Horner (section 2.6.3), `k` = 0..8 (`k` = 0 a load), `x` from row 1 of section 2.9.3 | `att_acc`, `att_cnt` |
| `MIX(ch)` | **1** | `mix_acc <= mix_acc + att_acc` (first channel: `mix_acc <= att_acc`) | `mix_acc`, `turn_ch` |
| | | repeated for `ch` = 0, 1, 2, 3, **fixed order** | |
| `OUT` | **1** | mix law, **limiting on the centred value**, **return to natural binary**, `snd_out <=` | `snd_out`, `turn_ph` |

`[COMPUTED]` **4 x (11 + 9 + 1) + 1 = 85 `clk` cycles per sample**: of **3000** at 32 kHz (**2.8 %**), about **4** fosc
periods of 132 (22.7 `clk` per fosc period at 4.224 MHz). **The cycle budget constrains no variant.**

#### What overlaps, and what does not

- **Only the ROM fetch overlaps** (`slot_fsm` on `cen_osc` fills `byte_buf[ch]`, the turn runs on `clk`; no shared
  adder); no race, `P6295_DEC_T0` = 30 being after the last fetch (24 + 5 + 1), an **elaboration constraint**.
- **`DEC`, `ATT`, `MIX` do not overlap** (simple, deterministic, free); `ATT(ch)` over `DEC(ch+1)` **is possible**
  (different adders): a **declared** lever, not to improvise.
- **One output register** (`snd_out`), written in `OUT`: the output instant is **derived**.

#### `[ARBITRATION V3]` The adder of the 6295 is ITS OWN, not the core's

Own 14-bit adder in `rmOKI_6295_voice.sv`, **40 uses per sample** (9 + 1 per channel); the core's would need **two
muxes on its 15-bit inputs** (**one more level in the longest cone**); `[COMPUTED]` **about 7 ALMs**, tolerant axis.

#### `[ARBITRATION V6]` The cone of the 6295, and it is not the longest of the chip

```
    att_acc / mix_acc -> operand mux (1 level) -> 14-bit adder -> limiting (1 level, only in OUT) -> register
```

`[COMPUTED]` **shorter** than the core cone (same levels, 14- vs 15-bit carry chain); recentring and return are one-bit
inversions outside it. The structural slack count stays the core's.

#### `[ARBITRATION C13]` The per-channel banks: four EXPLICIT groups, not an indexed array

**All registers**: **four explicit groups**, **4:1 read mux**, **one-hot write enable**. Same cells as an indexed
array, **different M10K risk**: the risk-free form wins (priority 2); an array kept for readability needs **`ramstyle =
"logic"`** (sections 1.13.7, 5.2); `[COMPUTED]` 4 words would waste a 32-word MLAB and add a read cycle. Read **one
channel at a time** by **one** decoder used four times: low ALMs **and** high slack.

#### `[ARBITRATION V5]` The step table: ONE, shared, never replicated

`P_STEP_TBL`: **49 x 11 = 539 bits** once for 4 channels (2156 if replicated); `romstyle = "logic"` **mandatory**; one
access per clock by the channel in turn (section 1.13.7).

#### `[ARBITRATION C9]` No multiplier, in any branch

**No `*`**, no `P6295_ATT_STYLE`: Horner on sums and shifts (section 2.6.3); `DSP = 0` is **structural**, the `.qsf`
attributes a **second** line of defence.

---

# PART 3 - CLOSED LIST OF THE `[UNKNOWN]` ITEMS OF THIS SECTION

Everything **not known** in this boundary, with the parametric form that keeps it from blocking the RTL and how it will
be filled. **No row is filled from general ADPCM knowledge or by analogy with another chip.**

| # | What is not known | Why | Parameter | Default | How it will be filled |
|---|---|---|---|---|---|
| I1 | Law tying `P0`-`P4` to the step index | only "they change the amplitude" (`[94]` p. 479) | `P6258_PTR_LAW`, `P6258_PTR_MAP[32]` | `DIRECT` | 32 runs at constant nibble, distinct amplitudes (section 1.4.3) |
| I2 | Whether the 5 internal-RAM bits are the pointers, per channel | `[ASSUMED]` pairing (section 1.12.5) | `P6258_PTR_PER_CHANNEL` | 0 | write a pointer, record on one channel, read back on another |
| I3 | 6258 status register map | **editions disagree** (section 1.3.2) | `P6258_STATUS_MAP` | **94** | **CLOSED** by Appendix B.1: idle 0x80 = the 1994 map |
| I4 | A write with **two** command bits high | not printed | `P6258_CMD_PRIORITY` | `SP` wins | write `SP`+`PLAY ST`, look at `PLAYM` |
| I5 | 6258 underrun / overrun | not printed | `P6258_STARVE_LAW` | 0 = repeat the last | skip a window, look at the output |
| I6 | `WR` with `CS` high | "inhibited", effect not stated | `P6258_CS_GATES_WR` | 1 = ignore | one write with `CS` high, one low |
| I7 | `SAM1` = `SAM2` = H ("Inhibited") | not printed | `P6258_SAM_HH` | 0 = `VCK` stopped | look at `VCK` |
| I8 | Which `VCK` phase is "high" on the pin | overlined trace in some figures | `P6258_VCK_POL` | 0 | `VCK` vs the transfer instant |
| I9 | Whether `tVM`, `tMH` hold at every fs | all figures at 8 kHz | `P6258_TVM`, `P6258_TMH` | 80, 160 | `MCK` vs `VCK` at 4 and 5.3 kHz |
| I10 | Numeric "centre" at start | "1/2 VDD" is analog | `P6258_CENTER` | `12'h800` | first sample after a start with a known nibble |
| I11 | 6258 state after reset, except flags and output | not printed | **`P_RST_IDX`**, `P6258_CENTER` | 0, `12'h800` | first samples after reset. `[MEASURED]` on the reference, `[UNKNOWN]` on silicon (section 1.8 point 3) |
| I12 | 8 internal-ADC bits -> 12 | not printed | `P6258_ADC8_ALIGN` | 0 = left, zeros | not measurable in an FPGA: declared choice |
| I13 | 6258 analyser latency | not printed | `P6258_ANA_LATENCY` | 1 `VCK` period | record a ramp, count the delay |
| I14 | Quantiser decision rule (sample -> `Ln`) | **published for no variant** | `P_QUANT_LAW` (core) | - | not closable against the data book alone |
| I15 | Voice-detector threshold and count | "a certain value", twice | `P6258_VDS_DELTA`, `P6258_VDS_COUNT`, `P6258_VDS_LAG` | 0, 0, 512 | not measurable without the chip: declared |
| I16 | `ST·SP` debounce duration | declared, not quantified | `P6258_CHATTER` | 0 | not measurable in digital |
| I17 | Whether the 2 Hz of `RECM` scales with fs | not distinguished | `P6258_2HZ_SOURCE` | 0 = from `VCK` | `RECM` in pause at two fs |
| I18 | `SP` during pause | "Do not input SP command during PAUSE" | `P6258_SP_IN_PAUSE` | 0 = ignore | try it |
| I19 | Address shift register 13 or 18 bits | **the volume says both** (section 1.12.4) | `P6258_SFR_W`, `P6258_SFR_USED` | 18, 13 | 18 pulses, read the resulting address |
| I20 | Predictor overflow on **every** variant | only "catched and re-routed as the MSB" | **`P_OVF`**, enum `{WRAP, SAT, MSB_INJECT}` | **per variant**: `WRAP` 5205 `[READ]`, `MSB_INJECT` 5218/6258/6585 `[INTERPRETATION]`, **`WRAP` 6295** `[UNKNOWN]`; `SAT` **the default nowhere** (sections 1.10, 2.9.4, `C8`) | push the predictor to the extremes at constant nibble |
| I21 | Output signed or unsigned | not printed | `P_OUT_SIGNED` | per variant, with `P_OVF` (`C8`) | follows from I20 |
| I22 | Which `I0~I3` bit is which channel (6295 busy) | "channels 1~4 ... on I0~I3" suggests | `P6295_BUSY_BIT0_IS_CH1` | 1 | **CLOSED** by Appendix B.2: bit 0 = channel 1 on the reference |
| I23 | 6295 attenuator linear coefficients | only dB, to 0.1 dB = ±1.2% | **`P6295_ATT_NUM[16]`**, `P6295_ATT_SHIFT` | 256, 177, 128, 89, 64, 48, 32, 24, 16 over 256, then seven times 16 (`B7`) | nine one-channel runs, sample ratios (section 2.6.3) |
| I24 | Attenuation codes `9h`..`Fh` | not in the table | `P6295_ATT_CODE_HI` | 0 = like `8h` | seven runs |
| I25 | 6295 attenuator rounding | not printed | `P6295_ATT_ROUND` | 0 = **arithmetic truncation**; 1 = **round up**, zero cost (carry-in, `B5`) | a case where they differ by 1 |
| I26 | Summing law of the 4 channels | not printed; **not a bare full sum** (section 2.9.2) | `P6295_MIX_LAW`, `P6295_MIX_CLIP_HI/LO` | 0, +2047 / -2048 **on the CENTRED value**, limiting **before** `+2048` (`B5`) | two channels, same phrase (section 2.9.3) |
| I27 | 6295 predictor width - **CLOSED** | the 12 is the DAC, **and the predictor width on all variants** | none | **12, not parametric** | `[ARBITRATION C7]`, section 2.9.1 |
| I28 | 6295 ROM read instants and channel order | not printed, no diagram | `P6295_SLOT_OFS[4]`, `P6295_SLOT_ORDER` | 0/8/16/24, fixed; **decoding instant decided**: `P6295_DEC_T0` = **30**, `>= SLOT_OFS[3] + ROM_LAT + 1` (section 2.8.3, `B2`/`B7`) | `A0~A17` on the pins, 4 channels active |
| I29 | Whether "5 x tCYC" is the true latency | a table max | `P6295_ROM_LAT` | 5 | count address -> data on the pins |
| I30 | 6295 end address inclusive or exclusive | not printed | `P6295_EA_INCLUSIVE` | 1 | a few-byte voice, count the samples |
| I31 | What drops `BUSY` at the end of a phrase | only "Address Compare" | `P6295_END_STOPS_BUSY` | 1 | short voice, read busy |
| I32 | Restarting a 6295 channel already active or starting | not printed; search without result (section 2.4.1) | `P6295_RESTART_ACTIVE` | **1 = ignore** from the 2nd byte to the end of the phrase (as the 6295 reference observed through a recorded program, section 2.4.1); 0 = reload with table re-read (as the 6295 reference measured at the pins); the two black-box references disagree | pin-level restart gates (`docs/14-verification.md` section 5.3.6) |
| I33 | Two "first bytes" in a row | not printed | `P6295_SECOND_BYTE_LAW` | 0 = the second replaces | try it |
| I34 | Whether `RESET` returns the bus machine to `WAIT_1st` | not printed | `P6295_RESET_CLEARS_SEQ` | 1 | reset between the two bytes |
| I35 | Several channel bits, or none, in the 2nd byte | "not possible", effect not stated | `P6295_MULTI_START` | 0 = lowest index | try it |
| I36 | Output during `48 x n` after start | not printed | `P6295_PRE_SILENCE` | 0 = centre | output in those 192/240 clocks |
| I37 | 6295 internal reset duration | not printed | `P6295_RESET_CYCLES` | 0 | a command right after reset |
| I38 | Meaning of `drq`, `sft` on the 6258 reference | no admitted source | `P6258_BENCH_ADAPTER` | - | drive its pins, probes declared first (Appendix B.1) |

### `[ARBITRATION]` Update of the list

Rows I20, I21, I23, I25, I26, I27, I28 carry the decisions `B2`, `B5`, `B7`, `C7`, `C8`. **New rows:**

| # | What is not known | Why | Parameter | Default | How it will be filled |
|---|---|---|---|---|---|
| I39 | 6295 channel state **at the start of a phrase** | `[NOT PRESENT]` | `P6295_PHRASE_RESET` | **`CENTRO_E_INDICE`** `[ASSUMED]` | two phrases in a row on one channel (section 2.11) |
| I40 | 6258 **DRAM** cycle machine: dimensions yes, **instants no** | `[READ]` absence (section 1.12.2) | `P6258_MEM = DRAM` | **DECLARED NOT WRITTEN**, refused by an elaboration guard | a diagram with instants, or a pin measurement |
| I41 | 6258 capture and output **instants** in the `VCK` period | not printed | `P6258_CAP_T`, `P6258_OUT_T` | `DIV/2`, `0` `[ASSUMED]` (section 1.7.2) | the pins. **Sample values unchanged** |

**Forty-one items, none blocking the RTL**: three **closed** (I3, I22, I27), **one declared refusal** (I40), thirty-seven
with a **running default**. I14 and I15 cannot be closed against the data book alone: **the 6258 ANALYSIS path is not
completable at 100% against paper**, while the **playback** path (what the X68000 needs) is untouched.

---

# PART 4 - THE COMPILE-TIME PARAMETERS INTRODUCED BY THIS SECTION

All inside `generate`, constant at synthesis, **none selectable at run time** (a variant register would leave every
variant's logic in silicon).

## 4.1 Selection of the variant and of its parts

| Parameter | Type | Values / default | What changes in silicon |
|---|---|---|---|
| `P_VARIANT` | enum | `V5205`, `V5218`, `V6258`, `V6295`, `V6585`; **no default** in the shells, which fix it | the other four boundaries **are not synthesised**; ALM ceiling per variant |
| `P6258_SA` (stand-alone; `docs/13-parametric-structure.md` section 4.4) | bit | **0** | 0: **not synthesised**: internal RAM (208), per-channel pointers (40), 13+8 counters, 18-bit SFR, flags, `CA1-3`, `A0~A18`, voice detector, 2 Hz, memory machine, refresh. `[COMPUTED]` **500 -> 163** state bits |
| `P_SER_EN` (serial paths; same section) | bit | **1** | 0: no `ADSI`/`SICK`, `DASO`/`SOCK`: **48 bits** and the three inference-risk shift registers |
| `P6258_ANALYZER` | bit | **0** | 0: no **analysis** path (quantiser, I14); the X68000 needs only **playback** |
| `P6258_MEM` | enum | `NONE` / `SRAM_ROM` / `DRAM`, **`NONE`** | `NONE`: no memory machine; `SRAM_ROM`: no refresh counter or `RAS`/`CAS` (**12 bits** fewer); **`DRAM` DECLARED NOT WRITTEN, REFUSED** (`[ARBITRATION B8]`) |
| `P6258_VDS` | bit | **0** | 0: no voice detector (**30 bits**) |
| `P_NCH` of the core (fixed at 4 by the shell) | int | 1...4, **4** | fewer per-channel groups, benches and section 2.9.3 gates only |

## 4.2 Operating parameters - MSM6258

| Parameter | Type | Values / default | Effect |
|---|---|---|---|
| `P6258_TVM` | int | fosc periods, **80** | `MCK` rise after the `VCK` rise; comparison only |
| `P6258_TMH` | int | fosc periods, **160** | `MCK` high phase |
| `P6258_CAP_T` | int | fosc periods, **`DIV/2`** (`VCK` fall) | nibble capture (`ld_stb`) in **every** `VCK` period (`[ARBITRATION B2]`) |
| `P6258_OUT_T` | int | fosc periods, **0** (`VCK` rise) | sample registration (`out_stb`), **one full period of latency** |
| `P6258_MCK_PHASE_PLAY` | int | `VCK` rises, **2** | `MCK` lock in playback |
| `P6258_MCK_PHASE_REC` | int | `VCK` rises, **4** | same in recording |
| `P6258_VCK_POL` | bit | **0** | `VCK` polarity: an inverter |
| `P6258_SAM_HH` | int | 0 / 1 / 2, **0** | inhibited divider combination |
| `P6258_STATUS_MAP` | int | 87 / 94 / 0, **94** (Appendix B.1) | status map; 94: **6 bits** and a mux fewer |
| `P6258_PTR_LAW` | int | 0 `DIRECT` / 1 `ZERO` / 2 `TABLE`, **0** | 0 and 1: `P6258_PTR_MAP` **not synthesised** (160 bits) |
| `P6258_PTR_MAP[32]` | table | identity | only with `P6258_PTR_LAW = 2` |
| `P6258_PTR_PER_CHANNEL` | bit | **0** | 0: **one** pointer register (5 bits), not 8 (40) |
| `P6258_CMD_PRIORITY` | int | 0 = `SP`, 1 = `REC`, 2 = `PLAY` wins, **0** | decoder precedence |
| `P6258_CS_GATES_WR` | bit | **1** | write requires `CS` low: one `and` |
| `P6258_STARVE_LAW` | int | 0 = repeat last nibble, 1 = zero nibble, 2 = freeze, **0** | underrun |
| `P6258_CENTER` | int | 12 bits, **`12'h800`** | predictor at start |
| `P6258_SOCK_DIV` | int | **16** | `SOCK` divider |
| `P6258_SOCK_START` | int | fosc periods, **32** | first `SOCK` edge after the `VCK` rise |
| `P6258_SFR_W` | int | **18** | address shift register width |
| `P6258_SFR_USED` | int | **13** | bits used |
| `P6258_ADC8_ALIGN` | int | 0 / 1, **0** | 8 ADC bits within 12 |
| `P6258_ANA_LATENCY` | int | `VCK` periods, **1** | analyser latency |
| `P6258_VDS_DELTA` | int | **0** | voice-detector threshold |
| `P6258_VDS_COUNT` | int | **0** | occurrences required |
| `P6258_VDS_LAG` | int | `VCK` periods, **512** | 64-128 ms delay |
| `P6258_CHATTER` | int | fosc periods, **0** | `ST·SP` debounce; 0 = no counter |
| `P6258_2HZ_SOURCE` | int | 0 = `VCK`, 1 = fosc, **0** | **12** vs **21** bits |
| `P6258_SP_IN_PAUSE` | bit | **0** | `SP` valid in pause |
| `P6258_OSC_WARMUP` | int | fosc periods, **0** | 0 = no start-up counter |
| `P6258_MEM_ADDR_AT` | int | fosc periods, **240** | address change (section 1.12.2) |
| `P6258_MEM_WE_AT` | int | fosc periods, **192** | `WE` fall |
| `P6258_MEM_WE_W` | int | fosc periods, **32** | `WE` pulse width |
| `P6258_MEM_RD_AT` | int | fosc periods, **208** | internal read |
| `P6258_FIRST_NIBBLE` | bit | 0 = low, 1 = high, **0** | first nibble of the first byte |
| `P6258_ADDR_RAM_MLAB` | bit | 1 = MLAB, 0 = `"logic"`, **1** | the 16 x 13 internal RAM; **never empty**; fallback `"logic"` (`[ARBITRATION V1]`) |
| `P6258_BENCH_ADAPTER` | int | 0 = none, 1 = adapter to the reference, **0** | bench only |

**No** output-truncation parameter (`[ARBITRATION C11]`): always `snd[11:0]`, silence at 2048; the host takes
`snd[11:2]` (section 1.10).

## 4.3 Operating parameters - MSM6295

| Parameter | Type | Values / default | Effect |
|---|---|---|---|
| `P6295_SMP_MUL` | int | **33** | the 33 of `33 x n` |
| `P6295_VOICE_MUL` | int | **48** | the 48 of `48 x n` |
| `P6295_BUSY_MUL` | int | **15** | the 15 of `15 x n` |
| `P6295_N_SS_H` | int | **4** | `n` with `SS` = "H" |
| `P6295_N_SS_L` | int | **5** | `n` with `SS` = "L" |
| `P6295_ATT_SHIFT` | int | **8** | denominator 256 |
| `P6295_ATT_NUM[16]` | table | **256, 177, 128, 89, 64, 48, 32, 24, 16**, then **seven times 16** | coefficients by direct 4-bit index; no logic change (section 2.6.3) |
| `P6295_ATT_CODE_HI` | int | 0...3, **0** | codes `9h`..`Fh`, realised by the trailing entries |
| `P6295_ATT_ROUND` | bit | **0** | 0 = arithmetic truncation per Horner step; 1 = round up, zero cost (`[ARBITRATION B5]`) |
| `P6295_MIX_LAW` | int | 0...3, **0** | combination of the 4 channels (section 2.9.3); last stage only |
| `P6295_MIX_W` | int | **14** | accumulator width, 12 + log2(4) |
| `P6295_MIX_CLIP_HI` / `_LO` | int | **+2047 / -2048** | limiting **on the CENTRED value**, **before** `+2048` |
| `P6295_PHRASE_RESET` | enum | `PROSEGUE` / `CENTRO` / `CENTRO_E_INDICE`, **`CENTRO_E_INDICE`** | phrase-start reset (section 2.11), `[ASSUMED]`; `ch_init_stb`, `P_CH_INIT = 1` |
| `P6295_DEC_T0` | int | fosc periods, **30** | turn start; **elaboration constraint** `>= P6295_SLOT_OFS[3] + P6295_ROM_LAT + 1` |
| `P6295_OUT_W` | int | **12** | output width (12-bit DAC) |
| `P6295_BUSY_BIT0_IS_CH1` | bit | **1** | busy bit mapping |
| `P6295_EA_INCLUSIVE` | bit | **1** | end address = last byte played |
| `P6295_END_STOPS_BUSY` | bit | **1** | address compare drops busy |
| `P6295_RESTART_ACTIVE` | bit | 0 = reload, 1 = ignore, **1** | restart of an active or starting channel (section 2.4.1, I32) |
| `P6295_SECOND_BYTE_LAW` | int | 0...2, **0** | a second "first byte" |
| `P6295_RESET_CLEARS_SEQ` | bit | **1** | reset clears the bus machine |
| `P6295_MULTI_START` | int | 0...2, **0** | several channel bits |
| `P6295_PRE_SILENCE` | bit | **0** | output during the `48 x n` wait |
| `P6295_RESET_CYCLES` | int | **0** | internal reset duration |
| `P6295_ROM_LAT` | int | fosc periods, **5** | address -> data latency (`tAD`) |
| `P6295_SLOT_OFS[4]` | table | **0, 8, 16, 24** | fetch instant per channel |
| `P6295_SLOT_ORDER` | bit | 0 = fixed, 1 = rotating, **0** | channel order on the ROM bus |
| `P_NIB_HI_FIRST` (shared, section 4.4) | bit | **1** on the 6295 | **high** nibble first, the **opposite** of the 6258 |

**No** `P6295_ATT_STYLE` (`[ARBITRATION C9]`) and **no** `P6295_PRED_W` (`[ARBITRATION C7]`).

## 4.4 Shared parameters that this section uses but does not define

Core parameters (definitive names, `[ARBITRATION B12/C8]`):

| Parameter | Value | Why the boundary touches it |
|---|---|---|
| `P_STEP_N` | **49** (range `2..64`) | step-table entries, `[MEASURED]` `docs/06-step-table.md` |
| `P_STEP_W` | **11** | entry width, from 1552 |
| `IXW` | **6** | index width, `$clog2(49)` |
| `P_STEP_TBL` | 49 entries | the 6258 pointers enter **the initial index** (section 1.4.3); **539 bits, one copy** (sections 1.13.7, 2.13.1) |
| `P_IDX_DELTA[8]` | `{-1,-1,-1,-1,+2,+4,+6,+8}` | index offset, held at 0 and 48 |
| `P_RST_IDX` | **0** | after reset and, on the 6295, at phrase start. `[MEASURED]` on the reference, `[UNKNOWN]` on silicon |
| `P_OVF`, `P_OUT_SIGNED` | per variant | output port and limiting law (sections 1.10, 2.9.4) |
| `P_D_REG`, `s_cur` | 1 | registered step in force: keeps the step ROM **out** of the critical cone |
| `P_CH_INIT` | **1** on 6258 and 6295 | enables `ch_init_stb` (`P6258_CENTER`, `P6295_PHRASE_RESET`) |
| `P_QUANT_LAW` | - | the 6258 analysis path, not closable against paper |
| `P_NIB_HI_FIRST` | 0 on the 6258, **1** on the 6295 | nibble order, **opposite** (sections 1.3.3, 2.7.3) |

---

# PART 5 - M10K = 0: WHAT GOES IN THE `.qsf` AND IN THE ATTRIBUTES, FROM DAY ONE

`M10K = 0` is **primary**, right **from the start**: another chip of the project got **2 M10K per instance** without
these lines.

## 5.1 In the `.qsf`

```tcl
set_global_assignment -name AUTO_SHIFT_REGISTER_RECOGNITION OFF
set_global_assignment -name AUTO_RAM_RECOGNITION OFF
set_global_assignment -name AUTO_ROM_RECOGNITION OFF
set_global_assignment -name AUTO_DSP_RECOGNITION OFF
```

The first matters most (`adsi_sr` 12, `daso_sr` 12, `sfr` 18 are exactly what becomes `altshift_taps`); RAM/ROM cover
the **539-bit** step table and the **208-bit** internal RAM; `DSP = 0` **does not rest** on the fourth (no `*` exists,
`[ARBITRATION C9]`), whose exact name must be confirmed on the Quartus in use. **`[ARBITRATION V8]` Two ELABORATION
guards** (deterministic, simulation-independent, **zero cells**): **the dummy step table does not compile for hardware**
(`P_TBL_SRC != TBL_MEAS` outside the bench) and **`P6258_MEM = DRAM` does not compile** (section 1.12.2); each is a
negative array size plus `$fatal` in `initial`:

```systemverilog
    localparam int G_TBL = (P_TBL_SRC != TBL_MEAS && !`RM_BANCO) ? -1 : 1;
    logic la_tabella_dei_passi_non_e_quella_misurata [G_TBL];      // G_DRAM: section 1.12.2
```

**Method note**: recognition off **globally**, on by hand where needed: **no array of this chip belongs in M10K**.

## 5.2 In the RTL attributes

| Construct | Bits | Attribute |
|---|---|---|
| `iram_addr` **16 x 13** (6258) | 208 | `(* ramstyle = "MLAB, no_rw_check" *)`; **declared fallback** `(* ramstyle = "logic" *)`, `[ARBITRATION V1]` |
| `iram_ptr` 8 x 5 (6258) | 40 | `(* ramstyle = "logic" *)` |
| step table `P_STEP_TBL`, **one copy** | **539** | `(* romstyle = "logic" *)` if an array and not a `case`, `[ARBITRATION V5]` |
| `adsi_sr` 12 **and** `daso_sr` 12, in **`rmOKI_ser.sv`** | 24 | `(* altera_attribute = "-name AUTO_SHIFT_REGISTER_RECOGNITION OFF" *)` **on `rmOKI_ser.sv`** |
| `sfr` 18, in **`rmOKI_6258_mem.sv`** | 18 | the **same**, **also on `rmOKI_6258_mem.sv`** (`[ARBITRATION V4]`) |
| the four per-channel groups of the 6295 | **228** | **four explicit register groups**; as arrays `(* ramstyle = "logic" *)` **mandatory**, `[ARBITRATION V2/C13]` |
| attenuator multiplier | - | **does not exist** (`[ARBITRATION C9]`); `(* multstyle = "logic" *)` only as second defence |

**No array without an attribute**: otherwise the fitter chooses, and on a large array it picks an M10K.

## 5.3 The check after compilation

*Resource Utilization by Entity*, chip instance, **all three**: `M10K blocks = 0`, `DSP blocks = 0`, `slack (setup,
96 MHz) >= 0` **and above the reference's**. If one fails, **do not trim cells**: come back to this PART.

---

# PART 6 - SLACK, SAVESTATE AND THE WRITING RULES THAT DEPEND ON THEM

## 6.1 Slack - the six rules of this section

Slack is the **first** constraint (`>= 0 at 96 MHz` **and above the reference's**); rule 7 was added by
`[ARBITRATION V6]`:
1. **No combinational path from a bus input to an output**: registered data, strobes drive **only** buffer enables
   (sections 1.6.1 point 5, 2.10).
2. **No asynchronous latch, no `always @(posedge wr_n)`**: one 96 MHz clock, enables for the rest.
3. **No adder tree**: a full period separates capture and output (>= 512 fosc periods on the 6258, 132 clocks on the
   6295): **one multi-cycle adder** (as for the 5205 core), which also saves cells.
4. **One 14-bit adder in the 6295, the voice module's own** (`rmOKI_6295_voice.sv`), **40 uses** per sample: not four
   blocks, not a multiplier (none exists, `[ARBITRATION C9]`), not the core's (two muxes on its 15-bit inputs = **a
   level in the longest cone**, `[ARBITRATION V3]`); `[COMPUTED]` **about 7 ALMs**.
5. **No deep mux on a long path**: the 6258 RAM in MLAB with registered read (section 1.13.6 decision 1).
6. **Timing comparisons (`tVM`, `tMH`, `P6258_CAP_T`, `P6258_OUT_T`, `P6295_DEC_T0`, the 6295 slots) are against
   constants**: one LUT each.
7. **The 6295 cone is not the longest**: operand mux -> **14**-bit adder -> limiting (output cycle only) -> register;
   shorter carry chain than the core's (14 < 15); recentring and return are outside it (section 2.13.1).

The 6258 reference is outside the repo: slack is compared **at equal boundary** (divider outside both, same outputs),
declared **before** measuring.

## 6.2 Savestate - in from day one

A project constraint (`[ARBITRATION B4]`). (1) **Flip-flop count** (area) and **savestate width** are distinct numbers,
never mixed. (2) **EVERY flip-flop enters the savestate**, the one project-wide exception being the frequency-pin
constants re-registered at every `cen` (`T_END`, `T_FALL`, `T_CAP`, `T_OUT`, **28 bits**), which rebuild themselves;
**empty on the 6258 and 6295**, so **synchronisers included** (`[ARBITRATION B11]`: the `AC` and `RESET` stages).
(3) **`SSW`, `SS_WORDS` are DERIVED `localparam`s**: `SS_WORDS = (SSW + 31) / 32`, `ss_addr` `$clog2(SS_WORDS)` wide;
fields packed **from bit 0 up** in the order of the tables of sections 1.13 and 2.13, **no field split across words**,
spare bits zero; **a later register goes at the end, never in the middle** (section 1.13.4 shows why totals are never
hand-written).

| Group | Bits | In the savestate? |
|---|---|---|
| A-core (section 1.13.1) | 61 | **yes**, `s_cur` and `acc` included |
| A-boundary of the 6258 | 19 | **yes**: without the fs counter the `VCK` phase is lost; `vck` is a register |
| B - CPU bus | 35 (map 94) | **yes, synchronisers included** |
| C - serial paths | 48 | **yes** if `P_SER_EN = 1`, shift registers included |
| D - stand-alone (`SRAM_ROM`, `P6258_PTR_PER_CHANNEL = 0`) | 337 | **yes**, **including the 208-bit RAM** (`[94]` p. 479: without it the external memory cannot be reproduced) |
| E - 6295 (185 + 345) | 530 | **yes**; `[NOTE]` `byte_buf` (or a wrong nibble on restart) and the **turn** state (`att_acc`, `att_cnt`, `turn_ph`, `turn_ch`) |

| Configuration | `SSW` | `SS_WORDS` | `ss_addr` |
|---|---|---|---|
| 6258 CPU, `P_SER_EN = 0` | **115** | **4** | 2 bits |
| 6258 CPU, `P_SER_EN = 1` | **163** | **6** | 3 bits |
| 6258 stand-alone (`SRAM_ROM`, `P_SER_EN = 1`) | **500** | **26** | 5 bits |
| 6295 | **530** | **17** | 5 bits |

**Write side, no shadow register**: the shell gives the core `ss_di[31:0]` = `ss_wdata` (**wires only**) and a
**one-hot** `ss_wsel[SS_WORDS-1:0]`; each register takes a **fixed slice** of `ss_di`, enabled by `ss_wsel[word]`;
`ss_do` leaves the core **flat** and the **only** `unique case (ss_addr)` is in the shell. `[COMPUTED]` **zero extra
flip-flops** (the per-bit 2:1 mux was counted); a shadow register would **double** the state; writes happen **with the
machine stopped**, out of the critical cone. **Check**: savestate off and on, **slack unchanged**. Written **from the
tables of sections 1.13 and 2.13** row by row; the bits must sum to the derived total, or a state is missing.

---

# PART 7 - WHAT THIS SECTION DOES **NOT** COVER

| Not here | Where it is / whose it is |
|---|---|
| The **quantisation step table** and `M(Ln)` | on no page of any volume (`docs/00-sources.md` section 9, 1337 pages: **do not redo it**); **MEASURED**: 49 entries, `docs/06-step-table.md`, confirmed by `docs/07-sine-gate.md`, written out in section 1.4.3 |
| **Sample reconstruction**, step update | core (`docs/10-core.md`) |
| **Overflow behaviour** per variant | core; here only the port and the parameter (sections 1.10, 2.9.4) |
| **MSM5205**, **MSM5218**, **MSM6585** | no register bus: nibbles on pins (5205, 6585); 4 bidirectional data pins, `ANA/SYN`, `SCON`, 12-bit serial output (5218) |
| **5205/5218 timing** and reset machines | **different** from the 6258 (a level on `AC`, section 1.8): **not copied either way** |
| The 6585 internal **low-pass filter** | only a graph: not bit-exact reproducible |
| **Cycle comparison with the 5205 reference** | timing, clock shape, reset and wrap-around **from the data book, not the reference** |
| **Numbered pinout** | `[PAGE NOT READ]`: `[94]` p. 438-443 (6258), p. 65-66 and `[87]` p. 42 (6295); **not needed** |
| **DAC**, **ADC**, **oscillator**, 96 MHz divider | outside the boundary (sections 0.1, 0.2) |

---

# APPENDIX A - THE CHECKS THAT MUST HOLD BY CONSTRUCTION

RTL `assert`s and bench gates, passed **before** any other number; they hold **by construction**, without any
`[UNKNOWN]`. A bench failing them is wrong and its numbers are not reported.

| # | Invariant | Why it holds by construction |
|---|---|---|
| A1 | 6258: `tMH + tML` = **two** sampling periods; 160 + 864 = **1024** = 2 x 512 at 8 kHz | `[COMPUTED]` section 1.5.2 point 1 |
| A2 | 6258: `tVH = tVL`, `VCK` 50% at every divider | `[READ]` + `[COMPUTED]` section 1.5.2 point 2 |
| A3 | 6258: `tVM + tMH` = 240 < 256: the `MCK` fall is **inside high `VCK`** | `[COMPUTED]` section 1.5.2 point 3 |
| A4 | 6258: with `ptr = 0` the three `P6258_PTR_LAW` laws agree | section 1.4.3: **makes I1 harmless** |
| A5 | 6258: with `P6258_SA = 0` no internal RAM, 13+8 counters, 18-bit SFR or channel flags in the fitter report | `generate` |
| A6 | 6295: `48 = 33 + 15`: `BUSY` at `15 x n`, voice **one sample later** | `[COMPUTED]` section 2.8.4 |
| A7 | 6295: `33 x 5 = 165` clocks = **156.25 µs** at 1.056 MHz = "Approx. 156 µs" | `[COMPUTED]` section 2.4 point 4 |
| A8 | 6295: `15 x 5 = 75` = "75 TCYC" = "71 µs" | `[COMPUTED]` section 2.3.2 |
| A9 | 6295: one channel at `0h`: mix laws 0, 2, 3 agree, law 1 gives **one quarter** | section 2.9.3: **makes I26 harmless** |
| A10 | 6295: even-code `P6295_ATT_NUM` = 256 ... 16: **exact** 1/1 ... 1/16, 1/16 **printed** | `[COMPUTED]` + `[READ]` section 2.6.2 |
| A11 | 6295: table address = `phrase x 8` by **concatenation**; 127 -> `0x3F8` (printed) | section 2.7.1 |
| A12 | 6295: terminal list = **44** = QFP44 | `[COMPUTED]` section 2.2 |
| A13 | 6258: 2^8 bytes x 8 = **2 K-bit**, the declared subdivision step | section 1.12.4: **explains 13 + 8** |
| A14 | 6258: `SOCK` = fosc/16: 192 < 512 fosc periods per sample at 8 kHz | `[COMPUTED]` section 1.9.4 |
| A15 | Both: `M10K = 0`, `DSP = 0` **for every variant compiled alone** | section 5.3 |
| **A16** | 6258: **one sample per `VCK` period** (exactly `fs` per second), one byte every **two** periods | section 1.7.2, `[ARBITRATION B3]`. **Fails = an octave high** |
| **A17** | 6295: at **`0h`** with `ROUND = 0` the attenuator output **equals** the input bit for bit; `ROUND = 1` gives `x + 1` | section 2.6.3: Horner bit order. **`x/256` = reversed index** |
| **A18** | 6295: a **mute** channel at **`8h`** gives `snd` = **2048**, not 128 | section 2.9.3, `[ARBITRATION B5]`: catches what `A9` misses |
| **A19** | 6295: the turn lasts **85** `clk` cycles (4 x 21 + 1), **inside** the period at every `SS` and fosc | section 2.13.1: **2.8 %** at 32 kHz |
| **A20** | 6258: `DIV/2` (256, 384, 512) falls **after** `tVM + tMH + tWMH` = **248.2** fosc periods | section 1.7.2, `[ARBITRATION B2]` |

## A.1 The order in which they are passed

`[METHOD NOTE]` First A1-A3, A6-A8, A10-A14 (arithmetic on printed numbers), then A4, A9, A5, A15 (a compilation and a
run), **only then** the real numbers. A wrong bench is worse than none: it sends you chasing ghosts.

---

# APPENDIX B - WHAT THE TWO REFERENCE GATES ADD TO THIS SECTION

`[MEASURED]` Two gates **at the pins** of two black-box references (one 6258, one 6295); **no line of their code was
opened**. Rule: **timing** from the **data book**; **gap 0** against a reference **only on the sequence of values per
sample**.

## B.1 MSM6258 - what was measured at the pins

| Item | `[MEASURED]` on the reference | Effect on this section |
|---|---|---|
| `addr` = 0 -> commands and status; `addr` = 1 -> ADPCM data | **closes I38 in part**: `addr` = `D/C` **inverted**; adapter `addr = ~dc` |
| `datout` with `addr` = 0: **0x80 at idle**, 0x00 in playback | **decides I3 for the 1994 map** (`[94]` p. 480: `D0`~`D6` 'L', `D7` 'H' = 0x80): `P6258_STATUS_MAP` = **94**; the 1987 map stays a parameter (6 bits, a mux) |
| `clkdiv[0]` = `SAM1`, `clkdiv[1]` = `SAM2`; periods **exactly 1024, 768, 512** ticks | **confirms** `[94]` p. 466 Table 1 and the bit order of section 1.7.1 |
| `clkdiv` = 3 (**inhibited**) -> 512 ticks, not stopped | I7: not a manufacturer datum; `P6258_SAM_HH` stays a parameter, value **1 = like /512** first to try in a comparison |
| One data request every **2.000 samples** at all dividers | **confirms** `[94]` p. 461, **closes B3**: one byte every TWO `VCK` periods, ONE nibble per period |
| START is **0x02** on `addr` = 0 | **confirms** section 1.3.1 (`D1` = `PLAY ST`); the `D1`-for-REC figure (`[94]` p. 451) is a misprint |
| `drq` **active high**, a **level** rising and staying until the data write | I38 closed for `drq`: not a real pin (no `WAIT`/`READY`, section 1.6); **not added**: the real request is `MCK`; a host DMA derives it from `MCK` **in the wrapper** |
| `sft` = **the host audio clock pulse**, from its instantiation in the host core that embeds the chip | I38 closed for `sft`: our `cen_osc` (section 0.1); **confirms the boundary** |
| START accepted **immediately** after reset (at 50, 500, 5000, 20000, 70000 ticks) | no `tAS >= 16 ms` in the reference, a driver constraint anyway; `P6258_OSC_WARMUP` = **0** |
| First `drq` **1.0 fosc period** after START in **all** 512 phases; first output at 1.1 | **DIVERGENT**: the data book wants the first `MCK` at the **2nd `VCK` rise** with `VCK` running (section 1.7.4); the reference **restarts the sample grid at START**. `P6258_MCK_PHASE_PLAY` = **2** stays; **gap 0 on start instants not obtainable** |
| `0x77` repeated stops at `0x7FF`, `0xFF` at `0x800`: **signed, saturating** | I20: the reference's protection, not a manufacturer datum. **`P_OVF`** (6258) = **`MSB_INJECT`** `[INTERPRETATION]`; `SAT` gives gap 0 against **that reference** only, **the default nowhere**; **not carried to the 6295** |
| Direction and minimum step **+2.00 / -2.00** per sample (half step 2, step 4 on 12 bits) | **CONFORMING**, identical to the 5205 reference (item V9); confirms the 5 mV invariant |

**Defaults changed**: `P6258_STATUS_MAP` -> **94** and, for the bench, `addr = ~dc`. Everything else confirms or is a
declared divergence: **no timing changes**.

## B.2 MSM6295 - what was measured at the pins

| Item | `[MEASURED]` on the reference | Effect on this section |
|---|---|---|
| Sampling period **132.00** ticks (`ss` = 1), **165.00** (`ss` = 0), constant over 70 samples | **CONFORMING**: `33 x n`, `SS` = "H" -> n = 4; `P6295_SMP_MUL` = 33, `P6295_N_SS_H` = 4, `P6295_N_SS_L` = 5 stay |
| Idle status **`0xF0`**; busy of **channel 1 = bit 0** | **closes I22**: `P6295_BUSY_BIT0_IS_CH1` = **1**; the four high "1"s are the reference's choice (our `I4`~`I7` are not outputs, section 2.2) |
| Voice audible **498.5-620.5** ticks after the second byte (`ss` = 1) vs **192**; 620.5-775.5 (`ss` = 0) vs 240 | **DIVERGENT**, phase-dependent; `P6295_VOICE_MUL` = **48** stays; **gap 0 on the start instant not obtainable** |
| Busy **almost never shows** while playing (19 starts of 24); when it does, 0.8-5.8 ticks after the second byte, not `15 x n` | **DIVERGENT**: `P6295_BUSY_MUL` = **15** stays |
| A start 10 ticks after reset behaves like one at 5000 | consistent with `tRC >= 250 ns` being a driver constraint; `P6295_RESET_CYCLES` = **0** |
| The reference's `sample` pin pulses **several times per sample** (795 pulses in about 16500 ticks) | recorded only: no such pin on the 6295 |

**No 6295 default changes**; the divergent instants (voice start, busy rise) stay **those of the data book**.

## B.3 Consequence on the method, for whoever writes the RTL

`[MEASURED]` The three gates (5205, 6295, 6258 references) agree: **references are reliable on values per sample, not
on instants**. (1) **Instants come from the data book** (sections 1.5, 1.7, 2.8, 2.10), never changed to match a
comparison. (2) **Gap 0 is measured only on the sequence of values per sample**, away from the extremes, where the
overflow protection (a signed saturation in the references, `[MEASURED]`) does not act. (3) **A mismatch on instants is
not our defect**: recorded as a declared divergence with the data-book page. (4) The gates **close** only
`P6258_STATUS_MAP` = 94 and `P6295_BUSY_BIT0_IS_CH1` = 1; the other thirty-six PART 3 rows stay `[UNKNOWN]` with their
defaults.

---

*End of section 12.*
