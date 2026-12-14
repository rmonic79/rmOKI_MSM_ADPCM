# 13 - Structure specification: file tree, parameters, area, timing, save state

> **What this file is for.** Whoever writes the RTL has **only this repository**: no data book, no reference, nobody
> to ask. Every number needed for structure, parameters, area and timing is therefore **written out here** with its
> page, and every datum that is **not known** has the **parametric form** in which it is written, so that the gap
> does not block the work. No pointer to a PDF. Allowed pointers are only documents of this repository
> (`docs/00-sources.md`, `docs/06-step-table.md`, `docs/07-sine-gate.md`, `SPECIFICATION.md`, `docs/10-core.md`,
> `docs/11-timing-and-reset.md`, `docs/12-bus-and-commands.md`, `docs/14-verification.md`), and none of them has to
> be opened to read a number of this section. Where this section overlaps docs/10, docs/11 or docs/14, its number
> carries its page and is compared with the other, not substituted.
>
> **Tags.** `[READ]` printed in the data book, with the page · `[COMPUTED]` with the formula · `[MEASURED]` at the
> pins or on a fitter report · `[ASSUMED]` our declared choice · `[UNKNOWN]` not known, written as a parameter ·
> `[CHOICE]` structural decision (how we build it, not a manufacturer datum) · `[INTERPRETATION]` our reading of an
> ambiguous text. **Pages.** `[87]` = OKI data book 1987, `[94]` = OKI data book 1994, `FEDL6585-03` = stand-alone
> MSM6585 datasheet (2004); page = PDF page (printed page = PDF page minus 5). The documents are outside the
> repository, which is why every number is transcribed here.
>
> **Forbidden**: anything that comes from a third-party implementation, here or in the RTL. Of the black-box
> references (they exist for MSM5205, MSM6295 and MSM6258) **only the pins** are used.

---

## 4.0 The two primary constraints, and how this section enforces them

Order of precedence declared by the author:

| # | Constraint | Enforced by |
|---|---|---|
| 1 | **TIMING: slack >= 0 at 96 MHz AND above the reference's** | section 4.8: multi-clock core on **one shared adder**, no carry chain longer than **15 bits**, no combinational path through two sums |
| 2 | **M10K = 0** (zero, not "few") | section 4.7: closed list of what synthesis would put in block memory, with a countermeasure for each; `.qsf` lines and source attributes |
| 3 | **GAP 0** where a reference exists, inside the legitimate band; elsewhere correctness against the data book | section 4.9: form of the comparison and the **half-scale offset** that makes it possible |
| 4 | **DSP = 0** | section 4.5: no `*` in the RTL; attenuator and step by **shifts and sums** |
| 5 | **ALM: TOLERANT axis** (the MSM5205 reference is at **58.8**; our number is declared, cells are not chased) | sections 4.6 and 4.11: same measurement boundary as the reference, count of the state bits |
| 6 | **All variants, as compile-time parameters inside `generate`** | sections 4.2, 4.3, 4.4 |
| 7 | **Save state built in from day one** | section 4.10 |
| 8 | **Zero attempts** | every number here is a computation declared beforehand, not a measurement chased afterwards |

Rule applied to every choice of this section: a decision that **costs cells to protect timing or M10K is taken
without discussion**; the opposite trade (losing slack or lighting an M10K to shave cells) **is never made**. ALMs
matter only at gross scale: a reference at 96 against ours at 500 would matter, against 150 it does not.
Constraints 1 and 2 are met **by construction** (sections 4.8 and 4.7), not measured afterwards in the hope they hold.

**The only baseline that exists**, `[MEASURED]` from the fitter report (*Fitter Resource Utilization by Entity*) of
the host core that embeds the chip, Cyclone V device **5CSEBA6U23I7**:

| Instance of the reference | ALM | Comb. ALUT | Registers | M10K | DSP |
|---|---|---|---|---|---|
| complete MSM5205 decoder | **58.8** | **98** | **82** | **0** | **0** |
| of which the ADPCM core | 52.8 | 86 | 74 | 0 | 0 |
| of which the timing generation | 6.0 | - | - | 0 | 0 |

The other four variants have **no area ceiling**: only M10K = 0, DSP = 0 and slack >= 0 at 96 MHz.

---

## 4.1 The measurement boundary - the first thing to fix, or different things are compared

The 58.8 ALM is measured in a precise context: **our module must sit at the same boundary**, or the number means
nothing.

| Element of the context | In the reference | In our module |
|---|---|---|
| Enable at oscillator frequency | **in the PARENT**: 8-bit counter, enable when the count reaches **249** | **outside the module**: one `cen` signal, one pulse per `fosc` period. No prescaler counter, no PLL inside |
| Divider from `fosc` to `fs` (/96, /64, /48) | inside the module (`VCK` is a chip pin) | **inside the module** |
| Divider selection | **CONSTANT** in the parent | tied to the **same constant** in the equal-boundary project, so the fitter prunes the decoding the same way |
| One of the outputs | **unconnected**, therefore pruned | the same output left unconnected in the equal-boundary project |

`[COMPUTED]` `96 000 000 / 250 = 384 000 Hz` **exactly** (a count to 249 from 0 is a 250-cycle period): for MSM5205
and MSM5218 the parent gives `fosc = 384 kHz` at 96 MHz with no frequency error. For the other variants the ratio
is **not an integer**, another reason why `cen` is generated outside: `96 / 4.096 = 23.4375` (MSM6258),
`96 / 1.056 = 90.909...` and `96 / 4.224 = 22.727...` (MSM6295), `96 / 0.640 = 150` **integer** (MSM6585: a counter
to 150). The 6258 and 6295 need a fractional divider, which **is the parent's job**.

**Measurement rule**, written in the Quartus project and not remembered: every ALM number is declared together with
its boundary. Two projects (section 4.12): `m5205` (boundary equal to the reference) and `m5205full` (every real pin
as a port).

---

## 4.2 RTL file tree

The 6258 bus has a file of its own (the CPU version must compile **without** the address chain, and the fitter
report must show them as **two distinct entities**), and the save-state packing has its own header:

| File | Contents | Variants |
|---|---|---|
| `rtl/rmOKIADPCM_pkg.sv` | package `rmOKIADPCM_pkg`: variant codes, **every `localparam` derived** from the variant (widths, dividers, pin maps, timing laws, instants, save-state width), types, pure stateless functions | all |
| `rtl/rmOKIADPCM_steps.svh` | **the MEASURED step table**: `P_NSTEP = 49`, the 49 values of `P_STEP_TBL`, the 8 entries of `P_IDX_DELTA`, `P_RST_IDX = 0`, `P_STEP_W = 11`, with the full provenance tag (section 4.6.1). Included by the core | all |
| `rtl/rmOKIADPCM_core.sv` | core `rmOKIADPCM_core`: 12-bit predictor, step register `s_cur`, **nine-state sequencer on one shared adder** (seven micro-steps at the time of the specification) (section 4.8.2), overflow law `P_OVF`, core save state as a flat vector | all |
| `rtl/rmOKIADPCM_tick.sv` | phase counter on `cen`, **registered** `VCK` output, capture instant, output instant, **the three reset machines** (three different machines, not one parameter), two-stage synchroniser of the reset pin | 5205, 5218, 6585 |
| `rtl/rmOKIADPCM_enc.sv` | quantiser of the **analysis** branch: `dn`, decision of the four bits, reuse of the core's predictor and step | MSM5218, MSM6258 |
| `rtl/rmOKI_ser.sv` | serial paths: 12-bit input shift register (`ADSI`/`SICK`), output register (`SOCK`/`DASO`/`MSB-SO`), their clocks. **Carries the attribute against shift-register recognition** (section 4.7 point 4) | MSM5218, MSM6258 |
| `rtl/rmOKI_6258_bus.sv` | CPU bus of the 6258: synchronisers of `CS`/`RD`/`WR`, the four registers, commands, status (`P6258_STATUS_MAP = 94`), `MCK`, `PLAYM`/`RECM`/`OVF` | MSM6258 |
| `rtl/rmOKI_6258_mem.sv` | stand-alone only: **internal address RAM 16 x 13 = 208 bits** (`[READ]` `[94]` p. 473, "Write addresses in all the thirteen bits D0 through D12"), address chain **13 + 8** (`cnt_hi` 13 and `cnt_lo` 8 are **two distinct registers**), end compare, channel flags, pause, voice detector, memory machine `P6258_MEM`. **Also carries the shift-register attribute**, for the 18-bit `sfr` (section 4.7 point 5-bis) | MSM6258 with `P6258_SA = 1` |
| `rtl/rmOKI_6295_voice.sv` | phrase table, path to the ROM, **four explicit register groups** (not an indexed array), attenuator by **shifts and sums on an own 14-bit adder**, sum of the four channels on the same adder, limiting and output | MSM6295 |
| `rtl/rmOKIADPCM.sv` | **parametric** top: one `generate` instantiating the shell of the chosen variant | optional single entry point |
| `rtl/rmMSM5205.sv`, `rtl/rmMSM5218.sv`, `rtl/rmMSM6258.sv`, `rtl/rmMSM6295.sv`, `rtl/rmMSM6585.sv` | **five shells**, one per variant: the port list is **exactly the chip's**, each instantiates core + periphery with `P_VARIANT` fixed | one each |
| `rtl/rmOKIADPCM_ss.svh` | save-state packing: the word-to-field map of section 4.10.2, declared **once only**. A save state written with one order and read with another is silently wrong | all |

**Why five shells and not one top with the union of the ports.** A union top lets into the measurement pins the
variant does not have (the fitter keeps top-level ports), and falsifies the number. With one shell per variant the
port list **is the chip's pinout**, checkable row by row against this document, and the fitter report gives one row
for the variant and **none** for the others. The parametric top `rmOKIADPCM.sv` stays for those who want one name:
its `generate` instantiates the right shell, and unused inputs are tied to constants **inside the `else` branch**.

---

## 4.3 Ports of the five shells - complete lists

The names below are the port names of the RTL (a pin with a bar is `_n`). Every shell also carries the verification
taps `tap_pred`, `tap_idx`, `tap_scur`, `tap_nib` and `tap_stb` (copies of the core state, meaningful with
`P_VER_TAPS = 1`, left unconnected in a release) and exposes `SS_WORDS` and `SS_AW` as `localparam`s. The stand-alone
6258 has the memory pins `a_out[18:0]`, `ras_oe_n`, `cas_n` and `we_n` (section 4.3.4).

Conventions common to all five:

| Port | Dir | Width | Meaning |
|---|---|---|---|
| `clk` | in | 1 | system clock, **96 MHz**. The only clock of the module |
| `cen` | in | 1 | **one pulse, high for one cycle, once per `fosc` period**, generated by the parent (section 4.1) |
| `rst` | in | 1 | **host** reset (FPGA power-up), synchronous, active high. **Not the chip's RESET pin** |
| `snd` | out | 12 | predictor value, **unsigned straight binary, silence at 2048** (section 4.9). **The only sound output of every shell, on all five variants** |
| `snd_sample` | out | 1 | one-cycle pulse in the `cen` in which `snd` changes |
| `ss_addr`, `ss_wdata`, `ss_we`, `ss_rdata` | in/out | section 4.10 | save state |

> **`dac10` does NOT exist as a port.** Every shell has the single sound output `snd[11:0]`, same width on all
> variants. Where the chip has an internal **10-bit** DAC (MSM5205, MSM5218, MSM6258) **the host** uses `snd[11:2]`
> (stated once, here); no DAC-width `localparam` exists. Truncating inside would lose **gap 0**, which compares
> **12 bits**: `[MEASURED]` on the reference's pins the two low bits move (section 4.9). The 10 bits are a fact of
> the converter, not of the internal value.

`[CHOICE]` `rst` and the chip's `RESET` pin are **two ports**: `rst` restores the power-up state, the pin runs the
manufacturer's reset machine, different in every variant (section 4.4.2). Merging them makes gap 0 on reset
impossible.

### 4.3.1 `rmMSM5205` - 18 pins, `[READ]` `[94]` p. 55 (MSM5205 column)

Chip pins: 1 `S1`, 2 `S2`, 3 `4B/3B`, 4-7 `D0..D3`, 8 `NC`, 9 `VSS`, 10 `DAOUT`, 11 `NC`, 12 `T1`, 13 `T2`, 14 `VCK`,
15 `RESET`, 16 `XT`, 17 `XT`, 18 `VDD`.

| RTL port | Dir | Width | Pin | Note |
|---|---|---|---|---|
| `clk`, `rst` | in | 1 | - | 96 MHz; host reset |
| `cen` | in | 1 | `XT` | one pulse per `fosc` period (384 kHz, or 768 kHz) |
| `sel` | in | 2 | `S1`,`S2` | `sel[1] = S1`, `sel[0] = S2`. **It is a pin** (section 4.5) |
| `mode4b` | in | 1 | `4B/3B` | 1 = 4 bits, 0 = 3 bits. `[READ]` "High = 4-bit" |
| `din` | in | 4 | `D0..D3` | `din[k] = Bk`; in 3-bit mode `D0` is grounded: `[READ]` `[94]` p. 44 |
| `res_pin` | in | 1 | `RESET` | **active high**, minimum width **2 VCK periods** `[READ]` `[87]` p. 30. **Synchronised**: two cascaded flip-flops in the `clk` domain; the reset machine reads the **second stage**, not the pin (section 4.10.2) |
| `vck` | out | 1 | `VCK` | 50% square wave, one period per sample `[READ]` `[87]` p. 30 |
| `snd` | out | 12 | (towards `DAOUT`) | 12-bit predictor. The internal DAC is **10 bits** `[READ]` `[94]` p. 10: the **host** uses `snd[11:2]`, no `dac10` port |
| `snd_sample` | out | 1 | - | strobe |
| save state | - | - | - | section 4.10 |

Pins that **do not become ports**: `VDD`, `VSS` (supplies), `T1`, `T2` (test: `[READ]` `[94]` p. 58 "pull-down, to be
kept low or open"), `NC`, `XT` (the second half of the oscillator is analogue).

### 4.3.2 `rmMSM6585` - 18 pins, `[READ]` `[94]` p. 55 (MSM6585 column)

Pins: 1 `S1`, 2 `S2`, 3 `T3`, 4-7 `D0..D3`, 8 `T4`, 9 `GND`, 10 `AOUT`, 11 `DAO`, 12 `T1`, 13 `T2`, 14 `VCK`,
15 `RESET`, 16 `XT`, 17 `XT`, 18 `VDD`. Ports identical to the 5205 **except**:

| Difference | Why |
|---|---|
| **`mode4b` does not exist** | `[READ]` `[94]` p. 55: no `4B/3B` pin on the 6585. 4 bits only |
| the 12-bit `snd` goes straight to `DAO` | `[READ]` `[94]` p. 59: maximum amplitude `(4095/4096) x VDD`, so a **12-bit** DAC `[COMPUTED]` |
| `aout` **does not exist as a bit-exact output** | the internal low-pass filter (-40 dB/oct) exists **only as a graph** `[READ]` `[94]` p. 60, with no order and no structure: **not reproducible bit-exact**; outside the boundary (`P6585_LPF`, section 4.4.1) |
| different `sel` map | section 4.4.2, `FS_DIV`: **the two mixed combinations are swapped** relative to the 5205 |

### 4.3.3 `rmMSM5218` - 24 pins, `[READ]` `[94]` p. 421

Pins: 1 `VCK`, 2-5 `D0..D3`, 6 `ANA/SYN`, 7 `4B/3B`, 8 `S1`, 9 `S2`, 10 `SICK`, 11 `ADSI`, 12 `VSS`, 13 `SCON`,
14 `SOCK`, 15 `DAS`, 16 `T1`, 17 `T2`, 18 `DAOUT`, 19 `MSB/SO`, 20 `BIN/TOC`, 21 `RESET`, 22 `XT`, 23 `XT`, 24 `VDD`.

| RTL port | Dir | Width | Pin | Note, with the page |
|---|---|---|---|---|
| `clk`, `cen`, `rst` | in | 1 | - | as above |
| `sel` | in | 2 | `S1`,`S2` | map **identical to the 5205** `[READ]` `[94]` p. 425 |
| `mode4b` | in | 1 | `4B/3B` | "High = 4-bit" `[READ]` `[94]` p. 424 |
| `ana_syn` | in | 1 | `ANA/SYN` | **high** = `D0..D3` are **outputs**, analysis + synthesis together; **low** = inputs, no analysis `[READ]` `[94]` p. 423 |
| `din` | in | 4 | `D0..D3` | used with `ana_syn = 0` |
| `dout` | out | 4 | `D0..D3` | used with `ana_syn = 1` |
| `dout_oe` | out | 1 | - | `= ana_syn`: the pin is bidirectional, the enable goes to the host |
| `adsi` | in | 1 | `ADSI` | 12-bit serial PCM, **MSB first**, left aligned; missing low bits enter as **zeros** `[READ]` `[94]` p. 465 |
| `sick` | in | 1 | `SICK` | serial input clock, **data enters on the RISING edge** `[READ]` `[94]` p. 465; **max 500 kHz** `[READ]` `[94]` p. 422. With more than 12 pulses in one `VCK` period **the last 12 count** `[READ]` `[94]` p. 426 Note 2 |
| `scon_n` | out | 1 | `SCON` | **active low**, starts the external converter; falls **5 T** after the rise of `VCK` `[READ]` `[94]` p. 426 |
| `sock` | out | 1 | `SOCK` | **192 kHz** with `das = 1` `[READ]` `[94]` p. 423; a train of **12 pulses** starting at **10 T** `[READ]` `[94]` p. 426 |
| `so` | out | 1 | `MSB/SO` | `das = 1`: 12-bit serial PCM, **MSB first**, **straight binary** `[READ]` `[94]` p. 437 Note 1; `das = 0`: MSB of the datum in the internal DAC `[READ]` `[94]` p. 423 |
| `das` | in | 1 | `DAS` | 0 = analogue output, 1 = serial PCM output `[READ]` `[94]` p. 423 |
| `bin_toc` | in | 1 | `BIN/TOC` | input PCM format, binary or two's complement. **Which level selects which: `[UNKNOWN]`** (section 4.6.2) |
| `res_pin` | in | 1 | `RESET` | active high, minimum width **one VCK period** `[READ]` `[94]` p. 424 |
| `vck` | out | 1 | `VCK` | |
| `snd` | out | 12 | - | predictor. Internal DAC **10 bits** `[READ]` `[94]` p. 420: the **host** uses `snd[11:2]`, no `dac10` port |
| save state | - | - | - | section 4.10 |

### 4.3.4 `rmMSM6258` - two versions on the same silicon

`[READ]` `[94]` p. 458 and p. 461: two versions with **different terminal lists**; the `MPU` pin high switches the LSI
to the CPU interface (input with internal pull-down). The **numbered pinout** was not read (`docs/00-sources.md`
section 7.2): all signals are here, the pin numbers are not, and the RTL does not need them.

CPU version (`mpu = 1`), the one the X68000 needs:

| RTL port | Dir | Width | Pin | Note, with the page |
|---|---|---|---|---|
| `clk`, `cen`, `rst` | in | 1 | - | `cen` = one pulse per `fosc` period (4-8 MHz) |
| `sam` | in | 2 | `SAM1`,`SAM2` | dividers, section 4.4.2 `[READ]` `[94]` p. 466 Table 1 |
| `mode4b` | in | 1 | `4B/3B` | "H" = 4 bits `[READ]` `[94]` p. 459 |
| `din` | in | 8 | `D0..D7` | **`D0..D3` = sample n, `D4..D7` = sample n+1**: `D0-D3` comes **first** `[READ]` `[94]` p. 467 Table 2 |
| `dout` | out | 8 | `D0..D7` | |
| `dout_oe` | out | 1 | - | high impedance with `cs_n = 1` `[READ]` `[94]` p. 479 Table 5 |
| `cs_n`, `rd_n` | in | 1 | `CS`, `RD` | active low |
| `wr_n` | in | 1 | `WR` | the datum is taken **on the RISING edge of WR** `[READ]` `[94]` p. 461 |
| `dc` | in | 1 | `D/C` | "H" = ADPCM data, "L" = command (write) or status (read) `[READ]` `[94]` p. 461 |
| `ac` | in | 1 | `AC` | All Clear, **active high**, minimum width **2.0 µs** `[READ]` `[87]` p. 134 |
| `vck` | out | 1 | `VCK` | 50% `[READ]` `[94]` p. 448 (`tVH = tVL = 1/fs x 0.5`) |
| `mck` | out | 1 | `MCK` | **fs/2**: one byte (two samples) per period `[READ]` `[94]` p. 461 |
| `playm`, `recm` | out | 1 | `PLAYM`,`RECM` | status monitors `[READ]` `[94]` p. 458 |
| `ovf` | out | 1 | `OVF` | "H" if the signal exceeds **about 80%** of the dynamic range `[READ]` `[94]` p. 463 |
| `snd` | out | 12 | - | predictor. Internal DAC **10 bits** `[READ]` `[87]` p. 116: the **host** uses `snd[11:2]`, no `dac10` port. With an external DAC the internal one **switches off** `[READ]` `[87]` p. 115: analogue, outside the boundary |
| `sock`, `daso`, `sick`, `adsi`, `iad_ead` | | 1 | | external serial paths `[READ]` `[87]` p. 129: `iad_ead = 0` makes `SICK`/`ADSI` active |
| save state | - | - | - | section 4.10 |

Stand-alone version (`mpu = 0`), **additional** ports, `[READ]` `[94]` p. 458-461: `rec_play`, `st_sp` (start/stop
pulses, internal pull-down, debounce), `pause`, `vds`, `frst`, `ca` [3] (channel, `CA1` = least significant bit
`[READ]` `[94]` p. 469 Table 3), `ovf_fst`, `a_out` [19] (`A0..A18`), `d_sram`, `rams` [2], `ras_oe_n`, `cas_n`, `we_n`.

`[CHOICE]` The version is a **pin** (`mpu`), as on silicon. Since a host using one version would pay for the other,
`P6258_SA` (section 4.4.1) **removes the stand-alone periphery from synthesis**: compile `1` and use the pin for the
real chip; compile `0` for the X68000 and do not pay for the internal RAM (**208 bits**), the two address counters
(**13 + 8**), the flags and the voice detector. **The default is `P6258_SA = 0`**: `[COMPUTED]` the stand-alone alone
takes the save state from **115** to **500** bits (section 4.10.2). Whoever compiles `1` **declares it beside the ALM
number**.

### 4.3.5 `rmMSM6295`

| RTL port | Dir | Width | Pin | Note, with the page |
|---|---|---|---|---|
| `clk`, `cen`, `rst` | in | 1 | - | `cen` = one pulse per `fosc` period (1-5 MHz `[READ]` `[94]` p. 67) |
| `ss` | in | 1 | `SS` | **a pin**: `SS = 1` gives 1 sample = `33 x 4` clocks, `SS = 0` gives `33 x 5` `[READ]` `[94]` p. 78 |
| `ibus_in` | in | 8 | `I0..I7` | commands |
| `ibus_out` | out | 4 | `I0..I3` | busy of channels 1..4, **"A high level indicates busy"** `[READ]` `[94]` p. 70; bit 0 = channel 1 (`P6295_BUSY_BIT0_IS_CH1 = 1` `[MEASURED]`, section 4.6.2) |
| `ibus_oe` | out | 1 | - | active with `cs_n = 0` and `rd_n = 0` |
| `cs_n`, `wr_n`, `rd_n` | in | 1 | `CS`,`WR`,`RD` | the datum is captured **on the rising edge of `WR`** with `CS` low `[READ]` `[94]` p. 75 |
| `res_n` | in | 1 | `RESET` | **active low** `[READ]` `[94]` p. 70; `tREL >= 100 ns`, `tRC >= 250 ns` `[READ]` `[94]` p. 68 |
| `rom_addr` | out | 18 | `A0..A17` | to the external ROM, up to **2 Mbit = 256 Kbyte** `[READ]` `[94]` p. 64 |
| `rom_data` | in | 8 | `D0..D7` | only timing constraint `tAD` max **`5 x tCYC + 90 ns`** `[READ]` `[94]` p. 68. **No strobe to the ROM** `[READ]` `[94]` p. 69 |
| `rom_ok` | in | 1 | - | `[CHOICE]` not a pin: the "data ready" of the host core, where the ROM sits behind a controller. On the real chip the ROM is always enabled and only `tAD` applies. Tie to 1 if not needed, and the logic is pruned. If it comes later than `P6295_ROM_LAT` periods the time of the chip stands still until it rises (docs/12 section 2.8.2, since 1.1) |
| `snd` | out | 12 | `DAO` | sum of the 4 channels towards the **12-bit** DAC `[READ]` `[87]` p. 51 |
| `snd_mix` | out | 14 | - | `[CHOICE]` since 1.1: the same sum **before** the 12-bit limit, signed, 0 at rest, for a host mixer with more headroom (docs/12 section 2.9.3) |
| save state | - | - | - | section 4.10 |

---

## 4.4 Compile-time parameters - complete table

General rule `[CHOICE]`: **one free parameter for each decision the user must be able to take**; every **fact of the
chip** is a `localparam` **derived** from `P_VARIANT` in `rmOKIADPCM_pkg.sv`, not a knob, so a combination that does
not exist in silicon cannot be compiled.

### 4.4.0 THE NAMES - the contract, and the conversion from earlier working names

Two prefixes, no exception: **`P_...` = RTL parameter**, enters synthesis; **`RM_...` = bench-only constant**, never
enters synthesis. The unified names of the contract (`SPECIFICATION.md` section 3.1) are the only valid ones.
Conversion from earlier working names: `VARIANT` -> `P_VARIANT` (no default) · `SS_EN` -> `P_SS` · `M6258_SA` ->
`P6258_SA` (default 0) · `ENC_EN` -> `P_ENC_EN` · `SER_EN` -> `P_SER_EN` · `LPF_EN` -> `P6585_LPF` (`OFF` only) ·
`CAP_LAW`, `OUT_LAW` -> `P5205_CAP_LAW`, `P5205_OUT_LAW` on 5205/5218 and `P6585_CAP_DEN` / `P6585_CAP_RND` on the
6585 (different parameters, not the same one) · `PROT_LAW` -> `P_OVF` · `STEP_IMPL` -> suppressed · `STEP_ENTRIES`
-> `P_NSTEP` · `STEP_W` -> `P_STEP_W` · `STEP_TAB`, `STEP_RESET`, `STEP_ADV` -> `P_STEP_TBL`, `P_RST_IDX`,
`P_IDX_DELTA` · `PRED_RESET` -> `P_RST_PRED` · `B3_SCALE`, `B3_WEIGHTS` -> `P_MODE` + `P_MODE3_SHIFT` + `P_MODE3_MAP`
· `MIX_LAW` -> `P6295_MIX_LAW` · `ATT_NUM[0:8]`, `ATT_SH` -> `P6295_ATT_NUM[16]` (**16** entries), `P6295_ATT_SHIFT`
· `SOCK_DIV` -> `P5218_SOCK_DIV` = 2 and `P6258_SOCK_DIV` = 16 (two chips, two values) · `Q_ROUND`, `Q_SAT`, `Q_ZERO`
-> `P_Q_RULE`, `P_Q_SAT`, `P_Q_ZERO` · `BINTOC_POL` -> `P5218_BINTOC_POL` · `ROM_SLOT[0:3]` -> `P6295_SLOT_OFS[4]` ·
`BUSY_MAP` -> `P6295_BUSY_BIT0_IS_CH1` (measured: 1) · `P_TO_STEP` -> `P6258_PTR_LAW` · `ADC_ALIGN` ->
`P6258_ADC8_ALIGN` · `DASO_EDGE` -> `P6258_DASO_EDGE` · `PRED_W`, `DAC_W` -> **not parameters** (the predictor is
12 bits on all variants and no DAC width exists, section 4.3).

**The bench group is named by whether it enters synthesis.** `P_VER_TAPS` (observation-only bundle) and `P_TBL_SRC`
(table selection) serve the bench but **enter synthesis**, so they carry **`P_`**; `RM_CHK` (simulation assertions)
**never enters**, so it carries **`RM_`**. The group is *"parameters that serve the bench"*, with a column saying
whether each enters synthesis.

### 4.4.1 Free parameters

| Name | Type | Allowed values | Default | What is NOT synthesised when it is off / changed |
|---|---|---|---|---|
| `P_VARIANT` | enum | `V5205=0`, `V5218=1`, `V6258=2`, `V6295=3`, `V6585=4` | **none: it must be given** (the choice ends up in the log) | **the whole periphery of the other four**: bus and commands, internal RAM and address chain of the 6258, phrase table/ROM/4 channels/attenuator/mix of the 6295, serial paths and quantiser of the 5218, the divider maps of the other variants, and their save-state registers. Only core + timing of the chosen variant remain |
| `P_SS` | `bit` | 0, 1 | 1 | the save-state read network to `ss_rdata` and the 2:1 multiplexer in front of every state register. With 0 `ss_rdata` is constant zero and the `ss_*` ports stay but drive nothing. **No shadow register in any configuration** (section 4.10.1) |
| `P6258_SA` | `bit` | 0, 1 | **0** | (only `V6258`) **internal RAM 16 x 13 = 208 bits**, the two counters **13 + 8**, end compare, 8 channel flags, pause, voice detector, outputs `A0..A18` and memory signals. With 0 **only the CPU version** remains |
| `P_ENC_EN` | `bit` | 0, 1 | **1** on 5218, **0** on 6258 | (5218, 6258) the whole `rmOKIADPCM_enc.sv` and the input shift register. With 0 the chip **only plays back**, which is what the X68000 needs |
| `P_SER_EN` | `bit` | 0, 1 | 1 | (5218, 6258) `rmOKI_ser.sv`: the two 12-bit shift registers, their pulse counters, `SOCK`/`SCON` generation. `[COMPUTED]` With 0 the 6258 CPU save state drops from **163** to **115** bits (section 4.10.2) |
| `P6585_LPF` | enum | **`OFF` only** | **`OFF`** | (6585) the low-pass filter. **Stays `OFF`**: only a graph (`[READ]` `[94]` p. 60, `fCUT` = 1.6 / 3.2 / 6.4 / 12.8 kHz at fs = 4 / 8 / 16 / 32 kHz, that is `[COMPUTED]` `fCUT = fSAM/2.5`), with no order and no structure: **not reproducible bit-exact**. `AOUT` **is not a port** |
| `P5205_CAP_LAW` / `P5205_CAP_T` / `P5205_CAP_DEN` | enum / int / int | `FIXED`, `PROP` / 1..15 / power of 2 | **`FIXED`** / **6** / **8** | `FIXED`: `T_CAP = T_FALL + 6`; `PROP`: `T_CAP = T_FALL + DIV/8`. **Computed at elaboration and registered**: no division in silicon. **An `[UNKNOWN]` of the data book**, section 4.6.2 |
| `P5205_OUT_LAW` / `P5205_OUT_T` / `P5205_OUT_DEN` | enum / int / int | `FIXED`, `PROP` / 1..15 / - | **`FIXED`** / **2** / **24** | same for the output instant. `[COMPUTED]` with `PROP` and divider 64 the value **is not an integer** (`64/24 = 2.667`): the combination is **rejected at elaboration**, not silently rounded |
| `P6585_CAP_DEN` / `P6585_CAP_RND` | int / enum | - / `FLOOR`, `CEIL` | **8** / **`FLOOR`** | (6585) `T_CAP = DIV / 8` rounded: **20, 10, 5, 2** `fosc` periods at 4 / 8 / 16 / 32 kHz. `[READ]` `[94]` p. 57 (`tVCK/8`); at 32 kHz `[COMPUTED]` `tVCK/8 = 3.9 us` is not an integer, and with 2 periods (3.125 us) the datum is guaranteed valid because `tS` max is **3 us** `[READ]` `[94]` p. 57 |
| `P_OVF` | enum | `WRAP` = `sum[11:0]`, `SAT` = 4095 / 0, `MSB_INJECT` = `{1'b1, sum[10:0]}` on the top side and `{1'b0, sum[10:0]}` on the bottom side | **`WRAP`** on 5205 `[READ]`; **`MSB_INJECT`** on 5218 / 6258 / 6585 `[INTERPRETATION]`; **`WRAP`** on 6295 `[UNKNOWN]` | `WRAP`: **no corrector**, the critical cone **loses one level**; `MSB_INJECT`: 1 LUT on bit 11 plus the two detectors; `SAT`: 12 LUTs. **"Saturate" is our word**, never used by the data books: `SAT` exists and **is the default nowhere** |
| ~~`STEP_IMPL`~~ | - | - | **suppressed** | the measurement gives a table of **integers** with index jumps (section 4.6.1); a multiplicative form would violate `DSP = 0`. **No `*` operator exists in the RTL, in any branch** |
| `P_NSTEP` | `int` | **2..64** | **49** `[MEASURED]` | depth of the step ROM and index width: `IXW = $clog2(49) = 6`. `[COMPUTED]` 49 entries on 6 address bits fit **one 6-input ALUT per output bit**, **one logic level**. An earlier ceiling of 32 came from the five bits `P0`-`P4` of the 6258 read too broadly: they choose **the starting state among 32**, not the table length |
| `P_STEP_W` | `int` | 8..14 | **11** `[COMPUTED]` from `max = 1552` | width of `S`. Does **not** fix the accumulator: `W_ACC` and `W_SUM` are derived (section 4.4.2) |
| `P_MODE` | enum | **`M4`**, **`M3`**, **`M_PIN`** | **`M_PIN`** on 5205 / 5218 / 6258, **`M4`** on 6295 / 6585 | `M4` = 4 bits only: 3-bit logic, `mode3_i` input, the extra operand-mux way and the extra bit of `W_ACC` **do not exist**. `M_PIN` = mode from the `4B/3B` pin. **`M3` = core fixed at 3 bits: no variant uses it in hardware; it makes the 2:1 ratio gate executable** (`G2` / `I3`) |
| `P_MODE3_SHIFT` | `int` | 0 = base unchanged, **-1** = base lowered by one | **-1** `[ASSUMED]` | doubles the 3-bit mode **by lowering the base of the shifts by one**: `base = mode3 ? -1 : 0`. **There is no final shift.** Not synthesised with `M4` |
| `P_MODE3_MAP` | enum | `HIGH` = `{B3,B2,B1,0}` (5205 map), `LOW` = `{B2,B1,B0}` (6258 map) | **`HIGH`** on 5205 / 5218, **`LOW`** on 6258 | changes **only the wiring** of the canonical code inside `generate`: **zero cells**. Which one is right is `[UNKNOWN]`: section 4.6.2 |
| `P_D_REG` | `bit` | 0 = `S` read combinationally from the ROM, 1 = **registered** in `s_cur` | **1** | 1 costs `P_STEP_W = 11` flip-flops per channel and **keeps the step ROM out of the adder's cone**. Default 1 **because timing is primary**, and for the same reason **not touched** |
| `P_NCH` | `int` | 1, 4 | **1**, **4** on the 6295 | multiplies `pred`, `idx`, `s_cur`, `pcm_r`; **not** `acc`, the shared adder, the step ROM or the sequencer. With 1 the `ch_i` port, `ch_r` and the 4-way muxes do not exist |
| `P_CH_INIT` | `bit` | 0, 1 | **derived: 1** on 6258 and 6295, **0** elsewhere | synthesises the core's `ch_init_stb` port (+ `ch_i`): at the start of a phrase `pred[ch] <= P_RST_PRED`, `idx[ch] <= P_RST_IDX`. `[COMPUTED]` one OR on the load enable plus the channel decoding, **about 4 LUTs on the 6295, 1 on the 6258, zero flip-flops**. Also implements `P6258_CENTER` |
| `P6295_PHRASE_RESET` | enum | `PROSEGUE`, `CENTRO`, `CENTRO_E_INDICE` (continue / centre / centre and index) | **`CENTRO_E_INDICE`** `[ASSUMED]` | channel state at the start of a phrase. `[COMPUTED]` with `PROSEGUE` the same phrase sounds **different at every replay**. No page says it |
| `P6295_MIX_LAW` / `P6295_MIX_W` / `P6295_MIX_CLIP_HI` / `_LO` | int / int / int / int | 0 = limiting, 1 = `>>> 2`, 2 = both, 3 = wrap / - / - / - | **0** / **14** / **+2047** / **-2048** | (6295) `P6295_MIX_W` is the width of the **signed re-centred accumulation**; the limits apply to the **CENTRED** signal, **before** the return to `+2048` (section 4.9.1). `[COMPUTED]` four re-centred channels give `[-8192, +8188]`, **exactly** 14 signed bits |
| `P6295_ATT_NUM[0:15]` / `P6295_ATT_SHIFT` / `P6295_ATT_ROUND` | int / int / bit | numerators 0..255 / 0..8 / 0, 1 | section 4.6.2 / **8** / **0** | (6295) attenuator `x * NUM / 256` **by Horner's scheme with shifts and sums on an own 14-bit adder** (section 4.8.5): nine micro-steps, **no product**. **16 entries**: codes `9h`..`Fh` take the value of entry 8, as **data**, not logic. `P6295_ATT_ROUND` is the **carry-in** of the same adder: **zero cost**. No `P6295_ATT_STYLE` exists: no branch has a `*` |
| `P6295_SLOT_OFS[0:3]` / `P6295_ROM_LAT` / `P6295_DEC_T0` | int | - | **{0, 8, 16, 24}** / **5** / **30** `[ASSUMED]` | (6295) instants, in `fosc` periods from the start of the sampling period, of each channel's ROM fetch, and start of **the decoding turn**. **Elaboration constraint**: `P6295_DEC_T0 >= P6295_SLOT_OFS[3] + P6295_ROM_LAT + 1` (`30 >= 24 + 5 + 1`), so no decoding phase reads `byte_buf[ch]` in the clock it is written |
| `P6258_CAP_T` / `P6258_OUT_T` | int | 0..`T_END` | **`DIV/2`** (the **fall** of `VCK`) / **0** (the **rise** of `VCK`) `[ASSUMED]` | (6258) nibble capture and output change instants. `DIV/2` falls **always after** the write window and `P6258_OUT_T = 0` gives a one-period latency (computations in section 4.4.2). **Neither changes the sequence of values** |
| `P6258_MEM` | enum | `NONE`, `SRAM_ROM`, ~~`DRAM`~~ | **`NONE`** | (6258, `P6258_SA = 1`) external memory cycle machine. `SRAM_ROM` is specified (instants 240 / 192 / 32 / 208). **`DRAM` is DECLARED NOT WRITTEN**, outside the first delivery, **rejected by an elaboration guard**: the printed figures exist (pulses on `RAS` 4, 4, 24, 8; `A8` at 4 and 2; cells `Rn..Rn+3`) but not the instant of each edge nor the refreshes per `VCK` period, so the machine **cannot be deduced** and inventing it is forbidden |
| `P6258_PTR_LAW` | enum | `PTR_DIRECT`, `PTR_ZERO`, `PTR_TABLE` | **`PTR_DIRECT`** `[ASSUMED]` | (6258) the five bits `P0`-`P4` of the command load `idx = {1'b0, ptr[4:0]}`, **a zero on TOP**. `[COMPUTED]` **zero** cost (a wire), no limiting since `ptr <= 31 < 49`. **Indices 32..48 cannot be reached by the command**. `[READ]` `[94]` p. 479: *"initial pointers"*, the **starting state among 32** |
| `P5218_SOCK_DIV` / `P6258_SOCK_DIV` | `int` | 2..64 | **2** for the 5218 (`[READ]` 192 kHz = `fosc/2`), **16** for the 6258 (`[MEASURED]`) | width of the serial clock counter. Two chips, two values |
| `P_VER_TAPS` | `bit` | 0, 1 | **0** | **enters synthesis**: at 1 an **observation-only** bundle (`pred`, `idx`, `s_cur`, nibble, strobe); at 0 it is inside a disabled `generate`, **not existing, not registered, no cell**. **Area and timing are ALWAYS measured with 0** |
| `P_TBL_SRC` | enum | `TBL_FLAT`, `TBL_MEAS` | **`TBL_MEAS`** | **enters synthesis**: `TBL_FLAT` is the degenerate table (all entries equal, identity update) with which sample `k` is computed **in closed form by hand**, to validate datapath and bench. **Never compiled for hardware, and the ban is EXECUTABLE**: elaboration guard (section 4.7.1) |
| `RM_CHK` | `bit` | 0, 1, always inside `ifndef SYNTHESIS` | **0** | **never enters synthesis**: simulation assertions (predictor band, one nibble per sample, index inside `0..48`, coherent save state) |

### 4.4.2 `localparam`s derived from `P_VARIANT` - every number, written out

`rmOKIADPCM_pkg.sv` holds these tables **as constants**. All are `[READ]` unless tagged otherwise.

**Dividers and frequency-pin map**, `FS_DIV[0:3]`, indexed by the two pins:

| Variant | index 0 (`S1=L,S2=L`) | 1 (`S1=L,S2=H`) | 2 (`S1=H,S2=L`) | 3 (`H,H`) | Page |
|---|---|---|---|---|---|
| **MSM5205** | **96** (4 kHz) | **64** (6 kHz) | **48** (8 kHz) | **forbidden** | `[87]` p. 29 Fig. 1, `[94]` p. 45 Fig. 1 |
| **MSM5218** | **96** (4 kHz) | **64** (6 kHz) | **48** (8 kHz) | **forbidden** | `[94]` p. 425 Fig. 1, **identical to the 5205** |
| **MSM6585** | **160** (4 kHz) | **40** (16 kHz) | **80** (8 kHz) | **20** (32 kHz) | `[94]` p. 59; dividers `[COMPUTED]`: `640/4 = 160`, `640/16 = 40`, `640/8 = 80`, `640/32 = 20` |
| **MSM6258** (`SAM1,SAM2`) | **1024** (4.0 kHz) | **512** (8.0 kHz) | **768** (5.3 kHz) | **forbidden** | `[94]` p. 466 Table 1: `L,L` -> /1024, `H,L` -> /768, `L,H` -> /512 |
| **MSM6295** | - | - | - | - | no two pins: `33 x 4` with `SS=H`, `33 x 5` with `SS=L`, `[94]` p. 78, so `FS_DIV = {132, 165}` |

> **TRAP number 1, and not a contradiction between sources**: on the 5205 `S1=L,S2=H` gives **6 kHz** and `S1=H,S2=L`
> **8 kHz**; on the 6585 `S1=L,S2=H` gives **16 kHz** and `S1=H,S2=L` **8 kHz**. **The two mixed combinations are
> swapped**: the decoding table **is not shared** and is indexed per variant. `[READ]` `[94]` p. 45 against p. 59.

`[COMPUTED]` Divider checks, all exact: `384/96 = 4.000` · `384/64 = 6.000` · `384/48 = 8.000` kHz · `640/160 = 4` ·
`640/80 = 8` · `640/40 = 16` · `640/20 = 32` kHz · `4 096 000/1024 = 4000.0` · `/768 = 5333.3` · `/512 = 8000.0` Hz ·
`1 056 000/132 = 8000.0` and `1 056 000/165 = 6400.0` Hz exactly.

**Allowed oscillator frequencies** (for comments and the bench only, not the logic): 5205 **384 kHz**, also
**768 kHz** (8/12/16 kHz) `[READ]` `[94]` p. 45 Note *1 · 5218 **384 kHz** `[READ]` `[94]` p. 425 (the `386 ~ 768 kHz`
of p. 421 is a **misprint**: `[COMPUTED]` 768 is exactly `2 x 384`, not `2 x 386 = 772`) · 6258 **4 - 8 MHz** `[READ]`
`[94]` p. 460, `fs` up to **15.6 kHz** `[READ]` `[87]` p. 152 · 6295 **1 - 5 MHz** `[READ]` `[94]` p. 67 · 6585
**640 kHz**, single value `[READ]` `[94]` p. 56. **Not to be used**: the `348kHz` of `[94]` p. 54 is a **misprint**,
contradicted by `[94]` p. 10, `[94]` p. 44-45 and `FEDL6585-03` p. 1, which all say **384 kHz**.

**Predictor and converter widths**: **neither is a parameter**. The predictor is **12 bits on all five variants**;
the DAC width does not exist in the RTL, because the `dac10` port does not exist:

| Variant | Predictor | Tag of the "12", and why | Chip DAC | Serial output | Bits per sample |
|---|---|---|---|---|---|
| MSM5205 | **12** | **`[READ]`** `[87]` p. 30: *"when all 12 PCM bits become 1"* | 10 bits `[READ]` `[94]` p. 10 | - | 3 or 4 |
| MSM5218 | **12** | **`[COMPUTED]`**: Note 1 of `[94]` p. 437 describes **the 12-bit serial output** to the external converter, not the internal register | 10 bits `[READ]` `[94]` p. 420 | **12** `[READ]` `[94]` p. 437 | 3 or 4 |
| MSM6258 | **12** | **`[COMPUTED]`**: from `[87]` p. 115, *"the block is identical to the MSM5218"* | 10 bits `[READ]` `[87]` p. 116 | **12** `[READ]` `[87]` p. 129 | 3 or 4 |
| MSM6295 | **12** | **`[COMPUTED]`**: the 12 is **the DAC and its bus** `[READ]` `[87]` p. 51, not the internal register | 12 bits | - | **4 only** `[READ]` `[94]` p. 64 |
| MSM6585 | **12** | **`[COMPUTED]`**: from `(4095/4096) x VDD`, `[READ]` `[94]` p. 59 | 12 bits | - | **4 only** `[READ]` `[94]` p. 55 |

The 12 is **read only on the 5205**. It changes no RTL line (12 bits is the choice anyway), but the tag is a
project constraint.

**Derived internal widths**, `[COMPUTED]`, `localparam`s and **not** free parameters: `P_STEP_W = 11` (width of `S`,
`max(S) = 1552 < 2048`) · `IXW = 6` (`$clog2(49)`, step index) · `CHW = $clog2(P_NCH)` (0 with one channel, 2 on
the 6295) · `W_ACC = 13` on the variants **with** the 3-bit mode pin (5205, 5218, 6258), **12** on 6295 and 6585 ·
`W_SUM = 15` where `W_ACC = 13`, **14** where `W_ACC = 12` (shared adder of the core). The four computations behind
them, with the measured table; the law is **per term**, so with `S = 4D` these are the widths (no "step width + 4"
rule built on a single truncation of `7.5 x D` applies):

| Quantity | Computation | Width |
|---|---|---|
| max `abs(q)`, 4-bit mode | `S + (S>>1) + (S>>2) + (S>>3) = 1552 + 776 + 388 + 194 = 2910` | 12 bits |
| max `abs(q)`, 3-bit mode | `(S<<1) + S + (S>>1) + (S>>2) = 3104 + 1552 + 776 + 388 = 5820` | 13 bits |
| sum into the predictor, 4 bits | from -2910 to +7005 | 14 signed bits |
| sum into the predictor, 3 bits | from -5820 to +9915 | 15 signed bits |

**Instants inside the period**, `CAP_OFS`, `OUT_OFS`, in `fosc` periods (T):

| Variant | Nibble capture | Output change | Reference edge | Page |
|---|---|---|---|---|
| **MSM5205** | **15.6 µs** = `[COMPUTED]` **6 T** (`6 x 1/384 kHz = 15.625 µs`) | **5.2 µs** = `[COMPUTED]` **2 T** (`2 x 2.604 = 5.208 µs`) | the **FALL** of `VCK` | `[87]` p. 30 Fig. 4, `[94]` p. 48 Fig. 7, identical numbers |
| **MSM5218** | **49.5 µs** = **19 T** `[READ]` | output datum valid at **57.3 µs = 22 T** `[READ]`; `DAOUT` updated at **13 µs = 5 T** `[READ]` | the **RISE** of `VCK` | `[94]` p. 426 = `[87]` p. 38, Figure 3 |
| **MSM6585** | **`tVCK/8`** after the **RISE** `[READ]` | not dimensioned; input-to-output delay **1 period** `[READ]` | the **RISE** | `[94]` p. 57 |
| **MSM6258** | **`P6258_CAP_T = DIV/2`**, the **FALL** of `VCK`, in **EVERY** `VCK` period `[ASSUMED]` | **`P6258_OUT_T = 0`**, the **RISE** of `VCK`: latency of **one full period** `[ASSUMED]` | the **rise** of `VCK` | `[87]` p. 133 and p. 136, `[94]` p. 459 and p. 461 |
| **MSM6295** | **no instant parameter**: the decoding turn starts at **`P6295_DEC_T0 = 30`** `[ASSUMED]`; the nibble comes from `byte_buf[ch]`, filled by the ROM fetch at `P6295_SLOT_OFS = {0, 8, 16, 24}` | **in the last micro-step of the turn** (`OUT`): **derived**, no second parameter | - | `[94]` p. 78 |

`[COMPUTED]` **Why `DIV/2` on the 6258 is always safe**: the CPU's byte write is guaranteed within
`tVM + tMH + tWMH = 240 + about 8 = 248` `fosc` periods from the rise of `VCK` (`[READ]` `[87]` p. 133), and `DIV/2`
is **256, 384, 512** for the dividers **512, 768, 1024**: always **>= 256**, always **after** the write window.
**Why one full period of latency**: the first `MCK` falls at the **2nd** rise of `VCK` and the output is valid from
the **3rd** (`[READ]` `[87]` p. 136). `[ASSUMED]` `P6295_DEC_T0 = P6295_SLOT_OFS[3] + P6295_ROM_LAT + 1 = 30`, **right
after the last ROM fetch**. **None of these three instants changes the sequence of sample values**, only the
cycle-by-cycle comparison on the address pins, so **they put no gap at risk**.

> **ONE NIBBLE PER `VCK` PERIOD ON THE 6258 (a factor 2 on pitch)**: **`fs = fVCK`**, two samples per byte, so **one
> byte every TWO `VCK` periods**, one per `MCK` period. `[READ]` `[94]` p. 461: `MCK = fs/2`, and `VCK` outputs the
> sampling frequency; `[READ]+[COMPUTED]` 2 samples per byte over 2 `VCK` periods = 1 sample per `VCK` period, the
> only reading consistent with `fs = fVCK`. `[MEASURED]` on the 6258 reference (docs/12 Appendix B.1): one data
> request every **2.000** samples, **at all dividers**. Measurement and computation agree and win over the prose. The
> micro-steps of section 4.8.2 (nine states in the current RTL) therefore run **once per `VCK` period**.

`[COMPUTED]` `T = 1/384 kHz = 2.604 µs`; 5218 checks: `3 T = 7.8125` · `5 T = 13.02` · `10 T = 26.04` ·
`19 T = 49.479` · `22 T = 57.292` µs, all matching the printed numbers. At 8 kHz the two 5205 laws **give the same
number** (`125/8 = 15.625 µs` = `6 x 2.604`); they separate only at 4 and 6 kHz (section 4.6.2). On the 6585
`tVCK/8` is **20, 10, 5 and 2.5** `fosc` periods at 4, 8, 16 and 32 kHz: at 32 kHz **not an integer**. `[ASSUMED]`,
declared in the RTL: rounded down to **2 T**, because `tS` max is **3 µs** `[READ]` `[94]` p. 57 while
`tVCK/8 = 3.9 µs`: with 2 T (3.125 µs) the datum is still guaranteed valid.

**Reset machines**, `RES_LAW`: **three different machines, not one parameter with three values**; the logic differs,
in three distinct `generate` branches.

| Variant | Polarity | Minimum width | Release of the internal reset | Re-activation | Page |
|---|---|---|---|---|---|
| **MSM5205** | high | **more than 2 `VCK` periods** | at the **1st FALL** of `VCK` after the fall of the pin | at the **2nd FALL** after its rise (the 1st has no effect) | `[87]` p. 30 Fig. 4 |
| **MSM5218** | high | **at least 1 `VCK` period** | the pin is **sampled** by a periodic latch pulse **3 T after every RISE** of `VCK`; the internal reset follows the latch | **`[UNKNOWN]`**: in the figure the pin never rises again | `[94]` p. 426 Note 1, p. 428 Fig. 7 |
| **MSM6258** | `AC` high | **`tACP >= 2.0 µs`** | level only, no diagram counted on `VCK`. From the fall of `AC` to the start command **`tAS >= 16 ms`** | - | `[87]` p. 134, `[87]` p. 133 |
| **MSM6295** | **low** | `tREL >= 100 ns`; `tRC` (reset to `CS`) `>= 250 ns` | "All functions are suspended during reset"; internal reset duration **`[UNKNOWN]`** | - | `[94]` p. 68, p. 70 |
| **MSM6585** | high | **`2 x tVCK`** | synchronised with `VCK`: **one full period** between release and the **first** capture | after the rise **two** captures remain, then they stop | `[94]` p. 57 |

> **The reset pin IS SYNCHRONISED.** `res_pin` (`RESET` on 5205 / 5218 / 6585, `AC` on the 6258, active-low `RESET`
> on the 6295) is asynchronous: **two cascaded flip-flops** in the `clk` domain, and **the reset machines read the
> second stage**, as docs/11 section 1.1 requires for every asynchronous input. `[COMPUTED]` **2 flip-flops per
> variant**, no sample value changes; the two bits **enter the save state** (section 4.10.2, rule 2).
> **`vck` IS A REGISTER**, one bit, **in the save state**: `vck = (t < T_FALL)` is its **load law** at every `cen`,
> not a combinational output, because *the output always comes from a register* and `VCK` is an output pin on 5205,
> 5218, 6258 and 6585. The 5205 save-state width depends on it.

**Order of the nibbles in a byte**, `NIB_ORDER`, unified name **`P_NIB_HI_FIRST`** (derived: **0** on the 6258, **1**
on the 6295):

| Variant | First in the byte | Page |
|---|---|---|
| **MSM6258** | **`D0..D3` = sample n**, `D4..D7` = sample n+1 | `[READ]` `[94]` p. 467 Table 2: "data D0 through D3 **precedes** data D4 through D7" |
| **MSM6295** | **`D4..D7` = sample n** | `[READ]` `[94]` p. 74: "Data arrangement proceeds from higher rank bits (D4~D7) to lower rank bits (D0~D3)" |
| 5205, 5218, 6585 | not applicable: **four data pins**, not a byte | - |

`[COMPUTED]` Independent check from `[94]` p. 481: the same sine written for the 6258 gives the bytes `(3 0)`, `(7 3)`,
`(7 F)`, `(4 F)` from the samples `0,3,3,7,F,7,F,4`: sample **n** is in the **low nibble**. **The 6295 is the other way
round**, and the manufacturer prints the instruction to **swap** `D0-D3` with `D4-D7` `[READ]` `[94]` p. 467.

**3-bit mode**, where the missing bit goes:

| Variant | Code used | Page |
|---|---|---|
| **MSM5205** | `{B3, B2, B1, 0}`: `D0` **unused, grounded**, so the magnitude bits are the **HIGH** ones | `[READ]` `[94]` p. 44 |
| **MSM6258** | `{B2 sign, B1 MSB, B0 LSB}`: `D0` and `D4` with **about 100 kΩ pull-down**, so the magnitude bits are the **LOW** ones and the word shifts by one position on the bus | `[READ]` `[94]` p. 467, `[87]` p. 139 |
| **MSM5218** | `D0` unused; **mapping not printed**: `[UNKNOWN]` | `[READ]` `[94]` p. 424 |
| 6295, 6585 | the 3-bit mode **does not exist** | `[READ]` `[94]` p. 64, p. 55 |

---

## 4.5 How the `generate` is written so that it really switches off, and what is NOT a parameter

### 4.5.1 The six rules of the parametric design

`[CHOICE]`, all checkable by reading the source:

1. **One `generate if` per variant, never a `case` on `P_VARIANT` inside an `always`.** A `case` inside
   `always_comb` is logic that synthesis first builds and then prunes by propagating the constant through the cone;
   with `if (P_VARIANT == V6295) begin : g_6295 ... end` the code **does not even enter elaboration**.
2. **Every periphery module is instantiated ONLY inside its branch.** Never instantiate and tie an enable to zero:
   what survives depends on the fitter, and M10K = 0 does not rely on the fitter.
3. **In the `else` branch unused outputs are tied to constants**, never left floating (an `x` in simulation and a
   warning in synthesis, hiding the real errors).
4. **No array sized to the maximum across variants.** The 6258 internal RAM (**`16 x 13` = 208 bits**) exists
   **only** with `P_VARIANT = V6258` **and** `P6258_SA = 1`. `[COMPUTED]` A **21**-bit word **does not fit** a
   Cyclone V MLAB (**32 x 20**): the fitter would split it or choose an **M10K**, breaking constraint 2. With **13**
   there is nothing to decide (section 4.7 point 2).
5. **Counter widths come from `$clog2` of the variant's divider**: `$clog2(96) = 7` bits (5205), `$clog2(1024) = 10`
   (6258), `$clog2(165) = 8` (6295), `$clog2(160) = 8` (6585). A 10-bit counter where 7 suffice wastes 3 registers
   and 3 cells **on every variant**.
6. **Invariant checked at every compilation**: in *Fitter Resource Utilization by Entity* **no row** of another
   variant's entities may appear. A row, even with 0 ALM, means the branch is instantiated and pruned: a structural
   error to fix at once.

### 4.5.2 What is NOT a compile-time parameter: it is a PIN

| Signal | What it is | Why confusing it falsifies the measurement |
|---|---|---|
| `4B/3B` (5205, 5218, 6258) | **input pin** `[READ]` `[94]` p. 424: "Specifies whether 3-bit or 4-bit ADPCM data is to be used. High = 4-bit" | as a parameter it **removes** the step scaling and the bit mapping, giving an ALM number the real chip cannot have. The chip changes mode **at run time** |
| `S1`, `S2` (5205, 5218, 6585), `SAM1`, `SAM2` (6258) | **input pins** | the divider becomes a constant, the counter shortens, the compares vanish. **The reference is measured with the selection constant**: to compare, **we** tie it too (section 4.1) and declare it. Real pins against 58.8 compares two different things |
| `SS` (6295) | **input pin** `[READ]` `[94]` p. 78 | same: it chooses `33 x 4` or `33 x 5` |
| `MPU`, `REC/PLAY`, `D/SRAM`, `RAMS1`, `RAMS2`, `IAD/EAD`, `DAS`, `ANA/SYN`, `BIN/TOC`, `VDS` | **input pins** | **chip modes**, not synthesis configurations. `P6258_SA` and `P_ENC_EN` **do not replace them**: they remove a **whole periphery** a host does not use, declared when a number is reported |
| `RESET` / `AC` | **input pin** | distinct from the host `rst` (section 4.3); tying them loses gap 0 on reset, which is measurable |

**The opposite holds for the variant**: `P_VARIANT` **must** be a parameter. A register choosing the chip at run time
would keep the logic of all five variants in silicon, paying for the 6295 when the 5205 is needed: by the project's
rules, an ALM failure by definition.

---

## 4.6 The data that are NOT known, and the parametric form in which they are written

Absolute rule: **never fill a gap with general knowledge of ADPCM.** Each row says how the RTL is written so that the
gap **does not block**, and how it will be filled.

### 4.6.1 The step table - **no longer a gap: it is measured**

Measured at the pins (`docs/06-step-table.md`) and confirmed against the printed data (`docs/07-sine-gate.md`). The
green constraints known before the measurement are kept below, because the measured table **meets every one**.

#### The table, in full - `P_NSTEP = 49`, `P_STEP_W = 11`

`[MEASURED]` `docs/06-step-table.md`, climb B, **two independent black-box references** in **two different
languages**, **md5 of the increments coinciding**. The 49 values `S`, index 0..48, ten per row, are in the block
below: `S[0] = 16`, `S[48] = 1552`.

**`S` is the data-book step times four, `S = 4D`: the table holds `S`, and `D` does NOT exist as a signal** (also in
sections 4.8.2 and 4.10.2). `[COMPUTED]` An intermediate `D` gets **45 steps out of 49** wrong: only **four** values
(16, 28, 408, 1060) are multiples of 4. **The law is per term**, each term truncated on its own:
`q = B2*S + B1*(S>>1) + B0*(S>>2) + (S>>3)`, minus sign if `B3 = 1`, `X(n) = X(n-1) + q`. `[MEASURED]` The per-term
form reproduces **49 steps out of 49**; the whole **single-truncation** family **at most 32** (12, 18, 26, 32
depending on the truncation bit). The two coincide only when `S` is a multiple of 8, and the table has 17, 19, 21,
23, 25...: **that is why the difference shows**.

**The index law** `[MEASURED]` (closure A confirmed by T, S and V: 561 predicted increments, **0 mismatches** on the
two references; the jumps **do not depend on the sign**, 342 and 350 comparisons, 0 mismatches):
`i' = i + P_IDX_DELTA[m]` with `m = {B2,B1,B0}`, `P_IDX_DELTA = {-1, -1, -1, -1, +2, +4, +6, +8}` for `m = 0..7`,
held at 0 at the bottom and at 48 at the top. **Eight entries on the three magnitude bits**, not sixteen on the
signed code: the sign **does not enter** the step update.

#### The block `rtl/rmOKIADPCM_steps.svh`, to be written exactly like this

Above the declarations the file carries, in full, a provenance comment stating: 49 entries `[MEASURED]` on two independent references
(md5 of the increments coinciding); the number of entries rests on the **plateau at the top**, a behaviour of those
implementations; **confirmed** against the printed data by docs/07; the **form** of the law chosen from a family
declared **before** the run from the printed formula alone (`[87]` p. 11), general knowledge as **generator of
hypotheses** and the measurement as **discriminant**; the expected interval `[2, 32]` declared before, and the
measurement came out of it; the provenance authorised by the author (next paragraph).

```
localparam int P_NSTEP  = 49;
localparam int P_STEP_W = 11;                // [COMPUTED] max(S) = 1552 < 2048
localparam int IXW      = 6;                 // [COMPUTED] $clog2(49)
localparam int P_RST_IDX = 0;                // [MEASURED] on the 5205 reference; [UNKNOWN] on silicon

(* romstyle = "logic" *)
localparam logic [P_STEP_W-1:0] P_STEP_TBL [0:P_NSTEP-1] = '{
     16,   17,   19,   21,   23,   25,   28,   31,   34,   37,
     41,   45,   50,   55,   60,   66,   73,   80,   88,   97,
    107,  118,  130,  143,  157,  173,  190,  209,  230,  253,
    279,  307,  337,  371,  408,  449,  494,  544,  598,  658,
    724,  796,  876,  963, 1060, 1166, 1282, 1411, 1552 };

(* romstyle = "logic" *)
localparam int signed P_IDX_DELTA [0:7] = '{ -1, -1, -1, -1, +2, +4, +6, +8 };
```

`[COMPUTED]` **Sizes**: `49 x 11 =` **539 bits** of step table, `8 x 5 =` **40 bits** of offsets. `romstyle = "logic"`
is **mandatory** on both: 539 bits are **above the threshold beyond which Quartus prefers a memory block** (section
4.7 point 1). Cells: 49 entries on 6 bits = **one 6-input ALUT per output bit**, **11 ALUTs at one level, about 5.5
ALM**; the index adder is **7 bits**; the whole step machine is **about 11 ALM**.

#### The provenance - the author's decision

The author's decision, verbatim: **"black box: only the output is analysed, not the code, as done with the 68000"**.
**Measuring the pins of a reference is the authorised method of this project**, the same already used for the
author's 68000 CPU and FM core: the **output** is observed, not the code. So **the 539 bits extracted at the pins CAN
live in `rtl/`**, and **`P_TBL_SRC = TBL_MEAS` is the release default**. Three supporting facts, cited beside it:
(1) the table is **confirmed against the printed data** (`docs/07-sine-gate.md`: three amplitudes at `-0.6 %`,
`-1.2 %`, `+1.6 %` on a declared `+-10 %`, 6-sample periodicity **exact**); (2) the **form** was chosen from a
**family declared BEFORE the run**, from the printed formula alone, the winner decided by measurement (49 of 49
against at most 32); (3) the number of entries **came out of** an **expected interval declared beforehand**
(`[2, 32]`): it was not written to please the expectation. **The alternative routes** (real silicon, OKI patents,
die photographs) **remain valid as future confirmation, no longer as a precondition**. **What does NOT change**: gap 0
against those references **is not a proof of correctness**; the proof is the green gates, and `docs/07-sine-gate.md`.

#### What was known before - and the comparison that counts

Before the measurement, `[UNKNOWN]` **the step table is printed on no page**: search closed on 1337 pages of the two
volumes plus the 16 of the 2004 datasheet, with no Δ values, no number of entries, no minimum, maximum or update
function (`docs/00-sources.md` section 9). **Do not repeat this search.** The known facts are the left column of the
reconciliation table below; the `Δmin ≈ 4` derivation: 100 samples of `0000` move the centre by **about 250 mV** on
`VDD = 5 V` `[READ]` `[94]` p. 46, so 2.5 mV per sample; one 12-bit unit is `5/4096 = 1.2207 mV`, so 2.05 units per
sample; with code `0000` the jump is `Δ/2`, so `Δmin ≈ 4`. At 3 bits **50 samples** give the same 250 mV (`[94]`
p. 46 and, independently, p. 429): 5.0 mV per sample, double.

`[CHOICE]` Why the parametric form is this one: (1) **indexed, not multiplicative**: the manufacturer writes
`Δ(n+1) = Δ(n) x M(Ln)` `[READ]` `[87]` p. 10, but a product needs a multiplier and **DSP = 0** is primary; the index
form does the same with an index sum and a table read, **no product**; (2) **`P_IDX_DELTA` is indexed by the three
magnitude bits**, not the whole code, because `[READ]` `[87]` p. 9 ties adaptation to the **magnitude** of the
difference; (3) **the value after reset is a separate parameter** (`P_RST_IDX`), an independent `[UNKNOWN]`: the data
book gives the initial Δ **on no variant**.

#### The reconciliation - every green constraint known before, against the measured table

| Green constraint declared **before** | What the measured table says | Outcome |
|---|---|---|
| `Δmin` at 4 bits is **about 4 units** `[COMPUTED]` from 250 mV over 100 samples | `S[0] = 16`, `D = S/4 =` **4** | **matches exactly** |
| `Δmin(3 bits) = 2 x Δmin(4 bits)` `[COMPUTED]` | `16>>2 = 4` against `16>>3 = 2`: ratio **exactly 2**, `S[0] = 16` being a multiple of 8 | **holds by construction** |
| `Δ` grows with large `abs(Ln)`, shrinks with small `abs(Ln)` `[READ]` `[87]` p. 9: "Δn is enlarged when the differential dn is large, and reduced when dn is small" | `P_IDX_DELTA` = `-1` for the four small magnitudes, `+2 +4 +6 +8` for the four large ones | **holds** |
| the **current** step is used and the emitted code computes the **next** `[READ]` `[87]` p. 9 and 11 | micro-step `S7` loads `s_cur` **for the following sample** (section 4.8.2) | **holds** |
| 100 samples of `0000` move the centre by about **+250 mV** `[READ]` `[94]` p. 46 | `q = 16>>3 = 2` units per sample, constant since `P_IDX_DELTA[0] = -1` is held at zero by the bottom clamp: **+200 units in 100 samples = 244.1 mV** | **holds by construction** |
| **At most 32 entries** `[COMPUTED]` from the five bits `P0`-`P4` ("initial pointers", which at high level change the playback amplitude `[READ]` `[94]` p. 479) | **49** entries `[MEASURED]` | **not a refutation: the computation was read too broadly** |
| *"the 49 that circulates has no source and cannot even be addressed with 5 bits"* `[COMPUTED]` | the 49 **has a source**: the measurement at the pins, reproducible from the log | **superseded** |

**Two tags on "49 against 5 bits"**, because the reconciliation is right but **is not a measurement**: the **49** is
`[MEASURED]`; that the **five bits do not contradict it** is `[INTERPRETATION]`, resting on `P0`-`P4` choosing **the
starting state among 32** (`[READ]` `[94]` p. 479) and on *"initial pointer = step index"*, itself `[ASSUMED]`. Hence
`idx = {1'b0, ptr[4:0]}` and **indices 32..48 cannot be reached by the command** (section 4.4.1). Any statement
elsewhere that the table has at most 32 entries, or that 49 has no source, predates the measurement and is superseded
by `docs/06-step-table.md`. **A declared coincidence** `[MEASURED]`: 49 equals one of two sizes accidentally exposed
by synthesis messages recorded in the measurement notes on one reference. **It does not come from there**: it comes
from climb B, is reproducible from the log, and would have been written the same had it been different.

### 4.6.2 The other unknown data, with the form in which they are written

| What is not known | Why it is unknown | Parametric form | How it will be filled |
|---|---|---|---|
| ~~`M(Ln)` valued~~ **CLOSED** | the manufacturer prints **only the symbol**, `[87]` p. 10 and p. 11 | **`P_IDX_DELTA` = `{-1,-1,-1,-1,+2,+4,+6,+8}`** `[MEASURED]`, 8 entries on the three magnitude bits (section 4.6.1) | **done**: `docs/06-step-table.md`, 561 predicted increments, 0 mismatches on the two references |
| Predictor **after reset** | never printed, on any variant | **`P_RST_PRED = 2048`** = half scale `[COMPUTED]`, silence being at `1/2 VDD` `[READ]` `[87]` p. 51, `[94]` p. 58 | first capture after reset, at the bench |
| **Step index after reset, on SILICON** | **two tags**: `[MEASURED]` on the **5205 reference** (index 0, `S = 16`), **NOT confirmed on the chip**, because reset is precisely where that reference is **DIVERGENT** from the data book; on silicon **`[UNKNOWN]`** | **`P_RST_IDX = 0`**, **declared default** | real silicon. **The default is harmless**: `docs/07-sine-gate.md` shows that all three manufacturer sines start with null or small codes, which bring the index to the minimum **in a few samples**, and the steady state does not depend on the initial index |
| **The index clamp at the two ends** | **two tags**: `[MEASURED]` at the top (**48**), `[COMPUTED]` at the bottom (**0**) | **`P_IDX_CLAMP = 1`** (saturates at both ends) | bottom clamp: a run of `0000` codes only, on silicon |
| How the 4 bits arise from `dn/Δn` (thresholds, truncation or rounding, saturation at `abs(dn) >= 8Δ`, the code for `dn = 0`) | `[87]` p. 9-11 print **only the division**; no threshold, no compare | **`P_Q_RULE`** (`FLOOR`, `ROUND_HALF_UP`; default **`FLOOR`**), **`P_Q_SAT`** (`CLIP7`, `WRAP`; default **`CLIP7`**), **`P_Q_ZERO`** (`CODE_0000`, `CODE_1000`; default **`CODE_0000`**), all `[ASSUMED]` | **no reference exists for the 5218**, only real silicon: "correct against the data book" **cannot be met 100%**, and **the encoder is verified only for INTERNAL COHERENCE** (round trip), **not for gap** |
| Whether the 5205/5218 capture is at a **fixed** or **proportional** offset | the data book prints the number (15.6 µs), not the law; `[COMPUTED]` at 8 kHz the two laws **coincide** | **`P5205_CAP_LAW`**, **`P5205_OUT_LAW`** and their instants (section 4.4.1) | measurement at **4 and 6 kHz**. At 8 kHz, the only frequency the first integration needs, **it blocks nothing** |
| The **mechanism** of overflow protection (5218, 6258, 6585) | **declared, never described**: `[READ]` `[94]` p. 430 says only "is equipped with an overflow protection unit"; "saturate", "saturation", "clip", "limit" **never appear**. The only mechanism sentence in the two volumes, `[READ]` `[87]` p. 30, "catched and **re-routed as the MSB**", **is not a saturation** | **`P_OVF = MSB_INJECT`** `[INTERPRETATION]` on 5218 / 6258 / 6585 (section 4.4.1) | measurement near full scale. **Not needed for the 5205**: `[READ]` `[87]` p. 30 "MSM5205 returns to 'all bits zero'" and `[94]` p. 45 "the D/A output will wrap around: from the most positive rail (+5V) to the most negative rail (0.0V)", so **12 unsigned bits, `mod 4096`**, complete |
| Overflow of the **6295** | **never said**: *overflow*, *protection*, *saturation* **appear on none** of the 28 pages of the chapter, in neither edition | **`P_OVF = WRAP`** `[UNKNOWN]`. A "signed saturation" default is **FORBIDDEN**: it is the form of a **reference** measured on a **different variant**, and "saturate" is our word. `WRAP` synthesises no corrector and the cone loses a level (priority 1) | measurement. **Stream** compatibility (`[87]` p. 46) does **not** imply identical overflow |
| **State of a 6295 channel at the start of a phrase** | `[NOT PRESENT]` on any page | **`P6295_PHRASE_RESET`** `{PROSEGUE, CENTRO, CENTRO_E_INDICE}`, default **`CENTRO_E_INDICE`** `[ASSUMED]`: `pred[ch] <= P_RST_PRED`, `idx[ch] <= P_RST_IDX`, via the core's **`ch_init_stb`** (`P_CH_INIT`, which also implements `P6258_CENTER`). `[COMPUTED]` about **4 LUTs** on the 6295, **1** on the 6258, **zero flip-flops** | two phrases in a row on one channel, at the reference's pins. `[READ]` each phrase is addressed by number in the voice table with its own start and end address: **a unit of its own**. `[COMPUTED]` with `PROSEGUE` the same phrase sounds **different at every replay** |
| **How the 6295 rounds the attenuator product** | not printed | **`P6295_ATT_ROUND`**: 0 = arithmetic truncation at every Horner step (towards minus infinity), 1 = round up. `[COMPUTED]` **zero cost**: the **carry-in** of the same adder | a case where the two laws differ by 1 |
| The **weights** of the 3-bit mode, and which map is right | the 3-bit formula **is printed nowhere**, and `[MEASURED]` **no reference has the `4B/3B` input**: **not measurable**. The 5205 implies the high bits, the 6258 the low bits | **`P_MODE3_SHIFT = -1`** `[ASSUMED]` (the **base** of the shifts is lowered by one; no final shift exists to omit) + **`P_MODE3_MAP`** = `HIGH` on 5205/5218, `LOW` on the 6258. `P_MODE = M3` compiles the core at fixed 3 bits to **run the gate** | **the SECOND step measured on real silicon**, which separates `5D` from `3D`. The only green constraint is the **2:1** ratio, met **exactly** on `S[0] = 16`: `16>>2 = 4` against `16>>3 = 2` |
| The **sum law** of the 4 channels of the 6295 into the 12 DAC bits, and its limits | `[NOT PRESENT]` on all 28 pages: full sum, division by 4 or sum with limiting is not known | **`P6295_MIX_LAW = 0`**, `P6295_MIX_W = 14`, **`CLIP_HI/LO = +2047 / -2048` on the signed CENTRED value** (section 4.9.1); the return to `+2048` comes **after** limiting | **two runs** at the 6295 reference's pins: two channels with the same phrase, then two at full scale |
| The **coefficients** of the 6295 attenuator | **only 9 values in dB** are printed, and `[COMPUTED]` the steps **are not uniform**: `3.2 / 2.8 / 3.2 / 2.8 / 2.5 / 3.5 / 2.5 / 3.5` dB. At 0.1 dB resolution **+-1.2 %** remains, which gap 0 does not tolerate | **`P6295_ATT_NUM[0:15]`**, **`P6295_ATT_SHIFT = 8`**; default `[ASSUMED]` `NUM[k] = round(256 x 10^(dB[k]/20))` with the read dB `0 / -3.2 / -6.0 / -9.2 / -12.0 / -14.5 / -18.0 / -20.5 / -24.0` `[READ]` `[94]` p. 72; the **odd coefficients** that result are 177, 89, 48, 24 out of 256. Entries **9..15 repeat entry 8** (data, not logic). That default **is not gap-0** and is tagged so in the source | **nine single-channel runs** at the reference's pins |
| What attenuation codes `9h` to `Fh` do | not said | `ATT_HIGH_LAW`: 0 = as `8h` (maximum attenuation), 1 = silence. In the final form it is data, not logic: entries 9..15 of `P6295_ATT_NUM` repeat entry 8 by default (section 4.4.1) | measurement |
| **When** in the sampling period the 6295 reads the ROM, and in **what order** among the 4 channels | not documented: only `tAD`, **no strobe** | **`P6295_SLOT_OFS[0:3] = {0, 8, 16, 24}`** `fosc` periods `[ASSUMED]`, `P6295_ROM_LAT = 5`, decoding turn at **`P6295_DEC_T0 = 30`**, with the **elaboration constraint** `P6295_DEC_T0 >= P6295_SLOT_OFS[3] + P6295_ROM_LAT + 1` | addresses at the reference's pins. **The sequence of values does not change**, only the cycle-by-cycle comparison on the pins |
| ~~Which bit of `I0..I3` is channel 1~~ **CLOSED by the gate** | *"busy state of channels 1~4 is output on I0~I3"* **suggests** `I0` = channel 1 without saying it | **`P6295_BUSY_BIT0_IS_CH1 = 1`** `[MEASURED]`: on the reference the busy bit of channel 1 is **bit 0** | **done**, on the 6295 reference |
| Whether the end address of a 6295 voice is **inclusive or exclusive** | not said | `P6295_EA_INCLUSIVE` (default 1 = inclusive) `[ASSUMED]` | measurement |
| The low-pass filter of the 6585 | **only a graph** `[READ]` `[94]` p. 60: no order, no structure, no dimension on the curve. `[READ]` "The cutoff frequency varies in proportion to the sampling frequency"; `fCUT` = 1.6 / 3.2 / 6.4 / 12.8 kHz for fs = 4 / 8 / 16 / 32 kHz, `[COMPUTED]` `fCUT = fSAM/2.5` | **`P6585_LPF = OFF`**, fixed: outside the chip boundary. The exposed output is `DAO` (straight from the DAC), which **is specified** | not filled from a graph; if ever needed, declared **not bit-exact** |
| Polarity of `BIN/TOC` (5218) | the pin is described, **which level selects which format is not** | **`P5218_BINTOC_POL`** (default 0 = high means binary) `[ASSUMED]` | a page not read: the 5218 chapter of the 1987 volume |
| The values of `P0-P4` of the 6258 | no numeric value for any combination; "table", "index", "step", "quantization" **never appear** next to `P0-P4` | **`P6258_PTR_LAW = DIRECT`** `[ASSUMED]`: written into the command register, they load **`idx = {1'b0, ptr[4:0]}`** (**a zero on TOP**). `[COMPUTED]` **zero** cost, **no limiting** (`ptr <= 31 < 49`). **Indices 32..48 cannot be reached by the command** | measurement at the 6258 reference's pins |
| **The DRAM memory-cycle machine of the 6258** | `[READ]` the **figures** exist (pulses on `RAS` 4, 4, 24, 8; `A8` at 4 and 2; cells `Rn..Rn+3`), but **not the instant of each edge** nor the refreshes per `VCK` period: **cannot be deduced**, inventing it is forbidden | **`P6258_MEM = DRAM` is DECLARED NOT WRITTEN**, outside the first delivery, **rejected by an elaboration guard** (section 4.7.1). `NONE` (default) and `SRAM_ROM` (specified: instants 240 / 192 / 32 / 208) remain | memory pins of a real stand-alone 6258. **Blocks nothing**: default `NONE` and `P6258_SA = 0`, so the branch **is not in the compilation that matters** |
| How the 8 bits of the 6258 internal ADC become the 12 bits of the analysis register | not said | **`P6258_ADC8_ALIGN`** (0 = left aligned, zeros at the bottom; 1 = right). **The ADC itself is analogue and outside the boundary** | measurement |
| The useful edge of `DASO` | the two editions contradict each other: "valid upon the **falling** edge" against "changes at the **rise**" | **`P6258_DASO_EDGE`** (default 0 = changes on the rise, valid on the fall: the **majority** reading of the reading-critique notes) | measurement |

---

## 4.7 M10K = 0: closed list of what the synthesiser would like to put into memory

The constraint is **zero**, not "few". On another chip of this project family **2 M10K per instance** appeared
precisely because the attributes were missing: here they are present from day one.

| # | What | Why synthesis tries | Countermeasure, in the order it is applied |
|---|---|---|---|
| 1 | **Step table**, `P_NSTEP x P_STEP_W` = **`49 x 11 = 539` bits** | a constant array **indexed by a register**: the model of a ROM, and **539 bits are above the threshold beyond which Quartus prefers a memory block** | (a) `(* romstyle = "logic" *)` on the declaration, **mandatory**; (b) `set_global_assignment -name AUTO_ROM_RECOGNITION OFF`; (c) write it as a combinational `unique case` with `default`, not `assign x = TAB[i]`. **(d) ONE ROM, SHARED BETWEEN THE CHANNELS, NEVER REPLICATED PER CHANNEL** (with `P_NCH = 4` it would be `4 x 539 =` **2156 bits**). `[COMPUTED]` The micro-step table (section 4.8.2) guarantees **one address per clock**, the `S7` of the channel in turn, so one ROM suffices |
| 2 | **Internal RAM of the 6258**: start and end addresses of 8 channels, **`16 words x 13 bits = 208` bits** | an array **written and read** by address: the model of a RAM | (a) `(* ramstyle = "MLAB, no_rw_check" *)`: **MLAB is not M10K**, and `[COMPUTED]` **13 <= 20**, so `16 x 13` fits **ONE MLAB** (32 x 20), nothing to decide; (b) **declared fallback** if the fitter refuses: `(* ramstyle = "logic" *)`, 208 flip-flops + a 16-way mux, **`M10K = 0` by construction**, more area and depth, **acceptable** since ALMs are tolerant and M10Ks are not; (c) `AUTO_RAM_RECOGNITION OFF` in the `.qsf`. **Check**: the M10K column of that entity's row is **0** |
| 2-bis | **The 21 bits are NOT one word**: the point that put the primary constraint at risk | `[COMPUTED]` a **21-bit word does not fit** a 32 x 20 MLAB: split, **or an M10K** | the 21 bits of the address counter are **`13 + 8`**: 13 **from the RAM**, the low 8 are **`cnt_lo`, a separate register** (section 4.10.2, group D), **not RAM contents**. `[READ]` `[94]` p. 473: *"Write addresses in all the thirteen bits D0 through D12"*, chain *"the low-order 8-bit and D0 through D12"*. **Cost: ZERO flip-flops, ZERO cells** (the 8 bits were already a register) |
| 3 | **Per-channel registers of the 6295**: **4 x 57 = 228 bits** (`cur_addr` 18, `end_addr` 18, `byte_buf` 8, `att` 4, `busy` 1, `nib_sel` 1, `start_dly` 7) | an array indexed by the channel scan counter and `fetch_ch`: a small RAM, **larger than the 6258 internal RAM** | **four explicit register groups**, 4:1 read mux, **one-hot** write enable, **not an indexed array**. If an array remains for readability, **`(* ramstyle = "logic" *)` is MANDATORY**. `[COMPUTED]` with 4 channels the mux is **one logic level**; both forms cost **the same cells** with **different M10K risk**: the one without risk wins (priority 2). **Project rule: an array without an attribute is a choice left to the fitter, so none exists** |
| 4 | **12-bit input shift register** of 5218 and 6258 (`ADSI`+`SICK`), `adsi_sr` | a pure shift with no taps: the typical candidate for shift-register recognition into block memory | (a) `set_global_assignment -name AUTO_SHIFT_REGISTER_RECOGNITION OFF`, **the most important line of the `.qsf`**; (b) `(* altera_attribute = "-name AUTO_SHIFT_REGISTER_RECOGNITION OFF" *)` **on the module `rmOKI_ser.sv`**, so the constraint travels with the source; (c) the pulse counter (max 12, 4 bits) makes it more than a plain shift and helps |
| 5 | **12-bit output shift register** (`MSB/SO`, `DASO`), `daso_sr` | as above | as above, **on the same module `rmOKI_ser.sv`** |
| 5-bis | **`sfr`, the 18-bit shift register of the 6258 stand-alone** | as above, **the largest of the three** | **the attribute goes on TWO modules**: `rmOKI_ser.sv` (`adsi_sr` 12, `daso_sr` 12) **and** `rmOKI_6258_mem.sv` (`sfr` 18). The three registers live in **two files**; the attribute "on the module that contains them", in the singular, is **the line that cost 2 M10K per instance on the sibling project** |
| 6 | **Byte buffer of the two nibbles** (6258, 6295), 8 bits | too short for a memory | none; it falls under the global line |
| 7 | **Save-state read multiplexer** | combinational, not a memory | none, **but** never write the state as an array indexed by `ss_addr` (that creates the RAM being avoided): `ss_rdata` is a `unique case` on `ss_addr`, **one only, in the shell** (section 4.10.1) |
| 7-bis | **The save-state shadow register** | a shadow of `SSW` bits is a second state bank (**530 bits** on the 6295, more than the 6258 RAM), exactly what the fitter sees as memory | **NOT USED.** `ss_di[31:0]` are **wires only**, each register loads its **fixed slice** with `ss_wsel[word]` (section 4.10.1). `[COMPUTED]` a shadow would cost **+75 flip-flops on the 5205**, which has **82** registers in all in the reference |
| 9 | **The 6295 attenuator** | `x * NUM` would be recognised as **DSP** (constraint 4: `DSP = 0`) | **no `*` operator in the RTL, in any branch**: **Horner's scheme** on sums and shifts on an **own 14-bit** adder (section 4.8.5). `multstyle = "logic"` and `AUTO_DSP_RECOGNITION OFF` are a **second line of defence**, not the basis |
| 8 | **Low-pass filter of the 6585**, if ever implemented | filter delay lines are memory | `P6585_LPF = OFF`: **outside the boundary** (section 4.6.2) |

**THE ATTRIBUTE TABLE** - no array without an attribute, none left to decide; checked before every compilation:

| Construct | Where it lives | Bits | **Mandatory** attribute | Declared fallback |
|---|---|---|---|---|
| `P_STEP_TBL` 49 x 11 | `rmOKIADPCM_steps.svh` | **539** | `(* romstyle = "logic" *)`, **one ROM, never replicated per channel** | write it as a constant `unique case` |
| `P_IDX_DELTA` 8 x 5 | `rmOKIADPCM_steps.svh` | 40 | `(* romstyle = "logic" *)` | - |
| `iram_addr` **16 x 13** | `rmOKI_6258_mem.sv` | **208** | `(* ramstyle = "MLAB, no_rw_check" *)` | `(* ramstyle = "logic" *)`: 208 flip-flops + 16-way mux, `M10K = 0` by construction |
| `iram_ptr` 8 x 5 | `rmOKI_6258_mem.sv` | 40 | `(* ramstyle = "logic" *)`: an MLAB for 40 bits is waste | - |
| `adsi_sr` 12, `daso_sr` 12 | **`rmOKI_ser.sv`** | 24 | `(* altera_attribute = "-name AUTO_SHIFT_REGISTER_RECOGNITION OFF" *)` **on the module** | - |
| `sfr` 18 | **`rmOKI_6258_mem.sv`** | 18 | the **same** attribute, **on this second module** | - |
| 6295 per-channel banks: `cur_addr` 18, `end_addr` 18, `byte_buf` 8, `att` 4, `busy` 1, `nib_sel` 1, `start_dly` 7 = **57 x 4** | `rmOKI_6295_voice.sv` | **228** | **four explicit register groups**, 4:1 read mux, one-hot write enable | if an array remains: `(* ramstyle = "logic" *)` |
| save-state state | all modules | section 4.10.2 | **no array indexed by `ss_addr`**, **no shadow register** | - |
| 6295 attenuator | `rmOKI_6295_voice.sv` | - | **no `*` operator**; should one appear, `(* multstyle = "logic" *)` | - |

**The status bits of the 6258 and 6295 were examined: NOTHING to change.** **6258**: with `P6258_STATUS_MAP = 94` the
status read is **`D7` plus constants**, **6 bits and one mux fewer** than the 1987 map; `[MEASURED]` (docs/12
Appendix B.1 and the 6258 reference) the idle status is **0x80**, exactly the 1994 map (`D7` high, `D0`-`D6` low), so
**`[MEASURED]` and `[READ]` agree**. **Do not implement the 1987 map by default**: it costs registers and muxes and
contradicts the measurement. **6295**: the busy flags are **4 registers**, `rd_n` drives **only `oe`**. **No memory
risk and no slack risk** in either: *the output comes from a register, and the strobe acts only on the enable*.

### 4.7.1 The `.qsf` lines

**Block A - proven on a working measurement project of this chip family** (same device, same 96 MHz clock). They
**all** go in, in this form:

```tcl
set_global_assignment -name FAMILY "Cyclone V"
set_global_assignment -name DEVICE 5CSEBA6U23I7
set_global_assignment -name TOP_LEVEL_ENTITY m5205
set_global_assignment -name PROJECT_OUTPUT_DIRECTORY output_files
set_global_assignment -name LAST_QUARTUS_VERSION "17.0.0 Lite Edition"
set_global_assignment -name SEARCH_PATH ../../rtl
set_global_assignment -name SYSTEMVERILOG_FILE ../../rtl/rmOKIADPCM_pkg.sv
set_global_assignment -name SYSTEMVERILOG_FILE ../../rtl/rmOKIADPCM_tick.sv
set_global_assignment -name SYSTEMVERILOG_FILE ../../rtl/rmOKIADPCM_core.sv
set_global_assignment -name SYSTEMVERILOG_FILE ../../rtl/rmMSM5205.sv
set_global_assignment -name SYSTEMVERILOG_FILE m5205.sv
set_global_assignment -name SDC_FILE m5205.sdc
set_global_assignment -name VERILOG_MACRO "SYNTHESIS=1"
set_global_assignment -name AUTO_SHIFT_REGISTER_RECOGNITION OFF
set_global_assignment -name AUTO_ROM_RECOGNITION OFF
set_global_assignment -name MIN_CORE_JUNCTION_TEMP "-40"
set_global_assignment -name MAX_CORE_JUNCTION_TEMP 100
set_global_assignment -name TIMEQUEST_MULTICORNER_ANALYSIS ON
set_global_assignment -name TIMEQUEST_REPORT_WORST_CASE_TIMING_PATHS ON
set_instance_assignment -name VIRTUAL_PIN ON -to *
set_instance_assignment -name VIRTUAL_PIN OFF -to clk
```

Three lines that are not obvious. `AUTO_SHIFT_REGISTER_RECOGNITION OFF` and `AUTO_ROM_RECOGNITION OFF` **keep M10K at
zero**: not optional, and put in first, not after seeing an M10K. `VIRTUAL_PIN ON -to *` with `OFF -to clk`: the
chip has many more ports than the device has pins; without it the fitter does not close, with it the pins consume no
resources and do not falsify the number (the only real pin is `clk`). `MIN/MAX_CORE_JUNCTION_TEMP` and
`TIMEQUEST_MULTICORNER_ANALYSIS ON` analyse **every corner**: the slack that counts is the **worst** of
`Slow 1100mV 100C` and `Slow 1100mV -40C`, not the hot corner alone.

**Block B - useful, but the exact assignment name must be confirmed on the Quartus in use first** (a wrong name fails
the compilation, and attempts are not made): `AUTO_RAM_RECOGNITION OFF`, `AUTO_RAM_TO_LCELL_CONVERSION ON`,
`AUTO_DSP_RECOGNITION OFF`. `[CHOICE]` **Not necessary**: the source attributes (`ramstyle`, `romstyle`) do the same
job with certainty and travel with the file; block B is belt and braces.

**`DSP = 0` IS STRUCTURAL and does not rest on block B**: **no `*` operator exists in the RTL, in any branch of any
variant** (the product by the step is the **constant shifts and sums** of section 4.8.2, the step update is **index
+ ROM**, the 6295 attenuator is **Horner** on its own adder), and **no `P6295_ATT_STYLE`** offers a product branch.
`multstyle = "logic"` and `AUTO_DSP_RECOGNITION OFF` are only a **second line of defence**, because **a primary
constraint does not rest on an unconfirmed line** of block B.

**THE TWO ELABORATION GUARDS - the bans are EXECUTABLE, not prose.** *"`TBL_FLAT` is never compiled for hardware"*
and *"the 6258 DRAM branch is not written"* are implemented by guards, which are deterministic, independent of
simulation and **cost no cell**:

```
// 1) The degenerate table must NEVER end up in a compilation for hardware.
`ifndef RM_BANCO
  if (P_TBL_SRC != TBL_MEAS) begin : g_tbl_illegale
      logic [ (P_TBL_SRC != TBL_MEAS) ? -1 : 0 : 0] errore_P_TBL_SRC_deve_essere_TBL_MEAS;
  end
`endif

// 2) The DRAM branch is declared NOT WRITTEN and outside the first delivery.
  if (P6258_MEM == DRAM) begin : g_dram_non_scritta
      logic [ -1 : 0 ] errore_P6258_MEM_DRAM_non_e_scritta;
  end
```

`[CHOICE]` The **negative-range vector** makes **elaboration** fail with a message naming the wrong parameter. In
simulation a `$fatal` with the same text is added in an `initial` block, and the release `.qsf` carries
`set_global_assignment -name VERILOG_MACRO "RM_RILASCIO=1"`, so the release log says which table was compiled.
**"The release build fails if it finds it" is not an implementation**: the guard is.

**The `.sdc` file**, the same for every measurement project:

```tcl
# 96 MHz. Slack >= 0 is a constraint, and it must be above the reference's.
create_clock -name clk -period 10.417 [get_ports clk]
derive_clock_uncertainty
```

`[CHOICE]` **No `multicycle`, no `false_path`.** `cen` **is not a clock**, it is data; every path is one `clk` cycle by
construction (section 4.8), so nothing is relaxed, and a `multicycle` added to make the numbers work would hide a
real path.

---

## 4.8 Timing: expected critical path, and why a single adder shortens it

### 4.8.1 How many clocks there are

`[READ]` from the bench notes on the 5205 reference: **one full `VCK` period** passes between the capture of a nibble
and the output of its sample. `[COMPUTED]` At 8 kHz and 96 MHz that is `96 000 000 / 8 000 = 12 000` clock cycles.

| Variant | Maximum `fs` | Clocks per sample `[COMPUTED]` = `96e6 / fs` | Channels | Clocks per channel |
|---|---|---|---|---|
| MSM5205 | 16 kHz (768 kHz crystal) | **6 000** | 1 | 6 000 |
| MSM5218 | 16 kHz | **6 000** | 1 | 6 000 |
| MSM6258 | 15.6 kHz | **6 144** | 1 at a time | 6 144 |
| MSM6295 | 32 kHz | **3 000** | 4 | **750** |
| MSM6585 | 32 kHz | **3 000** | 1 | 3 000 |

**The worst case of the whole family is 750 clocks.**

### 4.8.2 How many clocks are needed

> **Current RTL (timing rework of 2026-09-29).** The sequencer of `rtl/rmOKIADPCM_core.sv` has **nine states on a 4-bit
> `st`** (`S_IDLE`, `S_SH`, `S_T1`, `S_A1`..`S_A4`, `S_SUM`, `S_WR`): the second operand and the index sum are registered,
> the predictor is written one step later from `acc`, and no sample changes (`docs/10` section 8.1). On the 6295 the
> `DEC` window is **11 clocks** and the turn `4 x (11 + 9 + 1) + 1 = 85` clocks. Where this section says seven
> micro-steps, `S0..S7`, a 3-bit `st`, `DEC` of 7 or 8 clocks or a turn of 69 or 73 clocks, read the values above.

Sample reconstruction, `[READ]` `[87]` p. 11: `qn = (-1)^B3 x (4Δ·B2 + 2Δ·B1 + Δ·B0 + Δ/2)`, then
`X(n) = X(n-1) + qn`; the half step is **always** added. `[INTERPRETATION, with proof]`: the data book prints
`(-1 x B3)`, **false taken literally** (with `B3 = 0` the predictor would never rise); `(-1)^B3` is our reading, and
the green proof is that repeated `0000` makes the centre **rise** `[READ]` `[94]` p. 46 and that the sign bit is
"1 = waveform descending, 0 = ascending" `[READ]` `[94]` p. 467.

**How the printed formula becomes the one implemented** `[MEASURED]` `docs/06-step-table.md`: with **`S = 4D`** the
terms are `4D = S`, `2D = S>>1`, `D = S>>2`, `D/2 = S>>3`, **RIGHT shifts of `S`**, **each truncated on its own**:
`q = B2*S + B1*(S>>1) + B0*(S>>2) + (S>>3)`, sign from `B3`. It is **the printed formula** with `D = S/4` and no single
truncation point; the single-truncation family (`|q| = D x (2m+1) / 2`, left shifts of `D`, a final right shift)
reproduces **at most 32 steps of 49**, the per-term form **49 of 49**.

`[CHOICE]` **Table conventions**:

```
  lc_r  = {sgn, m[2], m[1], m[0]}     canonical code; lc_r[3] IS THE SIGN
                                      4-bit mode: m = {B2,B1,B0}; 3-bit mode: one bit forced to zero by the map
  s_cur = register of the step in force, P_STEP_W = 11 bits, per channel (P_D_REG = 1)
          reset value = P_STEP_TBL[P_RST_IDX] = 16, a CONSTANT: zero logic
  base  = 0 in 4-bit mode, -1 in 3-bit mode   (base = mode3 ? P_MODE3_SHIFT : 0)
  sh(k) = s_cur >> k        for k = 0, 1, 2, 3
  sh(-1) = s_cur << 1       exists ONLY if the 3-bit mode is synthesised; the second-operand mux is then 12 bits
  acc   width W_ACC = 13 (12 on 6295 and 6585);  shared adder width W_SUM = 15 (14 on 6295 and 6585)
  ovf() = law of P_OVF applied to the 12 output bits
```

**THE TABLE OF THE MICRO-STEPS** (the seven-step form of the specification; the current RTL has nine states, see the note above and `docs/10` section 8.1), the same in all five variants and both modes:

| State | `st` | Operation | **Operand A** | **Operand B** | **Carry-in** | **Register written** |
|---|---|---|---|---|---|---|
| `S0` | 0 | idle: waits for `ld_stb` | inactive | inactive | - | on `ld_stb`: `lc_r <= lc(ln_i)`, `ch_r <= ch_i`, `st <= 1` |
| `S1` | 1 | **LOAD** of the half step | `0` | `sh(3 + base)` | **`0`** | `acc` |
| `S2` | 2 | term of bit `m[0]` | `acc` | `m[0] ? sh(2 + base) : 0` | `0` | `acc` |
| `S3` | 3 | term of bit `m[1]` | `acc` | `m[1] ? sh(1 + base) : 0` | `0` | `acc` |
| `S4` | 4 | term of bit `m[2]` | `acc` | `m[2] ? sh(0 + base) : 0` | `0` | `acc` |
| `S5` | 5 | sum into the predictor | `pred[ch_r]` extended to `W_SUM` | `lc_r[3] ? ~acc : acc` extended to `W_SUM` | **`lc_r[3]`** | `pred[ch_r] <= ovf(sum[11:0])` |
| `S6` | 6 | update the index (**own adder**, `IXW+1 = 7` bits) | `idx[ch_r]` | `P_IDX_DELTA[m]` | `0` | `idx[ch_r] <= clamp(sum, 0, 48)` |
| `S7` | 7 | load the step of the **NEXT** sample (**no adder**) | - | - | - | `s_cur[ch_r] <= P_STEP_TBL[idx[ch_r]]`; `st <= 0` |

**Binding notes, all ten necessary:**

1. **`S1` is a LOAD, not a sum** (operand A and carry-in at zero): no half-step rounding parameter exists, because
   there is **no single truncation point**. It still **goes through the shared adder** (the zero way of operand A),
   so **no second load path onto `acc`** is created.
2. **`S5` contains NO shift**: `qn_mag = acc`. The negation is `~acc` with carry-in `lc_r[3]` (two's complement), **the
   same LUT level** as the operand mux.
3. **`acc` is `|q|`, not `2|q|`**: **no final shift**; adding one **halves every sample**.
4. **The table holds `S`; `D` does not exist as a signal.** `[COMPUTED]` With `S = 17` a `D` form gives `q = 18`, the
   measured law **19**; an intermediate `D` gets **45 of 49** steps wrong.
5. **`S2..S4` are never skipped** when their bit is zero (the zero way of the mux does the work): fixed duration,
   sequencer = **3-bit counter**, 8 states. Skipping would make duration data-dependent **for no gain**.
6. **`S6` has an own 7-bit adder**, `[COMPUTED]` about **3 ALM**. On the shared adder it would cost **two muxes on its
   15-bit inputs**, **one level in the longest cone of the chip**: the trade forbidden by priority 1.
7. **`S7` reads the step ROM from the `idx` REGISTER**, never from the combinational `idx_next`, and exists **for
   timing**: it removes from one cycle the series `offset ROM -> adder -> clamp -> step ROM -> s_cur`, splitting it
   into **`P3`** (`lc_r -> offset ROM -> 7-bit adder -> clamp -> idx`: 2 levels + 7-bit chain) and **`P4`** (`idx ->
   step ROM -> s_cur`: 1 level, **no chain**). `[COMPUTED]` One clock paid on a **99.9 %** margin: free.
8. **`S` in `S1` comes from `s_cur`**, loaded in `S7` of the **previous** sample; at reset the constant **16**. **No ROM
   read in `S1`.**
9. **`out_stb` is independent of the sequencer**: `pcm_r[ch] <= pred[ch]` when `out_stb` is high, in any state.
   `busy_o` is high in `S1..S7`.
10. **`ch_r` exists only with `P_NCH > 1`**; with `P_NCH = 1` the `[ch_r]` indices are wires.

**CHECK of the table** `[COMPUTED]`, index 0, `S = 16`, 4-bit mode (`base = 0`):

| Code `lc_r` | `S1` | `S2` | `S3` | `S4` | final `acc` = `q` | Expected |
|---|---|---|---|---|---|---|
| `0000` | `16>>3 = 2` | `+0` | `+0` | `+0` | **2** | **2**, matches |
| `0111` | `16>>3 = 2` | `+ 16>>2 = 4` -> 6 | `+ 16>>1 = 8` -> 14 | `+ 16>>0 = 16` -> 30 | **30** | `16+8+4+2 =` **30**, matches |

3-bit mode (`base = -1`), null magnitude, `HIGH` map: `S1 = sh(3-1) = 16>>2 = 4`, `S2..S4` add zero, `q = 4`: **ratio
to 4-bit mode `4/2 = 2` exactly**, the 2:1 gate **met by construction**; the same with `LOW` (`m[2]` forced to zero):
`q = sh(2) = 4`.

**THE SECOND-OPERAND MUX:**

| `P_MODE` | Mux ways | Width | LUT levels |
|---|---|---|---|
| `M4` or `M3` (constant base) | 4 shifts **+ zero** = **5 ways** | 11 bits (`M4`) / 12 bits (`M3`) | **1** |
| `M_PIN` (base from the pin) | `s_cur<<1`, `s_cur`, `>>1`, `>>2`, `>>3` **+ zero** = **6 ways** | **12 bits** | **2** |

`[COMPUTED]` **Two** levels with `M_PIN`: each output bit chooses among **5 distinct bits** of `s_cur` plus zero, 5 data
+ selection = **8 inputs**, and a Cyclone V ALUT has **6** (a count of one level, as in docs/10 section 8.2, is off by
one). **Not a risk**: cone `P1` with `M_PIN` and `P_OVF != WRAP` is **3 levels + 15-bit chain**, about
`3 x 0.7 + 1.5 = 3.6 ns` on **10.417 ns**, with the `[ASSUMED]` values of section 4.8.4, always cited with the number.

**Two levers, ALREADY CHOSEN in this order**, only if STA did not beat the reference: (1) split `S5` in two, moving the
overflow correction into an **eighth** micro-step (**12 flip-flops**, **one level** less); (2) **register the second
operand** of the adder, one micro-step every two (**12 flip-flops**, the **first level** removed). **Nothing else is
touched, and in particular not `P_D_REG`**, which is 1 precisely to keep the ROM out of the cone.

**Micro-steps per sample, variant by variant:**

| Variant | Micro-steps per sample | Clocks available | Occupancy `[COMPUTED]` |
|---|---|---|---|
| MSM5205, MSM6585 | **9** | 6 000 / 3 000 | **0.15 % / 0.3 %** |
| MSM5218 (analysis + synthesis) | 7 (synthesis) + 7 (quantiser, same shared adder) = **14** | 6 000 | **0.23 %** |
| MSM6258 | **7**, **once per `VCK` period** (one nibble per `VCK` period, section 4.4.2) | 6 144 | **0.11 %** |
| MSM6295 | `4 x (11 decoding + 9 attenuator + 1 mix) + 1 limiting/output` = **85** | **3 000** per sample | **2.8 %** |

**Margin: over 40 times what is needed in the worst case, over 800 times in the typical case.** There is no reason to
squeeze the computation into one clock, and squeezing it is the only way to lose slack. `[COMPUTED]` On the 6295 the
69 clocks are about **3 `fosc` periods** out of 132 (`SS = H`): the turn ends well inside the sampling period.

### 4.8.3 Expected critical path, variant by variant

With the step ROM read in a clock of its own the ROM **is out of the adder's cone** (`s_cur` is loaded in `S7` from the **register**
`idx`): four short cones, `P1` the longest of the chip.

| Name | Variant | Expected critical path | Logic levels | Carry chain |
|---|---|---|---|---|
| **`P1`** | all | `s_cur` -> **second-operand mux** (shifts + zero) -> **shared adder** -> `acc` | **1** with `M4`/`M3`; **2** with `M_PIN` (8 inputs on a 6-input ALUT) | **`W_SUM` = 15 bits** (14 on 6295 and 6585) |
| **`P2`** | all | `S5`: `acc`, `pred` -> mux `~acc`/`acc` -> **shared adder at `W_SUM`** -> `P_OVF` corrector -> `pred` | 1 + 1 (**zero** with `P_OVF = WRAP`, no corrector) | `W_SUM` = 15 bits |
| **`P3`** | all | `S6`: `lc_r` -> offset ROM -> **own 7-bit adder** -> clamp at 0 and 48 -> `idx` | **2** | **7 bits** |
| **`P4`** | all | `S7`: `idx` -> **step ROM** (49 entries, 6 address bits: **one ALUT per output bit**) -> `s_cur` | **1** | **none** |
| | **MSM5218** | in addition the quantiser: `pcm_in`, `pred` -> **same shared adder** (`dn = Xn - X^(n-1)`) -> compare with shifted `S` -> code bits | 1 + 1 | 13 bits (`dn` is the difference of two 12-bit values) |
| | **MSM6258** | in addition the **21-bit address counter** `[READ]` `[94]` p. 473 (*"the internal addresses are total 21-bit: the low-order 8-bit and D0 through D12"*) | 1 | **split as the data book describes**: **low 8 bits (`cnt_lo`) + 13 bits (`cnt_hi`)**, two counters, chains of **8** and **13**, **never one of 21** |
| | **MSM6295** | in addition `att_acc`/`mix_acc` -> operand mux -> **the voice's own 14-bit adder** -> limiting (output clock only) -> register | 1 + 1 | **14 bits** |
| | **MSM6295** | **18-bit** address counter `[READ]` `[94]` p. 73 (`A17..A0`) | 1 | **split** into 9 + 9 with a registered carry |

> **THE 6295 CONE IS DEFINED, AND IT IS NOT THE LONGEST**: `att_acc` / `mix_acc` -> operand mux (**1 level**) ->
> **14-bit adder** -> limiting (**1 level**, `OUT` clock only) -> register. `[COMPUTED]` **14 < 15** on the chain,
> **same levels** as `P1`: **no new cone**. Re-centring and the return to straight binary are **the inversion of one
> bit** (section 4.9.1) and stay out of the cone. **Why an own adder**: the attenuator operands on the shared adder
> would add **two muxes on its 15-bit inputs**, **one level in `P1`**. `[COMPUTED]` The own adder costs **about
> 7 ALM**, on the tolerant axis: exactly the trade priority 1 imposes.

`[CHOICE]` The three structural rules that hold the slack:

1. **Never two adders in series in one cycle.** The longest path crosses **one** carry chain; the "all in one clock"
   form (`X + S/8 + B0 S/4 + B1 S/2 + B2 S`) would cross **three** in cascade, the sure way not to close at 96 MHz,
   and larger. The adders are **three**: the **shared** core adder (`W_SUM` bits), the **own 7-bit** index adder
   (`S6`) and the **own 14-bit** 6295 voice adder, **never in series**; the two own adders exist **not to lengthen**
   `P1`. `[COMPUTED]` They cost about **3 + 7 = 10 ALM**, on the tolerant axis.
2. **No carry chain longer than 15 bits**: `W_SUM = 15` with the 3-bit mode, **14** on 6295 and 6585. Every wider
   counter is split with a **registered** carry: **8 + 13** on the 6258 (as the manufacturer describes), **9 + 9** on
   the 6295.
3. **No `multicycle`.** Every path is one `clk` cycle: `cen` enables the **phase advance**, the micro-steps run on the
   **full clock**. (On `cen`, at `fs = 32 kHz` with `fosc = 4.224 MHz` there are **132** `fosc` periods per sample and
   the **85** clocks of the turn would take **64 %**, a needlessly thin margin; on the full clock they are **2.8 %**, about
   **3** `fosc` periods of 132.)

### 4.8.4 The margin computation, with the declared assumptions

`[COMPUTED]` Period budget at 96 MHz: `10.417 ns - 0.10 ns` (clock uncertainty, `[ASSUMED]` typical for this device)
`- 0.60 ns` (register setup + clock-to-output, `[ASSUMED]`) `= ~9.72 ns` for logic. `[ASSUMED]`: one logic level with
routing **0.70 ns**, carry chain **0.10 ns per bit** (1.40 ns at 14 bits). Typical orders of magnitude of this device,
**not measurements**.

| Budget | Structure | Logic delay | Expected slack |
|---|---|---|---|
| first budget | worst case MSM6295: 4 levels + 14-bit chain | `4 x 0.70 + 1.40 = 4.20 ns` | **~ +5.5 ns** |
| first budget | MSM5205 and MSM6585: 3 levels + 16-bit chain | `3 x 0.70 + 1.60 = 3.70 ns` | ~ +6.0 ns |
| current structure | cone `P1` with `P_MODE = M_PIN` and `P_OVF != WRAP`: 3 levels + 15-bit chain | `3 x 0.70 + 1.50 = 3.60 ns` | **~ +6.1 ns** |
| current structure | MSM6295 (`W_SUM = 14`), voice cone: 2 levels + 14-bit chain | `2 x 0.70 + 1.40 = 2.80 ns` | ~ +6.9 ns |

With the current structure **the 6295 is no longer the worst case**: the core with the 3-bit mode pin is.

> **HOW THIS NUMBER IS CITED.** The `~ +5.5 ns` (and the `~ +6.1 ns` of the current structure) is cited **always with
> its four `[ASSUMED]` values**, never alone and **never as an estimate**: **(1)** 0.70 ns per logic level with
> routing; **(2)** 1.40 ns for a 14-bit carry chain, 0.10 ns per bit (1.50 ns at 15 bits); **(3)** 0.10 ns of clock
> uncertainty; **(4)** 0.60 ns between register setup and clock-to-output.

**This computation is not the acceptance criterion.** The criterion, in order: (1) the **measured** slack at the worst
corner, from the static-timing summary of the measurement project, is **>= 0**; (2) it is **greater** than that of
the **reference measured with the same boundary, the same wrapper and the same `.sdc`**. A number from a different
project is worthless.

### 4.8.5 The turn of the MSM6295 - the state table

> **Current RTL (timing rework of 2026-09-29).** The sequencer of `rtl/rmOKIADPCM_core.sv` has **nine states on a 4-bit
> `st`** (`S_IDLE`, `S_SH`, `S_T1`, `S_A1`..`S_A4`, `S_SUM`, `S_WR`): the second operand and the index sum are registered,
> the predictor is written one step later from `acc`, and no sample changes (`docs/10` section 8.1). On the 6295 the
> `DEC` window is **11 clocks** and the turn `4 x (11 + 9 + 1) + 1 = 85` clocks. Where this section says seven
> micro-steps, `S0..S7`, a 3-bit `st`, `DEC` of 7 or 8 clocks or a turn of 69 or 73 clocks, read the values above.

This table defines the 6295 cone, without which **the structural computation cannot be checked on that variant**.

| Block | Where it lives | Adder | Grid |
|---|---|---|---|
| ADPCM decoding | `rmOKIADPCM_core.sv` | **the shared core adder**, `W_SUM = 14` bits (`P_MODE = M4`) | `clk`, 11 clocks per channel (load, nine micro-steps, one of margin) |
| attenuator and mix | `rmOKI_6295_voice.sv` | **an own 14-bit adder** | `clk`, 9 + 1 micro-steps per channel |
| ROM fetch | `rmOKI_6295_voice.sv` | none (counters) | **`cen`**, `P6295_SLOT_OFS = {0, 8, 16, 24}` |
| bus and voice table | `rmOKI_6258_bus.sv` for the 6258, `rmOKI_6295_voice.sv` for the 6295 | none | `clk` / `cen` |

**The turn** starts at `t == P6295_DEC_T0 = 30` `fosc` periods and runs on `clk`, **with no internal overlap**:

| Phase | Clocks | What it does | Registers written |
|---|---|---|---|
| `DEC(ch)` | **11** | `ld_stb` to the core with `ch_i = ch`, then the nine states `S_SH..S_WR` (`docs/10` section 8.1) and one clock of margin. **`out_stb` falls at clock 10**: `pcm_r[ch] <= pred[ch]` | `pred[ch]`, `idx[ch]`, `s_cur[ch]`, `pcm_r[ch]`, `acc`, `lc_r`, `st` |
| `ATT(ch)` | **9** | **Horner from the HIGH bit** of the coefficient: `att_acc <= (att_acc >>> 1) + (NUM[8-k] ? x : 0)` for `k = 0..8`, `x` = the **re-centred** value (section 4.9.1), carry-in `P6295_ATT_ROUND` | `att_acc`, `att_cnt` |
| `MIX(ch)` | **1** | `mix_acc <= mix_acc + att_acc` (first channel of the period: `mix_acc <= att_acc`) | `mix_acc`, `turn_ch` |
| - | | the three phases repeat for `ch = 0, 1, 2, 3` **in fixed order** | |
| `OUT` | **1** | mix law, **limiting on the centred value**, return to straight binary, `snd_out <=` result; `snd_sample` is **the pulse of this clock** | `snd_out`, `turn_ph` |

`[COMPUTED]` **Total `4 x (11 + 9 + 1) + 1 = 85` `clk` cycles per sample**, of **3 000** at 32 kHz: **2.8 %**.

**What overlaps and what does not**: **only the ROM fetch overlaps** (its machine runs on `cen` and fills
`byte_buf[ch]`, the turn runs on `clk`; they **share no adder**). **No race on `byte_buf`**: `[COMPUTED]`
`P6295_DEC_T0 = 30` falls **after** the last fetch (`24 + 5`), an **elaboration constraint** (section 4.4.1).
**`DEC`, `ATT` and `MIX` do not overlap each other**: the simplest deterministic form, free given the clock budget;
overlapping `ATT(ch)` with `DEC(ch+1)` **is possible** (two different adders) and is a **declared lever**, not to be
improvised. **One output register** (`snd_out`), written in the single `OUT` clock: the output instant is **derived
from the turn**. `[COMPUTED]` **With Horner the accumulator stays at 14 bits and no 21-bit word enters the chip**,
which is why the attenuator is not a full-width product.

---

## 4.9 Gap 0: the form of the comparison, and the offset that makes it possible

`[MEASURED]` Bench notes on the 5205 reference (891 runs, 292.6 million cycles): the reference **does not conform to
the manufacturer** on the shape of the sampling clock, capture instant, output instant, reset and overflow; **no
reference edge is compatible with all the timing items.** The same holds for the other two references, and the rule
at the head of all three reference gates is **"timing is taken from the DATA BOOK, not from the references; gap 0
against a reference holds only on per-sample values"**. The table is the form of the comparison for **every** variant
that has a reference, written into the bench before running it:

| What | Where it is taken from | Gap 0 against the reference |
|---|---|---|
| Dividers (/96, /64, /48) | data book **and** reference: **they agree** `[MEASURED]` | **applies** |
| Direction of the sign, minimum step | they agree: `+2` and `-2` units per sample, `4.883 mV` every 2 samples, `244.1 mV` in 100 `[MEASURED]` | **applies** |
| Shape of `VCK`, capture instant, output instant, reset machine | **data book only** | **does not apply**: divergent by construction |
| Overflow | **data book only**: unsigned `mod 4096` on the 5205. The reference **saturates** at `+2047`/`-2048` with a **signed** predictor `[MEASURED]` | **does not apply near the extremes** |
| Sample-by-sample values, away from the extremes | both | **applies: the real gap 0** |

`[CHOICE]` **The conversion rule, without which the bench measures a gap that does not exist.** Our predictor is
**unsigned 12-bit, silence at 2048**, as the manufacturer describes it (`[READ]` `[87]` p. 30 "all 12 PCM bits",
`[READ]` `[94]` p. 437 Note 1 "the 12-bit output is in regular straight binary code", rest at `1/2 VDD` `[READ]` `[87]`
p. 51); the reference uses a **signed value centred on zero** `[MEASURED]`:

```
valid comparison  <=>  $signed(snd_ours) - 2048  ==  snd_reference
   and only while  256 <= snd_ours <= 3840   (outside this range the two overflow laws diverge by construction)
```

`[CHOICE]` The 10-bit output of 5205/5218/6258 drops **the 2 low bits** (`snd[11:2]`): `[ASSUMED]`, the data book does
not say how 12 bits become 10. `[COMPUTED]` `1 LSB(10 bits) = 5/1024 = 4.883 mV`, and the manufacturer's 5 mV are
**about one DAC LSB**, consistent with a half step of 2 units on 12 bits. `[MEASURED]` On the reference's pins **the 2
low bits move**, so the comparison is **on 12 bits**. **The truncation is done by the host, never by the module**
(section 4.3): inside, it would lose gap 0.

### 4.9.1 The MSM6295 chain, from the predictor to the output - **the chip works RE-CENTRED**

The attenuator acts on a **signed** quantity and the mix has **signed** limits, so the rest offset needs a precise
place. `[COMPUTED]` Without re-centring, attenuation `8h` would move the **silence** from 2048 to
`2048 x 16 / 256 =` **128**, a half-scale DC shift. The chain (`pred` is 12 bits **unsigned**, silence at 2048):

| # | Operation | Form | Width | Cost |
|---|---|---|---|---|
| 1 | **re-centring** | `x = {~pred[11], pred[10:0]}`, that is `pred - 2048` in two's complement | **12 bits SIGNED**, `[-2048, +2047]` | **zero cells** (one bit inverted) |
| 2 | attenuation | Horner on the voice's 14-bit adder, 9 micro-steps (section 4.8.5) | **14-bit signed** accumulator; result `x * NUM / 256`, magnitude `<= abs(x)` | one adder, **no product** |
| 3 | accumulation of the 4 channels | `mix_acc <= mix_acc + att_acc`, four times, **same adder** | **`P6295_MIX_W = 14` signed**: `[-8192, +8188]` fits **exactly** | - |
| 4 | mix law | `P6295_MIX_LAW`, **only at the end** | 14 bits signed | last stage |
| 5 | **limiting** | at `+2047` / `-2048` **on the CENTRED value**, **BEFORE** the return | **12 bits signed** out | two compares |
| 6 | **return to straight binary** | `snd = {~mix_clip[11], mix_clip[10:0]}`, that is `+2048` | **12 bits unsigned**, silence at 2048 | **zero cells** |

**Four rules of the chain:** (1) the centre is subtracted **once**, at the attenuator input, and put back **once**, at
the mix output; **in between everything is signed**; (2) `P6295_MIX_W = 14` is **right**: `[COMPUTED]` `pred - 2048`
on 12 unsigned bits is exactly `[-2048, +2047]` (**no extra bit**), four channels `[-8192, +8188]`; (3) **limiting acts
BEFORE the `+2048`**, so the return cannot overflow; (4) truncation of a **signed** number is an **arithmetic** shift:
`P6295_ATT_ROUND = 0` truncates towards minus infinity at every Horner step `[ASSUMED]`, `= 1` rounds up at **zero
cost** (carry-in). `[READ]` **The basis**: `[94]` p. 76 = `[87]` p. 49: at 0 dB and at -24 dB the **rest is 1/2 VDD**
and **only the amplitude** changes: **the rest does NOT move**.

**The probe that catches it** (a probe with **one** channel at attenuation `0h` passes even with a wrong re-centring,
since `0h` is `256/256`): **one silent channel, no phrase, attenuation `8h`: `snd` must be 2048, not 128.**

**Manufacturer invariants the bench must reproduce before its numbers count** (if not, **the bench is wrong** and no
number is taken):

1. `[READ]` `[94]` p. 46: **100 samples** of 4-bit `0000` move the centre by **about +250 mV** on `VDD = 5 V`; **50
   samples** at 3 bits do the same; `1000` moves it down.
2. `[READ]` `[87]` p. 199, the manufacturer's three sines (4-bit hex data, rest at `1/2 VDD`): **1.5 Vp-p**
   `0,0,0,3,3,3,7,F,7,F,4,C,4,C` then `4,0,9,C,8,1` repeated; **0.85 Vp-p** `0,0,0,B,B,B,7,F,7,F,4,C,0,0` then the same
   group repeated; **2.6 Vp-p** `0,0,0,0,7,F,7,F,7,F,4,C,0,0` then the same group repeated. `[COMPUTED]` The repeated
   group is **6 samples**: `8000/6 = 1333 Hz` at `fs = 8 kHz`, `667 Hz` at 4 kHz. **Run and CONFORMING**
   (`docs/07-sine-gate.md`): `[MEASURED]` **1221 against 1228.8** (`-0.6 %`), **688 against 696.3** (`-1.2 %`), **2164
   against 2129.9** (`+1.6 %`) on a declared **+-10 %**, period **exactly 6 samples**: the **independent confirmation
   of the step table against the printed data**, now a **re-check** to repeat when the core compiles.
3. `[READ]+[COMPUTED]` `[94]` p. 481: the same sine for the 6258 gives the bytes `(3 0)`, `(7 3)`, `(7 F)`, `(4 F)`,
   checking the nibble order **without guessing it**.
4. `[READ]` `[87]` p. 46 and `[94]` p. 420: the **stream is compatible** across variants, so a stream must sound
   identical on two variants: an invariant **across variants** needing no reference, valid for 5218, 6258, 6585 too.

**Invariant of the parametric design** `[CHOICE]`, holding **by construction** before any number is looked at: the
MSM5205 at `fs = 8 kHz` with `P5205_CAP_LAW = FIXED` and with `PROP` gives **identical traces cycle by cycle**, because
`[COMPUTED]` at 8 kHz the laws coincide (`125/8 = 15.625 µs` = `6 x 1/384 kHz`). If not, the bench or the tick is
wrong, and nothing else is measured.

---

## 4.10 Save state: built in from day one

### 4.10.1 Shape of the interface

`[CHOICE]` Same shape as the other chips of this family, because the host is the same:

| Port | Dir | Width | Note |
|---|---|---|---|
| `ss_addr` | in | `$clog2(SS_WORDS)` | word address; width **derived from the variant** |
| `ss_wdata` | in | 32 | datum to load |
| `ss_we` | in | 1 | write: **one `clk` cycle**, acts on the addressed word |
| `ss_rdata` | out | 32 | combinational read (`unique case` on `ss_addr`), registered by the host |

**THE WRITE SIDE HAS NO SHADOW REGISTER.** The form, with no alternative:

| Signal, **inside** the core | Dir | Width | What it is |
|---|---|---|---|
| `ss_di` | in | **32** | `ss_wdata`, **wires only**, no logic between shell and core |
| `ss_wsel` | in | `SS_WORDS` | **one-hot**, generated in the shell from `ss_addr` and `ss_we` |
| `ss_do` | out | `SSW_core` | the **flat** state vector, wires only |
| ~~`ss_ld`~~ | - | - | **does not exist**: the enable is `ss_wsel[word]` |

Every state register loads from a **FIXED SLICE of `ss_di`** (its position inside its word), enabled by
`ss_wsel[word]`; no field is split across words, so each register belongs to one word and the slice is constant. On
read the core exports `ss_do` **flat**, and **the only** `unique case (ss_addr)` lives **in the shell**, over
`{periphery, core}` (never an array read: that would create the RAM section 4.7 avoids). `[COMPUTED]` **Cost: ZERO
extra flip-flops**: one 2:1 mux per state bit, **already counted**, plus the read network; a shadow would cost **+75
flip-flops on the 5205**, which has **82** registers **in all** in the reference. **Writes happen with the machine
stopped** (`st == S0`, a clean pause, as the host uses it), so the mux is **off the critical cone**. Packing: fields
**from bit 0 upwards** in declaration order, **none split across two words** (a field that does not fit goes to the
next word, leftover bits zero). With `P_SS = 0` the ports stay (the host does not change), `ss_rdata` is constant zero
and the muxes do not exist: compiling both ways and subtracting measures the **cost** of the save state.
**Mandatory check**: `P_SS = 0` and `P_SS = 1` give **the same slack** (section 4.10.3).

### 4.10.2 THE SINGLE STATE INVENTORY - one only, field by field

The only inventory that holds, rebuilt **field by field**, not by difference from a total; its totals are **derived**
`localparam`s, never hand-written.

#### 4.10.2.1 The three rules that remove every judgement

1. **Two distinct numbers**: (a) the **flip-flop count** of the variant, for **area**, **including the synchronisers**;
   (b) the **save-state width**. Mixing them is what makes inventories diverge.
2. **EVERY flip-flop enters the save state, with ONE declared exception**: the **constants decoded from the frequency
   pins** (`T_END`, `T_FALL`, `T_CAP`, `T_OUT`, **7 x 4 = 28 bits**), a combinational function of `sel` re-registered
   at every `cen` that **rebuilds itself**. No other evaluation is made.
3. **`SSW` and `SS_WORDS` are DERIVED `localparam`s**: `SS_WORDS = ceil(SSW / 32)` on the **packed** width, `ss_addr`
   `$clog2(SS_WORDS)` wide; packing from bit 0 in the order of the tables below, no field split, leftover bits zero.
   **A register added later goes AT THE END, never in the middle**: the map never changes silently.

#### 4.10.2.2 Core - formula and values

```
  SSW_core = P_NCH * (12 + IXW + (P_D_REG ? P_STEP_W : 0) + 12) + W_ACC + 4 + CHW + 3
```

| Field | Bits | Per channel | What it is |
|---|---|---|---|
| `pred` | **12** | yes | predictor, straight binary, silence at 2048 |
| `idx` | `IXW` = **6** | yes | step index (49 entries) |
| `s_cur` | `P_STEP_W` = **11** | yes | the step in force, **holding `S`, not `D`** (`S = 4D`); exists because `P_D_REG = 1` |
| `pcm_r` | **12** | yes | output register |
| `acc` | `W_ACC` = **13** (12 on 6295 and 6585) | no | magnitude accumulator, **`abs(q)`**, not `2 abs(q)` |
| `lc_r` | **4** | no | the captured nibble, **holding the sign** in `lc_r[3]` |
| `ch_r` | `CHW` | no | only with `P_NCH > 1`: 2 bits on the 6295, **0** elsewhere |
| `st` | **4** | no | nine states, `S_IDLE..S_WR` |
| ~~`sgn`~~ | - | - | **DOES NOT EXIST**: the sign is `lc_r[3]`, used **only** in `S5` |

| Variant | `P_NCH` | `W_ACC` | `CHW` | **`SSW_core`** |
|---|---|---|---|---|
| MSM5205, MSM5218, MSM6258 | 1 | 13 | 0 | `1 x (12+6+11+12) + 13 + 4 + 0 + 3 =` **61** |
| MSM6585 | 1 | 12 | 0 | `41 + 12 + 4 + 0 + 3 =` **60** |
| MSM6295 | 4 | 12 | 2 | `4 x 41 + 12 + 4 + 2 + 3 =` **185** |

#### 4.10.2.3 Periphery, variant by variant

**MSM5205 - periphery 14 bits**: `t` 7, `vck` 1 (**a register**), `win_ok` 1, `irst` 1, `rst_pend` 1, `pin_d` 1, **reset
pin synchroniser 2**.

**MSM6585 - periphery 14 bits**: `t` 8, `vck` 1, `win_ok` 1, `irst` 1, `dis_pend` 1, **synchroniser 2**. (`t` becomes
9 bits with `P_CEN_MULT = 2`: `SSW` is derived and follows.)

**MSM5218 - periphery 75 bits**:

| Group | Fields | Bits |
|---|---|---|
| timing and reset | `t` 7, `vck` 1, `irst` 1, `rst_lat` 1, synchroniser 2 | **12** |
| serial PCM input | `sr_in` 12, `sick_sync` 2, `sick_d` 1, `sick_cnt` 4 | **19** |
| serial PCM output | `sr_out` 12, `sock_div` 1, `sock` 1, `sock_bit` 4, `scon` 1 | **19** |
| quantiser (`P_ENC_EN = 1`) | `dn` 13, `q_code` 4, `q_st` 3 | **20** |
| analysis with synthesis | `ana_syn` 1, `d_out_nib` 4 | **5** |

**MSM6258 - periphery by groups** (core fields are **not** counted here: `lc_r` and `pcm_r` belong to the core, and
counting them twice is what made inventories diverge):

| Group | Fields | Bits |
|---|---|---|
| **A - timing** | `fs_cnt` 10, `vck` 1, `mck` 1, `mck_half` 1, `nib_sel` 1, `mode` 2, `mck_phase_cnt` 3 | **19** |
| **B - bus** (`P6258_STATUS_MAP = 94`, so **without** the 2 status bits of the 1987 map) | synchronisers `cs_n`/`rd_n`/`wr_n` 6, `wr_q3`/`cs_q3` 2 (since 1.1; `wr_q3`/`rd_q3` before), `d_in_lat` 8, `d_out` 8, commands 3, `ptr` 5, `ac` synchroniser 2, `dc_lat` 1 | **35** |
| **C - serial paths** (`P_SER_EN = 1`) | `adsi_sr` 12, `sick` synchroniser plus edge 3, `pcm_in` 12, `daso_sr` 12, `sock_div` 4, `sock` 1, `sock_bit` 4 | **48** |
| **D - stand-alone** (`P6258_SA = 1`, `P6258_MEM = SRAM_ROM`) | `iram_addr` **208** (= 16 x 13), `cnt_hi` 13, **`cnt_lo` 8**, `sfr` 18, `sfr_cnt` 5, `fst` 8, `ca_lat` 3, `a_out` 19, synchronisers `stsp`/`pause`/`frst` 9, `pause_state` 1, `hz2_cnt` 12, `hz2` 1, `vds_cnt` 8, `vds_prev` 12, `vds_lag` 10, `mem_fsm` 2 | **337** |

`[COMPUTED]` Group D row by row: `208+13+8+18+5+8+3+19+9+1+12+1+8+12+10+2 =` **337**. **`cnt_lo` is here, as a
register**: the proof that the 21 bits are `13 + 8` and **not** a RAM word.

**MSM6295 - periphery 345 bits**:

| Group | Fields | Bits |
|---|---|---|
| **per channel (x4)** | `cur_addr` 18, `end_addr` 18, `byte_buf` 8, `nib_sel` 1, `att` 4, `busy` 1, `start_dly` 7 = **57** | **228** |
| turn, attenuator and mix | `mix_acc` 14, `att_acc` 14, `att_cnt` 4, `turn_ph` 2, `turn_ch` 2, `snd_out` 12 | **48** |
| timing | `smp_cnt` 8, `irst` 1 | **9** |
| ROM fetch | `slot_fsm` 4, `rom_lat_cnt` 3, `a_out` 18, `fetch_ch` 2 | **27** |
| voice table and commands | `tab_state` 3, `phrase_lat` 7, `seq_state` 1 | **11** |
| bus | synchronisers `cs_n`/`rd_n`/`wr_n` 6, `wr_q3`/`cs_q3` 2 (since 1.1; `wr_q3`/`rd_q3` before), `i_lat` 8, `d_out` 4, `reset_n` synchroniser 2 | **22** |

#### 4.10.2.4 THE TOTALS - `[COMPUTED]`, each the sum of the rows above

| Variant and configuration | Core | Periphery | **`SSW`** | **`SS_WORDS`** | `ss_addr` |
|---|---|---|---|---|---|
| **MSM5205** | 61 | 14 | **75** | **3** | 2 bits |
| **MSM6585** | 60 | 14 | **74** | **3** | 2 bits |
| **MSM5218** (`P_ENC_EN = 1`, `P_SER_EN = 1`) | 61 | 75 | **136** | **5** | 3 bits |
| **MSM6258 CPU**, `P_SER_EN = 0` | 61 | `19 + 35 = 54` | **115** | **4** | 2 bits |
| **MSM6258 CPU**, `P_SER_EN = 1` | 61 | `19 + 35 + 48 = 102` | **163** | **6** | 3 bits |
| **MSM6258 stand-alone** (`SRAM_ROM`, `P_SER_EN = 1`) | 61 | `102 + 337 = 439` | **500** | **26** | 5 bits |
| **MSM6295** | 185 | 345 | **530** | **17** | 5 bits |

**Implemented values.** The inventory that counts is the one in `rtl/rmOKIADPCM_ss.svh`; the public bench
prints its derived totals at every run (`make test` in `sim/`): MSM5205 **76** bits in **3** words, MSM6585
**75** in **3**, MSM5218 **133** in **5**, MSM6258 CPU version with the serial paths **165** in **6**, MSM6295
**561** in **21** (547 before 1.1: the 14 bits of `snd_mix` appended at the end). They differ by a few bits from the totals computed above: fields were added or widened at
implementation, and the 6295 is packed per channel without splitting a field across words.

**The 6258 stand-alone has its own packing rule**: the **internal RAM is exposed one word per word** (16 words, **13
bits used of 32**), so the save state **adds no multiplexer** to that memory. `[COMPUTED]` The remaining
`500 - 208 =` **292 bits** take **10** words: `16 + 10 =` **26**.

**Why these numbers**, all checkable: (a) `IXW = 6`, `P_STEP_W = 11`, `W_ACC = 13/12`, and **`s_cur` is included**;
(b) the captured nibble and the output register are **not counted twice** (`lc_r`, `pcm_r` are **core** fields);
(c) **no `sgn`**; (d) **only the 28 bits** of pin-decoded constants are excluded; (e) **synchronisers** and the 6295
turn state **are included**; (f) group D of the 6258 is rebuilt from scratch at **337**, the RAM being 208 bits
(16 x 13) and not 336; an earlier group-D subtotal written as 418 did not even match its own rows (389). Building **by
fields** also removes subtractions such as an earlier 6295 list's "-32 (already in the core)", where the core fields
were, in that list's form, 68 per channel, 31 global and 2 of scanning, 101 in all.

### 4.10.3 Where those bits end up, and why they cost neither M10K nor slack

`[COMPUTED]` A device ALM holds **4 registers**: in practice 2 per ALM when packed with their logic, up to 4 with light
logic.

| Variant | State bits `SSW` | ALM for the registers alone, between `bits/4` and `bits/2` |
|---|---|---|
| MSM5205 | **75** | **19 - 38** (the reference is at 58.8 in all; ALMs are the tolerant axis) |
| MSM6585 | **74** | 19 - 37 |
| MSM5218 | **136** | 34 - 68 |
| MSM6258 (CPU, `P_SER_EN = 0`) | **115** | 29 - 58 |
| MSM6258 (CPU, `P_SER_EN = 1`) | **163** | 41 - 82 |
| MSM6258 (stand-alone) | **500**, of which **208 in the internal RAM** | 292 bits in registers, **73 - 146**; the **208** in **ONE MLAB** (distributed memory, **not M10K**) instead of 52 - 104 ALM of registers |
| MSM6295 | **530** | 133 - 265 |

**Mind which number is read**: the column is the **save-state width**. `[COMPUTED]` The flip-flops are **`SSW` plus
the pin-decoded constants** (`T_END`, `T_FALL`, `T_CAP`, `T_OUT`, **7 bits each**, **28 bits** on 5205, 5218, 6585,
which have all four; fewer on 6258 and 6295, which decode fewer instants from the pins), **registered but not
saved**. MSM5205: **75 save-state bits, 103 flip-flops** (section 4.11).

**M10K**: only two groups are addressed memories, both with their countermeasure and mandatory attribute (section
4.7): (1) the **6258 internal RAM**, `16 x 13 = 208` bits, in **one MLAB**, fallback `ramstyle = "logic"`; (2) the **228
per-channel bits of the 6295**, **four explicit groups**, `ramstyle = "logic"` if they remain an array. The save state
**adds no memory** (it reads and writes existing registers) and **no flip-flops** (**no shadow register**, section
4.10.1, which would have been the largest memory of all, **530 bits** on the 6295).

**Slack**: a **2:1 multiplexer in front of each state register** and a combinational read network to `ss_rdata`.
`[CHOICE]` The write mux is off the critical path because **writes happen with the machine stopped** (`st == S0`); the
read network ends on an output port the host registers. **Check**: compile with `P_SS = 0` and `P_SS = 1`; **the slack
must not change**. If it does, the mux is on the critical path and must be moved (write enable constrained to
`st == S0`). The check is executable because `SS_WORDS` is defined for every variant.

---

## 4.11 Expected area count for the MSM5205, and what it is compared with

`[MEASURED]` The reference: **58.8 ALM**, 98 combinational ALUTs, **82 registers**, 0 M10K, 0 DSP; 52.8 for the core
and 6.0 for the timing generation. `[COMPUTED]` Ours, with this structure, the real widths and the measured table:

| Block | Registers | ALM estimate | Where the estimate comes from |
|---|---|---|---|
| Core: `pred` 12, `idx` 6, `s_cur` 11, `pcm_r` 12, `acc` 13, `lc_r` 4, `st` 3 | **61** | 24 - 28 | `[COMPUTED]` a **15**-bit adder in arithmetic mode is about **7.5** ALM; the 12-bit second-operand mux about 6 (two levels with `M_PIN`); registers pack into the same ALMs |
| **Step table, 49 entries x 11 bits = 539 bits** | 0 | **about 5.5** | `[COMPUTED]`, no longer a blind estimate: 49 entries on **6 bits** = **one 6-input ALUT per output bit**, **11 ALUTs at one level** |
| Offset table (8 x 5 bits) + 7-bit index adder + clamp at 0 and 48 | 0 | **about 5.5** | `[COMPUTED]` a few LUTs, a 7-bit adder (about 3 ALM), two compares |
| Timing: 7-bit counter, registered `vck`, compares with the capture and output constants, reset machine, **2-stage synchroniser** | **14** | 6 - 9 | the reference spends **6.0** on the same function `[MEASURED]` |
| **Constants decoded from the pins** (`T_END`, `T_FALL`, `T_CAP`, `T_OUT`, **7 x 4**) | **28** | 0 - 7 | **registered** so that `t` is compared against registers, not pins. **Not saved** (they recompute themselves): the only exception of section 4.10.2 |
| Save state (`P_SS = 1`) | **0** | 5 - 9 | 2:1 mux on **75** bits + read network on **3** words. **Zero flip-flops** (no shadow register) |
| **Total** | **103 flip-flops**, of which **75 in the save state** | **51 - 64** | |

> **THE TWO NUMBERS ARE NOT TO BE CONFUSED** (rule 1 of section 4.10.2): **103 flip-flops**, **75 bits of save state**.
> The reference has **82 registers** `[MEASURED]`, so on registers alone we are **21 above**: the 4 registered pin
> constants (28 bits) minus the packing difference. **Stated, not hidden, and not touched**: removing those 28
> flip-flops would compare `t` **against the pins**, one more combinational cone per compare, a trade **against** the
> primary constraint, hence forbidden.

`[COMPUTED]` The step machine in full: `5.5 + 5.5 =` **about 11 ALM**. **Honest reading**: the estimate is **below** the
reference (58.8 ALM), but **that does not decide**: ALMs are **tolerant** and the number is **declared**, not chased.
If the real total came out above 58.8, the answer is **to do nothing**: **slack and M10K are never traded to shave
cells**. What **cannot happen** is exceeding M10K or slack, and this structure holds them **by construction**.

---

## 4.12 The Quartus measurement project

### 4.12.1 How many projects, and which

`[CHOICE]` One sub-tree per project in `quartus/`, with **no** shared working folder: one per variant, plus a second
project for the MSM5205.

| Folder | Top | What it is for |
|---|---|---|
| `quartus/m5205/` | `m5205` | **boundary equal to the reference**: `sel` tied to a constant, one output unconnected. Its number is the one compared with the 58.8 |
| `quartus/m5205full/` | `m5205full` | every real pin as a port: the number of the **chip**, not of the comparison |
| `quartus/m5218/` | `m5218` | MSM5218 |
| `quartus/m6258/` | `m6258` | MSM6258 stand-alone (`P6258_SA = 1`, `P6258_MEM = SRAM_ROM`): the whole chip, declared beside the ALMs |
| `quartus/m6258cpu/` | `m6258cpu` | MSM6258 CPU version (`P6258_SA = 0`, the default): the configuration the X68000 needs |
| `quartus/m6295/` | `m6295` | MSM6295 |
| `quartus/m6585/` | `m6585` | MSM6585 |

### 4.12.2 The measurement wrapper

`[CHOICE]` Every port of the module **registered** inside the wrapper, inputs and outputs, and nothing else. Three
purposes: the fitter does not prune module logic because a port goes to a virtual pin; the measured paths are
register to register, as in the real host; the per-entity report gives a clean row for our module.

The equal-boundary wrapper `quartus/m5205/m5205.sv` has the ports `clk`, `cen`, `rst`, `din[3:0]`, `mode4b` in and
`snd[11:0]`, `vck` out; it registers `cen`, `rst`, `mode4b`, `din` before the chip and `snd`, `vck` after it, and
instantiates `rmMSM5205` with `P_SS = 1`, `P_VER_TAPS = 0`, `P_TBL_SRC = TBL_MEAS` and: `sel = 2'b10` (`S1 = H`,
`S2 = L`, /48, 8 kHz, **CONSTANT** as in the reference's parent); `res_pin = 1'b0` (the host uses `rst`);
`snd_sample` unconnected (in the reference one output is unconnected and so pruned); save-state inputs tied to zero
and `ss_rdata` unconnected. The other wrappers follow the same rule with all the variant's ports.

> **A line to fix in the project, not to remember**: which output the reference's parent leaves unconnected. Here
> `snd_sample` is assumed; it is to be checked on the instantiation in the host core that embeds the chip (ports are
> read **from the instantiation**, never from a synthesis tool) and written in a comment of the `.qsf`, because it
> changes the number. **A declared open pointer that whoever writes the chip CANNOT close**: that host core is **not
> in this repository**. It is the only item of this section needing an external file, and it **blocks no RTL line**,
> only the comparison with the **58.8 ALM**, on the tolerant axis. Until closed, every ALM number is reported
> **declaring which output was left unconnected**.

### 4.12.3 How the per-entity number is read from the fitter report

The report is `output_files/<project>.fit.rpt`; the section **`Fitter Resource Utilization by Entity`** ends at the
line starting with `Note: For table entries`. Rows are semicolon-delimited: removing the leading semicolon and splitting
on semicolons gives the columns in **this order** `[MEASURED]` (Quartus 17.0 Lite report format, checked on real
reports of this family of projects):

| Index | Column | What it is for |
|---|---|---|
| 0 | entity / instance name (hierarchy shown by leading vertical bars) | identifying our module |
| 1 | **ALM needed** | **the area number**, compared with the 58.8 |
| 5 | ALM as memory | a number here is distributed memory (MLAB): **fine**, not M10K |
| 6 | combinational ALUT | against the 98 of the reference |
| 7 | dedicated registers | against the 82 of the reference |
| 10 | **M10K** | **must be 0**, on every row, not only the total |
| 11 | **DSP** | **must be 0** |

Extraction, one line, no new scripts: `grep -A 40 "Fitter Resource Utilization by Entity" output_files/m5205.fit.rpt`.
The two primary constraints are read by eye on the same table: M10K and DSP columns hold `0` (or `--`) **on every
row**. The slack is read from `output_files/<project>.sta.summary`, which gives per corner the type (`Setup`, `Hold`,
`Recovery`, `Removal`) and the `Slack`: **the worst over all corners counts**, which is why the `.qsf` turns on
multi-corner analysis and declares both temperature extremes (`-40` and `100`). For the slack of paths **internal** to
an entity (useful when the wrapper adds paths of its own) a static-timing command filtering that instance's registers
is run for every available operating condition and the worst is reported; the number that counts for the constraint
remains **that of the whole project**, which decides whether the chip closes at 96 MHz.

### 4.12.4 The order in which measurements are made

`[CHOICE]`, project rule: **the periphery is measured first.** The periphery (dividers, `VCK`, the three reset
machines, bus and commands of 6258 and 6295, address chain, internal RAM, phrase table, attenuator, mix) **does not
depend on the step table**, and both primary constraints are decided there: if it is not already at **M10K = 0** and
**slack >= 0 above the reference**, the partitioning changes **at once**, not after writing the decoder. The step
table being known (section 4.6.1), the core is written in parallel with the micro-steps of section 4.8.2: the
rule is an order of **measurement**, not a constraint on writing.

---

## 4.13 What this section does NOT contain (so that nobody looks for it here)

- The **values** of the step table and of `M(Ln)` **are here** (section 4.6.1): 49 values, 8 offsets, the clamp at both
  ends, the widths, with the provenance tag for the source. Only the step index at reset **on silicon** stays
  `[UNKNOWN]` (section 4.6.2), with `P_RST_IDX = 0` as declared default and the argument for why it is harmless.
- The **decision rule of the quantiser** (5218, 6258): `[UNKNOWN]`, and for the 5218 **no reference exists**, printed or
  black-box. It is written declaring `P_Q_RULE`, `P_Q_SAT`, `P_Q_ZERO` as assumptions; **the encoder is verified for
  internal coherence (round trip), not for gap**.
- The **6258 DRAM memory-cycle machine**: `P6258_MEM = DRAM` is **DECLARED NOT WRITTEN**, outside the first delivery,
  rejected by an **elaboration guard** (section 4.7.1); the figures are printed, the instants are not, and inventing
  them is forbidden. **It blocks nothing**: default `NONE`, `P6258_SA = 0`.
- The 6585 **low-pass filter**: outside the boundary, `P6585_LPF = OFF`.
- The **analogue stages** (6258 ADC, DAC, oscillator): outside the boundary by nature.
- The 6258 **numbered pinout**: not read; the RTL does not need it, only whoever designs a board.
