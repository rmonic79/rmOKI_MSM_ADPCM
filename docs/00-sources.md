# 00 - Register of sources

> What is available, where it comes from, how it is classified, what it covers and **what it does NOT cover**,
> including the exhaustive search for the quantisation step table (section 9: verdict and coverage).

## 1. Documents on hand

- **`[87]`**: OKI, *Voice Synthesis LSI Data Book*, 1987 edition (`1987_OKI_Voice_Synthesis_LSI_Data_Book.pdf`, 214
  PDF pages); p. 3 carries "Copyright 1987, Oki Electric Industry Company, Ltd.".
- **`[94]`**: OKI, *Voice Synthesis ICs*, 1994 edition (`1994_OKI_Voice_Synthesis_ICs.pdf`, 1123 PDF pages, the last
  three "MEMO", "NOTICE" and the back cover); the year comes from the file name, the page header is "OKI Semiconductor".
- **Class** of both: manufacturer. **Provenance**: bitsavers.org/components/oki/ (as recorded in the project notes,
  not re-verified); kept outside the repository, with the rest of the reference material.
- **Numbering**: in every document of `docs/`, "page" means **PDF page**, from 1. The printed page is the PDF page
  **minus 5** in both volumes, re-verified on every range used.

### 1.1 Third source (outside the repository)

**`FEDL6585-03`**: stand-alone OKI data sheet of the **MSM6585**, 16 pages, "Issue Date: Aug. 25, 2004", class
manufacturer, from `https://www.tvsat.com.pl/pdf/m/msm6585_oki.pdf`. Pages **2-14** use fonts that the local renderer
does not draw: **only pages 1 and 15 were used as a source**. Its REVISION HISTORY (p. 15) lists only changes of tool
names, package trade names and an IC name in a schematic: **no technical change** from the `[94]` chapter. It adds:
`384 kHz` confirmed for the MSM5205 (against the "348kHz" misprint of `[94]` p. 54), packages SOP24 and SSOP30, the
tool `AR207` in place of `AR76-202`. There are no other sources, and no source code of implementations of the chip,
among the reference material; the black-box references stay black boxes on the bench and are not read.

## 2. Where the chips are

| Topic | `[87]` | `[94]` |
|---|---|---|
| ADPCM theory, in formulas | **8-11** (the only theory pages of the two volumes) | **absent** (one sentence only: 208, 265, 335, 391; no appendix) |
| Product table | 13-15 | 8-13 |
| **MSM5205** | 26-31 | 42-52 |
| MSM5205, application notes | 168-169 | inside the chapter (50-52) |
| MSM5205, questions and answers | 193-195, 199-200, 212 | inside the chapter (46-49) |
| **MSM5218** | 32-40 | **420-437** |
| **MSM6585** (successor of the 5205) | **absent** (zero occurrences of "6585" in the 214 pages) | **54-62** (53 and 63 blank) |
| **MSM6295** | 41-51 | 64-79 |
| **MSM6258 / MSM6258V** | 115-152, application note 177 | 438-494 (483-494 are schematics only) |

## 3. What they cover

- The **ADPCM method in formulas** (`[87]` p. 9-11): difference, coding, quantisation, reconstruction, width update,
  meaning of the code bits, the reason for the half step; the **analysis side (encoder)** contains the whole decoder,
  and the step is updated from the code just emitted.
- For each chip: pins, block diagram, clock dividers, data format, commands and status, electrical characteristics,
  bus timing, **timing diagrams** (reset, capture, output, CPU synchronisation; the whole 5218 grid in fosc periods;
  the stand-alone 6258 timing towards DRAM/SRAM/ROM); that the 5218/6258/6585, unlike the 5205, **have an overflow
  protection** (not **how** it works); the three sine waves of the 5205 and the 5 mV invariant, which serve to
  **validate the bench** (docs/07-sine-gate.md).

## 4. What they do NOT cover

- **The numerical table of the quantisation steps**: printed in none of the 1337 pages of the two volumes, nor in the
  6585 data sheet. The number 49 does not appear. **Search closed: section 9.**
- **The values of the function `M(Ln)`** that updates the width (only the symbol), and **how the four bits of `Ln`**
  are derived from `dn/Δn` (thresholds, rounding, saturation).
- **The formula of the 3-bit mode** (weights of the two magnitude bits: 5205 and 6258 imply different things);
  internal widths, rounding, order of the operations in the computation.
- **The mechanism** of the overflow protection (5218, 6258, 6585): declared, not described. The only sentence about a
  mechanism in both volumes is `[87]` p. 30, "catched and re-routed as the MSB".
- **The overflow behaviour of the 6295**: never stated, in none of the 28 pages of its chapter, in neither edition.
- The width after reset, on any variant: of the 6258 "initial pointers" P0-P4 (to be kept low) `[94]` p. 479 only says
  that at "H" they **change the amplitude of the waveform in playback**.

## 5. How it was read

Tags: `[READ]` / `[IMG]` read on the **image** of the page; `[OCR]` read only from the text layer of the PDF, **not**
verified on the image; `[COMPUTED]` not printed, computed from printed values with the formula beside it; `[ASSUMED]`
our hypothesis, declared as such, **not a datum**; `[UNCERTAIN]` / `[ILLEGIBLE]` doubtful glyph / unreadable number.
The two PDFs are scans with a text layer, reliable on prose but **not** on tables (shifted columns) and without the
figures; the pages were therefore rendered to images and read as images.

### 5.1 Pages read as images - complete list

**`[87]`**: 8-12 (theory and formulas), 29-30 (5205: S1/S2 table, overflow note, "DISTINCTION BETWEEN MSM5218 AND
MSM5205", oscillator), 34 and 38 (5218: DC/AC, Figure 3), 41-51 (6295), 85, 115-117 and 129-152 (6258), 168-177
(application notes, including p. 176 Fig. 8, 12-bit serial output), 190-201 (Q&A, the sine waves on p. 199-200).
**`[94]`**: 4-5 (CONTENTS), 8, 10, 19, 27 (product tree, typical characteristics, tools, packaging), 42 and 44-49
(5205, with "Precaution" / "SN ratio" and the time chart), 53-63 (6585), 64-80 (6295), 420-437 (5218), 444, 448, 449,
454-457 (6258 CPU version; 454-457 rotated or landscape), 458-494 (6258 / 6258V, pins to schematics); 467 and 481 at
full resolution. Every other page was seen at "contact sheet" level (section 9.2).

## 6. Reliability: the two editions do not coincide

- **6295**: different clock, intervals and delays; `[94]` is self-consistent, `[87]` is not (its figure on p. 49
  contradicts its note on p. 48), and its first 6295 page carries the **"Preliminary"** stamp.
- **6258**: three bus timings change; the status register is described in two ways; the recording figure of `[94]`
  contradicts its own command table; `DASO` is valid on the **falling** edge of `SOCK` in 1987 and "changes on the
  **rising** edge" in 1994; `OVF` changes description.
- **5205**: no timing discrepancy, but `[94]` p. 54 prints "**348kHz**" (misprint for 384 kHz: `[94]` p. 10, 44-45 and
  the 2004 data sheet), and `[94]` p. 45 admits the 768 kHz crystal (up to 16 kHz sampling), `[87]` p. 29 does not.
- **5218**: Figure 3 is **identical** in the two editions; inside `[94]`, `fosc` "386 ~ 768 kHz" in the table (p. 421)
  against the "384 kHz" resonator (p. 424, 425, 431, 432, 435).
- **Inside a single volume**: `[87]` p. 139 CONDITION `WR = L` against its own table; `[94]` p. 469 Table 4 cell "d";
  `[94]` p. 477 A14 against Figure 20, which draws A13; `[94]` p. 473 "thirteen bits" against 18 clock pulses; `[94]`
  refers to "Figure 34" for the mute, which is Figure 33; `[94]` p. 78 figure "+" against text "=".
- **Between two of our readings**, still to be closed: whether the **3.9 µs** of `[87]` p. 129 are the **period** of
  `SOCK` or only its **low phase**.

## 7. Not yet read

### 7.1 What has since been read

As images: the 6585 chapter (`[94]` 54-62, p. 54 with 1600 dpi crops), the 5218 chapter of `[94]` with `[87]` p. 38,
the 6295 chapters of both editions, the theory (`[87]` p. 8-12), all 61 pages of the stand-alone 6258.

### 7.2 What really remains unread (or read only at low resolution)

| What | Where | State | Needed for |
|---|---|---|---|
| Opening of the 6258 chapter of `[94]`: description, features, **numbered pinout**, AC table of the **stand-alone** version | `[94]` p. 438-443, 445-447, 450-453 | "half page" level | pin number <-> signal of the 6258; the doubtful value `tSRR` |
| Opening of the 5205 chapter | `[87]` p. 26-28; `[94]` p. 43, 50-52 | "half page", not transcribed | nothing critical |
| Body of the 6258 chapter of `[87]` | `[87]` p. 118-128 | "half page", not transcribed | DC tables and pinout |
| 5218 chapter of `[87]` | `[87]` p. 32-37, 39, 40 | "half page" (34, 38 as images) | comparison of editions |
| Application notes and Q&A of `[87]` | `[87]` p. 166-198, 201-212 | "half page" (176, 193, 199, 200 as images) | application data; **no Q&A touches the step** |
| `FEDL6585-03` p. 2-14 | source 1.1 | **rendered but illegible** | nothing (same content as `[94]`) |
| All the other chips | `[87]` 52-114, 153-165; `[94]` 80-419, 495-1120 | "contact sheet" | **not relevant** |

**None of these pages lies on the path of the ADPCM core**: the gap that remains (section 9) is on no page at all.

## 8. Consequences for the project notes

Checked against the data books, the core differs between variants in at least five points - overflow (the 5205 wraps,
the 5218/6258/6585 protect, the 6295 is not stated), bits per sample (3 or 4 on 5205, 5218, 6258; only 4 on the 6295
and the 6585, which has no `4B/3B` pin), nibble order (`D0-D3` first on the 6258, the reverse on the 6295, `[94]` p. 467
and p. 481), DAC width (10 bits on 5205/5218/6258, 12 on 6295/6585) and nibble capture point (falling edge, fixed, on
the 5205; rising edge, proportional to fs, on the 6585) - plus dividers and `S1/S2` map, different on 5205 and 6585.

## 9. VERDICT on the quantisation step table - search CLOSED

### 9.1 The verdict

**THE QUANTISATION STEP TABLE IS NOT PRINTED**: not in the **214** pages of `[87]`, the **1123** of `[94]`, the 16 of
`FEDL6585-03`, **in no form**: no Δ list, no table indexed by `Ln`, no index increment/decrement (+2/-1 kind), no state
machine or plot of the step, no multiplier per `Ln`, no subset, **not the number of entries**, no minimum, no maximum.

**`M(Ln)` appears only as a symbol**, in `[87]` p. 10 and p. 11, inside `Δn+1 = Δn·M(Ln)`, with the sole gloss
"(where M(Ln) is the Ln function format)": the manufacturer writes that line **and stops there**. **The number 49
appears on no page of either volume** (the only "49" in the 5218 chapter is inside "49.5 µsec"). A "49-step table"
assumed in the early project notes had **no printed source** and is treated as non-existent: the number of entries
comes from the measurement (docs/06-step-table.md).

**Consequence**: the table **is measured on the bench, not transcribed**. The project rule "the bench is the source,
not the paper" is here **not a preference of method but the only way**: the manufacturer never published it.

### 9.2 Where it was looked for - so that nobody repeats the search

**Coverage: 100 % of both volumes, 1337 pages.** Every page seen at least as a contact sheet (4x5 sheets, ~240 px per
page: blocks and **numeric grids** are visible, the numbers are not); the chapters of the five chips of the family as
2x2 montages (~666 px) or at full resolution (160-190 dpi, crops at 400-1600 dpi).

- **Indexes and appendices**: the CONTENTS of `[87]` p. 4 and `[94]` p. 4-5, entry by entry: **no entry can contain
  the table**. **`[94]` has no appendix** (zero occurrences of "appendix"). The **APPENDIX of `[87]`** (p. 166-212) is
  application circuits, the voice library and **12 Q&A** (duration/quality, DA precision, 5218->5205 noise, frequency
  response, class A/B, sine wave, reset, Chebyshev filters, impedances): **none touches the quantisation step**.
- **Four automatic screenings of the text layer of all 1337 pages, all empty** (every flagged page then looked at as
  an image): (1) keywords `quantiz`, `step`, `width`, `M(L`, `M (L`, `algorithm`, `adaptive`, `multipl`, `coeffic`,
  `encode`, `decode`, `appendix`, `delta`, `1.6`, `0.9` - `M(L` **only** in `[87]` p. 10-11, `quantiz` only in prose
  (`[87]` 9-11, `[94]` 208, 265, 335, 391, 510); (2) pages with >= 60 numbers: voice address lists, pin, package and
  electrical tables; (3) runs of >= 11 strictly increasing numbers (the signature of a Δ table): only `[87]` 4, 16, 18,
  85 and `[94]` 4, 113-122, 669, 821, 967, 973, all index, package, pad-map or address pages; (4) pages with >= 9 long
  table rules (24 in `[87]`, 10 in `[94]`): pin and AC/DC tables.
- **Chapters checked one by one**: 5205 (`[87]` 26-31, `[94]` 42-52), 5218 (`[87]` 32-40, `[94]` 420-437), 6585 (`[94]`
  54-62 **and** the 2004 data sheet), 6295 (`[87]` 41-51, `[94]` 64-79), 6258 (`[87]` 115-152, `[94]` 438-494), theory
  (`[87]` 8-12): **in none of them**. The 6585, the only chip with a recent stand-alone data sheet, was the best
  candidate **and did not close the gap**: it does not even repeat or cite the ADPCM formulas.
- **Cross-references**: `[94]` p. 481 refers to "ADPCM data of **P.29**", which **does not resolve** (printed p. 29
  is the QFP drawings in `[94]` and the 5218 DC/AC in `[87]`). The 5218 chapter of `[94]` cites only its Figures 1-18.
- **External routes excluded on principle**: `[87]` p. 129 states that the OKI ADPCM **is not G.721** and takes no
  u-LAW/A-LAW ("the device cannot fully replace an ADPCM CODEC"): **no public standard can supply the table**.

### 9.3 The only quantitative hint in print

The paragraph "**DA converter SN ratio improvement method**", printed **twice, identical** (`[94]` p. 46 for the 5205,
p. 429 for the 5218; reduced in `[87]` p. 193): **100 samples** of code `0000` at 4 bits shift the centre of the
output by **about 250 mV** at VDD = 5 V; at **3 bits** **50 samples** suffice.

- **[COMPUTED]** 2.5 mV per sample at 4 bits, 5.0 mV at 3 bits: **the 3-bit step is twice the 4-bit step** (two
  independent pages). With VDD = 5 V and a 12-bit predictor, 1 unit = 1.2207 mV; since with code `0000` the jump per
  sample is `½Δ`, **Δmin ≈ 4 units on 12 bits** at 4 bits and **≈ 8** at 3 bits.
- **[ASSUMED]**, two: (a) during a run of `0000` the step **stays at the minimum**; (b) the 12-bit predictor -> 10-bit
  DAC link is a **pure truncation**. The data book states neither; the printed numbers are "**about** 5 mV" and
  "**about** 250 mV". -> **An order of magnitude for a sanity check of the bench, not a value for the RTL**, and
  **a single point** of the table: everything else remains unknown.

The other hints (sine waves `[87]` p. 199, byte packing `[94]` p. 481, declared stream compatibility of 5205/5218/
6258/6295) are **known responses of the real chip**: they **validate the bench before its numbers are trusted**.

## 10. The full readings

One file per reading, outside the repository, with the cell-by-cell transcriptions that `docs/` summarises: MSM5205;
MSM6295 timing; MSM6258 CPU version; MSM5218; MSM6258 stand-alone (61 pages); MSM6295 commands (both editions);
MSM6585 (with `FEDL6585-03`); theory and analysis side (with the 6258 recording path); the search of section 9.

## Public sources and the black-box references

The RTL of rmOKI_MSM_ADPCM is derived from the manufacturer data books `[87]` and `[94]` and from measurements taken
at the pins of black-box reference models, one per chip where one exists. Those models are not part of this repository and are not
named: only their outputs were observed. No third-party RTL or emulator source code was read.
