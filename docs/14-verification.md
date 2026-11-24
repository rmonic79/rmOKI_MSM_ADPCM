# 14 - Verification specification: how the chip is shown to be right

> Section 5 of the chip specification, self-contained: the whole bench is here, with no PDF and no reference model to
> open; every number carries its source page (PDF page from 1; printed page = PDF page minus 5 in both volumes).
> `[87]` = *1987 OKI Voice Synthesis LSI Data Book* (214 pages) · `[94]` = *1994 OKI Voice Synthesis ICs* (1123 pages)
> · `FEDL6585-03` = MSM6585 datasheet, 2004 (not in the repository; their values are). Tags: [READ] printed, with page
> · [COMPUTED] with its formula · [ASSUMED] ours, declared · [MEASURED] at the pins · [UNKNOWN] not known, always with
> the parametric form used by the RTL · [INTERPRETATION] our reading of a printed line, with proof.
>
> **Public repository.** Only the autonomous bench `sim/tb_t1.cpp` + `sim/rm_t1.sv` ships (target T1, no reference
> model): `make test` in `sim/` runs **22 checks** - gates G1, G2, G3, G4, G12, G13a-c, G15, G19a/b, invariants I1, I5,
> I8a/b, counts A6H/A6L, A6b, A7, A16, and T5a/T5b (5.9). Everything compared against a black-box reference (gate runs
> 5.3, step-table extraction 5.7, gap runs 5.5, 6295 benches 5.3.5-5.3.6) was **measured during development**: results
> are reported, but **those benches and the references are not part of the public repository**. A reference is named by
> the variant it models (the 5205, 6258, 6295 reference); for the 6295 a further reference, observed through a recorded program and not at the pins, served only for a
> recorded command sequence and its restart policy. Only the port lists of the references were read, never their code.

---

## 5.0 The seven bench rules (every run, every variant)

| # | Rule | Why |
|---|---|---|
| R1 | **A probe that does not run is neither PASS nor FAIL.** Each probe declares `expected` and `taken` points; if they differ it prints `INCOMPLETE` and gives no verdict. | A 6295 gate run once printed `H2`/`H3 DIVERGENT` while its own line said 165/165 (voice) and 133/165 (busy) phases missing. The corrected bench prints `NOT MEASURABLE`, which is not a PASS: those probes remain to be run (5.3.2). |
| R2 | **Validity invariants first.** If one of section 5.1 fails, the run prints `BENCH NOT VALID` and no other number, not even good-looking ones. | A wrong bench is worse than none: it sends you chasing ghosts. |
| R3 | **No fuzzing.** Deterministic, listed stimuli; coverage is exhaustive over a declared space. | A random pass proves nothing; a random fail cannot be reproduced. |
| R4 | **One new log per run**, never reused, tagged `<target>_b<8>_r<8>_o<8>_<yyyymmdd-HHMMSS>.log`: md5 of the bench sources, of the `rtl/` files, of the reference files (absent without a reference). | Without `r` nobody knows which RTL a number refers to. |
| R5 | **Durations in seconds.** Every target declares its cycles and time (5.6); the suite stays under 60 s in nine independent parts `T0`...`T8`, two of them split by table index; computed total 57.1 s. | Short runs, once, and good. |
| R6 | **The reference compiles silently**: only the count of messages from its files is printed (expected 0), the build log is not read, and no `-Wall` while its files are compiled (style warnings escape the `lint_off` waiver). | It already cost two exposures (7 headers with internal signal names, 2 synthesis notes with the size of two internal tables); those files were deleted unread. |
| R7 | **Reference ports are read from the instantiation in the host core that embeds the chip**, never asked of a synthesis tool: synthesis, netlist and elaboration are not pins. | As R6: a VHDL synthesis exposed more than was needed. |

**Boundary of the measurement.** The area ceiling of the 5205 reference, **58.8 ALM** (Cyclone V 5CSEBA6U23I7,
*Fitter Resource Utilization by Entity*: 52.8 decoder + 6.0 timing, 0 M10K, 0 DSP), is measured with the sampling-clock
generator in the parent (8-bit counter, enable at count 249) reaching the module as one enable, the divider select
constant, and one output unconnected and pruned. Hence our module takes the enable from outside and has no clock
generator; area and timing are always measured with `P_VER_TAPS = 0` and only the pins the context uses connected; the
bench may hold that enable high on every cycle (I5), which brings the suite from minutes to seconds.

**One 12-bit output, no `dac10` port**: `snd[11:0]`, natural binary, silence at 2048, on all five variants; a real 10-bit
DAC (5205, 5218, 6258) takes `snd[11:2]` in the host, since gap 0 compares 12 bits (5.5) (arbitration item C11).

---

## 5.1 Bench validity invariants - they hold by construction

No reference and no step table needed. Printed before anything else; if one fails, `BENCH NOT VALID` (R2). The public
T1 bench runs I1, I5 and I8 (I8a on the 5205, I8b on the 6295).

| # | Invariant | Probe | Expected |
|---|---|---|---|
| I1 | Repeatability: the same stimulus gives identical traces on all pins | FNV-1a fingerprint of all outputs on every cycle, two runs | equal |
| I2 | Forward causality: a stimulus switch placed beyond the end of the run changes nothing | two runs, fingerprint | equal |
| I3 | Backward causality: a switch at cycle 0 equals a run with the stimulus fixed at the new value | two runs, fingerprint | equal |
| I4 | Self-test of every measurement routine (period, edge-to-edge delay, per-sample value and difference, peak-to-peak) on a synthetic trace known in closed form | trace with known `P`, `D`, `A` | exactly `P`, `D`, `A` |
| I5 | Identity over `cen`: the per-sample sequence is the same with the enable high 1 cycle in 250 or on every cycle | same nibbles, two cadences | identical |
| I6 | Zero-cost taps: the same per-sample sequence with `P_VER_TAPS = 1` and `0`, and with `0` the tap bundle does not exist in the per-entity fitter map | two compilations + fitter map | identical; extra cells only in the bundle |
| I7 | Variant off = variant absent: with the same stream, cadence and core parameters the cores of any two variants give the same samples, and variant X contains no entity of variant Y | core run per variant + fitter map | identical; no foreign entity |
| I8 | Neutral save state: save at any sample, reload into a fresh instance, continue: the same tail as the uninterrupted run. The 28 bits of constants decoded from the frequency pins are not saved but recomputed, so run B must have the same pins as run A | run A; run B = save at `k`, reload, continue | identical tails |
| I9 | Structural resources: the per-entity fitter map gives `M10K = 0` and `DSP = 0` | fitter report | otherwise `PRIMARY CONSTRAINT BROKEN` and no area numbers |
| I10 | The save state costs no timing: the same slack with it off and on | two compilations | same slack, otherwise the save-state write sits in the critical cone |

**I5 is also a gate on the reference**: the every-cycle enable is valid for the gap only if the reference passes I5 as
a black box; otherwise that target's gap runs at the slow cadence and its budget is multiplied by 250. **I8 is not an
extra**: the save state exists from day one and its chain is the primary probe of 5.6 and 5.7, verified on every run.

---

## 5.2 Green invariants - the gates that need no reference

Facts of the manufacturer, valid against the data book and therefore also for the variants with no reference: the only
way to show that the core is right without black boxes.

### 5.2.1 Units and conversions, once and for all

| Quantity | Value | Tag |
|---|---|---|
| Supply of the manufacturer's figures | `VDD = 5 V` | [READ] `[94]` p. 46: rest line labelled `1/2 VDD (2.5V)` |
| 1 unit of the 12-bit predictor, 1 LSB of a 12-bit DAC | `5 / 4096 = 1.2207 mV` | [COMPUTED] |
| 1 LSB of a 10-bit DAC | `5 / 1024 = 4.8828 mV` | [COMPUTED] |
| Centre of the scale (silence) | **2048** on 12 bits = `1/2 VDD = 2.5 V` | [COMPUTED] from `[94]` p. 46 + unsigned 12-bit predictor |
| Predictor | **12 bits unsigned**, silence at mid-scale, on all five variants, **not a parameter** | [READ] on the 5205 only: `[87]` p. 30 (*"when all 12 PCM bits become '1' ... MSM5205 returns to 'all bits zero'"*), corollary `[87]` p. 11. [COMPUTED] on 5218 and 6258: Note 1 of `[94]` p. 437 and Fig. 8 of `[87]` p. 176 (*"The 12-bit output is in regular straight binary code"*) describe the serial output to the external DAC, not the predictor; on the 6258 the width follows from *"the block is identical to the MSM5218"* (`[87]` p. 115). [COMPUTED] on 6295 and 6585: the 12 printed bits are the DAC and its bus (arbitration items C7, D5) |
| Module output | `snd[11:0]`, 12 bits, natural binary, silence at 2048, every variant | as the predictor; the host takes `snd[11:2]` for a 10-bit DAC (5.0) |
| 6295 chain | **recentred**: `x = pred - 2048` (12-bit signed), signed attenuation and accumulation on 14 bits, limiting to `+2047 / -2048` before the return, `snd = mix_clip + 2048` | [READ] `[94]` p. 76 = `[87]` p. 49: at 0 dB and at -24 dB the rest is `1/2 VDD`, only the amplitude changes. [COMPUTED] without recentring, code `8h` puts silence at `2048 x 16 / 256 = 128`; the two conversions are an inversion of bit 11 (`x = {~pred[11], pred[10:0]}`, `snd = {~mix_clip[11], mix_clip[10:0]}`), zero cells; four channels give `[-8192, +8188]`, exactly 14-bit signed. Gate G19 |

### 5.2.2 The core law, written out

```
dn      = Xn - Xcap(n-1)                      [READ] [87] p.9   (the subtrahend is the RECONSTRUCTED value, not the sample)
Ln      = dn / Dn                             [READ] [87] p.9   (with the CURRENT step: "at the present point of time")
qn      = (Ln + 1/2) * Dn                     [READ] [87] p.9
        = (-1 x B3)(4*Dn*B2 + 2*Dn*B1 + Dn*B0 + (1/2)*Dn)    <- printed like this  [READ] [87] p.11
Xcap(n) = Xcap(n-1) + qn                      [READ] [87] p.9 and p.11
D(n+1)  = Dn * M(Ln)                          [READ] [87] p.10 and p.11, "(where M(Ln) is the Ln function format)"
Ln      = {B3, B2, B1, B0}                    [READ] [87] p.10
          B3 = polarity of dn
          B2 = presence of a 4*Dn digit   (MSB)
          B1 = presence of 2*Dn           (2SB)
          B0 = presence of Dn             (LSB)
The half step (1/2)*Dn is ALWAYS added        [READ] [87] p.11 Note: "linear equalization for changed polarity"
```

**[INTERPRETATION, with proof]** `(-1 x B3)` is read `(-1)^B3`: taken literally, `B3 = 0` would give `qn = 0` and a
predictor that never rises. The sign reading is proven on two other manufacturer pages: `[94]` p. 46 (a run of `0000`
raises the centre, `1000` lowers it) and `[87]` p. 139 / `[94]` p. 467 (*"Sign bit = 1: waveform descending; 0:
ascending"*). The RTL implements `(-1)^B3` citing these pages, not general ADPCM knowledge, which is forbidden here.

**`M(Ln)` and the table are [MEASURED], no longer [UNKNOWN]**: the manufacturer prints only the symbol, but the values
were extracted at the pins of two independent references (5.7.5): **49 step values** and an index jump
**`-1 -1 -1 -1 +2 +4 +6 +8`** for magnitude `B2B1B0 = 0..7`, independent of the sign, held at 0 and at 48. The
parametric form of 5.8 stays, with the measured values as release defaults.

| Bench rule | Content |
|---|---|
| Trap 1: the table holds `S = 4D` | `D` does not exist as a signal; an intermediate `D` gets **45 steps out of 49** wrong ([COMPUTED] only `16, 28, 408, 1060` are multiples of 4; with `S = 17` the `D` form gives `q = 18`, the measured law **19**) |
| Trap 2: each term is truncated on its own | `q = B2*S + B1*(S>>1) + B0*(S>>2) + (S>>3)`, sign from `B3`; [MEASURED] the per-term form reproduces 49 steps out of 49, the whole single-truncation family at most 32 (5.7.5) |
| How the RTL realises it | nine sequencer states per sample (`docs/10` section 8.1): `S_A1` the half step (`S>>3`); `S_A2`-`S_A4` the terms `S>>2`, `S>>1`, `S` (each added only if its bit is 1, never skipping the clock); `S5` sum into the predictor (the accumulator holds `\|q\|`, not `2\|q\|`); `S6` index update on a dedicated 7-bit adder; `S7` next step read from the table at the index register. The bench does not measure them but counts them (7 clocks per sample and per channel) in the budgets of 5.6 and in the 6295 turn (5.4.1) |

### 5.2.3 The green gates, one by one

| # | Gate | Probe and expected value | Source | Applies to |
|---|---|---|---|---|
| **G1** | 5 mV invariant, 4 bits | From reset, `0000` repeated. Printed: about 5 mV every 2 samples, about +250 mV in 100. [COMPUTED] `250 / 1.2207 = 204.8 u` in 100 = **2 u per sample** = half step (`B2=B1=B0=0`), hence **Dmin = 4 u**. Expected: **+2 u per sample, +200 u in 100 = 244.1 mV**; accepted `[4.5 ; 5.5) mV` every 2 samples (the text says "about"). | [READ] `[94]` p. 46 (5205), identical `[94]` p. 429 (5218), shorter `[87]` p. 193: *"Since an offset of about 5 mV can be obtained for respection 2 samples of data, it is recommended that about 100 samples of data be entered to shift the waveform center about 250 mV."* | all |
| **G2** | 5 mV invariant at 3 bits, ratio 2:1 | At 3 bits the all-zero code moves the centre about 5 mV on every sample (50 samples for 250 mV). [COMPUTED] 2.5 against 5.0 mV per sample -> **Dmin(3 bit) = 2 x Dmin(4 bit) = 8 u**: the 3-bit mode is a **per-mode scaling**, not the 4-bit mode with one bit masked (that would give the same shift, not double). The comparison is between minima (`[87]` p. 9: *"Dn is enlarged when the differential dn is large, and reduced when dn is small"*). Run with **`P_MODE = M3`**, the value of the enum `{M4, M3, M_PIN}` that exists only for this gate (arbitration item B9; hardware uses `M_PIN` on 5205/5218/6258, `M4` on 6295/6585). Expected by construction with `S[0] = 16`: `q = S>>3 = 2` at 4 bits, `q = S>>2 = 4` at 3 bits (`base = -1`), ratio exactly 2, with map `HIGH` (`{B3,B2,B1,0}`, 5205/5218) and `LOW` (`{B2,B1,B0}`, 6258). [MEASURED] no reference has the `4B/3B` input (5.3.1, 5.3.3): this gate is the only proof of the 3-bit mode. | [READ] `[94]` p. 46 and p. 429, two independent pages | 5205, 5218, 6258 |
| **G3** | Sign direction | `0000` repeated raises the centre, `1000` lowers it: **+2 u** and **-2 u** per sample over 100 samples each. | [READ] `[94]` p. 46 ((A) raises, (B) lowers), `[87]` p. 139 / `[94]` p. 467 | all |
| **G4** | Modulo-4096 wrap of the MSM5205 | No protection: past full scale the output wraps. Ramp of `0111` beyond 4095: at the crossing the difference taken mod 4096 is a normal `qn`, one jump of `qn - 4096`, no saturation. Parameter `P_OVF` (5.8.2 n. 5, arbitration item C8): `WRAP` on the 5205 [READ]. [MEASURED] the 5205 and 6258 references saturate (`+2047/-2048`, `7FF/800`): not a source here, and gap runs stay away from the extremes (5.5). Downward test with `1111`: not declared, recorded without verdict. | [READ] `[87]` p. 30: *"...any further exceeding analog input would cause a data overflow which is catched and re-routed as the MSB in case of MSM5218. MSM5205 returns to 'all bits zero' when a data overflow sets in."* `[94]` p. 45: *"the D/A output will wrap around: from the most positive rail (+5V) to the most negative rail (0.0V)"*; `[87]` p. 29: *"wrap around: +5 -> 0.0 -> +5"* | 5205 only |
| **G5** | Overflow protection of the other variants: declared, mechanism [UNKNOWN] | A ban, not a pass/fail gate: the manufacturer's mechanism is never described as "saturation", a word the volumes never use. Behaviour at the extremes is printed without verdict; the mechanism is a parameter (5.8). | [READ] `[94]` p. 430 (5218): *"is equipped with an overflow protection unit"*; *saturate, saturation, clip, limit* appear nowhere in its 19 pages. `[87]` p. 115 (6258): *"...identical to the popular OKI MSM5218, that is, the bit overflow protection is included."* `[94]` p. 54 (6585): *"Overflow preventing circuit: Included"*. 6295: nothing in the 28 pages of its chapter, both editions (`[94]` p. 64-79, `[87]` p. 41-51). The only mechanism sentence, *"catched and re-routed as the MSB"* (`[87]` p. 30), does not describe a saturation. | 5218, 6258, 6585 declared; 6295 silent |
| **G6** | Dividers and frequency-pin map | **5205** [READ] `[87]` p. 29 Fig. 1, `[94]` p. 45 Fig. 1: `S1,S2 = L,L` 4 kHz (`fosc/96`) · `L,H` 6 kHz (`/64`) · `H,L` 8 kHz (`/48`) · `H,H` prohibited; `fosc = 384 kHz` (p. 45 Note *1 also admits 768 kHz -> 8/12/16 kHz). **6585** [READ] `[94]` p. 59: `L,L` 4 · `H,L` 8 · `L,H` 16 · `H,H` 32 kHz, `fosc = 640 kHz`, [COMPUTED] dividers 160/80/40/20 (not printed). **Trap: the mixed combinations are swapped between 5205 and 6585**, so the pin decode is not shared. **6258** [READ] `fs = fosc/1024, /768, /512` for `SAM1,SAM2 = L,L / H,L / L,H`, `H,H` prohibited, `fosc = 4 ~ 8 MHz`, typical fs 4.0/5.3/8.0 kHz. **6295** [READ] `[94]` p. 78: `1 sample = 33 x n` clocks, `n = 4` (`SS = H`) or 5 (`SS = L`); [COMPUTED] at 1.056 MHz exactly 8000.0 and 6400.0 Hz, at 4.224 MHz 32000 and 25600. Probe: sampling period in cycles for every combination; the prohibited case is declared (the 5205 reference stops the clock with `11`). | as in the cell | each its own |
| **G7** | Timing of the MSM5205 | Nibble captured **15.6 us after the falling edge** of the sampling clock; output changes **5.2 us after a falling edge**; latency 1 period; data window from rising to rising edge. [COMPUTED] `15.625 us = 6 x 1/384 kHz`, `5.208 us = 2 x 1/384 kHz`: the output change **precedes the capture by 4 oscillator periods**. Probe: stimulus switched in steps of one oscillator period; the last instant still ending in the previous sample, and the first departure from the fixed-stimulus run. | [READ] `[87]` p. 30 Fig. 4 = `[94]` p. 48 Fig. 7. [MEASURED] on the image: rising edges at x = 1088, 1215, 1351 px, falling at 1154, 1282, 1418 (period 133 px); data window x = 1080 to 1222 (rise to rise); the `15.6 usec` ticks at x = 1147 (falling edge) and 1178 (capture arrow). Not to scale; sampling frequency not stated. | 5205 |
| **G8** | Reset of the MSM5205 | Pin high **more than 2 sampling periods**; internal reset released at the **first** falling edge after the pin falls, re-asserted at the **second** falling edge after it rises. [COMPUTED] first capture between `T+6` and `2T+6` oscillator periods after release. Probe: release at every phase (one per oscillator period), widths always `>= 4` periods; below threshold not tested (out of spec). | [READ] `[87]` p. 30 Fig. 4 (*"At least twice TO"*), `[94]` p. 428 Figure 6 | 5205 |
| **G9** | Timing grid of the MSM5218, different from the 5205 | Multiples of `T = 1/384 kHz = 2.604 us` from the **rising** edge: reset latch **3 T** (`7.8 usec (3 x 1/384 kHz)`) · conversion command falling **5 T** (`13 usec`) · input serial clock train **10 T** (`26 usec`) · ADPCM capture **19 T** (`49.5 usec`) · output ADPCM valid **22 T** (`57.3 usec`) · analog output update **5 T** (`13 usec`); [COMPUTED] 7.8125 / 13.02 / 26.04 / 49.479 / 57.292 us, all agree. Serial clock **192 kHz** (one pulse per `2 T`); 12 pulses = `24 T` = 62.5 us = half a period at 8 kHz. Latency 1 period in synthesis, 2 in analysis with simultaneous synthesis. | [READ] `[94]` p. 426 = `[87]` p. 38 Figure 3, identical in both editions; `[94]` p. 431 Figure 11 (*"Data latched into 5218 approx. 49.5usec"*, *"Approx 57.3usec"*, 125 usec between edges). Notes under Figure 3: *"Up to 12 bits of PCM data may be strobed into the device by SICK. If more than 12 SICK pulses occur in a given VCK cycle, only the last 12 are regarded as valid. The cycle of SICK pulses must be completed before the next SCON- pulse."* and *"Analysis begins on the H to L transition of internal reset."* | 5218 |
| **G10** | Reset of the MSM5218: a different machine | Minimum width 1 sampling period; the pin is sampled only by a periodic latch **3 T after every rising edge**; analysis restarts on the H->L edge of the internal reset. Probe: the pin's falling edge at every phase of the period; the effect always falls on the next latch. [UNKNOWN] re-assertion after the pin rises (it never rises in Figure 7). | [READ] `[94]` p. 424 (*"at least one VCK time"*), p. 426 Note 1, p. 428 Figure 7 (`125 usec`, `7.8 usec (3 x 1/384 kHz)`); p. 428 prints Figure 6 (5205) above Figure 7 (5218), and the rules differ | 5218 |
| **G11** | Timing of the MSM6585: capture on the rising edge, proportional | Capture **`tVCK/8` after the rising edge**; latency 1 period; reset `>= 2` periods, synchronised; `tS` max 3 us (from the rising edge to valid data: a maximum delay, not a backward setup); `tH` min `tVCK/2`; oscillator duty 40/50/60 %. Periods: 250 / 125 / 62.5 / 31.25 us at 4 / 8 / 16 / 32 kHz. [COMPUTED] at 32 kHz `tVCK/8 = 3.9 us`: the 3 us fit with about 0.9 us margin, so the figure is tuned on the highest frequency. | [READ] `[94]` p. 57 (timing chart, AC characteristics); p. 54 (*"D3 to D0 input timing"*: arrows on rising edges for the 6585, falling for the 5205; *"When the MSM5205 and data are commonly used, note that the D3 to D0 selection timings of the MSM6585 and MSM5205 are different."*); p. 61: `RES` `MIN250usec` = [COMPUTED] 2 x 125 us; one whole period from reset release to the first capture, two capture arrows after reset rises again | 6585 |
| **G12** | Nibble order within a byte | **6258**: `D0-D3` = sample n, `D4-D7` = sample n+1. **6295**: `D4-D7` first, and an even number of samples per phrase. Probe: bytes `0x30, 0x73, 0x7F, 0x4F` must be consumed as `0, 3, 3, 7, F, 7, F, 4`. | [READ] `[94]` p. 467 Table 2; p. 74 (*"Data arrangement proceeds from higher rank bits (D4~D7) to lower rank bits (D0~D3). ... always store an even number of samples."*). Independent proof [READ]+[COMPUTED] p. 481: the sine packed for the 6258 gives `0x30, 0x73, 0x7F, 0x4F`, *"must be nibble swapped for the 6258"* | 6258, 6295 |
| **G13** | The three manufacturer sines: the only quantitative check on the whole table | 4-bit sequences, rest at `1/2 VDD`: **1.5 Vp-p** = `0,0,0,3,3,3,7,F,7,F,4,C,4,C` then `4,0,9,C,8,1` repeated · **0.85 Vp-p** = `0,0,0,B,B,B,7,F,7,F,4,C,0,0` then the same · **2.6 Vp-p** = `0,0,0,0,7,F,7,F,7,F,4,C,0,0` then the same. [COMPUTED] 6-sample group (1333 Hz at 8 kHz, 667 Hz at 4 kHz); amplitudes **1228.8 / 696.3 / 2129.9 u**. Probe: peak-to-peak in regime and 6-sample periodicity, tolerance +-10 % (two-digit values). 2129.9 u p-p leaves the gap band (5.5): a green-gate run, not a gap run. **PASSED** (`docs/07-sine-gate.md`, a [COMPUTED] on the integer model): **1221 (-0.6 %), 688 (-1.2 %), 2164 (+1.6 %)**, sample `n` = sample `n+6` bit for bit, inside the tolerance by a factor six. Conditions: group x 40, first 10 groups discarded, index 0 and predictor 2048 at reset, wrap mod 4096, the 5.7.5 table per term. Kept as a re-check in T1 (240 samples per sine; G13a-c in the public bench). It does not prove the single 49 values (three constraints on 49 numbers), the 3-bit mode, nor the index at reset (the sequences bring the index to the minimum in a few samples). | [READ] `[87]` p. 199 Q6/A6 (*"What is the best way to form a sinewave with MSM5205? - By input of the following data values. ... The data used is 4-bit data (in hexadecimal notation)"*, figures 36-38). `[94]` p. 481 prints a shorter preamble for the first (`0,3,3,7,F,7,F,4,C,4,C`), same repeated group | all (by G15) |
| **G14** | Number of table entries: 49 | [MEASURED] **49** (5.7.5), identical on two references. The probe was declared before the run with the expected interval `[2, 32]` (from the five pointer bits of the 6258 command); the measurement came out of it, and the measurement decides. Reconciliation: five bits choose the **starting state** among 32, not the table length [INTERPRETATION], resting on the [ASSUMED] identity of "initial pointer" and "step index". RTL: indices 32..48 unreachable by the 6258 command; initial index `{1'b0, ptr[4:0]}`, no clamp (`ptr <= 31 < 49`). Any count other than 49 is declared, not accepted. | [READ] `[94]` p. 479 (*"'L' level should be entered for initial pointers P0 through P4. If 'H' level is entered, the amplitude of the waveform for reproduction will be changed."*). 49 appears on none of the 1337 pages (only inside `49.5 usec`): it is ours, measured | all |
| **G15** | Stream compatibility across variants | The same stream, bits per sample and initial state give the same samples on different variants (= I7). [COMPUTED] the pages say the **data** are compatible, not the circuits: the deduction under the whole parametric design, marked as a deduction. | [READ] `[87]` p. 46 (6295 data *"compatible with the data which is analyzed by MSM5218 or MSM6258"*) · `[94]` p. 420 (5218 data with the MSM5205RS) · `[94]` p. 57 (*"When the MSM5205 and data are commonly used ..."*, the only printed link of the 6585) · `[87]` p. 115 (6258 *"block is identical"*) | all |
| **G16** | 6295 attenuator, 9 levels | `I3..I0`: `0000` 0 dB · `0001` -3.2 · `0010` -6.0 · `0011` -9.2 · `0100` -12.0 · `0101` -14.5 · `0110` -18.0 · `0111` -20.5 · `1000` -24.0 dB. [COMPUTED] non-uniform steps (3.2/2.8/3.2/2.8/2.5/3.5/2.5/3.5 dB; the text says *"steps of about -3 dB"*). 0 dB: max VDD p-p; -24 dB: max 1/16 VDD p-p; rest `1/2 VDD`; `10^(-24/20) = 0.0631` against 1/16 = 0.0625, consistent. [UNKNOWN] linear coefficients and codes `1001`-`1111` -> T6 (5.6). | [READ] `[94]` p. 72 / `[87]` p. 45 ("9 levels" in 1994, "8 levels" in 1987: the same table with and without 0 dB) | 6295 |
| **G17** | 6295 commands, addresses, timing | **Start, 2 bytes**: `I7 = 1` + phrase 1..127 on `I6..I0`; then one channel on `I7..I4` (channel 1 = `I4`; *"It is not possible to specify multiple channels at the same time"*) + attenuation on `I3..I0`. **Stop, 1 byte**: `I7 = 0`, channels on `I6..I3` (channel 1 = `I3`), `I2..I0` don't care, several at once allowed. Data on the **rising edge of WR** with `CS` low; *"Voice synthesis operation does not start till the second byte is fully latched."* Phrase table: 8 bytes at [COMPUTED] `phrase x 8` (not printed): `SA1..SA3`, `EA1..EA3`, two empty; 18-bit addresses (`SA1/EA1 = {0,0,0,0,0,0,A17,A16}`, then `A15..A8`, `A7..A0`); phrase 1 at `0x0008`, 127 at `0x03F8`, table ends at `0x03FF`, phrase 0 not selectable; ROM `0x00000-0x3FFFF` (256 Kbyte = 2 Mbit). Timing: voice **48 x n** clocks after `WR` of the 2nd byte; busy high after **15 x n**; more than one sampling period between a stop and a new start; **75 Tcyc** between phrases ([COMPUTED] 71.0 us at 1.056 MHz; the 1987 figure's 63.5 us at 1.18 MHz = 74.9 Tcyc, also 75); stop to end of waveform **156.25 us** = 165 clocks = one sampling period at `SS = L`. Bus: `tCYC` min 200 ns, `tWRL` 200, `tRDL` 300, `tSI` 80, `tHI` 80 ns, `tAD` max `5 x tCYC + 90 ns` (1090 ns at minimum tCYC, 4826 ns at 1.056 MHz). `RESET` active low, `tREL >= 100 ns`, `tRC >= 250 ns`. No ROM strobe: the ROM output enable is grounded, only access time matters. | [READ] `[94]` p. 68, 70-74, 77-79 / `[87]` p. 44-46, 48, 49 | 6295 |
| **G18** | Outputs at rest and full scale | **6258** stand-alone: GND in standby, max `1023/1024 x VDD` (10-bit DAC), `1/2 VDD` at start, level held when muted, rise to `1/2 VDD` in 15.6 ms after the standby command falls. **6295**: rest `1/2 VDD`, max VDD p-p, 12-bit DAC. **6585**: rest `1/2 VDD`, `4095/4096 x VDD` (12 bits), output impedance 10 ~ 40 kOhm, DAC error max 40 mV, staircase output. **5218**: internal 10-bit DAC plus 12-bit serial PCM in natural binary, MSB first, one bit per serial clock. **5205**: 12-bit predictor -> 10-bit DAC, **no shift register** (arbitration item D6): its 18 pins have no serial clock and no MSB pin; the 12-bit shift register and pages `[94]` p. 420, 423, 427, 437 and `[87]` p. 176 belong to 5218 and 6258. A shift register would add 12 flip-flops to the variant with the area ceiling and `M10K = 0`. | [READ] `[94]` p. 458, 462 (6258) · `[87]` p. 51 (6295) · `[94]` p. 56, 58, 59 (6585) · `[94]` p. 420, 423, 427, 437 and `[87]` p. 176 (5218) | each its own |
| **G19** | The 6295 rest does not move with the attenuation (arbitration item B5) | A mute channel with code `8h`: **`snd = 2048`** exactly, and 2048 with all 16 codes and any number of mute channels; a non-recentred chain gives **128** ([COMPUTED] `2048 x 16 / 256`). An active attenuated channel stays centred on 2048, only the amplitude shrinks. No other gate catches it: with `0h` the coefficient is 256/256 and every mix law agrees, even with the wrong recentring. | [READ] `[94]` p. 76 = `[87]` p. 49 (rest `1/2 VDD` at 0 dB and at -24 dB, only the amplitude changes); [COMPUTED] the recentred chain of 5.2.1 is the only compliant form, at zero cells | 6295 |

**Public coverage.** `sim/tb_t1.cpp` runs G1, G2, G3, G4, G12, G13a-c, G15, G19a (mute channel, all 16 codes) and G19b
(active channel at `0h` and `8h`); the 6295 part of G6 (`33 x n`) and two items of G17 (busy at `15 x n`, busy falling
after a stop) are the counts A6H/A6L, A6b and A7. G5 has no verdict; the rest belongs to the targets of 5.6.

---

## 5.3 The available references, and their MEASURED limits

Three references exist, all three run at the pins, outside the repository and only as black boxes:

| Variant | Reference | Last run |
|---|---|---|
| MSM5205 | a Verilog model | gate: 891 runs, 292.6 M cycles, 13.2 s ([COMPUTED] 22.2 M cycles/s); 5.3.1 |
| MSM6295 | a Verilog model | gate with the corrected bench: 29 runs, 13,418,323 cycles, 1.0 s ([MEASURED] 13.7 M cycles/s); one CONFORMING, one DIVERGENT, two NOT MEASURABLE (5.3.2) |
| MSM6258 | a VHDL model | gate: 535 runs, 100,491,120 cycles, 6.5 s ([MEASURED] 15.5 M cycles/s); six CONFORMING, two DIVERGENT, two NOT MEASURABLE (5.3.3) |
| MSM5218, MSM6585 | none | - |

Step-table extraction (5.7), after the gates: on the 5205 reference **49 entries**, `S` interval of width 0 on all 49
steps (`S` unique), 1284 runs, 21.0 s; on the 6258 reference the same 49 values and jump law, 1300 runs, 32.3 s.

### 5.3.1 MSM5205 - what gap 0 can and CANNOT prove. A bench rule, not a footnote.

| Item | Data book | Reference, [MEASURED] at the pins | Result |
|---|---|---|---|
| Dividers | `/96, /64, /48`; `H,H` prohibited | 96 / 64 / 48 periods for select `00 / 01 / 10`; with `11` the sampling clock stops; high bit = S1, low bit = S2 | CONFORMING |
| Sign direction | `0000` rises, `1000` falls | +2 u and -2 u per sample | CONFORMING |
| 5 mV invariant | about 5 mV per 2 samples, about 250 mV in 100 | 4.883 mV per 2 samples, 244.1 mV in 100 | CONFORMING |
| Sampling-clock shape | square wave at about 50 % (`[87]` p. 30, `[94]` p. 48) | a one-cycle high pulse at 96 MHz per sample; the two signalling outputs pulse in the same cycle | DIVERGENT |
| Capture instant | 6 oscillator periods after the falling edge | nibble read on one edge, 1 period after the pulse | DIVERGENT |
| Output instant | 2 periods after the falling edge, before the capture | on the same edge as the capture | DIVERGENT |
| Latency | 1 sampling period; [COMPUTED] capture to output = period minus 4 oscillator periods | exactly 1 period (96 / 64 / 48) | DIVERGENT by 4 periods |
| Reset release | first capture between `T+6` and `2T+6` periods | first capture within `T`, every phase and divider | DIVERGENT |
| Reset re-assertion | normal output until the 2nd falling edge after the pin rises | leaves the trajectory earlier; then, reset still high, 2 or 3 changes to small odd values (1 or 3) never produced in a normal run | DIVERGENT |
| Overflow | 12 bits unsigned, wraps mod 4096 | saturates at `+2047 / -2048`, signed predictor (4400 samples, no inversion) | DIVERGENT |
| 3-bit mode | 2:1 ratio | no `4B/3B` pin | NOT MEASURABLE |

**No reference edge fits all the timing items**: the data book puts 4 oscillator periods between output change and
capture, the reference 0; after reset release the data book does not capture before `T+6`, the reference always within
`T`; with a one-cycle pulse both readings of the printed edge are 1 cycle apart and give the same results.

| Bench rule | Content |
|---|---|
| 1 | Timing, clock shape, reset and wrap come from the **data book**; the reference is not a source on them |
| 2 | Gap 0 against the 5205 reference compares **only per-sample values** (`sample[k]` ours = reference), never the pins cycle by cycle, and **only away from the extremes** |
| 3 | "Away from the extremes" is a number: every comparison run keeps the predictor in `[1024, 3072]` (within 1024 of 2048), where neither our wrap nor its saturation can act; a run leaving the band is discarded and declared, neither PASS nor FAIL |
| 4 | The 3-bit mode is verified only by G2 and G13 |
| 5 | No gate item contradicts the step table; its one checkable number, the minimum step, agrees (4.883 mV per 2 samples = 2 u per sample = half step, `Dmin = 4 u`) |
| 6 | A whole period separates capture and output (12,000 clocks at 96 MHz at 8 kHz), so a core with several clocks on one adder is admissible, gives gap 0 on values and, with timing as first constraint, is the way: the core uses 9 clocks ([COMPUTED] 0.075 % of the period), the whole 6295 turn 85 of 3,000 at 32 kHz (2.8 %, 5.4.1). The clock budget constrains no variant |
| 7 | The step table was extracted from this reference **after** this gate, which says which of its items are a source; the meaning of gap 0 follows from the corollary of 5.5 and from 5.10 point 9 |
| 8 | [MEASURED] its saturation is transparent to its internal state: 22 states reached through full scale came back identical to those reached without touching it. It alters the output value, not the index nor the step, so a single out-of-band reading can be discarded without discarding the run - the opposite of what one would assume |

### 5.3.2 MSM6295 - what is measured, what is NOT a PASS, and the alignment law (now with a default)

Run of the corrected gate (the earlier run is not cited, R1). Units: cycle = 96 MHz clock, tick = one enable every 96
cycles (1 MHz); reset high until cycle 1920; write-strobe rising edges midway between enables.

| Item | Result [MEASURED] |
|---|---|
| `H1` sampling period | CONFORMING: 15,840 cycles = 165.00 ticks with `ss = 0` (`33 x 5`), 12,672 = 132.00 with `ss = 1` (`33 x 4`) |
| Validity invariants | OK: repeatability, forward causality, synthetic self-test |
| Bus before the first write, between the two start bytes | `F0`; no output change between the bytes (*"Voice synthesis operation does not start till the second byte is fully latched."*) |
| `H4` command right after reset | DIVERGENT: the voice delay depends on the wait after release and never settles: 620.51 to 775.51 ticks (`ss = 0`), 498.51 to 620.51 (`ss = 1`), over waits of 10, 30, 100, 200, 400, 600, 800, 1000, 1500, 2000, 3000, 5000 ticks; the criterion declared beforehand (delays at 3000 and 5000 ticks within one sampling period) prints `NO` for both. The data book says only `tRC >= 250 ns` |
| Sample-strobe pin of the reference | no constant period (795 rising edges): it measures something that is not a period, not a PASS |
| `H2` voice at `48 x n`, `H3` busy at `15 x n` from the 2nd byte | NOT MEASURABLE, not a PASS: the phase sweep never starts because no settled state is reached. [COMPUTED] the observed 3.8 to 4.7 sampling periods are an order of magnitude above `48 x 5 = 240` clocks: window and edge definition must be redone, not the chip. To close them, in one run: a window declared beforehand of at least 5 sampling periods from the 2nd byte, the first voice change and the first busy edge in the same pass, `expected` / `taken` printed (R1). Until then `48 x n` and `15 x n` stay from the paper, with no verdict |

**Alignment law, with a declared default.** Ports of the reference, [MEASURED] from its instantiation: reset, clock and
enable, `SS`, CPU bus (write strobe, 8-bit data in and out), 8-bit ROM data with a ready flag, 18-bit ROM address,
sample strobe and a **14-bit** sound output. Ours: `snd[11:0]`, silence at 2048. Default [ASSUMED], bench-only
constants (`RM_`, never synthesised):

```
RM_REF6295_SHIFT  = 0      arithmetic shift applied to the reference value
RM_REF6295_OFFSET = 0      DC removed from the reference value
per-sample comparison, with ONE channel active and the other three mute:
   ( our snd[11:0] - 2048 )  ==  ( sound[13:0] read AS SIGNED >>> RM_REF6295_SHIFT ) - RM_REF6295_OFFSET
band of the run:  | our snd - 2048 | < 1024      (as in section 5.5)
```

[COMPUTED] our chain is recentred, so one channel is signed in `[-2048, +2047]`, and 14 bits is exactly the width of
four such channels (`[-8192, +8188]`): the same per-channel scale, no shift, and with one channel the numbers coincide
exactly. Confirmation in one run (probe T6), three measurements declared beforehand and printed at the head of the log
(R4), without which the 6295 gap is not measured:

| Measurement | Expected, and what a deviation means |
|---|---|
| 1. reference at rest, no phrase started: read `sound` | it is the offset: expected 0; 2048 would mean an uncentred reference |
| 2. one channel, `0000` x 100, attenuation `0h` | increment +2 units (G1); `+2 x 2^k` would mean `RM_REF6295_SHIFT = k` |
| 3. the same channel taken to full scale | the ratio of 1 and 2 holds; otherwise the reference saturates and the run is discarded and declared (5.5) |

The development gap runs of the 6295 use the scale `k = 0` (5.3.6). **The 6295 table is not extracted from its
reference** (four channels, attenuator, mix, divergent timing): the table measured on 5205 and 6258 is used (5.7.5), a
motivated, unmeasured extension; `[87]` p. 46 declares the data compatible, not the circuits (G15).

### 5.3.3 MSM6258 - gate RUN

535 runs, 100,491,120 cycles, 6.5 s ([MEASURED] 15.5 M cycles/s). Units: cycle = 96 MHz, tick = one enable every 24
cycles (one oscillator period); reset active low until cycle 4800; two clocks with two enables, both driven from the same
96 MHz clock, ratios at the head of the log. [MEASURED] its 13 ports, from the entity declaration (the only thing read):
1-bit register select (`0` = command, `1` = data, found by a discovery probe), 8-bit data in, 8-bit data out (`80` at
rest: the 1994 status map, bit 7 only), write strobe (level), data request (active high, 8 cycles per request), 2-bit
divider select, an audio clock pulse (one tick every 24 cycles), 12-bit parallel sound out, a system and a sound clock
each with an enable defaulting to `'1'`, active-low reset.

| Item | Data book | Reference, [MEASURED] at the pins | Result |
|---|---|---|---|
| Dividers | `fs = fosc/1024, /768, /512` (`SAM1,SAM2 = L,L / H,L / L,H`), `H,H` prohibited | select 0: 24,576 cycles = 1024.00 ticks · 1: 18,432 = 768.00 · 2: 12,288 = 512.00 · 3 (prohibited): 512.00 | CONFORMING on the three allowed; the prohibited case acts as `/512` instead of stopping: declared, not replicated |
| One nibble per `VCK` period | `MCK = fs/2`: one byte (two samples) per `MCK` period | one data request every 2.000 samples at all four selects (49,152 / 36,864 / 24,576 / 24,576 cycles) | CONFORMING; closes the factor 2 on pitch: `fs = fVCK` (5.4.1) |
| Sign direction | `0x00` rises, `0x88` falls | +2.00 and -2.00 units per sample | CONFORMING |
| Minimum step (5 mV) | about 5 mV per 2 samples | 4.883 mV per 2 samples | CONFORMING |
| Overflow protection | *"the bit overflow protection is included"* (`[87]` p. 115) | `0x77` x 300: the last 30 held at `7FF`; `0xFF`: held at `800` | CONFORMING as presence; the mechanism seen is a saturation, not the manufacturer's word: it stays `MSB_INJECT` [INTERPRETATION] (5.8.2 n. 5) |
| First `MCK` after START | at the 2nd `VCK` rising edge plus `tVM` (79.9 oscillator periods) | first request 1.0 period after START at all 512 phases, first output change 1.1; 0 phases of 476 within spec | DIVERGENT |
| Wait after reset | `tAS >= 16 ms` before START | START accepted at once at 50, 500, 5000, 20,000 and 70,000 ticks (first request always at 1.0) | DIVERGENT on the wait |
| Serial clock at `fosc/16` | `[87]` p. 129 | no serial output nor serial clock | NOT MEASURABLE: data book |
| 3-bit mode | 2:1 ratio | no `4B/3B` input | NOT MEASURABLE: G2 only |
| First sample after START (seen in the extraction) | no special sample | `0, 4, ..., 28` for codes 0..7 and `-4, ..., -32` for 8..15: no half step, asymmetric sign; all the 6258 symmetry mismatches fall in that state and nowhere else | DIVERGENT: not replicated |

| Consequence | Content |
|---|---|
| Serial clock | closed from the data book: [MEASURED] on the image of `[87]` p. 129, falling edges at x = 917, 998, 1078, 1159, 1239, 1319 px (period 81 px), rising at 957, 1037, 1117 (duty 50 %), the `3.9us` ticks at x = 914 and 994 (one period). So 3.9 us is the **period**: `fSOCK = fosc/16 = 256 kHz` at 4.096 MHz; 12 bits take [COMPUTED] 46.9 us of the 125 us sample at 8 kHz; the 7.8 us run from the sampling-clock rising edge to the first serial falling edge (32 oscillator periods = 2 serial periods) |
| Useful serial edge | `[87]` p. 129 says *"Every bit of the PCM pulse train is valid upon the falling edge"* and its drawing changes on falling edges; `[94]` p. 465 says *"The data from DASO changes at the rise of SOCK"*. [INTERPRETATION by majority, two witnesses of three]: changes on rising, valid on falling; half a serial period of uncertainty -> parameter (5.8) |
| Internal memory of the stand-alone 6258 | **208 bits = 16 words of 13** ([READ] `[94]` p. 473, *"Write addresses in all the thirteen bits D0 through D12"*; the "21 bits" were 13 plus a separate 8-bit counter; arbitration items C3, V1). [COMPUTED] 13 <= 20 fits one MLAB (32 x 20); a 21-bit word would not, and could land in an M10K. `ramstyle = MLAB` mandatory (`no_rw_check` where needed); declared fallback `ramstyle = logic` (208 flip-flops and a 16-way mux, `M10K = 0` by construction, more area on the tolerant axis). I9 fails the run if that entity uses an M10K |

### 5.3.4 The probe chart: which are a PASS and which are not

R1 literally: no row marked NOT MEASURABLE or TO BE REDONE counts as a PASS or may be cited as a verdict.

| Probe | Variant | State | What closes it |
|---|---|---|---|
| Sampling period `33 x n` | 6295 | PASS on the reference (165.00 / 132.00 ticks); on our RTL A6H/A6L of the public T1 | - |
| Voice delay `48 x n` | 6295 | on the reference NOT MEASURABLE, not a PASS | declared window of at least 5 periods, first-edge search, `expected`/`taken` |
| Busy delay `15 x n` | 6295 | on the reference NOT MEASURABLE, not a PASS; on our RTL A6b of the public T1 (`15 x 4` periods plus the synchroniser) | the run above, on the reference |
| Sample-strobe pin period | 6295 | not measurable: 795 rising edges, no constant period | understand that pin, then measure again |
| Command right after reset (`tRC`) | 6295 | DIVERGENT (498 to 775 ticks, never settled) | nothing: data book |
| 14-bit alignment law | 6295 | declared default (5.3.2); the 6295 gap runs use `k = 0` | the three measurements of 5.3.2 at the head of the log |
| Rest unmoved by attenuation (G19) | 6295 | PASS on our RTL (G19a, G19b of the public T1) | - |
| Dividers, `MCK = fs/2`, direction, 5 mV, overflow | 6258 | PASS on the reference (five items) | - |
| First `MCK`, wait after reset | 6258 | DIVERGENT | nothing: data book |
| Serial clock, 3-bit mode | 6258 | NOT MEASURABLE (pins missing) | data book; G2 |
| Timing, clock shape, reset, wrap | 5205 | DIVERGENT on all six items (5.3.1) | nothing: data book |
| Three sines (G13 / V6) | all | PASS (`docs/07-sine-gate.md`) | re-check in T1 on every run |
| Step table, 49 entries | 5205, 6258 | PASS: two independent extractions, same table | real silicon, which does not block |
| Core, periphery, save state of **our** chip | all | T1 22 PASS of 22; gap 0 runs 5205 3496 samples, 6295 3277, 6258 3277 on the increments, 0 mismatches; the 6295 gates of 5.3.5 and 5.3.6 green after corrections R1 and R3 | the rest of the suite of 5.6 |

### 5.3.5 MSM6295 - repeated starts on the same channel: gate `start6295`

| Part | Content |
|---|---|
| Why | In a commercial arcade program (in the host core that embeds the chip) sound command 67 sends three stops of channel 4, then four starts `F0 81` with the second bytes 42.8 us apart (sequence recorded from the 6295 reference observed through a recorded program). With the RTL of 2026-11-14 the voice started from the phrase **pointer** in the table (0x380) instead of the start address: a start arriving during the table read of the same channel rewrote `cur_addr` with the pointer, and the end of the read cleared `start_pend` without reading again (register trace: 2 phases of 9 corrupted relative to reset; the negative proof of the gate, on the RTL before the fix) |
| Measure | The 6295 reference (pins only: ROM address, sound, bus output) and two of our `rmMSM6295`, with `P6295_RESTART_ACTIVE = 1` (default, ignore) and `0` (reload); one synthetic ROM (phrase 0x70 at 0x380 -> SA 0x00A00, EA 0x00BFF, sine data); the program's sequence in `fosc` periods at 1.5 MHz, `SS = 0`, shifted by 0, 20, ... 160 periods from reset (9 phases). Checks first: C1 (one start) and C2 (four starts 400 periods apart, beyond busy and table read) give the first voice fetch at 0x00A00 on all three models and, on ours, one table read per accepted start (1 with ignore, the channel then being busy; 4 with reload). PASS: in every phase the first fetch outside the table is 0x00A00 on all three, and `rom_addr` returns to 0x380 once (ignore) or >= 1 times, all complete (reload). First-fetch time and output extremes are information only (start latencies differ by construction) |
| Result | C1, C2 OK; 9 phases of 9 PASS (ignore: 1 complete table read; reload: 4, the last complete); 4.5 s. On the same RTL: gaps 5205 3496 samples, 6295 3277, 6258 3277 on the increments, 0 mismatches; T1 22 of 22 (the T1 bench gained only the `sc_time_stamp()` definition that Verilator 5.048 requires at link time; no criterion changed) |
| Limit | Four starts of the same phrase give SA under both policies, so this gate cannot tell ignore from reload; the conclusion once drawn that the reference starts from the first start was wrong (it reloads, 5.3.6). The gate stays valid for what it measures: voice from SA, table read redone from the pointer |

### 5.3.6 MSM6295 - restart with a different phrase, in-flight fetch, table read across the sample

On the target board (host core, same program) the author heard sporadic loud sounds with `P6295_RESTART_ACTIVE = 1` and
a snare too loud and wrong with `0`; the 6295 reference reloads. Benches on a board wrapper: the 6295 reference (pins
only) and three of ours, a = board configuration (ignore, `P_OVF = SAT`, attenuations 9..15 = 0), b = the defaults of
that time (ignore, `WRAP`), c = reload (`SAT`, 9..15 = 0), with a ROM latency model L on the "ready" flag.

| Bench | Set-up | Measured | Defect and fix |
|---|---|---|---|
| `restart6295` | phrases 0x70/0x71/0x72 in ROM regions A/B/C: `rom_addr` alone tells which phrase is fetched, when, and any fetch outside table and regions (ANOMALY); the reference shows the table address when idle and SA twice per byte, so T is not counted for it and its starts are deduplicated at 330 periods; checks C1 (one start), C2 (70 on channel 4, 71 on channel 3: both play); cases (a)(b) 71 at +30..+160 after the 2nd byte of 70 on three phases, (c) 71 at +3000 (A playing), (f) 70 at +3000, (d) stop then 71 at +30/+100/+250, (e) 71 as A ends and after, (g) 71 at each of +3000..+3329 (every phase of A's fetch) | the reference reloads in (c), (f) and 330/330 of (g), but loses the second start in some (a)(b) windows (D=40 phase 0, D=100 phase 110, D=160 phase 55: A plays); ours with `1` never restarts (consistent); ours with `0` reloads ("the last one wins") but in 6 of 330 instants of (g), and at D=130 phase 110, A stops and B never starts (MUTE) | **R1, in-flight fetch race**: the accepted start writes `cur_addr <= pointer`; a voice fetch of the same channel in flight (slot + `ROM_LAT` = 6 periods every 2 samples) then ends with `cur_addr <= cur_addr + 1`, so the table is read from pointer + 1 (wrong SA/EA: mute if SA > EA, or an arbitrary start); in the same clock the table byte (`cur_addr[..] <= rom_data`) and `nib_sel` (inverted by the turn) are hit. Impossible with `P6295_RESTART_ACTIVE = 1` (a start on a fetching channel is refused: 0/330). **Fix**: wire `st_acc` (start accepted for the channel in this clock); the in-flight fetch leaves the pointer alone (`!st_acc && !start_pend[c]`), the table byte of that clock is discarded, `nib_sel` is not inverted |
| `tabsplit6295` | channel 1 plays a long phrase started at 100 and at 265 (both parities of its fetch, one byte every two samples; one parity alone gave 0, its slot always falling in the harmless sample), channel 4 gets a start at each of the 165 phases | reference 0/330, ours 15/330 (phases 93..107 with the long phrase at 265), voice from 0x0A81, 0x08140, 0x1409C | **R3**, shown by the `game6295` trace at phase 79: the 6-byte table read uses `a_out` as pointer and can start up to `smp_cnt` 157; bytes beyond `t_tab_hi` (158) wait for the next sample's window, but the slots come first, and another active channel's slot wrote `a_out <= cur_addr[slot_ch]`, so SA3 and EA1-3 were read from that channel's voice data (table 380@143, 381@150, 382@157, channel-1 slot at smp 0, then 01E09..01E0C read as table, voice from 0x0AFD with garbage EA). Conditions: a start with the window nearly closed (about 15 phases of 165) while another channel fetches. With ignore the damage stays (the loud sounds on the board at `1`); with reload the program's three following starts reread the table in a good window and hide it by chance. **Fix**: the voice fetch drives `cur_addr[fetch_ch]` (stable until `fetch_end`) and no longer touches `a_out`, which is only the table-read pointer: `rom_addr = (slot_fsm == 1) ? cur_addr[fetch_ch] : a_out`; no new state, save state unchanged |
| `game6295` | the program's exact scheme (stops at 0/73.7/147.4 us, starts of the same phrase with second bytes at 119.3/162.1/205.0/247.8 us after the last stop) on the real phrase 0x70 of its sample ROM, channel 1 playing phrase 0x19, 165 phases, ideal or slow ROM (L) | phases lost before: reference 0, a 15, b 15, c 0 (L=0); a 17 (L=8). **After R1+R3: 0 for all four**; `restart6295` (g) 0/330 also with reload; `tabsplit6295` 0/330; `latency6295` (L=8) 0; `start6295` 9/9; T1 22 PASS; gaps 5205 3496/0, 6295 3277/0, 6258 3277/0 on the increments | - |
| `ovf6295` | real phrases of the program alone at full volume | phrase 0x19 (the hit of its music) reaches full scale: with `WRAP` (6295 package default, [UNKNOWN]) 53 jumps between the extremes (the snare of the board build at `0`, which lacked `SAT`), with `SAT` 0, the 6295 reference 0. [OPEN] on real phrases the reference peaks lower than ours at the gap's scale `k = 0` (phrase 70: 1504 against our 1789; 19: 1252 against 2048; 73: 448 against 1031; 71: 380 against 390), while on the gap's sine they coincide: the gap covers 687 of 784 (index, code) pairs, not the high steps nor the extremes | who is right at the extremes has no manufacturer source |

**Author's decision (2026-11-17): `P_OVF = SAT` is the default of the `rmMSM6295` shell** ([NO MANUFACTURER SOURCE];
core, package and 5205 unchanged, `docs/10-core.md` section 6.2). `P6295_RESTART_ACTIVE` stays 1, as in the program-observed
black-box reference, which ignores a start on a busy channel (a reading, not usable as a source, consistent with the
recorded comparison of command 67); the 6295 reference reloads, with lost windows. For the program's scheme the two
policies sound the same: the default is the author's choice, and the parameter stays.

## 5.4 Variant by variant: what is verified, against what, and what CANNOT be proven

| Variant | Core | Periphery | What CANNOT be proven 100 % (declared in the log and in the release) |
|---|---|---|---|
| **MSM5205** | gap 0 at the pins on per-sample values in `[1024, 3072]`, 4-bit mode (T3); exhaustive against the model (T2); G1, G3, G13 | data book: G6, G7 (capture at 6 periods, output at 2, latency 1 period), G8, G4 (`P_OVF = WRAP` [READ]; the reference saturates, no source here) | (a) Capture at 4 and 6 kHz: fixed 6 oscillator periods or proportional `tVCK/8` (12/8/6 periods at 4/6/8 kHz)? No page says; at 8 kHz both give 15.625 us, the figure cannot separate them, and the reference has no mid-period edge; 96/64/48 are all divisible by 8, so both are realisable -> parameter (5.8); at 8 kHz, the known use case, nothing is blocked. (b) The same for the 5.2 us output (2 periods or `tVCK/24`). (c) 3-bit mode: G2 and G13 only. (d) The step while reset is high: [UNKNOWN]. (e) Values after reset: index 0 [MEASURED] on the reference, [UNKNOWN] on silicon; predictor 2048 [ASSUMED] (5.4.1). |
| **MSM5218** | no reference. Decoder against the data book (G1, G2 with `P_MODE = M3`, G3, G13) and by identity with the 5205 core (I7, G15); the encoder cannot be | data book: G9, G10, G18 | The quantiser decision rule is not published (truncation or rounding and its direction, saturation at `\|dn\| >= 8*Dn`, code for `dn = 0`, step update before or after emission; `[87]` p. 9-11 print only the division) and no black box exists, so "correct against the data book" cannot be met 100 %: the encoder uses three declared [ASSUMED] parameters (5.4.1) and is checked only for internal consistency (T5, round trip). Not in `[94]`: polarity of the PCM-format pin, 3-bit mapping, duty and setup/hold in ns (perhaps in the 5218 chapter of `[87]`, p. 32-37, 39, 40, never read as images). Reset re-assertion [UNKNOWN]. `[94]` p. 421 prints `fosc = 386 ~ 768 kHz` while p. 424, 425, 431, 432, 435 say 384 kHz ([COMPUTED] 768 = 2 x 384 exactly, 2 x 386 = 772: "386" is a scanning typo). |
| **MSM6258 / 6258V** | gap 0 at the pins on per-sample values (compared on the increments), using the reference only on the items its gate found conforming (5.3.3); data book; I7 | data book: dividers with `H,H` prohibited; G12 (low nibbles first); command `D0 = SP`, `D1 = PLAY ST`, `D2 = REC ST`, `D3..D7 = P4..P0` (*"always enter L"*); data on the rising edge of the write strobe; data clock `fs/2`, one byte (two samples) per period; at 4.096 MHz / 8 kHz `tVM = 19.5 us` (80 clocks), `tMH = 39.1 us` (160), `tML = 210.9 us` (864); relative to the data-clock falling edge: read `tRMS = 15 us` before and `tRMH = 55 us` after, write `tWMS = 70 us` before and `tWMH = 2 us` after; `tAS >= 16 ms`, command 4 to 120 us before the sampling-clock rising edge; first data-clock pulse at the 2nd rising edge after start in playback (output valid from about the 3rd), at the 4th in recording; G18 | Internal RAM 208 bits (16 x 13) in one MLAB: I9 from day one. [UNKNOWN]: amplitudes of `P0-P4`, analyser latency, how the 8 ADC bits become the 12-bit analysis register. [ASSUMED]: the 1987 pins `S1/S2` (`[87]` p. 147-152) are the 1994 `SAM1/SAM2` (`[94]` p. 459, 463): same fs, never stated. Numbered pinout not read (`[94]` p. 438-443). Two status-register descriptions (`[87]` p. 139: `D0..D4 = P0..P4`, `D6 = VOICE`, `D7 = REC/PLAY`; `[94]` p. 480: only `D7`, `D0-D6 = L` at rest) -> parameter. The 3-bit mode uses the low bits on the 6258 (`{B2 sign, B1 MSB, B0 LSB}`, `[87]` p. 139 / `[94]` p. 467) and the high bits on the 5205 (`{B3,B2,B1,0}`, `D0` grounded, `[94]` p. 44 / `[87]` p. 28); the 3-bit formula is printed nowhere (only G2 constrains it). |
| **MSM6295** | gap 0 at the pins on the per-sample values of one channel (the other three still), in band, with the declared alignment law (5.3.2); the 4-channel mix is not gap-verified while its law is [UNKNOWN] | data book: G6 (`33 x n`), G16, G17, G12 (high nibbles first, even sample count), G19, reset active low | (a) 4-channel sum law (full sum, /4, mix saturation?): never stated. (b) Linear attenuator coefficients: only 9 dB values, non-uniform steps; from the dB the ratios are known to 1 %, and gap 0 does not tolerate 1 %. (c) Codes `1001`-`1111`. (d) Predictor width not printed (12 bits [COMPUTED], 5.2.1). (e) Overflow: never stated in 28 pages, both editions; data compatibility (`[87]` p. 46) implies nothing on protection (package `WRAP` [UNKNOWN], shell `SAT` by the author's decision, 5.3.6). (f) Which of `I0~I3` is channel 1 on read (*"busy state of channels 1~4 is output on I0~I3"* suggests `I0`, does not say it); what ends busy at the end of a phrase; end address inclusive or exclusive; restart of an active channel (measured in 5.3.5 and 5.3.6, parameter `P6295_RESTART_ACTIVE`); register state after reset. (g) When, and in which channel order, the ROM is read (no strobe; only `tAD`). (a), (b), (c), (f), (g) are parameters measured at the pins with T6. |
| **MSM6585** | no reference. Core against the data book (G1, G3, G13) and identity with the 5205 (I7, G15; *"and data are commonly used"*, `[94]` p. 57, is the only printed link) | data book: G6 (map swapped against the 5205, dividers 160/80/40/20), G11, G18 (`4095/4096 x VDD`, rest `1/2 VDD`) | (a) The internal low-pass filter (-40 dB/oct) exists only as a graph (`[94]` p. 60: 0/-20/-40/-60 dB against log 100/1k/10k Hz; at 8 kHz flat to a little above 3 kHz, steep fall, narrow minimum just above 6 kHz at about -65 dB, two ripples up to about -52 dB towards 20 kHz; *"The cutoff frequency varies in proportion to the sampling frequency"*; [COMPUTED] `fCUT = fSAM / 2.5`: 1.6/3.2/6.4/12.8 kHz). No order, structure or dimensioned value: not reproducible bit-exact; the chip output is the direct DAC output and the filter stays outside (5.4.1). (b) Overflow mechanism: only *"Included"*. (c) [COMPUTED] `tVCK/8` at 32 kHz = 2.5 oscillator periods: both edges or a nominal value, a parameter decided knowingly. (d) No manufacturer test sequence: the 5205 sines apply only through G15. |

### 5.4.1 Details per variant that complete the table

| Variant | Item | Detail |
|---|---|---|
| all | G13 | passed (`docs/07-sine-gate.md`); stays as a re-check on every run |
| all | values after reset | two true tags: index 0 is [MEASURED] on the 5205 reference (and on the 6258 after a first null code), but those references are DIVERGENT on reset, so for silicon it stays [UNKNOWN]; predictor 2048 is [ASSUMED]. `P_RST_IDX = 0` is harmless for the gates: the three sines bring the index to the minimum in a few samples, and the regime does not depend on the initial index (`docs/07-sine-gate.md`) |
| all | output | no `dac10` port anywhere (5.0) |
| 5205 | overflow | `P_OVF = WRAP` [READ] (G4); the saturating reference is no source on this item |
| 5218 | 3-bit mode, encoder | tested with `P_MODE = M3` (G2, arbitration item B9). The unpublished quantiser rule is written with three declared [ASSUMED] parameters: truncation downward, magnitude saturated at 7, all-zero code for a null difference; checked only by internal consistency (T5), never by gap |
| 6258 | cadence | one nibble per `VCK` period, not two (a factor 2 on the pitch, closed): `fs = fVCK`, two samples per byte, one byte per data-clock period ([READ] `[94]` p. 461, `MCK = fs/2` and `VCK` outputs the sampling frequency; [MEASURED] one request every 2.000 samples at all dividers, 5.3.3) |
| 6258 | internal memory | 208 bits (16 x 13), not 340 nor `16 x 21` (5.3.3); I9 from day one |
| 6258 | status register | default the 1994 map, confirmed by the reference (`80` at rest); the 1987 map stays a parameter, not the default (6 bits and a mux with no measurement behind them) |
| 6258 | capture and output instants | not printed: two [ASSUMED] parameters, capture at mid-period of `VCK` (its falling edge), output on its rising edge (latency one period). [COMPUTED] the byte write ends within `240 + about 8 = 248` oscillator periods after the `VCK` rising edge ([READ] `[87]` p. 133), and half a period is at least 256 for dividers 512/768/1024, so the capture always follows the data window. Neither changes the value sequence; only the pin-level comparison is affected |
| 6258 | initial pointer | `{1'b0, ptr[4:0]}`: indices 32..48 unreachable by command ([READ] `[94]` p. 479, the *"initial pointers"* choose among 32 starting states); cost: a wire |
| 6258 | DRAM | not written, outside the first delivery: the memory parameter is *no memory* (default), *static memory or ROM* (specified) or DRAM, refused by an elaboration guard. The data book gives the dimensions but not the edge instants nor the refreshes per `VCK` period: inventing the machine is forbidden, and the default blocks nothing |
| 6295 | alignment, recentring | the alignment law has a declared default (5.3.2); recentred chain (5.2.1) with G19, the only gate that catches the silence at 128 of a non-recentred chain under code `8h` |
| 6295 | attenuator | Horner's scheme on sums and shifts, 9 micro-steps, on a dedicated 14-bit adder of the voice module, with no multiplier and no shared adder ([COMPUTED] about 7 ALM; sharing would add two 15-bit muxes, one level in the longest cone of the chip): `DSP = 0` is structural (I9) |
| 6295 | turn of one sample | `4 x (11 decode + 9 attenuation + 1 accumulation) + 1 limiting and output = 85` clocks of 3,000 at 32 kHz (2.8 %), starting after the last ROM fetch (the only overlapping machine); the output is registered in the last clock, so no second instant parameter is needed |
| 6295 | overflow | package `WRAP` [UNKNOWN] (no corrector, one level less in the cone); the `rmMSM6295` shell uses `SAT` by the author's decision (5.3.6), [NO MANUFACTURER SOURCE]. A default copied from the form of a reference measured on another variant stays forbidden |
| 6295 | channel state at phrase start | *continue*, *recentre the predictor*, *recentre and clear the index* (default, [ASSUMED]). [READ] each phrase is a unit addressed by number with its own start and end; [COMPUTED] with *continue* the same phrase would sound different at every replay. About 4 LUT, zero flip-flops (the load constant is the reset one); closed by two phrases in a row on one channel |
| 6295 | per-channel banks | four explicit register groups, 4:1 read mux and one-hot write enable, not an addressed array (same cells, no memory-inference risk); an array kept for readability needs the keep-in-logic attribute (228 bits for the four channels: current and end address, byte in transit, attenuation, busy, nibble select, start delay) |
| 6585 | low-pass filter | not synthesised (parameter at zero by default), outside the module boundary; the filtered-output pin is not a port |

---

## 5.5 Gap 0: what is compared, exactly

Gap 0 measures agreement with a reference; it is **not a proof of correctness** (SPECIFICATION section 2.3).

```
GAP 0 (operational definition, valid for 5205, 6295 and 6258)
  Stimulus:   identical for the two modules, cycle by cycle, from the same reset.
  Compare:    the sequence of PER-SAMPLE OUTPUT VALUES, indexed by sample number.
              sample[k] = output value read just before the k-th sampling edge.
  Band:       every sample of the run must lie in [1024, 3072] on 12 bits.
  Result:     PASS      = all pairs sample[k] coincide, for every k of the run;
              FAIL      = some k in band has a different sample[k] (k, the two values, the captured
                          nibble and the step state read from the save state are printed);
              DISCARDED = the run left the band: neither PASS nor FAIL.
  NOT compared: sampling-clock shape, capture instant, output instant, reset behaviour, behaviour at
              the extremes. There the reference is MEASURED DIVERGENT from the manufacturer
              (section 5.3.1) and the DATA BOOK is the source.
  For the 6295: the 14-bit / 12-bit alignment law HAS A DECLARED DEFAULT (section 5.3.2: no shift, no DC,
              CENTRED values, one channel active); measured only with its three confirmation lines at the head of the log.
  Width:      ALWAYS 12 bits, snd[11:0]; the 10-bit DAC of 5205, 5218 and 6258 belongs to the host (snd[11:2]):
              truncating inside the module would lose gap 0 against a 12-bit reference.
```

**Corollary.** Since the step table was extracted from the reference (5.7), gap 0 against that reference **stops being
a proof of correctness**: a copy is compared with its original, and an error of the reference would enter our silicon
unnoticed by every bench. The green gates (G1, G2, G13, G14) are the only proof of correctness left, reported **first**.

---

## 5.6 The structure of the suite: targets, probes, partitions, durations in seconds

The primary probe is the **save-state chain**: it exposes predictor (12 bits), step index, step in force (11 bits) and
captured nibble at no extra cell, and can **load** any state, which makes `T2` exhaustive. Its mechanism:

| Property | Rule |
|---|---|
| No shadow register | the core gets the 32 write-data bits as wires plus a one-hot word select; each register loads from its fixed slice when its word bit is high; the single load signal is suppressed ([COMPUTED] a word-wide shadow would double the state: +75 flip-flops on the 5205, against the 82 registers of the reference in all) |
| Read and write | flat read wires, the only address selector in the shell; writes valid with the sequencer idle, so the load mux stays out of the critical cone; the same slack with the save state off and on (I10) |
| Content | every flip-flop except the 28 bits of constants decoded from the frequency pins (end of period, falling edge, capture and output instants), which are recomputed and so neither loaded nor compared |
| Packing | from bit 0 up, no field split across words, new registers at the end; the flip-flop count (area) and the save-state width are distinct numbers, never compared |
| Step register | `s_cur`, 11 bits, holds `S` (= `4D`): read as `D` it is wrong on 45 steps of 49 |
| Widths and words | printed at the head of every `T8` run (design figures; the per-configuration totals are kept in SPECIFICATION section 3.6.4, and the public T1 prints the widths of the shells it builds: 5205 76 bits in 3 words, 5218 133 in 5, 6585 75 in 3, 6258 CPU 165 in 6, 6295 547 in 21): 5205 = 75 bits, 3 words · 6585 = 74, 3 · 5218 = 136, 5 · 6258 bus interface only = 115, 4 (163, 6 with the serial paths) · 6258 stand-alone = 500, 26 (16 for the 208-bit internal memory) · 6295 = 530, 17 |

**Duration basis.** [MEASURED] 22.2 M cycles/s (5205 gate) and 13.4 M cycles/s (6295 gate); budgets use a conservative
13 M cycles/s. With the enable high on every cycle (I5) a sample at `/48` costs 48 cycles instead of 12,000 (factor 250).

| Target | What it proves | Stimulus (declared, not random) | Cycles | Time |
|---|---|---|---|---|
| **T0** validity | I1...I10 (5.1) | the twin-run pairs of 5.1 + one synthetic trace per routine | 2 M | 0.2 s |
| **T1** green gates of the core | G1, G2, G3, G4, G13, G14, G19 | 100 `0000` and 100 `1000` at 4 bits; 50 `0000` and 50 `1000` on a core with `P_MODE = M3` (without it G2 cannot run); ramp `0111` beyond 4095 and `1111` below 0; the three sines, 240 samples each; the 6295 mute channel at `8h` (expected `snd = 2048`). G13 has already passed (`docs/07-sine-gate.md`) and is a re-check; the G14 expectation is 49 entries | 0.1 M | < 0.1 s |
| **T2** exhaustive transition function, no reference | the RTL realises exactly the law of 5.2.2 in every state, extremes included | every `(predictor, index)` with predictor `0..4095` and index `0..48`: load the state through the save state, apply each of the 16 codes, compare sample and new state with the model (form from the data book 5.2.2, values from the measured table 5.7.5, never from the reference). [COMPUTED] `4096 x 49 x 16 = 3,211,264` transitions x 64 cycles (48 + 16 of load) = 205,520,896 | 205.5 M | 15.8 s (49 parts of 0.32 s, one per index) |
| **T3** gap 0 against the 5205 reference | gap 0 on per-sample values, in band | exhaustive at depth 4: all `16^4 = 65,536` sequences of 4 samples from reset; + the three sines; + 100 `0000`; + 100 `1000`; a run leaving `[1024, 3072]` is discarded | 13 M | 1.0 s (depth 5: `16^5 x 5 x 48 = 252 M`, 19.4 s, optional, separate part) |
| **T4** timing and reset against the data book | G6, G7, G8 (5205); G9, G10 (5218); G11 (6585) | stimulus switched in steps of one oscillator period over a whole sampling period, every divider; reset release and re-assertion at every phase, widths `>= 4` periods | 40 M | 3.1 s |
| **T5** 5218 encoder, internal consistency | encoder and decoder are consistent inverses (not that the encoder is the manufacturer's: not provable) | every predictor `0..4095` and each of the 49 indices: `Xn = Xcap + delta` with 29 declared deltas (`0`, `+-1`, `+-(Dn/2)`, `+-Dn`, `+-2Dn`, `+-4Dn`, `+-8Dn`, and the two neighbours of each of the 8 thresholds); the emitted code, fed to the decoder, must reproduce the next `Xcap` computed inside the encoder. [COMPUTED] `4096 x 49 x 29 = 5,820,416` cases x 64 cycles = 372,506,624 | 372.5 M | 28.7 s (49 parts of 0.59 s) |
| **T6** periphery of the 6295 | G16, G17; measurement of the [UNKNOWN] parameters: attenuator coefficients, codes `1001..1111`, mix law, ROM read order, busy bit, end-address inclusiveness | one channel at a time, constant data, all 16 codes (64 runs): coefficients as output ratios; 2, 3, 4 channels with known different data: mix law by difference; address-bus probe for the channel order; a 1-byte phrase (is the last address played?); the three alignment measurements of 5.3.2 at the head of the log; G19; two phrases in a row on one channel; the retake of the two NOT MEASURABLE probes (`48 x n`, `15 x n`) with a window of at least 5 sampling periods | 30 M | 2.3 s |
| **T7** periphery of the 6258 | bus, commands, status register (two variants), nibble order, external memory, the two clock machines | writes at every phase of the data-clock period; status read in both maps; the four bytes of G12; start, voice, pause | 30 M | 2.3 s |
| **T8** save state | I8 on every variant, saving at every sample of a 256-sample run | 256 samples x 256 save points per variant, plus read and rewrite of every word of the map (3, 3, 5, 26, 17 words, design figures). [COMPUTED] `65,536` sample-runs x per-sample cost with the enable on every cycle (48 for 5205 at `/48`, 48 for 5218, 20 for 6585 at `/20`, 512 for 6258 at `/512`, 132 for 6295 with `SS = H`; sum 760) = 49,807,360 | 49.8 M | 3.8 s |

**Total of the mandatory suite**, [COMPUTED]: `2 + 0.1 + 205.5 + 13 + 40 + 372.5 + 30 + 30 + 49.8 = 742.9 M cycles` =
**57.1 s**, within the 60 s of R5 with no margin: nine parts, `T2` and `T5` in 49 parts each, the longest part `T4` at
3.1 s; if the total ever breaks 60 s the lever is partitioning, never less coverage (the exhaustive `T2` and `T5` alone
prove the law in every state without a reference); the optional `T3` at depth 5 (+19.4 s) runs only when `T2` and `T3`
are green. Every run prints, in order: head line (tag, RTL, reference, compile parameters, all constants), validity
invariants, `expected` / `taken`, numbers, verdicts, runs / cycles / duration / cycles/s, stopping after the invariants
if they are not all OK.

**Public repository**: only `T1`, extended (5.9): its gates (without the G14 count, which belongs to 5.7), plus I1, I5,
I8 from `T0`, the counts A6H/A6L, A6b, A7 from `T6`, A16 from `T7`, and two reduced `T5` checks (T5a, T5b, not the
exhaustive `T5`); `PASS`, `FAIL` or `INCOMPLETE` per check, a final count, non-zero exit if any check fails.

---

## 5.7 The STEP TABLE: the provenance decision, the extraction done, and the values

### 5.7.1 Provenance precondition - SATISFIED

The data books do not contain the table (verified on the images of every chapter of every variant, the theory pages,
the 1987 appendix, the indexes of both volumes and the 2004 datasheet of the 6585: neither the number of entries, nor
the values, nor `M(Ln)`; the search is not to be redone). Extracting it at the pins of a reference yields a datum of
someone else's implementation through a probe, so it was treated as a licence and provenance decision of the author, to
be taken before writing the decoder. **It was taken on 2026-09-29**, in the author's words:

> **"a black box: only the output is analysed, never the code, as done with the 68000"**

| Point | Content |
|---|---|
| Rule 1 | Measuring the pins of a reference is the **authorised method** of the project, the same used for the 68000 CPU against its reference and for the FM core against its own, over billions of cycles: the output is observed, not the code |
| Rule 2 | The 539 extracted bits ([COMPUTED] 49 entries x 11 bits) may sit in `rtl/`, and the measured table is the release default; the degenerate verification table is never compiled for hardware (5.8.1) |
| Rule 3 | Real silicon, manufacturer patents and die photos stay valid as future confirmation, no longer as a precondition; 5.7.2-5.7.3 run identically on real silicon, reading the sample on the analog output instead of a bus |
| Rule 4 | Every citation of the table repeats that gap 0 against those references is not a proof of correctness (5.5 corollary, 5.10 point 9): the proof is the green gates and `docs/07-sine-gate.md` |
| Fact: confirmed against the printed data | the three manufacturer amplitudes reproduced at -0.6 %, -1.2 % and +1.6 % on a declared +-10 %, periodicity exactly 6 (G13) |
| Fact: the form was not guessed afterwards | chosen within a family of rules declared before the run and derived from the printed formula alone (`[87]` p. 11), the winner set by measurement: [MEASURED] 49 steps of 49 for the per-term form, at most 32 for the whole single-truncation family (12, 18, 26, 32 for the four truncations tried). The per-term form is also known from general ADPCM literature, which is why it was declared inside a whole family beforehand: general knowledge as generator of hypotheses, measurement as discriminant |
| Fact: the count came out of a declared interval | the expected interval `[2, 32]` was declared beforehand and the measurement came out of it: 49 was not written to please the expectation |

These facts are cited beside the decision every time; the rest of 5.7 is the procedure to redo the extraction.

### 5.7.2 Setup common to all probes

| Setting | Rule |
|---|---|
| Common set-up | 4-bit mode, divider `/48` (8 kHz), reset released, a new run from reset for every measurement point (reading the step consumes a sample, which changes the step) |
| Reading the step without internal probes | after a prefix one `0000` is applied and the difference `d` of the new sample measured. The jump is the half step `S >> 3`, a truncation, so `d` gives `S` only to within 8 units (`S` in `[8d, 8d+7]`): `S = 16` gives `d = 2`, and so do `S = 17 ... 23`. (A formula `D = 2 x d` holds for the printed step `D`, not for the table number `S`, and is wrong by up to 8 units) |
| Fixing `S` exactly (what the extraction did) | for every step the vector of the 8 increments of codes `1000` to `1111` is measured (negative sign, away from full scale), and all integers `S` from 0 to 65535 that reproduce all eight with the per-term rule are searched; [MEASURED] on all 49 steps the solution set has width 0 (`S` unique): one code is not enough, eight are |
| Signature of a state | the 6 increments of the tail `0, 8, 0, 8, 0, 8`, to recognise a step twice; [MEASURED] it does not separate indices 0 to 4 (same half step, 2 units), which need the full vector |
| Away from the extremes | `Xcap` stays in `[1024, 3072]`; the step is raised without moving `Xcap` by the alternating ladder `0111, 1111, 0111, 1111, ...` (same magnitude, opposite signs); a run leaving the band is discarded and declared |

### 5.7.3 The probes, in order, with what they measure - and what they gave when run

Run on both references (5205: 1284 runs, 21.0 s; 6258: 1300 runs, 32.3 s), with the extraction-bench invariants
(identical runs give identical readings; readings do not depend on later codes) OK on both. **Result: the same 49-value
table and the same jump law**, 49 vectors of 49. The column "run as" names the routine of the extraction bench.

| Probe | Run as | Stimulus (one run per point, from reset) | What it yields, and [MEASURED] result | Runs |
|---|---|---|---|---|
| E1 step after reset | *closure A*, first sample | reset, one `0000` | `S[0]` (to within 8 units; exactly with the vector): jump +2, `S[0] = 16`, `D0 = 4 u`, agrees with G1. Otherwise the reference is wrong, not us: declared, and no other number of the extraction is taken | 1 |
| E2 formula weights | *closure A* + *check V* | reset, code `c` (each of 16), difference of the first sample | expected `q(c) = (-1)^B3 x (4*B2 + 2*B1 + B0 + 0.5) x D0`, with `D0 = 4 u` the values `+2, +6, +10, +14, +18, +22, +26, +30` and their negatives for `B3 = 1`: the 16 agree, sign symmetry exact on the 5205 (343 comparisons, 0 mismatches); confirms 5.2.2 and `(-1)^B3` at the pins | 16 |
| E3 `M(Ln)` from the minimum | *closure A*, *lock T*, *jumps S* | reset, `c`, one `0000`, read `d2` | an index jump, not a ratio: `-1` for magnitudes 0..3, `+2, +4, +6, +8` for 4..7, sign-independent (342 and 350 comparisons, 0 mismatches); the 12 apparent mismatches of A are [COMPUTED] transitions to indices 1..4, which the signature confuses with 0 | 16 |
| E4 orbit of every code | *climb B* | reset, `c` repeated `k = 1..64` times, one `0000`, read `d` | distinct values of `D(k)` before it stops = entries above the start; small codes go down to the floor, large ones use the alternating ladder; counted to the plateau (from step 47) plus the top, which a further `+8` does not move: **49**, identical on both, outside the interval `[2, 32]` declared beforehand | 16 x 64 = 1024 |
| E5 complete transition table | *jumps S* | for every step `Dj` of E4 (known prefix) and each code: prefix, `c`, one `0000` | `M` as an index jump `(Dj, c) -> Dj'`, [COMPUTED] at most `49 x 16 = 784` points: the value table and the index law of 5.8 | <= 784 |
| E6 sign dependence | *check V* | E3 and E5 for `(0,b2,b1,b0)` and `(1,b2,b1,b0)` | `M(0abc) == M(1abc)` for all 8 magnitudes: 8-entry jump table. No page says so; it changes the RTL width, so it was measured, not assumed | 16 |
| (none designed) | *analysis R*, outside the bench criteria | - | per term: 49 of 49 with `S` unique and increasing; the four single truncations: 12, 18, 26, 32. The measurement picks the form within the family declared beforehand | - |

**Rules for redoing it**: one code gives `S` only to within 8 units (use the 8-increment vector and the exhaustive
search); take E4 to the plateau and beyond; the reference's saturation does not falsify the extraction (5.3.1 rule 8):
discard the single out-of-band reading, not the run. **Cost**: about 1600 runs of about 70 samples at 48 cycles =
[COMPUTED] 5.4 M cycles = 0.4 s. One run, and good.

### 5.7.4 How the extracted table is verified - and what invalidates it

| # | Check | Expected | If it fails / result |
|---|---|---|---|
| V1 | `D0 = 4 u` (E1) against G1 | 4 | the reference is wrong, the extraction is void. [MEASURED] AGREES: `S[0] = 16`, `D0 = 16 / 4 = 4 u`, first jump `16 >> 3 = +2` |
| V2 | 100 `0000` from reset move the centre by `+200 u` = 244.1 mV | +2 u per sample | as V1 |
| V3 | 3-bit mode: `Dmin(3 bit) = 2 x Dmin(4 bit) = 8 u` (G2) | 8 | the 5205 reference has no 3-bit mode: checked only against the data book; the per-mode scaling stays a declared parameter |
| V4 | number of entries | 49 | [MEASURED] `N = 49` on both references, outside the interval `[2, 32]` declared beforehand: declared, and the measurement wins (reconciliation: G14). A new extraction giving another number contradicts two measurements and is declared, not accepted |
| V5 | monotonicity: the step grows with large magnitudes and shrinks with small ones (`[87]` p. 9) | monotone both ways | the reference contradicts the manufacturer: declared |
| V6 | the three sines (G13): 1228.8, 696.3, 2129.9 u p-p (+-10 %), period 6 | the three values | the strongest check, on the whole table; if it fails the table is wrong even if V1-V5 pass. [MEASURED] PASSES (`docs/07-sine-gate.md`): 1221 (-0.6 %), 688 (-1.2 %), 2164 (+1.6 %), period exactly 6; re-check in T1 |
| V7 | every extraction run stayed in `[1024, 3072]` | zero discarded runs among those used | a discarded run contributes to no value |
| V8 | two complete extractions give the same table bit for bit | identical | otherwise `BENCH NOT VALID`. [MEASURED] OK on both benches (I1, I2 at the head of both logs) |
| V9 | the form is not chosen afterwards: the family is declared before the run from the printed formula; the form reproducing most steps wins | one form reproduces all steps with `S` unique and increasing | [MEASURED] per term 49 of 49, `S` interval width 0; single truncation 12/18/26/32 of 49, `S` not increasing. If two forms ever reproduced 49, the choice would no longer be the measurement's and must be declared |
| V10 | two extractions on different, independent references agree | identical entry by entry | [MEASURED] 49 of 49 equal, same jump law, between a Verilog and a VHDL reference; if they diverged, neither would be taken |

**Clean-room note**: the extraction produces only numbers at the pins; no line of a reference is looked at, searched or
cited, and nothing is speculated about its inside - the method authorised by the author on 2026-09-29 (5.7.1), used on
the other chips of the project. **The mark that goes in the source beside the 539 bits (definitive text):**

> **49 entries [MEASURED]**, extracted at the pins of **two independent references** used as black boxes (md5 of the
> increments coinciding). The **number** of entries rests on the **plateau at the top**, a behaviour of those
> implementations. The table is **CONFIRMED against the printed data** by the **three manufacturer amplitudes**
> (-0.6 %, -1.2 %, +1.6 % on +-10 %, periodicity 6 exact). The **form** of the law comes from a **family of rules
> declared before the run**, derived from the formula printed by the manufacturer, with the **declared** help of
> general knowledge as a **generator of hypotheses** and the **measurement as discriminant** (49 of 49 against at most
> 32). **Gap 0 against those references is NOT a proof of correctness** of these values: the proof is the green gates
> G1, G2, G3 and G13.

**A coincidence to declare, not hide.** The number 49 coincides with one of the two dimensions that the synthesis notes
of a tool had exposed by accident on one of the references (R6). It does not come from there: it comes out of the climb
of 5.7.3, is reproducible from the log and the bench, and would have been written the same had it been different. The
declaration goes in the release too, where provenance is defended.

### 5.7.5 THE MEASURED VALUES - the table, the law and the widths, written out

[MEASURED], two independent references, same values (5.3). This section exists so that the bench needs no other file to
know the model. **The 49 step values `S`, index `i` from 0 to 48:**

```
 i :   0    1    2    3    4    5    6    7    8    9   10   11   12   13   14   15
 S :  16   17   19   21   23   25   28   31   34   37   41   45   50   55   60   66

 i :  16   17   18   19   20   21   22   23   24   25   26   27   28   29   30   31
 S :  73   80   88   97  107  118  130  143  157  173  190  209  230  253  279  307

 i :  32   33   34   35   36   37   38   39   40   41   42   43   44   45   46   47   48
 S : 337  371  408  449  494  544  598  658  724  796  876  963 1060 1166 1282 1411 1552
```

**The sample law**, for code `L = {B3, B2, B1, B0}` and the step `S` of the current index:

```
q  =  B2*S + B1*(S>>1) + B0*(S>>2) + (S>>3)          each term truncated ON ITS OWN
sign of q = minus if B3 = 1, plus if B3 = 0
predictor(n) = ovf( predictor(n-1) + q )            ovf = law of P_OVF (section 5.8.2 n. 5)
index(n)     = clamp( index(n-1) + DELTA[B2B1B0], 0, 48 )
DELTA[0..7]  = { -1, -1, -1, -1, +2, +4, +6, +8 }    does NOT depend on the sign
```

| Quantity | Value | [COMPUTED] |
|---|---|---|
| Number of entries | **49** | [MEASURED] |
| Width of an entry | **11 bits** | maximum `1552 < 2048 = 2^11` |
| Table constants | **539 bits** | `49 x 11` |
| Index width | **6 bits** | `2^6 = 64 >= 49` |
| Index adder | **7 bits** | 6 bits plus the sign of the jump |
| Jump table | **8 entries** | sign-independent ([MEASURED], E6 / check V of 5.7.3) |
| Register of the step in force | **11 bits**, holds `S` (= `4D`) | 5.2.2 |

**Values at reset:** index 0, hence step 16 (a constant, zero logic to load); predictor 2048. Index 0 is [MEASURED] on
the reference and [UNKNOWN] on the chip (5.4.1); predictor 2048 is [ASSUMED]. **Hand check, repeated by the bench as its
first check** ([COMPUTED], index 0, `S = 16`, 4-bit mode):

| Code | Terms | `q` | Expected |
|---|---|---|---|
| `0000` | `16>>3 = 2` | 2 | +2 units per sample = G1 |
| `0111` | `2 + (16>>2 = 4) + (16>>1 = 8) + 16` | 30 | `16+8+4+2 = 30` |
| `1000` | `16>>3 = 2`, minus | -2 | G3 |
| 3-bit mode, zero magnitude | `16>>2 = 4` (one shift less) | 4 | ratio `4/2 = 2` exactly = G2 |

**One table only, never replicated per channel - a constraint.** The 539 bits sit in one table shared by the channels,
read one address per clock (the last micro-step of the channel in turn, 5.2.2), with the attribute that keeps it in
logic. [COMPUTED] four copies for the 6295 would make 2156 bits, above which the fitter prefers a memory block and
`M10K = 0` would break by a writing choice; I9 catches it, but it must be avoided, not discovered.

---

## 5.8 Parameters and [UNKNOWN]s: the form in which the RTL is written so that absence does not block

### 5.8.1 Parameters needed by the bench - and which ones are synthesised

Naming rule: `P_` = RTL parameter, synthesised; `RM_` = bench-only constant, never synthesised (arbitration item C10).

| Name | Synthesised? | Values and default | Effect |
|---|---|---|---|
| `P_VER_TAPS` | YES | `0` (default) / `1` | At `1` an observation-only bundle (12-bit predictor, step index, step in force, captured nibble, sample strobe). At `0` the bundle sits in a disabled `generate`: it does not exist and costs no cell; area and timing are always measured at `0`. I6 proves that both give the same samples. |
| `RM_CHK` | NO, never | `0` (default) / `1`, always inside `ifndef SYNTHESIS` | At `1` it compiles the simulation assertion checkers (predictor band, one captured nibble per sample, index within `0..48`, consistent save state). |
| `P_TBL_SRC` | YES | `TBL_MEAS` (release default: the 49 values of 5.7.5) / `TBL_FLAT` | `TBL_FLAT` = degenerate verification table (all entries at the minimum step, identity update): for `T0` and `T2` sample `k` is then computable by hand in closed form, so the invariant holds by construction and validates the datapath independently of the values. Never compiled for hardware. |

**The ban on `TBL_FLAT` is enforced, not just written** (arbitration item V8), by three safeguards in this order:

| # | Safeguard |
|---|---|
| 1 | **Elaboration guard** (deterministic, independent of simulation, zero cells, fires before synthesis): outside the bench any value other than `TBL_MEAS` makes elaboration fail. `RM_BANCO` is defined only by the simulation benches (publicly: `sim/Makefile`), never by a synthesis project. In `rtl/` the guard is the instantiation of the non-existent module `RM_PARAMETRO_NON_AMMESSO` inside `ifndef RM_BANCO` (SPECIFICATION section 3.7); the same kind of guard refuses the DRAM value of the 6258 memory parameter (5.8.2 n. 25) |
| 2 | `$fatal` in an `initial` block, for a readable message in simulation; alone it would not do, since not every compilation goes through a simulation |
| 3 | a line in the project file fixing `P_TBL_SRC = TBL_MEAS` for the release build, so the value does not depend on a forgotten default |

### 5.8.2 The [UNKNOWN]s and the parameters: state, form in which the RTL is written, and how they close

| # | Datum | State | Parametric form and values | How it closes |
|---|---|---|---|---|
| 1 | Step-table values | CLOSED, [MEASURED] | `P_STEP_TBL[0..48]` = the 49 values of 5.7.5; `P_NSTEP = 49`; `P_STEP_W = 11`; 539 bits, one table, never replicated per channel | closed (5.7); real silicon as confirmation, not blocking |
| 2 | Step update law | CLOSED, [MEASURED] | `P_IDX_DELTA[0..7] = { -1, -1, -1, -1, +2, +4, +6, +8 }`, addressed by the 3 magnitude bits (8 entries); `P_IDX_CLAMP = 1`; held at 48 [MEASURED], held at 0 [COMPUTED] | closed |
| 3 | Index and predictor after reset | partly open | `P_RST_IDX = 0`: [MEASURED] on the reference (DIVERGENT on reset), [UNKNOWN] on the chip; `P_RST_PRED = 2048` [ASSUMED] | real silicon; harmless for the gates (`docs/07-sine-gate.md`) |
| 4 | 3-bit mode | open | `P_MODE` `{M4, M3, M_PIN}`; `P_MODE3_SHIFT = -1` [ASSUMED] (one shift less, double step); `P_MODE3_MAP` = `HIGH` (`{B3,B2,B1,0}`, 5205/5218) or `LOW` (`{B2,B1,B0}`, 6258). A scaling, not a bit mask | the 2:1 ratio is green by construction (G2: `q = 2` and `4` with `S[0] = 16`); the formula closes with a measurement of the second step on real silicon |
| 5 | Overflow law | open, one name | `P_OVF` `{WRAP, SAT, MSB_INJECT}`, one package value per variant: `WRAP` 5205 [READ], `MSB_INJECT` 5218/6258/6585 [INTERPRETATION], `WRAP` 6295 [UNKNOWN]; the `rmMSM6295` shell overrides with `SAT` by the author's decision (5.3.6), [NO MANUFACTURER SOURCE]; `SAT` is a default nowhere else | measurement where a reference exists, a declared choice elsewhere; a default taken from a reference measured on another variant is forbidden |
| 6 | Nibble capture, fixed or proportional (5205) | open | fixed oscillator periods (6 on the 5205) or one eighth of the sampling period, plus the edge (falling on the 5205, rising on the 6585) and the period count | identical at 8 kHz ([COMPUTED] 125/8 = 6 x 1/384 kHz = 15.625 us); matters only at 4 and 6 kHz, no page says; real silicon |
| 7 | Output instant of the 5205 | open | 2 fixed oscillator periods, or 1/24 of the period | as n. 6 |
| 8 | Capture of the 6585 at 32 kHz | open | one bit: `1` counts both oscillator edges (2.5 periods representable); `0` nominal, rounded to 2 ([COMPUTED] the other cases, 20/10/5, are integers) | real silicon |
| 9 | Step while reset is high | open | one bit: clear (default) or freeze | real silicon; the reference is divergent on reset |
| 10 | Re-assertion of the 5218 internal reset | open | at the first or the second latch pulse after the pin rises | the manufacturer's figure never shows it rising: real silicon only |
| 11 | Useful edge of the 6258 serial output | open | changes on rising, valid on falling (default, two witnesses of three), or changes on falling; half a serial period | real silicon or a third manufacturer source |
| 12 | 6295 attenuator coefficients | open | `P6295_ATT_NUM[0..15]` over 256 (`P6295_ATT_SHIFT = 8`), Horner's scheme on sums and shifts, no multiplier in any branch; default from the dB, declared approximate to 1 %: odd values 177, 89, 48, 24 | 9 one-channel runs (ratio of two outputs, same data); [COMPUTED] dB at 0.1 resolution leaves +-1.2 %, and gap 0 does not tolerate 1 % |
| 13 | Attenuation codes `1001`-`1111` | open | entries 9..15 of `P6295_ATT_NUM`, default equal to entry 8 (-24 dB), declared in the log | T6 |
| 14 | 6295 sum law of 4 channels | open | `P6295_MIX_LAW`: 0 limiting (default), 1 divide by 4, 2 both, 3 wrap; `P6295_MIX_W = 14` signed (recentred, `[-8192, +8188]`); limiting to `+2047 / -2048` on the centred value, before the return to 2048 | two runs: two channels with the same phrase, then two at full scale |
| 15 | Order and instant of the 6295 ROM read | open | `P6295_SLOT_OFS[0..3] = { 0, 8, 16, 24 }` oscillator periods, `P6295_ROM_LAT`, compute turn at `P6295_DEC_T0 = 30` [ASSUMED]; elaboration constraint `P6295_DEC_T0 >= P6295_SLOT_OFS[3] + P6295_ROM_LAT + 1` (no decode reads a byte in the clock it is written) | address-bus probe (T6); the value sequence does not change, only the pin-level comparison |
| 16 | 6258 status register | almost closed | `P6258_STATUS_MAP`: default the 1994 map (bit 7 only), alternative the 1987 map (pointer bits, voice, record/playback) | [MEASURED] the reference prints `80` at rest: measurement and paper coincide; the 1987 map is not the default (6 bits and a mux, no measurement) |
| 17 | The five pointer bits of the 6258 | open | initial index `{1'b0, ptr[4:0]}`, zero extension, default 0 (*"always enter L"*); indices 32..48 unreachable by command | a dedicated probe on the 6258 reference, or real silicon |
| 18 | Encoder quantisation (5218, 6258) | open and not closable | `P_Q_RULE = FLOOR`, `P_Q_SAT = CLIP7`, `P_Q_ZERO = CODE_0000`, plus the order of code emission and step update; all [ASSUMED] | no source, paper or black box: internal consistency only (T5), never gap |
| 19 | 6585 low-pass filter | open, not bit-exact by construction | `P6585_LPF` off by default: not synthesised, outside the module, no port; only datum `fCUT = fSAM / 2.5` (1.6/3.2/6.4/12.8 kHz) | a graph only; nobody pretends it is bit-exact |
| 20 | Predictor width | CLOSED | 12 bits on all variants, not a parameter (5.2.1) | closed |
| 21 | Alignment of the 6295 reference (14 bits) with our 12 bits | has a default | `RM_REF6295_SHIFT = 0`, `RM_REF6295_OFFSET = 0`, bench-only: centred values, one channel (5.3.2) | the three measurements of 5.3.2 at the head of the log, before the first comparison |
| 22 | 6295 channel state at phrase start | open | `P6295_PHRASE_RESET`: continue, recentre the predictor, recentre and clear the index (default, [ASSUMED]); a core port existing only on 6258 and 6295, about 4 LUT, zero flip-flops | two phrases in a row on one channel; [COMPUTED] with *continue* a phrase sounds different at every replay |
| 23 | 6295 attenuator rounding | open | `P6295_ATT_ROUND`: 0 arithmetic truncation at every Horner step (default, [ASSUMED]), 1 rounding up at no cost (carry-in of the same adder) | a case where the two laws differ by 1 |
| 24 | 6258 capture and output instants | open | capture at mid-period of `VCK` (falling edge), output on its rising edge (one-period latency), [ASSUMED] with the computation of 5.4.1 | they do not change the value sequence, no gap at risk; real silicon |
| 25 | 6258 DRAM cycle machine | DECLARED NOT WRITTEN | `P6258_MEM`: no memory (default), static memory or ROM (specified), DRAM outside the first delivery, refused by an elaboration guard (5.8.1) | dimensions known, instants not: inventing it is forbidden; the default blocks nothing |
| 26 | 6258 voice detector, internal ADC, debounce | open | detector threshold, count and delay; alignment of the 8 ADC bits on 12; debounce duration on the two commands; declared defaults of zero | not measurable in an FPGA: declared choices, no verdict |
| 27 | Which output of the 5205 reference is unconnected in the host core | open | no parameter: a boundary datum of the area measurement (5.0) that changes what is compared with 58.8 ALM | read from the instantiation in the host core, not in this repository: declared in the log, not guessed |

**Closing rule**: no parameter is a run-time `if`. All are compile-time constants inside `generate`, so compiling one
variant synthesises no logic of the others and the fitter numbers belong to that variant alone; the ceiling is measured
per variant, not on the sum.

---

## 5.9 The bench that exists, and what is reused of it

**In the public repository** (`sim/`):

| File | What it is |
|---|---|
| `sim/tb_t1.cpp` | T1 bench, no reference model: declared units and stimuli, FNV-1a fingerprint, `expected` / `taken` per probe (R1); `INCOMPLETE` gives no verdict and counts as a failure. The 22 checks: G1 and G3 (`0000` +2 u per sample and +200 u in 100; `1000` -2 u), G2 (20 zero codes on three bare cores `M4`, `M3/HIGH`, `M3/LOW`: ratio exactly 2), G4 (wraps mod 4096, no sample stuck at 4095), G13a-c (the three sines against `docs/07-sine-gate.md` and +-10 %, period 6), G15 (the same stream on 5218, 6585, 6258 and 6295 against the 5205), G12 (bytes `30 73 7F 4F` on the 6258 and from the 6295 ROM), A16 (6258: one sample per `VCK` period, one byte every two), A6H/A6L (6295 sample period `33 x n`), G19a/G19b (6295 rest 2048 with every code; active channel at `0h` and `8h`, rest unmoved, amplitude 1/16), A6b (6295 busy at `15 x n` after the 2nd byte, plus the synchroniser), A7 (busy falls within one sample after a stop), I8a/I8b (save state on 5205 and 6295), I5, I1, T5a (5218 analysis + synthesis on a ramp, declared error threshold 64 u), T5b (serial word: 12 pulses per period, MSB first, natural binary). A6, A7, A16 are named after the invariants of `docs/12-bus-and-commands.md`, Appendix A |
| `sim/rm_t1.sv` | T1 wrapper: one instance per shell (5205, 5218, 6585, 6258 with CPU bus, 6295) plus three bare cores for G2 (`P_MODE = M3` exists only for this); `P_TBL_SRC = TBL_MEAS` |
| `sim/Makefile` | `make test` (build with Verilator and run, a few seconds), `make lint` (Verilator `-Wall` on every shell and on the lint-only wrappers), `make clean`; `RM_BANCO` is defined here only |
| `sim/lint.vlt`, `sim/lint_wrap.sv` | lint waivers that are not defects, each with its reason; lint-only wrappers for the configurations that change the save-state map and for the parametric top |

**Used during development, not in the public repository** (they compile the black-box references):

| Bench | What it is |
|---|---|
| gate build and run scripts | always-new build folder, R4 tag, only the count of reference messages, no `-Wall`, reference taken from outside through an environment variable, unique logs never overwritten |
| reference lint waiver | `lint_off` on all reference files; it does not cover style warnings |
| wrappers of the three references | ports of the host-core instantiation (5205: reset, clock, enable, 2-bit select, 4-bit data, 12-bit sound, sample, interrupt, clock out; 6258: 13 ports, two clocks with two enables; 6295: 14-bit sound, 18-bit ROM bus) |
| interface stub of the references | ports only, no logic: our wrappers pass `-Wall` lint without compiling a single reference file - the key piece for the clean room |
| gate benches | every-phase probes, double judgement on the two readings of the printed edge, automatic answer to the 6258 data request, zero-latency synthetic ROM for the 6295 |
| step-table extraction | closure, climb, lock, jumps, check, arithmetic analysis (5.7.3); on the 5205 the nibble changes at mid-period and the sample is read at mid of the next, on the 6258 the grid restarts from START; it is what reruns on real silicon or a third reference |
| gap benches, 6295 benches | 5.5; 5.3.5 and 5.3.6 |
| listed by the design as to be added | the `T2` model (form from 5.2.2, values from 5.7.5, never from the reference); the state load with the one-hot word select (5.6; the save/reload path is exercised by I8a/I8b of the public T1); I9 and I10; `r<md5 of rtl/>` in the tag (in use in the development logs); the two 6295 delay probes on the reference with the declared window, and the three alignment measurements of 5.3.2; G19 (in the public T1, G19a and G19b) |

---

## 5.10 Final declaration: what remains NOT provable, and must be written in the release

1. **The step table and the update law have no manufacturer source**, but they are [MEASURED]: 49 entries extracted at the pins of two independent references giving the same values and jump law (5.7.5), provenance decided by the author on 2026-09-29 (5.7.1). Confirmed from outside by `Dmin = 4 u` (G1), the 2:1 ratio between 3 and 4 bits (G2), the sign direction (G3), monotonicity and above all the three manufacturer amplitudes (1228.8, 696.3 and 2129.9 u reproduced at -0.6 %, -1.2 %, +1.6 %, periodicity exactly 6; G13), the only check on the whole table. The single 49 values stay unverified by any independent source: three amplitudes are three constraints on 49 numbers.
2. **Gap 0 against the 5205 reference covers neither timing, nor sampling-clock shape, nor reset, nor the extremes**: there the reference is measured divergent from the manufacturer.
3. **The 3-bit mode cannot be compared with any reference** (no pin on the 5205 one): verified only by G2 and G13.
4. **The encoder of the 5218 and of the 6258 is not provable**: the quantiser rule is unpublished and no black box exists; only encoder/decoder internal consistency is verified.
5. **The 6295 mix law and attenuator coefficients are unpublished**: from the dB the ratios come out to 1.2 %, and gap 0 does not tolerate 1 %, so either they are measured at the pins (9 one-channel runs, two mix runs) or they stay declared parameters and the 6295 has no gap 0 on the mix. Decided and no longer open: sums and shifts (Horner, no multiplier in any branch), recentred chain (silence at 2048 with any attenuation, G19), limiting on the centred value.
6. **The 6585 low-pass filter exists only as a graph**: not bit-exact by construction; outside the chip boundary, or in a block declared non-bit-exact and excluded from the gap.
7. **The 6295 overflow behaviour is written nowhere** (28 pages, both editions): a declared choice, not a datum. The package value is `P_OVF = WRAP`, [UNKNOWN]; the `rmMSM6295` shell uses `SAT`, the author's decision of 2026-11-17 ([NO MANUFACTURER SOURCE]), motivated by measurements on the 6295 itself (5.3.6: a real phrase wrapped 53 times with `WRAP`, 0 with `SAT`, 0 on the 6295 reference). A default taken from a reference measured on another variant stays forbidden.
8. **No variant has manufacturer values for step and predictor after reset**: [MEASURED] on the reference the index is 0 (step 16), but on reset that reference is DIVERGENT, so for silicon it stays [UNKNOWN]; the predictor at 2048 is [ASSUMED]. The default moves no gate (5.4.1).
9. **The table was extracted from two references**, so gap 0 against them is not a proof of correctness of the table: their errors would enter our silicon unnoticed. The green gates are the only proof of correctness left and are reported first in every log and in the release; gap 0 remains the proof that our machine reproduces the same function, cycle after cycle, on a long stream.
10. **The provenance of the table is a decision of the author, not a technical conclusion**, recorded with date and words in 5.7.1; the release must carry it, with point 9 and the declaration on the coincidence of 49 (5.7.4).
11. **Not run, or not runnable**: on the 6295 reference the voice and busy delays are NOT MEASURABLE, and the alignment law is a declared default (the 6295 gap runs use `k = 0`); the 3-bit mode has no black box; the encoder has no reference; 5218 and 6585 have no reference and rest on the data book and the identity of the core. Run on our RTL: the T1 bench (22 checks, all PASS, public), the gap 0 runs on 5205, 6295 and 6258 (0 mismatches in band) and the 6295 gates of 5.3.5 and 5.3.6; none of the reference-based runs is part of the public repository.
