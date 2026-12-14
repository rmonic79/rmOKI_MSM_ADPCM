# SPECIFICATION - rmOKI_MSM_ADPCM: the entry point

> **What this file is.** The document **from which one starts** to write the RTL of the OKI/MSM ADPCM family, for a writer
> who has **only this repository**: no data book (the PDFs are outside version control), no black-box reference (kept
> outside the repository, GPL), nobody to ask. Read **this file**, then the five sections, then write.
>
> | File | What it delivers |
> |---|---|
> | `docs/10-core.md` | the ADPCM core: canonical code, sample computation, overflow, step machine, single-adder sequencer, save state, invariants I1-I9 |
> | `docs/11-timing-and-reset.md` | timing wrapper and reset of **5205, 5218, 6585**: dividers, `VCK`, capture and output instants, three reset machines written edge by edge, the 5218 analyser side, the 6585 filter |
> | `docs/12-bus-and-commands.md` | bus wrapper of **6258/6258V and 6295**: pinouts, registers, commands, 31 rows of bus timing, internal RAM, phrase table, attenuator, bit-by-bit state inventory |
> | `docs/13-parametric-structure.md` | file tree, ports of the five shells, `generate`, `.qsf`, `.sdc`, area and timing estimate, save state, Quartus measurement projects |
> | `docs/14-verification.md` | bench: seven rules, nine validity invariants, eighteen green gates, operational definition of gap 0, target suite, extraction procedure |
>
> **Supporting documents** in `docs/`: `00-sources.md` (source register and gaps); **`06-step-table.md`** (the step table
> **measured at the pins**: 49 entries, the index law, the logs to redo the run); **`07-sine-gate.md`** (the table's
> **acceptance gate**: three manufacturer sine waves, **CONFORMING**, maximum deviation **1.6 %** on a declared **+-10 %**,
> 6-sample periodicity **exact**). The other notes (data-book readings, critique of the readings, cycle gates on the three
> black-box references, ports of the 6258 reference, project constraints, review and arbitration record) are development
> notes outside this repository, cited by content; every arbitration decision falling in this file is applied.
> **Precedence**: where this file corrects a section, this file holds, and section 0 names the superseded point (whoever
> writes a module opens that module's section); where this file says nothing, the section holds.
>
> **Tags**: `[READ]` printed in the data book, with the page · `[COMPUTED]` with the formula beside · `[MEASURED]` at the
> pins, with the log · `[INTERPRETATION]` our reading of an ambiguous line, with the proof · `[ASSUMED]` our declared choice
> · `[UNKNOWN]` not known, with the parametric form beside. `[87]` = OKI data book 1987 (214 pages), `[94]` = OKI data book
> 1994 (1123 pages); pages are PDF pages, for provenance only.

---

## 0. READ FIRST: the step table is NO LONGER unknown

The five sections declare `[UNKNOWN]` the size, values and update law of the step table. `docs/06` **measures them at the
pins** of **two independent black-box references** (5205 and 6258), in two different languages: **the same 49 values** and
**the same jump law**. `docs/07` confirms the **whole** table against **three amplitudes printed by the manufacturer**
(`-0.6 %`, `-1.2 %`, `+1.6 %` on `+-10 %`, exact 6-sample periodicity). **The RTL is written with the table inside.** Ten
corrections follow, 0.1-0.8 in the core, 0.9 (6258 rate) and 0.10 (6295 chain) in the wrapper; each names the points of the
sections it supersedes, and sections 1.3, 1.4, 2.2, 3.2, 3.5 and 3.7 name the others.

### 0.1 Correction 1 - the number of entries is **49**, not "at most 32"

`[MEASURED]` `docs/06`, climb B: 48 distinct vectors up to the plateau plus the top = **49 entries**, identical on the two
references, out of an expected interval `[2, 32]` declared **before** the run. The ceiling of 32 (`docs/10` sections 7.1
and 13, `docs/14` `G14`, `docs/13` section 4.6.1: *"the 49 is to be treated as non-existent"*) was a `[COMPUTED]` from the
five 6258 command bits `P0`-`P4` (`[READ]` `[94]` p. 479, "initial pointers") **read too broadly**: they choose **the
starting state among 32**, not the table length. So `P_NSTEP = 49`, `IXW = 6`, and row V4 of `docs/14` (declare `N > 32`,
never accept it silently) is executed here. The tags stay separate: the **49** is `[MEASURED]` (coinciding md5 of the
increments); that `P0`-`P4` do not contradict it is `[INTERPRETATION]`, resting on the `[ASSUMED]` "initial pointer = step
index" (`docs/12` section 1.12.5), whose fall would drop the reconciliation, **not** the 49. The 49 includes the **plateau at
the top**, a behaviour of the two implementations, not a printed datum (`docs/07` confirms the whole table). It also
coincides with a dimension accidentally exposed by synthesis notes kept in the development notes: **it does not come from
there** (climb B, reproducible from the log), and the coincidence is declared, also in the release (section 7.8).

### 0.2 Correction 2 - the arithmetic law is **per term**, not a single truncation

`[MEASURED]` `docs/06`, analysis R, code `L = {B3,B2,B1,B0}`, `S` = value of the entry:

```
    q  =  B2 * S  +  B1 * (S >> 1)  +  B0 * (S >> 2)  +  (S >> 3)        minus sign if B3 = 1;   X(n) = X(n-1) + q
```

**Each term is truncated on its own.** `S` is the data-book step times 4 (`4D = S`, `2D = S>>1`, `D = S>>2`, `D/2 = S>>3`):
the printed formula (`[READ]` `[87]` p. 11) with `D = S/4`. `[MEASURED]` the single-truncation closed form `|q| = D * (2m+1)
/ 2` (`docs/10` sections 5.2, 8.1, `docs/13` section 4.8.2, superseded) reproduces **at most 32 steps of 49** (12, 18, 26,
32 by truncation bit), the per-term form (`a = 0`) **49 of 49**, with `S` unique and increasing; the rule family was declared
in full before the run, from the printed formula alone. The forms coincide only for `S` multiple of 8 (the table has 17, 19,
21 ...). Hence `P_HALF_ROUND` **no longer exists** (the half step `S>>3` is always added, so invariant I6 of `docs/10` holds)
and the partial products are **right shifts** of `S`, with **no final shift**.

#### 0.2.1 The core micro-step table - **third draft, and this is the one to write**

Without it the core cannot be written: the step put into the old tables gives `q = 8` instead of 2 for code `0000`, failing
every green gate. **(1) The table holds `S`; `D` does NOT exist as a signal**, and the register is `s_cur` (a different
magnitude, not a new name): `[COMPUTED]` an intermediate `D` is wrong on **37 steps of 49**, since only **12** values are
multiples of 4 (16, 28, 60, 80, 88, 408, 544, 724, 796, 876, 1060, 1552); with `S = 17` it gives `q = 18`, the law **19**.
**(2) `acc` holds the magnitude of `q`**, not twice it (`docs/10` section 3): **no final shift**, the old `>>1` in `S5`
would halve every sample. **(3)** With `P_HALF_ROUND` gone, **the first micro-step is a LOAD**, with no carry in. **(4)
SEVEN micro-steps, not six** (28 on the 6295, against the 6 and 24 of `docs/10` section 8.3; nine states since the timing rework of 2026-09-29, `docs/10` section 8.1): the seventh takes the chain
`delta ROM -> adder -> clamp -> step ROM -> s_cur` out of one cycle, for one tick on a 99.9 % margin.

**Conventions.** `lc_r = {sgn, m[2], m[1], m[0]}` = canonical code (`docs/10` section 2.2), `lc_r[3]` = sign; 4-bit mode
`m = {B2,B1,B0}`, 3-bit mode one bit forced to zero by `P_MODE3_MAP` (`HIGH` = `{B3,B2,B1,0}` on 5205/5218, `LOW` =
`{B2,B1,B0}` on 6258). `s_cur`: `P_STEP_W = 11` bits per channel (`P_D_REG = 1`), reset value `P_STEP_TBL[P_RST_IDX] = 16`.
`base = mode3 ? P_MODE3_SHIFT : 0` (section 0.6). Operand B on **12 bits**: `sh(k) = s_cur >> k` for k = 0..3 and, only if
the 3-bit mode is synthesised, `sh(-1) = s_cur << 1`. `acc` is `W_ACC` = **13** bits and the shared adder `W_SUM` = **15**
(12 and 14 on 6295 and 6585, which lack the 3-bit pin). `ovf()` = the `P_OVF` law (`WRAP` / `SAT` / `MSB_INJECT`) on 12 bits.

| State | `st` | Operation | Operand A | Operand B | Carry in | Register written |
|---|---|---|---|---|---|---|
| `S0` | `0` | idle: waits for `ld_stb` | inactive | inactive | - | on `ld_stb`: `lc_r <= lc(ln_i)`, `ch_r <= ch_i`, `st <= 1` |
| `S1` | `1` | **load** of the half step | `0` | `sh(3 + base)` | **`0`** | `acc` |
| `S2` | `2` | term of bit `m[0]` | `acc` | `m[0] ? sh(2 + base) : 0` | `0` | `acc` |
| `S3` | `3` | term of bit `m[1]` | `acc` | `m[1] ? sh(1 + base) : 0` | `0` | `acc` |
| `S4` | `4` | term of bit `m[2]` | `acc` | `m[2] ? sh(0 + base) : 0` | `0` | `acc` |
| `S5` | `5` | sum to the predictor | `pred[ch_r]` extended to `W_SUM` (sign-extended if `P_SIGNED`, zero-extended otherwise) | `{{(W_SUM-W_ACC){lc_r[3]}}, (lc_r[3] ? ~acc : acc)}`, **extended with `lc_r[3]`, NOT with zero**: `acc` is unsigned, and with zero extension `pred = 0, acc = 2, lc_r[3] = 1` gives `sum = 8190` instead of `-2`, so the upper overflow fires on an **underflow** and the lower one never. Invisible on the 5205 (`WRAP` takes `sum[11:0]`), **fatal on 5218, 6258, 6585** and on the 6295 with `P_OVF != WRAP` (`docs/10` section 6.2) | **`lc_r[3]`** | `pred[ch_r] <= ovf(sum[11:0])` |
| `S6` | `6` | index update, on an **own adder** of `IXW+1 = 7` bits | `idx[ch_r]` | `P_IDX_DELTA[m]` | `0` | `idx[ch_r] <= clamp(sum, 0, 48)` |
| `S7` | `7` | load the step of the **next** sample (**no adder**) | - | - | - | `s_cur[ch_r] <= P_STEP_TBL[idx[ch_r]]` ; `st <= 0` |

**Binding notes, all ten needed.** (1) **`S1` is a load** (operand A and carry at zero) **through the shared adder**: no
second load path onto `acc`. (2) **`S5` has no shift**; the negation `~acc` with carry in `lc_r[3]` sits on the **same LUT
level** as the mux. (3) **`acc` holds the magnitude of `q`**. (4) **The table holds `S`**. (5) **`S2..S4` are never
skipped** when their bit is zero: fixed length, **3-bit** sequencer, eight states. (6) **`S6` has its own 7-bit adder**
(about **3 ALM**): on the shared one, two muxes on 15-bit inputs would add **one level to the longest cone**, the trade
forbidden by priority 1. (7) **`S7` reads the step ROM from the `idx` REGISTER**, never from a combinational `idx_next`:
paths `P3` (`lc_r -> delta ROM -> 7-bit adder -> clamp -> idx`, 2 levels plus a 7-bit chain) and `P4` (`idx -> step ROM ->
s_cur`, 1 level, no chain). (8) **`S` in `S1` comes from `s_cur`**, loaded in `S7` of the previous sample (16 at reset): no
ROM read in `S1`. (9) **`out_stb` is independent of the sequencer**: `pcm_r[ch] <= pred[ch]` when `out_stb` is high, in
**any** state; `busy_o` is high in `S1..S7`. (10) **`ch_r` exists only with `P_NCH > 1`** (otherwise `[ch_r]` are wires).

**CHECK** `[COMPUTED]`, index 0, `S = 16`, 4-bit mode: `0000` gives `S1 = 16>>3 = 2` then `+0 +0 +0`, `acc` = **2**; `0111`
gives `2 + 4 + 8 + 16` = **30** = `16+8+4+2`. 3-bit mode (`base = -1`), zero magnitude: `S1 = sh(2) = 4`, **exactly twice**,
with either map. So `G1`/`I1`, `G2`/`I3`, `G3`/`I2` (direction = `lc_r[3]`, used only in `S5`), `V1` and `I6` (`sh(3+base)`
always added in `S1`) hold by construction (section 0.5), and `G13` has passed with this law (`docs/07`).

**Operand mux.** `M4` or `M3` (constant base): 4 shifts plus zero = **5 inputs**, 11 bits (`M4`) or 12 (`M3`), **1** LUT
level. `M_PIN` (base from the pin): `s_cur<<1`, `s_cur`, `>>1`, `>>2`, `>>3` plus zero = **6 inputs**, **12 bits**, **2**
levels (`[COMPUTED]` 5 distinct bits plus zero plus the select = 8 inputs on a **6**-input ALUT; `docs/10` section 8.2
counts one). **Not a risk**: cone `P1` with `M_PIN` and `P_OVF != WRAP` is **3 levels plus a 15-bit chain**, about `3 x 0.7
+ 1.4 = 3.5 ns` plus uncertainty and setup on **10.417 ns**, with the four `[ASSUMED]` of `docs/13` section 4.8.4 (section
2.0). **Levers already chosen, in order**: (1) split `S5`, moving the overflow correction into an **eighth** micro-step (**12
flip-flops**, one level less; `st` becomes 4 bits or `S7` is merged); (2) **register operand B** (**12 flip-flops**, removes
the first level). Nothing else is touched, **`P_D_REG` included**: it is 1 to keep the ROM out of the cone.

### 0.3 Correction 3 - widths: `P_STEP_W = 11`, `W_ACC = 13`, `W_SUM = 15`

`[MEASURED]` The measured table, index `i` = 0..48:

```
  i :   0    1    2    3    4    5    6    7    8    9   10   11   12   13   14   15
  S :  16   17   19   21   23   25   28   31   34   37   41   45   50   55   60   66
  i :  16   17   18   19   20   21   22   23   24   25   26   27   28   29   30   31
  S :  73   80   88   97  107  118  130  143  157  173  190  209  230  253  279  307
  i :  32   33   34   35   36   37   38   39   40   41   42   43   44   45   46   47   48
  S : 337  371  408  449  494  544  598  658  724  796  876  963 1060 1166 1282 1411 1552
```

`[COMPUTED]` Maximum 1552 -> **11 bits** (the constraint `7.5 * max <= 2047`, i.e. `max(D) <= 272`, of `docs/10` section
7.2 falls: the true maximum is `D = 388`). `|q|` maximum at 4 bits: `1552 + 776 + 388 + 194 = 2910` (12 bits); at 3 bits only
**two** magnitude bits plus the half step: `(S<<1) + S + (S>>2) = 3104 + 1552 + 388 = 5044` (13 bits) with the `HIGH` map
(5205, 5218), `S + (S>>1) + (S>>2) = 1552 + 776 + 388 = 2716` (12 bits) with `LOW` (6258). Sum to the predictor: `-2910 ..
+7005` (14 bits signed) at 4 bits, `-5044 .. +9139` (15 bits signed) at 3 bits. So `W_ACC = 13`, `W_SUM = 15` with the 3-bit
pin (5205, 5218, 6258), `12` and `14` on 6295 and 6585: derived `localparam` (section 3.1). **The area does not change order
of magnitude**: 49 entries on 6 address bits fit **one 6-input ALUT per output bit** (11 ALUTs at one level, about **5.5
ALM**), the delta table has **8 entries**, the index adder 7 bits: **about 11 ALM** in all, less than the 18-20 of `docs/10`
section 11.3. The 539 bits are **above the threshold where Quartus prefers a memory block**: the attribute of section 2.2 is
mandatory.

#### 0.3.1 `rtl/rmOKIADPCM_steps.svh` - the file, written in full

It opens with the mark of section 2.3, in full, and holds `P_NSTEP = 49`, `P_STEP_W = 11`, `IXW = $clog2(P_NSTEP)`;
`logic [P_STEP_W-1:0] P_STEP_TBL [0:P_NSTEP-1]` = the 49 values of section 0.3 as `11'd` constants; `logic signed [4:0]
P_IDX_DELTA [0:7] = '{-5'sd1, -5'sd1, -5'sd1, -5'sd1, +5'sd2, +5'sd4, +5'sd6, +5'sd8}`; `P_RST_IDX = 0` and `P_IDX_CLAMP = 1`
with their tags (section 0.4); the three elaboration checks of section 5 step 1. It supersedes the 32-entry, all-zero draft
of `docs/13` sections 4.4.1, 4.6.1; declared ranges **`2..64`, default 49** (`2..32` / `1..32` made the measured value illegal).

### 0.4 Correction 4 - `M(Ln)` is measured, and depends on the magnitude only

`[MEASURED]` `docs/06` (closure A, confirmed by T, S and V: 561 predicted increments, **0 mismatches** on both references; no
sign dependence over 342 and 350 comparisons): `i' = i + DELTA[m]`, `m = {B2,B1,B0}`, `DELTA = {-1, -1, -1, -1, +2, +4, +6,
+8}`, held at 0 and at 48. So `P_IDX_DELTA` has **8 entries** on the magnitude bits (the choice `docs/10` section 7.3 left
`[UNKNOWN]`). `P_IDX_CLAMP = 1` has **two tags**: top stop (48) `[MEASURED]`, bottom stop (0) `[COMPUTED]`; "wraps" stays an
unused value. `P_RST_IDX = 0` has **two tags, both written**: `[MEASURED]` **on the 5205 reference** (`S = 16` after reset),
**NOT confirmed on the chip**, because reset is exactly where that reference is declared **DIVERGENT** from the data book
(V5, V6 of its gate): **for the silicon it stays `[UNKNOWN]`**. **The default is harmless** (`docs/07`): the manufacturer
sine waves start with null or small codes that take the index to the minimum in a few samples, and other initial indices
give the **same steady state**. Not a proof that the chip starts from 0: only why the RTL can be written without knowing it.

### 0.5 Correction 5 - the measured table **confirms** the green gates, and turns them into closed computations

`[COMPUTED]` With `S[0] = 16` and code `0000`, `q = 2` units per sample and `DELTA[0] = -1` held at zero: **G1 / I1** (+2 u
per sample, +200 u = 244.1 mV in 100 samples) and **G2 / I3** (`16>>2 = 4` against `16>>3 = 2`, exact since 16 is a multiple
of 8) hold **by construction**; the minimum step and **V1** coincide exactly (`D = S/4 = 4` u); **G3 / I2** (sign from `B3`,
exact symmetry on the 5205: 343 comparisons, 0 mismatches `[MEASURED]`) and **V5** (`DELTA` = `-1` for the four small
magnitudes, `+2 +4 +6 +8` for the four large, `[READ]` `[87]` p. 9) match. The **true acceptance gate is G13** (`docs/14`
`G13`, `V6`, `docs/10` `I9`), the only quantitative check on the **whole** table, and **it has passed**:

| Case | Expected peak-to-peak | Obtained | Deviation | 6-sample periodicity |
|---|---|---|---|---|
| 1.5 Vpp, preamble `0 0 0 3 3 3 7 F 7 F 4 C 4 C` | 1228.8 units | **1221** | **-0.6 %** | **exact** |
| 0.85 Vpp, preamble `0 0 0 B B B 7 F 7 F 4 C 0 0` | 696.3 units | **688** | **-1.2 %** | **exact** |
| 2.6 Vpp, preamble `0 0 0 0 7 F 7 F 7 F 4 C 0 0` | 2129.9 units | **2164** | **+1.6 %** | **exact** |

Group `4 0 9 C 8 1` repeated 40 times, first 10 discarded; tolerance **+-10 %** (two-digit manufacturer values); samples `n`
and `n+6` coincide **bit for bit**; the third case reaches **+-1082 units** from centre. It is a **computation** on a model
with nothing unknown left, not a simulation; on the bench it is probe **`T1`** (240 samples per sine wave, under a tenth of a
second, green at every run), a **re-check** in section 5, not a precondition. **It does NOT prove** each single entry (three
constraints for 49 numbers: the model is right as a whole and no walked entry is grossly wrong), the **3-bit mode** (no
reference input, no manufacturer sine waves: the 2:1 ratio stays `[ASSUMED]`), or the **index at reset** (`[UNKNOWN]`).

### 0.6 Correction 6 - the 3-bit mode is made with the **shift base**, not by omitting a final shift

There is no final shift to omit (`docs/10` section 5.3): the doubling **lowers the shift base by one**, the parameter `a` of
the rule family of `docs/06`, and is made **only** through `base`: 3-bit mode `q = B2 * (S<<1) + B1 * S + B0 * (S>>1) +
(S>>2)`, with `mode3 = (P_MODE == M3) ? 1'b1 : (P_MODE == M_PIN) ? mode3_i : 1'b0` (`mode3_i` = level of the `4B/3B` pin)
and `base = mode3 ? P_MODE3_SHIFT : 0`, `P_MODE3_SHIFT = -1`. `[ASSUMED]`, marked in the RTL: **no reference has the
`4B/3B` input** (V10 of the 5205 reference gate, G8 of the 6258 one), so the form **is not measurable** and rests on the green
2:1 invariant, exact on `S[0] = 16`; `P_MODE3_SHIFT` keeps it open, `P_MODE3_MAP` the pin mapping. **`M3`**, no variant's
default, exists because with `M4` and `M_PIN` alone no value compiles a 3-bit-only core, and `G2` / `I3` (`docs/14`,
`docs/10`), **the only proof of the 3-bit mode**, could not run. Defaults: `M_PIN` on 5205 / 5218 / 6258, `M4` on 6295 / 6585.

### 0.7 Correction 7 - what of the reference is **not** replicated, and what stays open

| Reference | What it does (`[MEASURED]` `docs/06`) | What we do |
|---|---|---|
| 6258 | **first sample after START**: codes 0..7 give 0, 4, 8 ... 28, codes 8..15 give -4, -8 ... -32; no half step, asymmetric sign; all 8 symmetry mismatches of the 6258 fall here | **not replicated**: the data book has no special sample; ours follows the normal law with `idx = P_RST_IDX` (`[MEASURED]` on the 5205 reference, `[UNKNOWN]` on the chip) |
| 5205 and 6258 | **saturate** at full scale | overflow **from the data book**: `P_OVF = WRAP` on the 5205 (`[READ]` `[87]` p. 30), `MSB_INJECT` where the protection is declared. Saturation alters neither index nor stored value: it did not pollute the extraction (22 states of 45 reached **through** full scale come back identical) |

Open (section 4): the **3-bit mode**, the **6295 table** (its reference has a 14-bit output and divergent timing), and **the
same table** on 5218, 6295 and 6585, backed by three witnesses (`docs/06`) but **not measured**.

### 0.8 Correction 8 - `docs/14` section 5.3.2 cites a superseded log

The 6295 gate run cited there ("partial, 302 runs, two probes of three INCOMPLETE") is **unusable** (window shorter than the
real delays); the valid run (29 runs, 13.4 M cycles, 1.0 s) gives H1 **CONFORMING** (132.00 and 165.00 ticks), H2 and H3
**DIVERGENT**, H4 not contradicted at 10 us. The 6258 gate, "never run" for `docs/14` section 5.3.3, was run (535 runs, 100.5 M
cycles, 6.5 s): G1/G2/G4/G5/G6 **CONFORMING**, G3 **DIVERGENT**, G7/G8 not measurable. **No RTL line changes** (section 2.3).

### 0.9 Correction 9 - on the 6258 **ONE** nibble is consumed per `VCK` period, not two

The most audible correction (a **factor 2 on the pitch** of every sound): **one nibble per `VCK` period (`fs = fVCK`), two
samples per byte, one byte every two `VCK` periods = one byte per `MCK` period.** `[READ]` `[94]` p. 461: **`MCK = fs/2`**,
and `VCK` **outputs the sampling frequency**. `[COMPUTED]` two samples per byte over two `VCK` periods = one per `VCK` period,
the only reading consistent with `fs = fVCK`. `[MEASURED]` G2 of the 6258 reference gate and `docs/12` Appendix B.1: **one
data request every 2.000 samples**, at **all** dividers. Measurement and computation win over prose: `docs/12` sections 1.7.2
and 1.1.2 (two nibbles) and the **12** micro-steps of `docs/13` section 4.8.2 are superseded: **9** micro-steps per `VCK`
period. `[COMPUTED]` at 8 kHz that period is 512 `fosc` periods, **about 12000 `clk` ticks at 96 MHz**, for **9** needed.

### 0.10 Correction 10 - the 6295 works **RE-CENTRED**: where the 2048 goes in and where it comes out

The predictor is 12 bits **unsigned**, silence at **2048**; the attenuator multiplies by a fraction; the mix has **signed**
limits (`+2047 / -2048`). `[COMPUTED]` without re-centring, code `8h` would move silence from 2048 to `2048 x 16 / 256 = 128`,
**a half-scale DC offset**. `[READ]` `[94]` p. 76 = `[87]` p. 49: at **0 dB** and **-24 dB** the rest is **1/2 VDD** and
**only the amplitude** changes: the attenuator acts on the **deviation from centre**.

| # | Operation | Form | Width | Cost |
|---|---|---|---|---|
| 1 | **re-centring** | `x = {~pred[11], pred[10:0]}`, i.e. `pred - 2048` in two's complement | **12 bits SIGNED**, `[-2048, +2047]` | **zero cells**: one bit inverted |
| 2 | **attenuation** | Horner on the 14-bit adder of the voice module, 9 micro-steps (section 2.2.1) | **14-bit signed** accumulator; `x * NUM / 256`, magnitude not above that of `x` | one adder, **no product** |
| 3 | **accumulation of the 4 channels** | `mix_acc <= mix_acc + att_acc`, four times, on the **same** adder | `P6295_MIX_W = 14` **signed**: `[-8192, +8188]` fits **exactly**, **only with `P6295_ATT_ROUND = 0`** (default). With `ATT_ROUND = 1` each channel gains 1 unit, the maximum **8192** does not fit: `P6295_MIX_W` is **15**, derived by the elaboration guard, not a free choice | - |
| 4 | **mix law** | `P6295_MIX_LAW` (0 = limit, 1 = `>>> 2`, 2 = both, 3 = wrap), **only at the end** | 14 bits signed | last stage |
| 5 | **limiting** | to `P6295_MIX_CLIP_HI = +2047`, `_LO = -2048`, **on the CENTRED value**, **before** the return | **12 bits signed** | two comparisons |
| 6 | **return to natural binary** | `snd = {~mix_clip[11], mix_clip[10:0]}`, i.e. `+2048` | **12 bits unsigned**, silence at 2048 | **zero cells** |

**Rules.** (1) The centre is subtracted **once** at the attenuator input and added back **once** at the mix output; **in
between everything is signed**. (2) `P6295_MIX_W = 14` is the **re-centred** width; the `+2047 / -2048` of `docs/12` section
2.9.3 are the **centred** limits. (3) **Limiting acts BEFORE the `+2048`**: the return cannot overflow. (4) Truncation of a
**signed** number is an **arithmetic** shift (the *"toward zero"* of `docs/12` section 2.6.3 was written for an unsigned
quantity): `P6295_ATT_ROUND = 0` = **toward minus infinity at each Horner step** (`[ASSUMED]`; the true law is `[UNKNOWN]`),
`= 1` = **rounding up**, free as the **carry in** of the same adder. **No gate caught it**: the mix gate `A6`-`A12` of
`docs/12` (one channel, attenuation `0h`) passes with wrong re-centring too, since at `0h` the coefficient is `256/256`. **New
probe** for `docs/14`: *a **muted** channel (no phrase) with attenuation **`8h`** must give `snd = 2048`, not 128.*

---

## 1. WHAT MUST BE DELIVERED

### 1.1 One parametric RTL, not five RTLs

**All variants (`MSM5205`, `MSM5218`, `MSM6258/6258V`, `MSM6295`, `MSM6585`) live in one RTL, selected by constant
compile-time parameters inside `generate`, so that one variant does not synthesise the other four** (the author's decision).
**Runtime selection is forbidden** (it would keep all five in silicon); the area ceiling **is per variant**, not on the sum.

### 1.2 The top-level module

**`rmOKIADPCM`**: one `generate` instantiating the shell of the chosen variant. The **five shells** `rmMSM5205`, `rmMSM5218`,
`rmMSM6258`, `rmMSM6295`, `rmMSM6585` have **exactly the chip pinout** as ports and are the top of the measurement projects
(`docs/13` sections 4.3, 6); a top with the union of the ports would measure pins a variant lacks (`docs/13` section 4.2).

### 1.3 The RTL files to write

The tree of `docs/13` section 4.2 plus **one declared addition**: the 6258 bus in its own file, apart from the stand-alone
memory, so that the CPU version compiles **without** the address chain and the fitter shows two entities.

| # | File | Content | Used by |
|---|---|---|---|
| 1 | `rtl/rmOKIADPCM_pkg.sv` | package: variant codes, **all** derived `localparam` (dividers, pin maps, widths, instants, laws), types, pure functions | all |
| 2 | `rtl/rmOKIADPCM_steps.svh` | **the measured step table** (section 0.3.1), included by the core | all |
| 3 | `rtl/rmOKIADPCM_core.sv` | core **`rmOKIADPCM_core`** (not `rm_adpcm_core` as in `docs/10` section 1): 12-bit predictor, `s_cur`, **nine sequencer states on one adder** (section 0.2.1 and `docs/10` section 8.1; seven micro-steps at the time of the specification, section 0.2.1), own 7-bit index adder, overflow, core save state | all |
| 4 | `rtl/rmOKIADPCM_tick.sv` | phase counter on `cen`, `VCK`, capture and output instants, **the three reset machines** of 5205 / 5218 / 6585 (three, not one parameter) | 5205, 5218, 6585 |
| 5 | `rtl/rmOKIADPCM_enc.sv` | **analysis** quantiser: `dn`, decision of the four bits, reuse of the core predictor and step | 5218, 6258 |
| 6 | `rtl/rmOKI_ser.sv` | serial paths: 12-bit input and output shift registers, `SOCK` / `SCON` / `DASO` | 5218, 6258 |
| 7 | `rtl/rmOKI_6258_bus.sv` | **(addition)** 6258 CPU bus: synchronisers, four registers, commands, status, `MCK`, `PLAYM` / `RECM` / `OVF` | 6258 |
| 8 | `rtl/rmOKI_6258_mem.sv` | stand-alone only: internal RAM 16 x 13, address chain 13 + 8, end compare, channel flags, pause, voice detector, memory machine | 6258, `P6258_SA = 1` |
| 9 | `rtl/rmOKI_6295_voice.sv` | phrase table, ROM path, four channels as **four explicit register groups**, **Horner** attenuator and mix on an **own 14-bit adder** (section 2.2.1), re-centring (section 0.10) | 6295 |
| 10 | `rtl/rmOKIADPCM.sv` | parametric top: one `generate` instantiating the shell | entry point |
| 11 | `rtl/rmMSM5205.sv`, `rmMSM5218.sv`, `rmMSM6258.sv`, `rmMSM6295.sv`, `rmMSM6585.sv` | the **five shells**, ports = chip pinout | one per variant |
| 12 | `rtl/rmOKIADPCM_ss.svh` | save-state packing: the map from words to fields, declared once (section 3.6) | all |

**Besides the RTL**: `quartus/`, one measurement project per variant (`m5205`, `m5205full`, `m5218`, `m6258cpu`, `m6258`,
`m6295`, `m6585`), while the comparison projects `o5205`, `o6258`, `o6295` mount the black-box references in the **same
wrapper** (`docs/13` section 4.12) and stay outside the repository with them; `sim/`, the suite of `docs/14` section 5.6.

### 1.4 Unified names of ports and signals

| Unified name (wins over the section names) | Where | Aliases in the sections |
|---|---|---|
| `clk` | all | same |
| `cen` | all: **a one-cycle pulse per `fosc` period**, produced by the parent | `cen_osc` (`docs/12`) |
| `rst` | host reset, synchronous, active high: brings the module to the power-on state | same |
| `res_pin` | the chip's `RESET` / `AC` / `RESET`-bar **pin**, **another port**: confusing it with `rst` loses gap 0 on reset | `reset_i` (`docs/11`), `ac`, `res_n` |
| `snd[11:0]`, `snd_sample` | **shell** output: 12-bit predictor value, natural binary, silence at 2048, and its strobe | `snd` (`docs/12`, `docs/13`), `pcm_o` (`docs/11`) |
| `ld_stb`, `ln_i[3:0]` | **core** inputs: capture strobe (1 `clk` cycle) and captured code | `smp_stb`, `smp_nib` (`docs/11`) |
| `out_stb`, `pcm_o[11:0]` | **core** output toward the wrapper output register | `core_pcm` (`docs/11`) |
| `core_rst` | **core** reset, from the wrapper reset machine | `rst` (`docs/10`), `core_init` (`docs/11`) |
| `mode3_i` | level from the `4B/3B` pin: 1 = 3-bit mode | `mode3` (`docs/11`), inverted `mode4b` (`docs/13`) |
| `sel[1:0]` | the two frequency pins, **`sel[1] = S1`/`SAM1`, `sel[0] = S2`/`SAM2` on ALL variants** (section 3.3) | `sel` (`docs/13`), `sam` in the opposite order (`docs/12`) |
| `ss_addr`, `ss_wdata`, `ss_we`, `ss_rdata` | save state at the **shell**, 32-bit words | `docs/13` section 4.10.1 |
| `ss_di[31:0]`, `ss_do`, `ss_wsel` | save state **inside the core**: `ss_di` = `ss_wdata` (**wires**); `ss_wsel[SS_WORDS-1:0]` one-hot from `ss_addr`, `ss_we`; `ss_do` **flat**, `SSW_core` bits. **`ss_ld` suppressed**, **no shadow register** (section 3.6) | `ss_di`/`ss_do`/`ss_ld` (`docs/10` section 10) |
| `ch_init_stb`, `ch_i` | **new core port**: a pulse that, on channel `ch_i`, loads `pred <= P_RST_PRED`, `idx <= P_RST_IDX` at the **start of a phrase**; only with `P_CH_INIT = 1` (1 on 6258 and 6295). Realises `P6295_PHRASE_RESET` and `P6258_CENTER` with **one** circuit (sections 3.2, 4) | new |
| `vck` | **a 1-bit REGISTER**, in the save state; `vck = (t < T_FALL)` is its **load law** at each `cen`, not a combinational output (section 6.2 rule 13: `VCK` is an **output pin** on 5205, 5218, 6258, 6585). The 5205 save-state width depends on it | `docs/11` sections 1.2, 7.1 (*"if held in a register"*: now yes) |
| **`dac10` does NOT exist** | one output `snd[11:0]` per shell, 12 bits, natural binary, silence at 2048, on **all** variants. Where the real chip has a 10-bit DAC (5205, 5218, 6258) **the host uses `snd[11:2]`**, said once, here; truncating inside would lose gap 0, which compares 12 bits. The 10 bits are a fact of the **converter** (`docs/14` `G18`), and the 5205 has **no shift register** (its 18 pins include neither `SOCK` nor `MSB/SO`, `docs/11` section 2.1), contrary to the 5205 cell of `G18`: writing one would add 12 flip-flops and an `altshift_taps` to the only variant with an area ceiling | `docs/13` section 4.3.1 |

`[CHOICE]` The flat-vector and addressed-word save-state forms of sections 10 and 13 are **both kept, at different levels**:
the core exposes the flat vector for reading and a word select for writing, the shell exposes addressed words to the host,
and `rtl/rmOKIADPCM_ss.svh` holds the map, **declared once, never changed** (another order reads back silently wrong). The
write side, decided (**no shadow register**, zero extra flip-flops), is in section 3.6.5.

---

## 2. THE CONSTRAINTS, IN ORDER OF PRECEDENCE

Order declared by the author; it **qualifies**, and does not cancel, the rule "equal or better on EVERY axis together".

### 2.0 The table

| # | Constraint | When it must be right | How it is measured |
|---|---|---|---|
| **1** | **TIMING: slack >= 0 at 96 MHz AND above that of the reference** | **at once, by construction** | `output_files/<project>.sta.summary`, **worst over all corners**, and the same number in `o<variant>`: the reference **in the same wrapper, device, `.sdc`** |
| **2** | **M10K = 0.** Zero, not "a few" | **at once, by construction** | M10K column of `Fitter Resource Utilization by Entity`, **on every row** |
| **3** | **GAP 0** where a reference exists; elsewhere **correctness against the DATA BOOK** | downstream, on what is comparable | section 2.3 |
| **4** | **DSP = 0** | at once, by construction | DSP column; no `lpm_mult` / `altmult` in the synthesis report |
| **5** | **ALM: ceiling 58 for the MSM5205**, and **tolerant** | downstream | `ALM needed` of our instance row |
| **6** | **All variants**, as compile-time parameters inside `generate` | by construction | **no row** of the other variants in the per-entity report, not even with 0 ALM |
| **7** | **Save state inside from day one** | by construction | invariant I8 of `docs/14`, every variant |
| **8** | **ZERO ATTEMPTS**: think first, write once, and it works | always | every run declares **beforehand** what it measures and what would be decided |

**On ALMs, in the author's words**: trivial amounts; reference 96 and us 500, no; reference 96 and us 150, it does not
matter at all. A **large ratio** is a problem, a small absolute margin is not: **slack or M10K are never traded to shave
cells**, nor a reset machine simplified to gain ALMs. **The only slack number**, `+5.5 ns` on the longest cone (`docs/13`
section 4.8.4), is **always** cited with its four `[ASSUMED]` (**0.7 ns per logic level**, **1.4 ns per 14-bit carry
chain**, **0.10 ns uncertainty**, **0.60 ns setup and routing**), never bare: the criterion is **the STA on the comparison
project**. **The only area ceiling**, the 5205 one, `[MEASURED]` in the fitter report of the host project that embeds the
reference (Cyclone V **5CSEBA6U23I7**): complete MSM5205 decoder **58.8** ALM, 98 combinational ALUTs, 82 registers, **0**
M10K, **0** DSP, of which ADPCM core 52.8 ALM (86 ALUTs, 74 registers) and timing generation 6.0 ALM. None on the other four.

### 2.1 The measurement boundary - fixed first, or different things get compared

**Our module sits at the boundary of the 58.8**: (1) the oscillator-rate enable is made in the **PARENT** (8-bit counter,
enable at **249**) and arrives as **one `cen`**: no prescaler, no PLL (`[COMPUTED]` `96000000 / 250 = 384000 Hz` exactly);
(2) the **divider selection is a constant** in the parent, tied to the same constant in the comparison project; (3) **one
output is unconnected** and pruned, the same in the comparison project (section 7.2). `[COMPUTED]` Elsewhere the ratio is
**not an integer** (`96/4.096 = 23.4375` on the 6258; `96/1.056 = 90.909...` and `96/4.224 = 22.727...` on the 6295): the
fractional divider is **the parent's job**; `96/0.640 = 150` (6585). **Two declared differences**: the reference **has no
3-bit mode**, a **pin** on our 5205 and a **legitimate cost** (quantifiable by a compile fixed at 4 bits, but **the chip's
number is the one with the pin**); our wrapper adds `VCK` at 50 % (not a one-cycle pulse), 4 T between output change and
capture (not zero) and the two-falling-edge reset machine (`docs/11` section 7.5, `[MEASURED]` on the 5205 reference):
**those ALMs buy conformity to the data book**, constraint 3.

### 2.2 M10K = 0 and DSP = 0: the lines that go in **first**, not after seeing an M10K

On another chip of this project **2 M10K per instance** appeared because these lines were missing. In the `.qsf`, from day
one (union of `docs/11` section 7.2, `docs/12` section 5.1, `docs/13` section 4.7.1):

```tcl
set_global_assignment -name FAMILY "Cyclone V"
set_global_assignment -name DEVICE 5CSEBA6U23I7
set_global_assignment -name AUTO_SHIFT_REGISTER_RECOGNITION OFF
set_global_assignment -name AUTO_ROM_RECOGNITION OFF
set_global_assignment -name VERILOG_MACRO "SYNTHESIS=1"
set_global_assignment -name MIN_CORE_JUNCTION_TEMP "-40"
set_global_assignment -name MAX_CORE_JUNCTION_TEMP 100
set_global_assignment -name TIMEQUEST_MULTICORNER_ANALYSIS ON
set_global_assignment -name TIMEQUEST_REPORT_WORST_CASE_TIMING_PATHS ON
set_instance_assignment -name VIRTUAL_PIN ON -to *
set_instance_assignment -name VIRTUAL_PIN OFF -to clk
# A release project NEVER defines the RM_BANCO macro. Without it the elaboration guard of section 3.7
# rejects P_TBL_SRC = TBL_FLAT and the guard of section 3.5 rejects P6258_MEM = DRAM: EXECUTABLE, not prose.
```

**The two forbidden combinations are ILLEGAL**: each is an **elaboration guard** (a vector with a negative range when the
combination is present and `RM_BANCO` undefined) plus a `$fatal` in `initial` inside `ifndef SYNTHESIS`: deterministic, no
cell, failing **before** the fitter. `AUTO_RAM_RECOGNITION OFF` and `AUTO_DSP_RECOGNITION OFF` are **belt and braces**, their
names to be **confirmed on the Quartus in use** (`docs/13` section 4.7.1): no trial and error, the source attributes do the
job with certainty. **No array without an attribute**:

| Construct | Bits | Attribute |
|---|---|---|
| `P_STEP_TBL` 49 x 11 | **539** | `(* romstyle = "logic" *)` or a constant `unique case`. **The most dangerous array** (above the memory-block threshold). **ONE, shared by the channels, never replicated** (`[COMPUTED]` `4 x 539 = 2156` bits with `P_NCH = 4`): the micro-step table guarantees **one access per tick**, `S7` of the channel in turn |
| `P_IDX_DELTA` 8 x 5 | 40 | `(* romstyle = "logic" *)` |
| `iram_addr` **16 x 13** of the stand-alone 6258 | **208** | `(* ramstyle = "MLAB, no_rw_check" *)`. **13-bit word, NOT 21** (`[READ]` `[94]` p. 473: *"Write addresses in all the thirteen bits D0 through D12"*; the 336 bits of `docs/13` sections 4.2, 4.3.4, 4.7, 4.10 are superseded); the 21 are 13 + 8 (`cnt_lo`, a separate counter). `[COMPUTED]` 13 fits **ONE MLAB** (32 x 20), 21 would be split or become an **M10K**. **MLAB is not M10K**; the registered read takes the 16-way mux off the critical path; cost **zero**. **Declared fallback**: `(* ramstyle = "logic" *)`, 208 flip-flops plus a 16-way mux, `M10K = 0` by construction. **Check**: M10K of the `rmOKI_6258_mem` row = **0** |
| `iram_ptr` 8 x 5 of the 6258 | 40 | `(* ramstyle = "logic" *)`: an MLAB for 40 bits is a waste |
| `adsi_sr` 12, `daso_sr` 12, in **`rtl/rmOKI_ser.sv`** | 24 | `(* altera_attribute = "-name AUTO_SHIFT_REGISTER_RECOGNITION OFF" *)` **on `rmOKI_ser`**: they become `altshift_taps`, i.e. memory, the 2 M10K per instance of the sister project |
| `sfr` 18, in **`rtl/rmOKI_6258_mem.sv`** | 18 | **the same attribute on `rmOKI_6258_mem`**: these registers live in **TWO** files, and one attribute leaves the other uncovered, exactly how the defect appeared on the sister project |
| **6295 per channel**: `cur_addr` 18, `end_addr` 18, `byte_buf` 8, `att` 4, `busy` 1, `nib_sel` 1, `start_dly` 7 = **57 x 4** | **228** | **four explicit register groups**, 4:1 read mux, one-hot write enable, **not** an addressed array (if kept for readability, `(* ramstyle = "logic" *)` is **MANDATORY**): 228 indexed bits exceed the 6258 internal RAM, and the fitter's choice on a large array is an M10K. With 4 channels the mux is one level (`docs/13` section 4.7 point 3): same cells, the risk-free form wins |
| save-state read mux | - | `ss_rdata` is a `case` **on the registers**, never a read from an array addressed by `ss_addr`; **no shadow register** for writing |

**DSP = 0 is STRUCTURAL**, resting on no `.qsf` line: **no `*` operator in any branch**. `D * (2m+1)` is the constant sums
and shifts of section 0.2; the step update is index plus ROM; the 6295 attenuator is **Horner** on the own 14-bit adder
(section 2.2.1): one adder, no product, a **14-bit** accumulator, **no 21-bit word**. **`P6295_ATT_STYLE` is SUPPRESSED**
(it allowed `*` with `multstyle`): the structural form wins, by priority 4 and because `AUTO_DSP_RECOGNITION` is in the
*"block B to be confirmed"* of `docs/13` section 4.7.1; `multstyle` and `AUTO_DSP_RECOGNITION OFF` are only a **second line
of defence**. The `.sdc`, the same for all measurement projects, is `create_clock -name clk -period 10.417 [get_ports clk]`
plus `derive_clock_uncertainty`, with `[CHOICE]` **no `multicycle`, no `false_path`**: `cen` **is data, not a clock**, every
path is one `clk` cycle, and a `multicycle` would hide a real path. **Reading the number** (`docs/13` section 4.12.3):
`output_files/<project>.fit.rpt`, section `Fitter Resource Utilization by Entity` (`grep -A 40` on that title),
semicolon-delimited columns 0 entity, **1 ALM needed**, 5 ALM as memory (MLAB: fine), 6 combinational ALUTs, 7 registers,
**10 M10K**, **11 DSP**. If M10K or DSP is not zero, **do not shave cells**: come back here.

### 2.2.1 The 6295 sequence, clock by clock - without it its cone is not defined

> **Current RTL (timing rework of 2026-09-29).** The sequencer of `rtl/rmOKIADPCM_core.sv` has **nine states on a 4-bit
> `st`** (`S_IDLE`, `S_SH`, `S_T1`, `S_A1`..`S_A4`, `S_SUM`, `S_WR`): the second operand and the index sum are registered,
> the predictor is written one step later from `acc`, and no sample changes (`docs/10` section 8.1). On the 6295 the
> `DEC` window is **11 clocks** and the turn `4 x (11 + 9 + 1) + 1 = 85` clocks. Where this section says seven
> micro-steps, `S0..S7`, a 3-bit `st`, `DEC` of 7 or 8 clocks or a turn of 69 or 73 clocks, read the values above.

It protects the two primary constraints on the largest variant: without it the adder in use is unknown and the structural
timing estimate cannot be checked there.

| Block | Where it lives | Adder | Grid |
|---|---|---|---|
| ADPCM decoding | `rmOKIADPCM_core.sv` | **the shared core adder**, 14 bits (`P_MODE = M4`) | `clk`, **11** clocks per channel (load, nine micro-steps, one of margin) |
| attenuator and mix | `rmOKI_6295_voice.sv` | **an OWN 14-bit adder** | `clk`, **9 + 1** micro-steps per channel |
| ROM fetch | `rmOKI_6295_voice.sv` | none (counters) | **`cen`**, `P6295_SLOT_OFS[4] = {0, 8, 16, 24}` |
| bus and voice table | `rmOKI_6295_voice.sv` (no separate bus file: synthesis attributes go on **this** module) | none | `clk` / `cen` |

**The turn** starts at `t == P6295_DEC_T0` (**30**, `[ASSUMED]`: `P6295_SLOT_OFS[3] + P6295_ROM_LAT + 1`, right after the last
fetch) and runs on `clk` **with no internal overlap**:

| Phase | Ticks | What it does | Registers written |
|---|---|---|---|
| `DEC(ch)` | **11** | `ld_stb` to the core with `ch_i = ch`, then the nine states `S_SH..S_WR` (`docs/10` section 8.1) and one clock of margin; **`out_stb` falls at clock 10**: `pcm_r[ch] <= pred[ch]` | `pred[ch]`, `idx[ch]`, `s_cur[ch]`, `pcm_r[ch]`, `acc`, `lc_r`, `st` |
| `ATT(ch)` | **9** | Horner from the **LOW** coefficient bit, `k` **increasing**: at `k = 0` a **LOAD**, `att_acc <= (NUM[0] ? x : 0) + P6295_ATT_ROUND`; at `k = 1..8`, `att_acc <= (att_acc >>> 1) + (NUM[k] ? x : 0) + P6295_ATT_ROUND`; `x` from row 1 of section 0.10. From the **high** bit (`NUM[8-k]`) code `0h` would give `x/256`, **7 instead of 2047**; a sum at `k = 0` would never clear `att_acc`, carrying up to `+-8` units of the previous channel. The right form is that of `docs/12` section 2.6.3 | `att_acc`, `att_cnt` |
| `MIX(ch)` | **1** | `mix_acc <= mix_acc + att_acc`; on the **first** channel of the period `mix_acc <= att_acc` | `mix_acc`, `turn_ch` |
| - | - | the three phases repeat for `ch = 0..3`, fixed order 0, 1, 2, 3 | - |
| `OUT` | **1** | mix law, limiting, return to natural binary (rows 4-6 of section 0.10), `snd_out <=` result, **`snd_sample` = this tick's pulse** | `snd_out`, `turn_ph` |

`[COMPUTED]` **`4 x (11 + 9 + 1) + 1 = 85` `clk` ticks per sample**, of **3000** at 32 kHz (**2.8 %**, about **4 of 132** `fosc`
periods with `SS = H`): **the tick budget constrains no variant** (`docs/10` section 8.3). **Only the ROM fetch overlaps**
(`slot_fsm` on `cen` fills `byte_buf[ch]`, the turn runs on `clk`, no shared adder). **No race on `byte_buf`**: `DEC_T0 = 30`
follows the last fetch (`24 + 6`), and **`P6295_DEC_T0 >= P6295_SLOT_OFS[3] + P6295_ROM_LAT + 1`** is an **elaboration
constraint**. **`DEC`, `ATT`, `MIX` do not overlap** (simplest, deterministic, free given the budget); overlapping `ATT(ch)`
with `DEC(ch+1)` is a **declared lever**, not to be improvised. **One output register** (`snd_out`), written in the single
`OUT` tick: the output instant is **derived**. **Why an OWN adder** (priority 1): the 6295 operands on the shared adder would
add **two muxes on its 15-bit inputs**, **one level in cone `P1`**, the longest of the chip; the own adder costs **about 7
ALM**, on the tolerant axis (the *"single multiplier used four times"* of `docs/12` section 2.13.1 is superseded). **The 6295
cone** (`att_acc / mix_acc -> operand mux, 1 level -> 14-bit adder -> limiting, 1 level, ONLY in OUT -> register`) is
**shorter** than `P1` (same levels, a 14-bit chain instead of 15); re-centring is one bit inversion, outside the cone; the
estimate of `docs/13` section 4.8.4 stays valid, with its four `[ASSUMED]`.

### 2.3 What gap 0 can and CANNOT prove

The three cycle gates on the black-box references (5205, 6295, 6258) agree. **A bench rule: timing is taken from the DATA
BOOK, not from the references; gap 0 against a reference holds only on the sequence of per-sample values, and away from the
limits.**

| Item | Where it is taken from | Gap 0 against the reference |
|---|---|---|
| dividers | data book **and** references, **coinciding** (`[MEASURED]` 96/64/48 on the 5205; 1024/768/512 on the 6258; 132/165 on the 6295) | **applies** |
| sign direction and minimum step | coincide: `+2` / `-2` units per sample, 4.883 mV every 2 samples, 244.1 mV in 100 | **applies** |
| `VCK` waveform, capture and output instants, reset machines, start instants | **data book only** | **does not apply**: divergent by construction |
| overflow | **data book only** (`mod 4096` unsigned on the 5205); the references **saturate signed** at `+2047`/`-2048` | **not near the limits** |
| sample-by-sample values, away from the limits | both | **applies: the true gap 0** |

**Operational definition** (`docs/14` section 5.5), written in the bench before running it: **stimulus** identical to both
modules, cycle by cycle, from the same reset; **comparison** of the sequence of **per-sample values**, indexed by sample
number; **band**: every sample of the run in `[1024, 3072]` on 12 bits; **result**: PASS = all pairs coincide, FAIL = some
`k` in band with different values, DISCARDED = the run left the band (neither PASS nor FAIL); **conversion**: ours is
unsigned with silence at 2048, the 5205 reference signed around zero, so `$signed(snd_ours) - 2048 == snd_reference`; on the
6295 (14-bit output) the alignment law (`RM_REF6295_SHIFT`, `RM_REF6295_OFFSET`) is **declared** first, or the gap is not
measured. `[COMPUTED]` **The band holds the exhaustive run at depth 4** (`docs/14` T3): from reset, four maximum-magnitude
codes use `S` = 16, 34, 73, 157 and add `30 + 63 + 136 + 293 = 522`, `2048 -> 2570`; at depth 5 the fifth sample (`S[32] =
337`) adds up to 631, `3201`, **out of band**, so those runs are **discarded and declared discarded**. **Corollary**: the
table was **extracted from the pins of two GPL black-box references**, so **gap 0 against them is no longer a proof of
correctness** (`docs/14` sections 5.5, 5.7.1): a copy is compared with its original, whose errors would pass unnoticed. **The
green gates remain the only proof, reported first**, `docs/07` among them. **The mark the table carries in the source,
beside the 539 bits, in full** (it supersedes an older, shorter mark that omitted the plateau, `docs/07` and the origin of
the form):

> **49 entries `[MEASURED]`** on **two independent references**, in two different languages, with **coinciding md5 of the
> increments**. The **number** of entries rests on the **plateau at the top**, which is a behaviour of those
> implementations and not a printed datum. **CONFIRMED against the printed data** by `docs/07`: three manufacturer
> amplitudes reproduced at `-0.6 %`, `-1.2 %` and `+1.6 %` on a tolerance of `+-10 %`, with **exact** 6-sample periodicity.
> The **FORM** of the law comes from a **family of rules declared BEFORE the run**, derived from **the printed formula
> alone** (`[87]` p. 11), with the **declared** help of general knowledge as a **generator of hypotheses** and the
> **measurement as the discriminant**: **49 steps out of 49** for the "per term" form against **at most 32 out of 49** for
> the whole single-truncation family. The expected interval had been declared before (`[2, 32]`) and the measurement
> **came out of it**.

---

## 3. THE PARAMETER CONTRACT

### 3.1 The rules of the contract - read before the table

1. **`P_` = RTL parameter, `RM_` = bench-only constant.** No `RM_` enters synthesis.
2. **One free parameter per decision the user must take.** A **fact of the chip** is a `localparam` **derived** from
   `P_VARIANT` in `rmOKIADPCM_pkg.sv`, so a combination absent from silicon cannot compile (`docs/13` section 4.4). Column
   "L/D": **L** = free, **D** = derived.
3. **No parameter is a register**; none is selectable at runtime.
4. **`generate if` per variant, never `case (P_VARIANT)` in an `always`**: with `if (P_VARIANT == V6295) begin : g_6295 ...
   end` the code **does not even enter elaboration** (`docs/13` section 4.5.1).
5. **Each wrapper module is instantiated ONLY inside its branch**, never instantiated with an enable tied to zero: `M10K =
   0` is not left to the fitter. 6. **In the `else` branch unused outputs are tied to constants.**
7. **No array sized to the maximum across variants; counter widths from `$clog2` of the variant's divider.**
8. **A parameter without a default must be chosen at compilation**, and the choice ends up in the log.

### 3.2 Core

`IXW = $clog2(P_NSTEP) = 6`; `W_ACC`, `W_SUM` as in section 0.3; `CHW = $clog2(P_NCH)`. Alias numbers = section document.

| Unified name | L/D | Type | Values | Default | Effect in silicon / what is not synthesised | Aliases in the sections |
|---|---|---|---|---|---|---|
| `P_VARIANT` | **L** | enum | `V5205=0`, `V5218=1`, `V6258=2`, `V6295=3`, `V6585=4` | **none: must be given** | the wrapper of the other four **is not synthesised**; no logic itself, it sets the defaults of everything else | `VARIANT` (13) |
| `P_NSTEP` | D | int | 2..64 | **49** `[MEASURED]` | step ROM depth and index width; 6-bit address, **one ALUT per output bit, one level** | `STEP_ENTRIES` (13), `RM_TBL_N` (14), `P_STEP_N` (12) |
| `P_STEP_TBL` | D | array `[49]` of `P_STEP_W` bits | the 49 values of section 0.3 | **the 49 measured values** | the step ROM: 539 bits, `romstyle = "logic"` mandatory | `STEP_TAB` (13), `RM_TBL` (14), `P_STEP_TAB` (12) |
| `P_STEP_W` | D | int | 8..14 | **11** `[COMPUTED]` from `max = 1552` | width of `S`, accumulator and adder; **replaces** `W_D = 9` (10) and `STEP_W = 12` (13) | `W_D` (10), `STEP_W` (13), `RM_TBL_W` (14) |
| `P_IDX_DELTA` | D | signed array `[8]` of 5 bits | `{-1,-1,-1,-1,+2,+4,+6,+8}` | **the 8 measured entries** | indexed by the **magnitude bits** `{B2,B1,B0}`, sign excluded `[MEASURED]` (section 0.4) | `STEP_ADV` (13), `RM_MSTEP[16]` (14), `P_IDX_DELTA[16]` (10) |
| `P_IDX_CLAMP` | D | bit | 0 = wraps, 1 = saturates at both ends | **1** `[MEASURED]` | with 1, two 7-bit compares (about 2 LUTs; the upper one is with 48) | `RM_MIDX_CLAMP` (14) |
| `P_RST_IDX` | **L** | int | 0..48 | **0** `[MEASURED]` on the 5205, `[COMPUTED]` elsewhere | step index at reset (`S = 16`), the flip-flop reset value | `P_IDX_RST` (11), `STEP_RESET` (13), `RM_IDX0` (14), `P_STEP_RESET` (12) |
| `P_RST_PRED` | **L** | 12 bits | 0..4095 | **2048** `[COMPUTED]` from rest at 1/2 VDD | predictor value at reset; no logic | `P_X_RST` (11), `PRED_RESET` (13), `RM_XCAP0` (14) |
| `P_RST_FREEZE` | **L** | bit | 0 = reset **clears** to the reset values, 1 = **freezes** the state | **0** | with 1 reset blocks the enables, cheaper, but the output after reset would not be rest (read at 1/2 VDD on three variants). `acc`, `lc_r`, `ch_r`, `st` are **always cleared** | `P_RST_HOLD` (11), `RM_RST_STEP` (14) |
| `P_OUT_RST` | **L** | enum | `MIDSCALE` = `P_RST_PRED`, `HOLD_LAST` | **`MIDSCALE`** | output register value while the internal reset is high; with `HOLD_LAST` its mux is not synthesised. On the 6585 `MIDSCALE` is **`[READ]`** (`[94]` p. 58, "AOUT and DAO output 1/2 VDD") | same (11) |
| `P_MODE` | D | enum | **`M4`** = 4 bits only · **`M3`** = 3 bits only · **`M_PIN`** = from the `4B/3B` pin | **`M_PIN`** on 5205 / 5218 / 6258, **`M4`** on 6295 / 6585; **`M3` is no variant's default** | **one encoding** (the sections had a two-value enum and an integer 3/4/2; with the enum no value compiled a 3-bit-only core, so `G2` / `I3` could not run; `M3` serves that). **Not a knob**: the pin exists or not (section 3.3). With `M4` the 3-bit logic, `mode3_i`, the sixth mux input and the extra `W_ACC` bit **do not exist**. `mode3`, `base`: section 0.6; **no final shift** | `P_MODE` 3/4/2 (10), `B3_SCALE` (13), `RM_MODE3_SCALE` (14) |
| `P_MODE3_SHIFT` | **L** | int | 0 = base unchanged, **-1** = base lowered by one | **-1** `[ASSUMED]` | the 3-bit doubling (section 0.6); not synthesised with `M4`; **replaces** the omitted final shift of `docs/10` section 5.3 | new: unifies `B3_SCALE` (13), `RM_MODE3_SCALE` (14) |
| `P_MODE3_MAP` | **L** | enum | `HIGH` = `{B3,B2,B1,0}` (5205), `LOW` = `{B2,B1,B0}` (6258) | **`HIGH`** on 5205 / 5218, **`LOW`** on 6258 | wiring of the canonical code inside `generate`: **zero cost**. Which is right is `[UNKNOWN]` (section 4) | `B3_WEIGHTS` (13), `RM_MODE3_MAP` (14) |
| `P_SIGNED` | D | bit | 0 = natural binary, 1 = two's complement | **0** on all | with 0 silence at mid-scale, overflow detected on `[0, 4095]`; two comparators change, **not** the adder | `P_OUT_SIGNED` (12) |
| `P_OVF` | **L** | enum | `WRAP` = `sum[11:0]`, `SAT` = 4095 / 0, `MSB_INJECT` = `{1'b1, sum[10:0]}` on top, `{1'b0, sum[10:0]}` at the bottom | **`WRAP`** on 5205 `[READ]`; **`MSB_INJECT`** on 5218 / 6258 / 6585 `[INTERPRETATION]`; **`WRAP`** on 6295 `[UNKNOWN]` | `WRAP`: **no corrector**, one level less in the critical cone; `MSB_INJECT`: 1 LUT on bit 11 plus two detectors; `SAT`: 12 LUTs. **"Saturate" is our word**, never the volumes': `SAT` is nowhere the default | `PROT_LAW` (13), `P_OVF_LAW` with 4 values (12), `RM_OVF` (14) |
| `P_NCH` | D | int | 1, 4 | **1**, **4** on the 6295 | multiplies `pred`, `idx`, `s_cur`, `pcm_r`; **not** `acc`, adder, ROM, sequencer. With 1 no `ch_i`, `ch_r`, 4-way muxes | `P6295_CHANNELS` (12) |
| `P_D_REG` | **L** | bit | 0 = `S` read from the ROM combinationally, 1 = registered | **1** | with 1, `P_STEP_W` flip-flops per channel and the **ROM out of the adder cone** (timing first) | same (10) |
| `P_SS` | **L** | bit | 0, 1 | **1** | with 0 no 2-way muxes on the state flip-flops, no read network; ports kept, `ss_rdata` = 0. Used to **measure the save-state cost** | `SS_EN` (13) |
| ~~`P_HALF_ROUND`~~ | - | - | - | **suppressed** | no single truncation point: the law is per term (section 0.2) | `P_HALF_ROUND` (10) |
| ~~`P_STEP_MIN`~~ | - | - | - | **suppressed** | filled the flat table; kept as the check `P_STEP_TBL[0] == 16` (`D = 4` units) | `P_STEP_MIN` (10), `RM_DMIN` (14) |
| ~~`P_STEP_IMPL`~~ | - | - | - | **suppressed** | the table is **integers** with index jumps; a multiplicative form would violate `DSP = 0` | `STEP_IMPL` (13) |
| ~~`P_PRED_W`~~ | - | - | - | **not a parameter** | **12 bits on ALL variants**, tags differing: `[READ]` **on the 5205 only** (`[87]` p. 30, *"when all 12 PCM bits become 1"*); `[COMPUTED]` on the **5218** (Note 1: serial output to the external DAC) and **6258** (*"the block is identical to the MSM5218"*); `[COMPUTED]` on **6295** and **6585** (12 = the DAC and its bus, `docs/12` section 2.9.1). `P6295_PRED_W` is suppressed | `PRED_W` (13), `P6295_PRED_W` (12), `RM_XW` (14) |
| `P_CH_INIT` | D | bit | 0, 1 | **1** on 6258 and 6295, **0** elsewhere | enables the core port **`ch_init_stb`** (section 1.4): on channel `ch_i`, `pred <= P_RST_PRED`, `idx <= P_RST_IDX`; realises **`P6295_PHRASE_RESET`** (sections 3.5, 4) and **`P6258_CENTER`** with one circuit. `[COMPUTED]` an OR on the `pred`/`idx` load enable plus the channel decode, **about 4 LUTs (6295), 1 (6258), zero flip-flops** (the load constant is the reset one). With 0, nothing | new |

### 3.3 Common wrapper, timing and reset

**What is NOT a parameter is a PIN**: `4B/3B`, `S1`/`S2`, `SAM1`/`SAM2`, `SS`, `MPU`, `REC/PLAY`, `D/SRAM`, `RAMS1`/`RAMS2`,
`IAD/EAD`, `DAS`, `ANA/SYN`, `BIN/TOC`, `VDS`, `RESET`/`AC` (`docs/13` section 4.5.2); a parameter would remove logic the
chip has. **Divider map, one convention on all variants**: `sel[1]` = first pin (`S1`/`SAM1`), `sel[0]` = second pin
(`S2`/`SAM2`); `docs/12` section 1.7.1 writes the 6258 code with `sam[0] = SAM1`, and **this table, the conversion, wins.**

| `sel` = `{S1,S2}` | 5205 / 5218 | 6585 | 6258 |
|---|---|---|---|
| `00` | **96** (4 kHz) | **160** (4 kHz) | **1024** (4.0 kHz) |
| `01` | **64** (6 kHz) | **40** (16 kHz) | **512** (8.0 kHz) |
| `10` | **48** (8 kHz) | **80** (8 kHz) | **768** (5.3 kHz) |
| `11` | **forbidden** (`P_SEL_HH`) | **20** (32 kHz) | **forbidden** (`P6258_SAM_HH`) |

**TRAP number one**: the mixed combinations are **swapped** between 5205 (`01` = 6 kHz, `10` = 8 kHz) and 6585 (`01` = 16
kHz, `10` = 8 kHz), so the decode table **is not shared** between `generate` branches; `11` on the 6585 is the highest
frequency, and `P_SEL_HH` **does not exist** there. `[MEASURED]` V1 of the 5205 reference gate: `00/01/10` give 96/64/48
ticks, i.e. `sel[1] = S1`.

| Unified name | L/D | Type | Values | Default | Effect | Aliases |
|---|---|---|---|---|---|---|
| `P_CEN_MULT` | **L** | int | 1, 2 | **1** | `cen` pulses per `fosc` period; with 2 the constants double and `t` gains a bit. Only for route B of the 6585 at 32 kHz (`docs/11` section 4.3) | same (11) |
| `P_SEL_HH` | **L** | enum | `STOP`, `DIV_MIN` | **`STOP`** | `S1 = S2 = H` on 5205 and 5218: `STOP` freezes the phase counter (one AND). `[MEASURED]` V1: the 5205 reference clock **is stopped**, so gap 0 holds on this corner too | same (11) |
| `P5205_CAP_LAW` | **L** | enum | `FIXED`, `PROP` | **`FIXED`** | `FIXED`: `T_CAP = T_FALL + P5205_CAP_T`; `PROP`: `T_FALL + DIV/P5205_CAP_DEN`; computed at **elaboration** and registered, no division in silicon | `CAP_LAW` (13), `RM_CAP_LAW` (14) |
| `P5205_CAP_T` / `P5205_CAP_DEN` | **L** | int | 1..15 / power of 2 | **6** / **8** | the numbers of the two laws | `RM_CAP_N` (14) |
| `P5205_OUT_LAW` | **L** | enum | `FIXED`, `PROP` | **`FIXED`** | the same for the output instant; `PROP` with divider 64 is not an integer (`64/24 = 2.667`): **rejected** at elaboration, never rounded silently | `OUT_LAW` (13), `RM_OUT_LAW` (14) |
| `P5205_OUT_T` / `P5205_OUT_DEN` | **L** | int | 1..15 / - | **2** / **24** | idem | `RM_OUT_N` (14) |
| `P6585_CAP_DEN` / `P6585_CAP_RND` | **L** | int / enum | - / `FLOOR`, `CEIL` | **8** / **`FLOOR`** | `T_CAP = DIV / DEN` rounded: 20, 10, 5, **2**; zero logic | `RM_CAP_HALFSTEP` (14) is route B (`P_CEN_MULT = 2`) |
| `P6585_OUT_T` | **L** | int | 0..`T_END` | **`T_FALL`** (80, 40, 20, 10) | output change instant on the 6585 | same (11) |
| `P6585_DIS_DLY` | **L** | int | 1, 2 | **2** | periods of delay of the input disable after the pin rises; with 1 no `dis_pend` | same (11) |
| `P6585_LPF` | D | enum | **only `OFF`** | **`OFF`** | the low-pass filter **is outside the module**: analog, an external 0.01 uF capacitor and a load resistor, only a **graph**; `AOUT` **is not a port** | `LPF_EN` (13), `RM_LPF` (14) |

`T_END = DIV - 1`, `T_FALL = DIV / 2` (all dividers are even), `T_CAP`, `T_OUT` from the laws: **registered constants**
decoded from the pins, compared against `t` (`docs/11` section 1.3). The three reset machines are **three machines**
(`docs/11` sections 2.5, 3.4, 4.5), **not parameterised into each other**; the 6258 one is a level on `AC` (`docs/12`
section 1.8).

### 3.4 MSM5218

| Unified name | L/D | Type | Values | Default | Effect | Aliases |
|---|---|---|---|---|---|---|
| `P_ENC_EN` | **L** | bit | 0, 1 | **1** on 5218, **0** on 6258 | with 0 no `rmOKIADPCM_enc.sv` and no input shift register: playback only, all the host core that embeds the chip needs | `ENC_EN` (13), `P6258_ANALYZER` (12) |
| `P_SER_EN` | **L** | bit | 0, 1 | **1** | with 0 no `ADSI`/`SICK`, `DASO`/`SOCK` paths: **48 bits** and the shift registers at risk of memory inference | `SER_EN` (13), `P6258_SERIAL` (12) |
| `P5218_RST_REASSERT` | **L** | enum | `LATCH_SYM`, `PIN_DIRECT` | **`LATCH_SYM`** | the internal reset follows the value sampled by the latch pulse at `t = 3` **in both directions**: no edge detector on the pin | same (11) |
| `P5218_SCON_W` | **L** | int | 1..4 periods `T` | **1** | width of the low pulse of `SCON`-bar | same (11) |
| `P5218_SICK_EDGE` | **L** | enum | `RISING`, `FALLING` | **`RISING`** | active edge of the input serial clock; `SICK` is **asynchronous**: two registers in `clk` plus edge detector, **never a clock** | same (11) |
| `P5218_ADSI_ORDER` | **L** | enum | `MSB_FIRST`, `LSB_FIRST` | **`MSB_FIRST`** | shift direction of the 12-bit input register | same (11) |
| `P5218_BINTOC_POL` | **L** | enum | `H_IS_BIN`, `H_IS_TOC` | **`H_IS_BIN`** | which level selects binary; the conversion is **one XOR on the MSB** | `BINTOC_POL` (13) |
| `P5218_SR_RST` | **L** | 12 bits | 0..4095 | **0** | input shift register value after reset | same (11) |
| `P5218_ANA_SYNTH_T` | **L** | int | 0..`T_END` | **22** | instant at which, in analysis with simultaneous synthesis, the produced code is consumed | same (11) |
| `P5218_SOCK_DIV` | D | int | - | **2** `[READ]` (192 kHz = `fosc/2`) | 5218 output serial clock divider, **different from the 6258 one** | `SOCK_DIV` (13) merged the two |
| `P5218_SOCK_PHASE` / `_SOCK_IDLE` / `_SO_INV` / `_D0_OUT_3B` | **L** | enum / bit / bit / enum | `LOW_FIRST`,`HIGH_FIRST` / 0,1 / 0,1 / `ZERO`,`COPY_B1` | **`LOW_FIRST`** / **0** / **0** / **`ZERO`** | constants or polarities: zero area | same (11) |
| `P_Q_RULE` | **L** | enum | `FLOOR`, `ROUND_HALF_UP` | **`FLOOR`** saturated at 7 | quantiser decision rule; `ROUND_HALF_UP` adds an adder in the compare | `P5218_Q_RULE` (11), `Q_ROUND` (13), `RM_Q_ROUND` (14) |
| `P_Q_SAT` | **L** | enum | `CLIP7`, `WRAP` | **`CLIP7`** | with `WRAP` no 3-bit saturator | `P5218_Q_SAT` (11), `Q_SAT` (13) |
| `P_Q_ZERO` | **L** | enum | `CODE_0000`, `CODE_1000` | **`CODE_0000`** | code emitted with zero difference | `P5218_Q_ZERO` (11), `Q_ZERO` (13) |
| ~~`P_Q_ORDER`~~ | - | - | - | **suppressed** | **fixed by the printed formulas** (`[READ]` `[87]` p. 9, 11: `Dn` is used "at the present point of time", the update gives `Dn+1`); not a parameter (`docs/10` section 7.3) | `RM_Q_ORDER` (14) |

`[COMPUTED]` **One predictor and one step for the whole chip**, shared by analysis and synthesis (`docs/11` section 3.6): a
separate analyser predictor would make the stream non-reproducible, and the 5218 data are declared compatible with the
5205RS. It also saves area.

### 3.5 MSM6258 and MSM6295

The full tables are in **`docs/12` sections 4.2 and 4.3**, used **as they are** with these corrections, which **win**:

| Correction | What changes | Why |
|---|---|---|
| `P6258_STANDALONE` -> **`P6258_SA`**, default **0** | `docs/13` section 4.4.1 gave `M6258_SA` default 1, `docs/12` section 4.1 `P6258_STANDALONE` default 0 | **0**: the CPU version is the one needed; the stand-alone takes the state from **137** to **555** bits (`docs/12` section 1.13.5; corrected sum in section 3.6) plus 208 bits of RAM. Compiling `1` is **declared** beside the number |
| `P6295_ATT_NUM` from **9** to **16** entries; `P6295_ATT_CODE_HI` **suppressed** | codes `9h`..`Fh` are not in the table (`[READ]` as absence) | entries 9..15 = entry 8: **data**, not logic; one 4-bit addressing (`docs/14` section 5.8.2 row 13) |
| `P6258_SOCK_DIV` stays **16**, distinct from `P5218_SOCK_DIV = 2` | `docs/13` had one `SOCK_DIV` with two defaults | `[MEASURED]`/`[COMPUTED]` `fSOCK = fosc/16` on the 6258, `[READ]` 192 kHz = `fosc/2` on the 5218 |
| `P_NIB_HI_FIRST` | **derived**: **0** on the 6258, **1** on the 6295 | `[READ]` twice: the lower-index sample is in the **low** nibble on the 6258 (`[94]` p. 467 Table 2, "D0 through D3 precedes"), in the **high** one on the 6295 (`[94]` p. 74). `P6258_FIRST_NIBBLE` differs: which nibble of the **first byte after start** comes first, `[ASSUMED]`. Aliases `NIB_ORDER` (13), `P6295_NIBBLE_HI_FIRST` (12) |
| **fifth**: `P6258_PTR_LAW = DIRECT` | `initial_idx = {1'b0, ptr[4:0]}`: **zero extension at the top**; **indices 32..48 are not reachable from the command**; nothing to synthesise | `[READ]` `[94]` p. 479: `P0`-`P4` are *"initial pointers"*. `[COMPUTED]` `ptr <= 31 < 49`: **a wire** |
| **sixth**: `P6295_PRED_W` **suppressed** | 12 bits on all variants (section 3.2) | `docs/12` section 2.9.3 and PART 3 `I27` superseded |
| **seventh**: `P6295_ATT_STYLE` **suppressed** | the attenuator is **always** Horner (sections 2.2, 2.2.1) | `*` with `multstyle` is the **opposite** of **structural `DSP = 0`** |
| **eighth**: `P6295_PHRASE_RESET`, **new** | enum `{PROSEGUE, CENTRO, CENTRO_E_INDICE}` (continue, centre, centre and index), default **`CENTRO_E_INDICE`** `[ASSUMED]`: at the **start of a phrase** `pred[ch] <= P_RST_PRED`, `idx[ch] <= P_RST_IDX`, through `ch_init_stb` (`P_CH_INIT`) | the only `[UNKNOWN]` **without a parametric form**. `[READ]` `docs/12` section 2.7: each phrase has **its own start and end address**. `[COMPUTED]` with `PROSEGUE` a phrase would sound **different at every replay**. No page says it. Cost about **4 LUTs** (6295), **1** (6258), **zero flip-flops** |

**The missing instants** (`docs/10` section 8.4 covers only 5205, 5218, 6585). **None changes the sample values**, only the
cycle comparison on the address pins: **no gap at risk**.

| Parameter | Default | Tag | What it rests on |
|---|---|---|---|
| **`P6258_CAP_T`**: `ld_stb` in **every** `VCK` period | **`DIV/2`**, the **fall** of `VCK` | `[ASSUMED]`, motivated | `[COMPUTED]` the byte write is guaranteed within `tVM + tMH + tWMH = 240 + about 8 = 248` `fosc` periods from the rise of `VCK` (`[READ]` `[87]` p. 133), and `DIV/2 >= 256` for **all** allowed dividers (512, 768, 1024) |
| **`P6258_OUT_T`**: `out_stb` | **`0`**, the **rise** of `VCK` | `[ASSUMED]` | a **one-period latency**, consistent with the first `MCK` at the 2nd rise and valid output from the 3rd (`[READ]` `[87]` p. 136) |
| **`P6295_DEC_T0`**: start of the decode turn | **30** `fosc` periods | `[ASSUMED]` | `= P6295_SLOT_OFS[3] + P6295_ROM_LAT + 1 = 24 + 5 + 1`; **no second instant parameter** (output in the `OUT` tick, section 2.2.1) |

**`P6258_MEM`**: **`NONE`** (**default**, no memory machine); **`SRAM_ROM`** (**specified**, instants **240 / 192 / 32 /
208**, section 5 step 10, gates `A5`, `A13`); **`DRAM`**, **DECLARED NOT WRITTEN, outside the first delivery**, rejected by
an **elaboration guard** (section 3.7), since `docs/12` section 1.12.2 gives dimensions but no edge instants and the machine
cannot be deduced (section 4 row 25); with the defaults (`NONE`, `P6258_SA = 0`) it is outside the compilation needed.

**Closed by the gates** (`docs/12` Appendix B, the 6258 and 6295 reference gates), defaults fixed:
`P6258_STATUS_MAP = 94` (`[MEASURED]` idle status **0x80** = the 1994 map, `D7` = H, `D0`-`D6` = L, coinciding with
`[READ]`; no pointer read-back, no `VOICE` bit; **never the 1987 map by default**: `D7` plus constants is **6 bits and one
mux fewer**; the 6295 busy is **4 registers** read with `rd_n` driving **only** `oe`: no memory risk, slack held by section
6.2 rule 13); `P6295_BUSY_BIT0_IS_CH1 = 1` (`[MEASURED]` channel 1 busy = **bit 0**). **Bench only**: on the 6258 reference
`sft` is **the host's audio clock pulse** (our `cen`) and `drq` a **level** request the chip **lacks** (no `WAIT`/`READY`,
`docs/12` section 1.6): **`drq` is not added**; a host derives DMA requests from `MCK` **in its wrapper**.

### 3.6 Save state: the single inventory, field by field

**This inventory replaces the four divergent lists** (`docs/10` section 10, `docs/11` section 7.1, `docs/12` section 1.13,
`docs/13` section 4.10.2), which mixed two numbers, used old widths and counted registers twice.

#### 3.6.1 The three rules that remove all judgement

1. **Two distinct numbers**: the **flip-flop count** (area, **including synchronisers**) and the **save-state width**.
2. **EVERY flip-flop enters the save state, with ONE exception**: the **pin-decoded constants** `T_END`, `T_FALL`, `T_CAP`,
   `T_OUT` (**7 x 4 = 28 bits**), re-registered from `sel` at each `cen`, which **rebuild themselves** (`docs/11` section 7.1).
3. **`SSW` and `SS_WORDS` are DERIVED `localparam`.** Fields are packed **from bit 0 upward** in the order of the tables,
   **no field split across words**, leftover bits zero; `ss_addr` is `$clog2(SS_WORDS)` wide. **`SS_WORDS` comes FROM THE
   PACKING**: `(SSW + 31) / 32` is only a **lower bound** (16 against **27** on the stand-alone 6258). **The 6295 packs per
   channel** (all fields of channel 0, then channel 1, ...): 20 words, against 22 field by field. A register added later
   goes **at the end**: the map **never changes silently**, since another order reads back silently wrong.

`[COMPUTED]` **Arithmetic error corrected**: the group D subtotal of `docs/12` section 1.13.4 is **389**, not 418, so its
totals **555**, **543**, **525** (section 1.13.5) are off by **29** (true `A+B+C+D` = **526**).

#### 3.6.2 Core - formula and fields

```
      SSW_core = P_NCH * (12 + IXW + (P_D_REG ? P_STEP_W : 0) + 12) + W_ACC + 4 + CHW + 3
```

| Field | Bits | Per channel | Note |
|---|---|---|---|
| `pred` | 12 | yes | the predictor |
| `idx` | `IXW` = **6** | yes | **was 5** in the sections |
| `s_cur` | `P_STEP_W` = **11** | yes | with `P_D_REG = 1`; **was `W_D = 9` or `STEP_W = 12`**, **missing** in `docs/13` |
| `pcm_r` | 12 | yes | the core output register |
| `acc` | `W_ACC` | no | **13** with the 3-bit mode (5205, 5218, 6258), **12** without (6295, 6585); **was 16**; **DERIVED**: `[COMPUTED]` maximum magnitude of `q` 2910 at 4 bits (12 bits) and 5820 at 3 bits (13 bits) |
| `lc_r` | 4 | no | the captured nibble, **holding the sign** `lc_r[3]` |
| `ch_r` | `CHW` | no | only with `P_NCH > 1` |
| `st` | 4 | no | nine states, `S_IDLE..S_WR` |
| ~~`sgn`~~ | - | - | **DOES NOT EXIST**: the sign is used only in `S5`, from `lc_r[3]` |

| Variant | `P_NCH` | `W_ACC` | `CHW` | **`SSW_core`** |
|---|---|---|---|---|
| 5205, 5218, 6258 | 1 | 13 | 0 | **61** |
| 6585 | 1 | 12 | 0 | **60** |
| 6295 | 4 | 12 | 2 | **185** |

#### 3.6.3 Wrapper, variant by variant

**MSM5205 - 14 bits**: `t` 7, **`vck` 1** (a register), `win_ok` 1, `irst` 1, `rst_pend` 1, `pin_d` 1, **`res_pin`
synchroniser 2**. **MSM6585 - 14 bits**: `t` 8, **`vck` 1**, `win_ok` 1, `irst` 1, `dis_pend` 1, **synchroniser 2** (`t` is 9
with `P_CEN_MULT = 2`; `SSW` follows).

**MSM5218 - 75 bits**:

| Group | Fields | Bits |
|---|---|---|
| timing and reset | `t` 7, `vck` 1, `irst` 1, `rst_lat` 1, synchroniser 2 | **12** |
| PCM serial input | `sr_in` 12, `sick_sync` 2, `sick_d` 1, `sick_cnt` 4 | **19** |
| PCM serial output | `sr_out` 12, `sock_div` 1, `sock` 1, `sock_bit` 4, `scon` 1 | **19** |
| quantiser (`P_ENC_EN = 1`) | `dn` 13, `q_code` 4, `q_st` 3 | **20** |
| analysis with synthesis | `ana_syn` 1, `d_out_nib` 4 | **5** |

**MSM6258 - wrapper by groups** (from `docs/12` section 1.13, **minus** the core fields):

| Group | Fields | Bits |
|---|---|---|
| **A - timing** | `fs_cnt` 10, `vck` 1, `mck` 1, `mck_half` 1, `nib_sel` 1, `mode` 2, `mck_phase_cnt` 3 | **19** |
| **B - bus** (`P6258_STATUS_MAP = 94`, **without** the 2 status bits of 1987) | `cs_n` / `rd_n` / `wr_n` synchronisers 6, `wr_q3` / `cs_q3` 2 (since 1.1; `wr_q3` / `rd_q3` before), `d_in_lat` 8, `d_out` 8, commands 3, `ptr` 5, `ac` synchroniser 2, `dc_lat` 1 | **35** |
| **C - serial paths** (`P_SER_EN = 1`) | `adsi_sr` 12, `sick` synchroniser plus edge 3, `pcm_in` 12, `daso_sr` 12, `sock_div` 4, `sock` 1, `sock_bit` 4 | **48** |
| **D - stand-alone** (`P6258_SA = 1`, `P6258_MEM = SRAM_ROM`, `P6258_PTR_PER_CHANNEL = 0`) | **`iram_addr` 208** (16 x 13, **not** 16 x 21), `cnt_hi` 13, **`cnt_lo` 8** (**separate** counter), `sfr` 18, `sfr_cnt` 5, `fst` 8, `ca_lat` 3, `a_out` 19, `stsp` / `pause` / `frst` synchronisers 9, `pause_state` 1, `hz2_cnt` 12, `hz2` 1, `vds_cnt` 8, `vds_prev` 12, `vds_lag` 10, `mem_fsm` 2 | **337** |

**MSM6295 - 345 bits**:

| Group | Fields | Bits |
|---|---|---|
| per channel (x4) | `cur_addr` 18, `end_addr` 18, `byte_buf` 8, `nib_sel` 1, `att` 4, `busy` 1, `start_dly` 7 = **57** | **228** |
| turn, attenuator and mix (section 2.2.1) | `mix_acc` 14, `att_acc` 14, `att_cnt` 4, `turn_ph` 2, `turn_ch` 2, `snd_out` 12 | **48** |
| timing | `smp_cnt` 8, `irst` 1 | **9** |
| ROM fetch | `slot_fsm` 4, `rom_lat_cnt` 3, `a_out` 18, `fetch_ch` 2 | **27** |
| voice table and commands | `tab_state` 3, `phrase_lat` 7, `seq_state` 1 | **11** |
| bus | `cs_n` / `rd_n` / `wr_n` synchronisers 6, `wr_q3` / `cs_q3` 2 (since 1.1; `wr_q3` / `rd_q3` before), `i_lat` 8, `d_out` 4, `reset_n` synchroniser 2 | **22** |

#### 3.6.4 The totals - `[COMPUTED]`, each one the sum of the rows above

| Variant and configuration | Core | Wrapper | **`SSW`** | **`SS_WORDS`** | `ss_addr` |
|---|---|---|---|---|---|
| **MSM5205** | 61 | 14 | **75** | **3** | 2 bits |
| **MSM6585** | 60 | 14 | **74** | **3** | 2 bits |
| **MSM5218** (`P_ENC_EN = 1`, `P_SER_EN = 1`) | 61 | 75 | **136** | **5** | 3 bits |
| **MSM6258 CPU**, `P_SER_EN = 0` | 61 | 19 + 35 = 54 | **115** | **4** | 2 bits |
| **MSM6258 CPU**, `P_SER_EN = 1` | 61 | 19 + 35 + 48 = 102 | **163** | **6** | 3 bits |
| **MSM6258 stand-alone** (`SRAM_ROM`, `P_SER_EN = 1`) | 61 | 102 + 337 = 439 | **500** | **27**: 16 for the internal RAM (one word each, 13 of 32 bits used) plus 11 for the other 292 bits, **by packing** | 5 bits |
| **MSM6295** | 185 | 345 | **530** (`[COMPUTED]` 630 bits once packed per channel) | **20** (per channel, no split; bits over 32 would give 17) | 5 bits |

**Implemented values.** The inventory that counts is the one in `rtl/rmOKIADPCM_ss.svh`; the public bench
prints its derived totals at every run (`make test` in `sim/`): MSM5205 **76** bits in **3** words, MSM6585
**75** in **3**, MSM5218 **133** in **5**, MSM6258 CPU version with the serial paths **165** in **6**, MSM6295
**547** in **21**. They differ by a few bits from the totals computed above: fields were added or widened at
implementation, and the 6295 is packed per channel without splitting a field across words.

These numbers use `IXW = 6`, `P_STEP_W = 11`, `W_ACC = 13/12` and **contain `s_cur`**; they do **not** count twice `smp_nib`
and `pcm_o` (the core's `lc_r`, `pcm_r`) nor `sgn`; they **exclude** the 28 pin-decoded bits, **include** synchronisers and
the 6295 turn state, and use group D = **389**. They are built **by fields, not by difference**: an older 6295 draft
subtracted `- 32 (already in the core)`, while the core fields of the `docs/13` inventory were **101** (`xn` 12 plus `stepi`
5 per channel = 68, `acc` 16 plus `seq` 3 plus the DAC register 12 = 31, `ch_r` 2).

#### 3.6.5 The write side, in numbers

The shell brings **`ss_di[31:0]` = `ss_wdata`** (wires) and one-hot **`ss_wsel[SS_WORDS-1:0]`** (from `ss_addr`, `ss_we`);
each register takes a **fixed slice** of `ss_di`, enabled by `ss_wsel[word]`, and belongs to **one** word; **`ss_ld` is
suppressed**. The core exports **flat `ss_do`**; the **only** `unique case (ss_addr)` is in the **shell**. **No shadow
register**: `[COMPUTED]` it would **double** the state (+75 flip-flops on the 5205, against **82** reference registers),
while the replicated `ss_di` costs **the same 2:1 mux per bit** already planned and **zero flip-flops**. Writing happens with
`st == S0`, outside the critical cone. **Mandatory check**: `P_SS = 0` and `P_SS = 1` give **the same slack**.

### 3.7 Parameters needed by the bench

Rule 1 of section 3.1 holds here too: **no `RM_` in synthesis**; the "In synthesis" column says how each name stands.

| Name | In synthesis | Values | Default | What it is for |
|---|---|---|---|---|
| **`P_VER_TAPS`** | **yes** (hence `P_`) | 0, 1 | **0** | at 1, an **observation-only** bundle (`pred`, `idx`, `s_cur`, nibble, strobes); at 0 it is in a disabled `generate`, **no cell**. **Area and timing ALWAYS with 0**; invariant `I6` proves both compilations give the same sequence. `RM_VER_TAPS` of `docs/14` is superseded |
| **`RM_CHK`** | **no**, never | 0, 1, inside `ifndef SYNTHESIS` | **0** | simulation assertions: predictor band, one nibble per sample, index in `0..48`, coherent save state (formerly `P_CHK`) |
| **`P_TBL_SRC`** | **yes** (hence `P_`) | **`TBL_FLAT`**, **`TBL_MEAS`** | **`TBL_MEAS`** | `TBL_FLAT` = degenerate table (all entries equal, identity update), sample `k` computable **in closed form by hand**, to validate datapath and bench; `TBL_PARAM` **does not exist**. **`TBL_FLAT` is never compiled for hardware**, and the prohibition is **EXECUTABLE** |
| `RM_REF6295_SHIFT`, `RM_REF6295_OFFSET` | no | int | **none** | alignment of the **14-bit** 6295 reference output with our 12 bits; **declared before** the first comparison, kept in the log, otherwise **no** 6295 gap |
| `RM_6258_ADAPTER` | no | 0, 1 | **0** | adapter toward the 6258 reference: `addr = ~dc` `[MEASURED]` (`docs/12` App. B.1) |
| `RM_BANCO` | no | defined / not defined | **not defined** | **the key of the two guards**: a release project **never defines it**, the bench does |

**The guard** is deterministic, independent of simulation, **costs no cell**, fails **before** the fitter; plus a `$fatal`
in `initial` inside `ifndef SYNTHESIS`, plus the `.qsf` comment of section 2.2:

```systemverilog
// Guard 1: degenerate table compiled for hardware.  Guard 2: 6258 DRAM branch, declared NOT WRITTEN (section 3.5).
`ifndef RM_BANCO
  localparam int RM_GUARD_TBL = (P_TBL_SRC == TBL_MEAS) ? 0 : -1;
  localparam int RM_GUARD_MEM = (P6258_MEM != DRAM)     ? 0 : -1;
  logic [RM_GUARD_TBL:0] rm_guard_tbl;   // NEGATIVE range -> elaboration rejected
  logic [RM_GUARD_MEM:0] rm_guard_mem;
`endif
```

---

## 4. THE UNKNOWN DATA - all in one list

**Closed, not returning here**: the **49 values** (section 0.3), **`M(Ln)`** with its two stops (section 0.4), the
**per-term form** (section 0.2), all `[MEASURED]` `docs/06`, and the **acceptance gate of the whole table** (`docs/07`,
**PASSED**). **No row below blocks writing**: each has **a parameter, a default and a declared argument**; **the whole RTL is
written now**. **Absolute rule: no hole is filled with general knowledge about ADPCM, nor by analogy with another chip**;
until a page or a measurement exists, the parameter keeps its default and its tag.

| # | What is not known | Why | Parameter | Default | How it will be filled |
|---|---|---|---|---|---|
| 1 | The table values for the **3-bit mode**, and whether the two magnitude bits are the high ones (`4D, 2D`, as the 5205 implies) or the low ones (`2D, D`, as the 6258 names imply) | the 3-bit formula **is printed on no page**, and **no reference has the `4B/3B` input** | `P_MODE3_SHIFT` = `-1`, `P_MODE3_MAP` | `-1`, `HIGH` on 5205/5218 and `LOW` on 6258 | measurement of the **second** step on silicon: the maps give the ladders `D, 5D, 9D, 13D` against `D, 3D, 5D, 7D`, separating at the second code. The **2:1 ratio** is already green by construction (section 0.5) |
| 2 | Whether the same table holds on **5218, 6295 and 6585** | measured on 5205 and 6258; three witnesses support it (two independent implementations agreeing, the same minimum step, the manufacturer declaring the ADPCM block of 5218 and 6258 identical and the 6295 data compatible), but it is **not measured there** | `P_STEP_TBL` per variant, if ever needed | the same for all | measurement on real silicon, or pin extraction from the 6295 reference (not done: its output goes through channels and attenuation, `docs/06`) |
| 3 | The **mechanism** of the overflow protection of 5218, 6258, 6585 | declared on three variants, **never described**; "saturate / saturation / clip / limit" never appear in the volumes; the only mechanism phrase is "catched and re-routed as the MSB" | `P_OVF` | `MSB_INJECT` `[INTERPRETATION]` | on silicon: drive the predictor to full scale and see whether it returns to zero, stops, or re-enters the upper half; **three outcomes in one run**. The references **saturate signed**, their form, not a manufacturer datum |
| 4 | The protection **at the bottom** | the printed phrase describes only the **upper** overflow | the `{1'b0, sum[10:0]}` branch of `P_OVF = MSB_INJECT`, tagged `[ASSUMED]` in the RTL | the mirror | same measurement as row 3, with code `1000` |
| 5 | The overflow of the **6295** | "overflow", "protection", "saturation" **do not appear** in the 28 pages of the chapter, in **both** editions | `P_OVF` | `WRAP`: the only law a page of this manufacturer describes unambiguously, at zero cost | measurement at the pins, away from the limits |
| 6 | Whether the step is **cleared or frozen** while reset is high | not in the volumes | `P_RST_FREEZE` | 0 = clears | short reset mid-phrase: does the step restart from the minimum or from the previous value |
| 7 | Predictor and step values after reset, **in numbers, on any variant** | not printed | `P_RST_PRED` = 2048 `[COMPUTED]` from rest at 1/2 VDD read on three variants; `P_RST_IDX` = 0 (`[MEASURED]` on the 5205 reference) | 2048, 0 | first sample after a reset with a known stream |
| 8 | 5205: whether the **15.6 us** of capture are **6 T fixed** or `tVCK/8`, and the **5.2 us** of output **2 T** or `tVCK/24` | neither edition says, and `[COMPUTED]` **at 8 kHz the two laws give the same number** | `P5205_CAP_LAW`, `P5205_OUT_LAW` | `FIXED` | oscilloscope at **4 or 6 kHz**, delay from the fall of `VCK` to the output change. **At 8 kHz, the only frequency the first integration needs, it blocks nothing** |
| 9 | 5205 and 5218: the **duty** of `VCK` in numbers | no `tVH`/`tVL` table in either edition | `T_FALL = DIV/2` | `DIV/2` | measurement. On the 5218 **not load-bearing**: all its events start from the rise |
| 10 | 5205 and 5218: what `S1 = S2 = H` does | the data book says only "Prohibited", not a behaviour | `P_SEL_HH` | `STOP` | **no need to fill**: a corner forbidden by the manufacturer, and `STOP` is what the reference does |
| 11 | 5218: **re-activation** of the internal reset after the pin goes high again | in the figure the pin **never rises again** | `P5218_RST_REASSERT` | `LATCH_SYM` | measurement on silicon |
| 12 | 5218: active edge of `SICK`, bit order on `ADSI`, polarity of `BIN/TOC`, phase and idle of `SOCK`, inversion of `MSB/SO`, `D0` output in 3-bit mode, shift register value after reset | not printed for the input | `P5218_SICK_EDGE`, `_ADSI_ORDER`, `_BINTOC_POL`, `_SOCK_PHASE`, `_SOCK_IDLE`, `_SO_INV`, `_D0_OUT_3B`, `_SR_RST` | `RISING`, `MSB_FIRST`, `H_IS_BIN`, `LOW_FIRST`, 0, 0, `ZERO`, 0 | measurement; **for `BIN/TOC` a READING not done**: 5218 chapter of `[87]`, pages 32-37, 39, 40, never opened as images, a minutes-long reading |
| 13 | 5218 and 6258: the **quantiser decision rule** (thresholds, truncation or rounding, saturation when the magnitude of `dn` reaches `8D`, code with `dn = 0`) | `[87]` p. 9-11 print **only the division**, and **no reference exists for the 5218** | `P_Q_RULE`, `P_Q_SAT`, `P_Q_ZERO`, behind `P_ENC_EN` | `FLOOR`, `CLIP7`, `CODE_0000` | **not closable against paper alone**: only encoder-decoder **internal consistency** (T5). With `P_ENC_EN = 0` the analysis path is not synthesised; the host core that embeds the chip needs only playback |
| 14 | 6585: capture instant at **32 kHz** (`tVCK/8 = 2.5 T`, not an integer) and output change instant | the dimension is not an integer, the output instant is not dimensioned | `P6585_CAP_RND`, `P_CEN_MULT`, `P6585_OUT_T`, `P6585_DIS_DLY` | `FLOOR`, 1, `T_FALL`, 2 | measurement on silicon. **No choice changes the sample values**; `tS` max 3 us / `tH` min `tVCK/2` put both 2 T and 3 T inside the valid-data window |
| 15 | 6585: the internal **low-pass filter** at -40 dB/oct | **only a graph**, no order, structure, poles or dimensions, depends on external components | `P6585_LPF = OFF` **fixed** | `OFF` | **not filled from a graph**: outside the boundary; if ever needed, a separate module **declared not bit-exact**, excluded from the gap and counted apart |
| 16 | 6258: the law linking `P0`-`P4` to the step index, and whether the 5 internal-RAM bits are the per-channel pointers | the volume only says they "change the amplitude"; matching the 5 bits of the diagram to the 5 command bits is `[ASSUMED]` | `P6258_PTR_LAW`, `P6258_PTR_MAP[32]`, `P6258_PTR_PER_CHANNEL` | `DIRECT`, identity, 0 | 32 runs with a constant nibble, counting distinct amplitudes. **Invariant**: with `ptr = 0`, the normal use (`[READ]`), the three laws coincide by construction, so **the 6258 is complete even with the law unknown** |
| 17 | 6258: eighteen unprinted boundary cases (two command bits high, `WR` with `CS` high, `SAM1=SAM2=H`, `SP` during pause, underrun and overrun, `VCK` polarity, whether `tVM`/`tMH` hold at every fs, alignment of the 8 ADC bits, analyser latency, whether the 2 Hz scales with fs, 13 or 18 bits in the address register, debounce, ...) | not printed | one each, in `docs/12` PART 3 (I4-I19) with default and effect | see `docs/12` section 4.2 | one by one, as `docs/12` PART 3 says |
| 18 | 6258: threshold and occurrences of the **voice detector** (`VDS`) | the volume writes "a certain value" **twice** | `P6258_VDS_DELTA`, `_VDS_COUNT`, `_VDS_LAG`, behind `P6258_VDS = 0` | 0, 0, 512 `VCK` periods | **not measurable without the chip**: declared. With `P6258_VDS = 0` no counter is synthesised |
| 19 | 6295: the **linear coefficients** of the attenuator, and what codes `9h`..`Fh` do | **only dB** printed, rounded to 0.1 dB = **+-1.2 %** on the coefficient, and **gap 0 does not tolerate 1.2 %**. The five **even** codes fall on 256, 128, 64, 32, 16, exact powers of two, and the `1/16` of `8h` is **printed**; the four odd ones fall on 177, 89, 48, 24, with no constant ratio: **no extrapolation** | `P6295_ATT_NUM[16]` on `P6295_ATT_SHIFT = 8` | `{256,177,128,89,64,48,32,24,16, then 16 repeated}` | on the bench: one phrase on **one channel** with the 16 codes, ratio of samples read at the same instant; an integer over 256 if the denominator is right, otherwise the true denominator is read. **No reference needed: one channel, sixteen runs** |
| 20 | 6295: the **summing law** of the 4 channels into 12 bits | not printed. `[COMPUTED]`: **one channel alone at 0 dB reaches full scale**, so four **do not fit in 12 bits** and the law **cannot be a bare full sum**: it limits or divides | `P6295_MIX_LAW`, `P6295_MIX_CLIP_HI/LO`, `P6295_MIX_W = 14` | 0 = limit, `+2047`/`-2048` | two channels with the **same** phrase: output doubled = law 0 or 3, unchanged = 1; then two channels at full scale to tell limiting from wrapping. **Two runs, four laws.** Invariant: with **one** channel at 0 dB laws 0, 2, 3 coincide and law 1 gives a quarter |
| 21 | 6295: **when** within the period it reads the ROM and in which channel **order**; whether the `5 x tCYC` of `tAD` are latency or margin | not printed, no diagram beyond the `tAD` dimension | `P6295_SLOT_OFS[4]`, `P6295_SLOT_ORDER`, `P6295_ROM_LAT = 5` | `{0,8,16,24}`, fixed, 5 | `A0~A17` on the pins with 4 active channels. **Nothing audible**: the byte is needed **within** the period, not at an instant |
| 22 | 6295: **inclusive** end address, what drops busy at phrase end, which bit is which channel, restart of an active channel, two first bytes in a row, whether reset clears the two-state machine, several channel bits in the second byte, output during the `48 x n` wait clocks, internal reset duration | not printed | `P6295_EA_INCLUSIVE`, `_END_STOPS_BUSY`, `_BUSY_BIT0_IS_CH1` (**closed at 1**), `_RESTART_ACTIVE`, `_SECOND_BYTE_LAW`, `_RESET_CLEARS_SEQ`, `_MULTI_START`, `_PRE_SILENCE`, `_RESET_CYCLES` | 1, 1, 1, 0, 0, 1, 0, 0, 0 | `docs/12` PART 3 (I22, I30-I37) gives the run for each. **`EA_INCLUSIVE` is audible**: wrong, it changes every voice length by 2 samples; measured with a short voice |
| **23** | 6295: the **channel state at the start of a phrase**: predictor and index continue, or restart from centre | `[NOT PRESENT]` in all 28 pages of the chapter, in **both** editions. **It was the only `[UNKNOWN]` WITHOUT a parametric form**: now it has one | **`P6295_PHRASE_RESET`**, enum `{PROSEGUE, CENTRO, CENTRO_E_INDICE}`, through the core port `ch_init_stb` (`P_CH_INIT`, section 3.2) | **`CENTRO_E_INDICE`** `[ASSUMED]`: `pred[ch] <= P_RST_PRED`, `idx[ch] <= P_RST_IDX` | **two phrases in a row on one channel**. `[READ]` `docs/12` section 2.7: each phrase has **its own start and end address**. `[COMPUTED]` with `PROSEGUE` a phrase sounds **different at every replay**, depending on what preceded it. Cost about **4 LUTs** (6295), **1** (6258), **zero flip-flops** |
| **24** | The **instants** of nibble capture and sample output on **6258** and **6295** | not printed (`docs/10` section 8.4 has three rows; `docs/13` section 4.4.2 wrote `[UNKNOWN]` for the 6295) | `P6258_CAP_T`, `P6258_OUT_T`, `P6295_DEC_T0` (section 3.5) | **`DIV/2`**, **`0`**, **`30`**, all `[ASSUMED]`, motivated | at the pins. **None changes the sample values**, only the cycle comparison on the address pins: **no gap at risk**. `[COMPUTED]` `DIV/2 >= 256` for all allowed dividers, and the byte write window closes within **248** `fosc` periods (`[READ]` `[87]` p. 133) |
| **25** | 6258: the **DRAM memory cycle machine** | `[READ]` `docs/12` section 1.12.2 gives the **dimensions** (`RAS` pulses 4, 4, 24, 8; `A8` at 4 and 2; cells `Rn..Rn+3`) but **not the `t` of each edge**, nor the refreshes per `VCK` period: **not deducible**, inventing it is forbidden (section 6.3 point 17) | `P6258_MEM = DRAM`, **DECLARED NOT WRITTEN**, outside the first delivery, rejected by an **elaboration guard** (sections 3.5, 3.7) | **`NONE`**, and `P6258_SA` = **0** | when a diagram with the **instants**, or a measurement, exists. **Blocks nothing**: outside the compilation needed |

---

## 5. THE WRITING ORDER, AND THE GATE THAT CLOSES EACH STEP

**First measure the wrapper, then write the core** (`docs/13` section 4.12.4): the wrapper does not depend on the table and
the primary constraints are played there; if it is not at `M10K = 0` and slack above the reference, the partitioning
changes **now**. **Every gate** (`docs/14` R1, R2): a probe that **does not run** is neither PASS nor FAIL; **validity
invariants first**: if one fails, the run prints `BANCO NON VALIDO` (bench not valid) and **no other number is reported**.

| Step | What is written | Gate that closes it |
|---|---|---|
| **1** | `rmOKIADPCM_pkg.sv` and `rmOKIADPCM_steps.svh`: constants only | elaborates without warnings; **three elaboration `assert`**: `P_STEP_TBL[0] == 16`; `P_STEP_TBL` **strictly increasing** over 49 entries; `1.875 * P_STEP_TBL[48]` fits in `W_ACC` bits (`2910 < 4096`) and the sum in `W_SUM` signed |
| **2** | `rmOKIADPCM_tick.sv`, **5205** branch: phase counter, `VCK` at 50 %, `T_CAP`/`T_OUT`, two-falling-edge reset machine | **C1-C4, C9, C10** of `docs/11` section 8, **G6, G7, G8** of `docs/14`. Then the **first fit**: `M10K = 0`, `DSP = 0`, **slack compared** with `o5205`; area noted as "wrapper only" (the reference spends **6.0**) |
| **3** | `rmOKIADPCM_core.sv` with the measured table, **nine states on one adder** (seven micro-steps at the time of the specification, section 0.2.1; nine since the timing rework, `docs/10` section 8.1) plus the own 7-bit index adder | **I1-I8** of `docs/10` section 12 and **I1-I9** of `docs/14` section 5.1, in this order: **I5** (identity on `cen`, the lever taking the suite from minutes to seconds), **I7** (**fixed 7 cycles** per code), **I1/I2/I3** (5 mV, direction, 2:1 ratio; **`I3` with `P_MODE = M3`**), **I4** (`mod 4096` wrap of the 5205), **I6** (`sh(3+base)` always added in `S1`), **I8** (neutral save state) |
| **4** | - | **TABLE ACCEPTANCE GATE G13 / I9 / V6, ALREADY PASSED (`docs/07`)**: the three sine waves (`0,0,0,3,3,3,7,F,7,F,4,C,4,C` then `4,0,9,C,8,1` repeated, and the other two) must give **1228.8 / 696.3 / 2129.9 units +-10 %** peak-to-peak and a **6-sample** period: obtained **1221 / 688 / 2164** (**-0.6 % / -1.2 % / +1.6 %**), exact. **Here a RE-CHECK on the compiled silicon, not a precondition**: probe `T1` (240 samples per sine wave, under a tenth of a second), **green at every run**; if it failed, the table would be wrong even if all else matched |
| **5** | `sim/`: the **model written from the data book** and state loading via save state | **T2** of `docs/14`, exhaustive on the transition function: `[COMPUTED]` `4096 x 49 x 16 = 3 211 264` transitions of `64` cycles = **205.5 M cycles = 15.8 s** at 13 M cycles/s, **49 parts of 0.32 s**. Zero mismatches against the model, in **every** state, limits included |
| **6** | `rmMSM5205.sv` and project `m5205` | **T3**: gap 0 against the 5205 reference, exhaustive at **depth 4** (`16^4 = 65 536` sequences), **per-sample values** in band `[1024, 3072]`, conversion `$signed(ours) - 2048`. Full fit: **ALM** against 58.8 with the differences of section 2.1, `M10K = 0`, `DSP = 0`, **slack above `o5205`** |
| **7** | `rmOKIADPCM_tick.sv`, **6585** branch, and `rmMSM6585.sv` | **C8, C11** of `docs/11`, **G11** of `docs/14`: capture on the **rise**, divider map **swapped** relative to the 5205, one whole period between release and first capture, two residual captures after the rise. No reference: the data book is the criterion. Fit: `M10K = 0`, `DSP = 0`, slack >= 0 |
| **8** | `rmOKIADPCM_tick.sv` **5218** branch, `rmOKI_ser.sv`, `rmOKIADPCM_enc.sv`, `rmMSM5218.sv` | **C5, C6, C7** of `docs/11`, **G9, G10** of `docs/14`: grid `3T / 5T / 10T / 19T / 22T`, **independent of the divider**; 12 `SOCK` edges per period ending by `t = 33`; "only the last 12 `SICK` pulses count", **free** in a 12-stage shift register. **T5**: encoder-decoder consistency (about **46 M cycles = 3.5 s**). **Check**: no `altshift_taps`, `M10K = 0` |
| **9** | `rmOKI_6258_bus.sv` and `rmMSM6258.sv`, `P6258_SA = 0`, **rate of section 0.9**: **one** nibble per `VCK` period, two samples per byte, **one byte per `MCK` period**, **7 micro-steps per `VCK` period** | **A1-A4** of `docs/12` App. A (`tMH + tML = 1024` fosc periods = 2 x 512; `VCK` at 50 %; `tVM + tMH = 240 < 256`, the fall of `MCK` **inside `VCK` high**, against the contradicting drawings; with `ptr = 0` the three laws coincide). **T7** and gap 0 against the 6258 reference on **per-sample values** (its gate: dividers, rate, direction, minimum step **CONFORMING**; start **DIVERGENT**, not chased) |
| **10** | `rmOKI_6258_mem.sv`, `P6258_SA = 1`, **ONLY `P6258_MEM = SRAM_ROM`** (instants 240 / 192 / 32 / 208); **`DRAM` declared NOT WRITTEN** and rejected by a guard (section 3.5) | **A5**, **A13** of `docs/12` (`2^8 x 8 = 2 K-bit`, the external RAM subdivision step, explaining the **13 + 8** counter), **for `SRAM_ROM` only**. **I9**: the **208-bit** internal RAM (16 x **13**) in **ONE MLAB**, `M10K = 0` on that entity's row; fallback `ramstyle = "logic"` (section 2.2). The point where the primary constraint is most at risk |
| **11** | `rmOKI_6295_voice.sv` and `rmMSM6295.sv` | **A6-A12** of `docs/12` (`48 = 33 + 15`: busy rises at `15 x n` and the voice starts **one sample later**, one mechanism for all three dimensions; `33 x 5 = 165` clocks = 156.25 us = one period; table address = `phrase x 8` by **concatenation**; the exact even coefficients; the 44-terminal count). **T6**, which also **measures** rows 19-22 of section 4. **Sequence of section 2.2.1**: 69 `clk` ticks per sample, **NO multiplier**, **one 14-bit adder OWN to the voice module, used 40 times**, not the shared core adder (priority 1). Plus the **probe of section 0.10**: a **muted** channel at **`8h`** gives `snd = 2048`, not 128 |
| **12** | Closure | **T8** (save state on every variant, saved at **every** sample of a 256-sample run); **T0** repeated; the **structural gate** on all five variants: no entity of the others in each per-entity report, `M10K = 0` and `DSP = 0` **on every row**, slack above the reference **in the same wrapper** where one exists |

`[COMPUTED]` **Suite budget** with 49 entries: `T0` 2 + `T1` 0.1 + `T2` 205.5 + `T3` 13 + `T4` 40 + `T5` 46 + `T6` 30 + `T7`
30 + `T8` 20 = **about 390 M cycles = about 30 s** at 13 M cycles/s, in **nine** independent parts (`T2` alone in 49); `T2`
and `T5` grow with `P_NSTEP`, by `49/32 = 1.53`.

---

## 6. WHAT NOT TO DO

### 6.1 Clean room

1. **Reading, opening, searching or citing third-party RTL sources is forbidden**, and so is **speculating** on their
   insides. **Allowed**: using them as a black box, observing their **PINS**.
2. **The reference is compiled SILENT**: the build prints only the **count** of messages from its files (expected 0). **No
   `-Wall`** with its files compiled (`lint_off` covers lint, **not style** warnings): it cost two exposures (7 headers with
   internal signal names, 2 synthesis notes with two internal table sizes), deleted unread. Strict lint on **our** files
   uses a ports-only stub of the references.
3. **Ports are read from the instantiation in the host project**, never asked of a synthesis tool: synthesis, netlist and
   elaboration **are not pins** (so `sft` of the 6258 reference was found to be the audio clock pulse, after a run had
   driven it the wrong way).
4. **No data on the internal structure of a reference enters the RTL or the documents**; the netlist a conversion tool
   produces from a reference **is not opened**.
5. Nothing from a third-party implementation enters the document or the RTL; the table carries its mark (section 2.3).

#### 6.1.1 The provenance of the table is DECIDED, and the precondition is MET

`docs/14` section 5.7.1 required a **licence and provenance decision by the author BEFORE** writing the decoder. **It has been
taken** (2026-09-29), in the author's words: **"a black box: only the output is analysed, never the code, as done with the
68000"**. So
**measuring the pins of a reference is the AUTHORISED method**, the **same** already used for the **68000 CPU** and the
**FM core** (over **5.66 billion cycles**), observing the **output**, never the code; **the 539 bits extracted at the pins MAY
be in `rtl/`**, and **`P_TBL_SRC = TBL_MEAS` is the release default**; the precondition is **MET**, and its alternatives
(measurement on real silicon, OKI patents, die photos) **remain future confirmation, not a block**. **Three supporting
facts**, cited beside the decision and spelled out in the mark of section 2.3: (1) confirmation against the printed data by
`docs/07`; (2) the **form** chosen by measurement (**49 of 49** against **at most 32 of 49**) from a rule family declared
before the run, on the printed formula alone; (3) the **number** out of an interval declared beforehand (`[2, 32]`).
**Unchanged**: **gap 0 against those references is not a proof of correctness** (section 2.3, `docs/14` sections 5.5 and
5.10 point 9); the proof is the **green gates** and **`docs/07`**.

### 6.2 Structure and synthesis

6. **Forbidden**: runtime selection of the variant; a `case (P_VARIANT)` inside an `always` (use `generate if`).
7. **Forbidden** to turn a **pin** into a compile-time parameter (`4B/3B`, `S1`/`S2`, `SAM1`/`SAM2`, `SS`, `MPU`, `DAS`,
   `ANA/SYN`, `BIN/TOC`, `IAD/EAD`, `RESET`/`AC`): it removes logic the real chip has.
8. **Forbidden** an array without an attribute: the fitter's choice on a large array is an M10K.
9. **Forbidden** an `always @(posedge <not clk>)`, a derived clock, an asynchronous latch. `cen`, `SICK`, `WR`, `RD`, `CS`,
   `ST.SP`, `PAUSE`, `FRST`, `AC`, **`RESET`**, **`res_pin`** are **data**: **two cascaded registers** in the `clk` domain,
   edge detected. **`res_pin` IS SYNCHRONISED, and the reset machines read the SECOND stage** (`docs/11` section 1.1: two
   registers on **EVERY** asynchronous input; `docs/13` section 4.10.2 counts *"pin synchroniser 2"* on 5205 and 6585):
   `[COMPUTED]` **2 flip-flops per variant**, no sample value changes, both bits **in the save state** (section 3.6.1).
10. **Forbidden** an adder tree, two adders in series on one path, a carry chain longer than `W_SUM` bits: wider counters
    split with a **registered** carry (6258: 8 + 13, as the manufacturer describes; 6295: 9 + 9).
11. **Forbidden** a `multicycle` or `false_path` in the `.sdc`: if a path does not close, the structure changes.
12. **Forbidden** an array sized to the maximum across variants, or a counter wider than `$clog2` of the divider.
13. **Forbidden** a combinational path from a bus input to an output: the output **always** comes from a register, the
    strobe drives **only** the buffer enable. **This decides `vck`**: a **1-bit REGISTER** in the save state (`VCK` is an
    **output pin** on 5205, 5218, 6258, 6585), `vck = (t < T_FALL)` being its **load law** (sections 1.4, 3.6.3).
14. **Forbidden** to implement the 6258 transfer windows as an **acceptance condition**: they are a contract toward the CPU,
    not a filter; the chip takes the data when it arrives.
15. **Forbidden** to add ports the chip lacks (`drq` of the 6258 reference, the `sample` pin of the 6295 reference): a host
    derives them **in its wrapper**.
16. **Forbidden** to trade slack or M10K to shave cells, or to simplify a reset machine to gain ALMs.

### 6.3 Data and method

17. **Forbidden to fill an `[UNKNOWN]` with general knowledge about ADPCM** or by analogy: write the parameter, keep the
    default, set the tag.
18. **Forbidden** to present "saturate" as the manufacturer's word: **the volumes never use it**; the only mechanism phrase
    is "catched and re-routed as the MSB".
19. **Forbidden** `(-1 x B3)` literally (a mute decoder) **and** "as it is known to work": it is `(-1)^B3`, **citing the two
    pages** that prove it, tagged `[INTERPRETATION]`.
20. **Forbidden to redo the step-table search in the data books** (negative over 1337 pages, `docs/00-sources.md` section 9)
    and **to re-derive the ceiling of 32** (section 0.1).
21. **Forbidden** to chase a comparison of **instants** against a reference: they are declared divergent; a failing timing
    comparison **is not our defect**, recorded as a declared divergence with the data-book page.
22. **Forbidden** to report a number without its measurement **boundary**, or to compare slacks from different projects.
23. **Forbidden** to compile `P_TBL_SRC = TBL_FLAT` for hardware, or `P6258_MEM = DRAM` (**declared not written**, section
    3.5): **not prose**, two **elaboration guards** make them **illegal** (section 3.7), plus a `$fatal`, plus the `.qsf`
    line (section 2.2). Also forbidden to measure area or timing with `P_VER_TAPS = 1`.
24. **Forbidden to reuse a log**: a new log per run, tagged `b<md5 bench>_r<md5 of rtl/>_o<md5 reference>_<date-time>`;
    without `r` it is not known which RTL a number refers to.
25. **Fuzzing is forbidden**: deterministic, listed stimuli; coverage means **exhaustive over a declared space**.
26. **ZERO ATTEMPTS**: every run declares **beforehand** what it measures and what would be decided; if that cannot be
    answered, it is not run. A bench that is itself wrong is **worse** than none: it sends one chasing ghosts.

---

## 7. HOLES TO FILL BEFORE DELIVERY

Things **no section had written**, listed as work, not surprises. Of eight, **7.1 is CLOSED**; **none of the other seven
prevents writing RTL**: six close with a run or a reading, and only **7.2** cannot be closed from this repository (it changes
the number the 58.8 ALM is compared with, not the RTL).

### 7.1 The table acceptance gate had never been tested - **CLOSED**

**Closed** by `docs/07` (**CONFORMING**, `-0.6 %` / `-1.2 %` / `+1.6 %` on `+-10 %`, exact periodicity); kept as a
**re-check** (section 5 step 4, probe `T1`); what it does not prove is listed in section 0.5.

### 7.2 Which output the reference's parent leaves unconnected

**Open**: read **from the instantiation** in the host project that embeds the reference (supposed `snd_sample`), not from a
tool, and written in a comment of the `m5205` `.qsf` (`docs/13` section 4.12.2); without it the area comparison is uneven.

### 7.3 The alignment law of the 6295 reference output

**Open**: 14 bits against our 12; `RM_REF6295_SHIFT`, `RM_REF6295_OFFSET` have **no default**, a bench convention declared
before the first comparison and logged; until then the 6295 value gap **is not measured** (`docs/14` sections 5.3.2, 5.5).

### 7.4 The names of the `.qsf` assignments of block B

**Open**: `AUTO_RAM_RECOGNITION`, `AUTO_RAM_TO_LCELL_CONVERSION`, `AUTO_DSP_RECOGNITION` to be **confirmed once on the
project's Quartus** (`docs/13` section 4.7.1), with no trial and error; the source attributes remain the primary defence.

### 7.5 Two 6295 probes and one 6258 probe remain to be fixed or run

**Open**: the 6295 bench verdict lines are **unusable** (the steady-state criterion required busy, the measured quantity;
H2/H3 come from the log data) and the probe must be **fixed**; the 6295 `sample` pin count prints `?` (**not implemented, not
a PASS**); `fSOCK` and the 3-bit mode are **not measurable on any reference**, kept from the data book, declared in release.

### 7.6 The numbered pinout of 6258 and 6295

**To declare, not fill**: `[PAGE NOT READ]` `[94]` p. 438-443 (6258), `[94]` p. 65-66 and `[87]` p. 42 (6295); the RTL does
not need it (every signal is there; the 6295 count closes at **44 on a QFP44**); it matters only to a board designer.

### 7.7 A minutes-long reading that has not been done

**Open**: the 5218 `BIN/TOC`-bar polarity is `[UNKNOWN]` but **may be printed** in the 5218 chapter of `[87]`, pages
**32-37, 39, 40**, never opened as images (`docs/11` section 9 row 12): the only hole closed by reading.

### 7.8 Six things that remain undemonstrable or to be declared, and must be written in the release

Not holes: limits and provenance declarations, listed so they are not lost.

1. **The 5218 and 6258 encoder cannot be demonstrated**: the quantiser decision rule is not published and **no black box
   exists for the 5218**; only encoder-decoder internal consistency is checked. The host core that embeds the chip needs
   playback only (`P_ENC_EN = 0`).
2. **The 6295 mix and attenuator have no gap 0** until the coefficients are measured: from the decibels alone they are
   derived at 1.2 %, and gap 0 does not tolerate 1.2 %.
3. **The 6585 filter is not bit-exact by construction**: only a graph, dependent on external components, outside the
   chip boundary.
4. **The coincidence of the number 49 is declared IN THE RELEASE**, beside the 539 bits, where provenance is defended. The
   text, as is: *"`P_NSTEP = 49` coincides with one of the two dimensions exposed by accident by the synthesis notes
   recorded in the development notes (not part of this repository). It does not come from there: it comes out of **climb
   B** of `docs/06`, it is **reproducible from the log**, and it would have been written the same had it been different -
   the expected value declared before the run was `[2, 32]`, and the measurement came out of it."* The claim of `docs/10`
   section 15 that those numbers *"influenced neither `P_NSTEP` nor `W_D`"* no longer holds after correction 0.1 and is
   updated there, so that a reader can compare it with section 0.1.
5. **The 3-bit mode is not measurable on any black box** (no reference has the `4B/3B` input), nor is the 6258 `fSOCK`: both
   stay from the data book, the 2:1 ratio (exact on `S[0] = 16`, section 0.2.1) being the only green invariant.
6. **The 6258 DRAM branch is declared not written** (section 3.5): dimensions without **instants**, a guard rejects the
   value. A **declared choice**, not a gap found later.

---

## 8. WRITING CAN START - what is closed, and what remains

**The four blocking items of the review are closed in this file**, each with the numbers in full:

| Item | Was | Now |
|---|---|---|
| the core could not be written: no micro-step table existed in any document | two drafts suppressed, no third | **section 0.2.1**: seven micro-steps, checked (`0000` gives **2**, `0111` **30**, the 3-bit mode the **exact 2:1** ratio) |
| the 6258: one nibble or two per `VCK` period, a factor 2 on the pitch | the documents contradicted each other | **section 0.9**: **one**, with `[READ]`, `[COMPUTED]` and `[MEASURED]` coinciding |
| the save state had four inventories, old widths and a wrong subtraction | totals between 426 and 526 bits | **section 3.6**: one inventory by fields, `SSW`, `SS_WORDS` **derived**, totals **75 / 74 / 136 / 115 / 163 / 500 / 530** |
| the 6295 2048 offset had no home | with code `8h` silence would go to 128 | **section 0.10**: **re-centred** chain, six rows, **zero cells** to enter and leave the centre |

**The direct threat to the primary constraint is removed**: the **21-bit word does not exist**; the 6258 array is **16 x 13
= 208 bits** in **one MLAB**, the 8 low bits a separate counter (sections 2.2, 3.6.3), no M10K by construction, with a
declared fallback. **What remains does not block**: the **25 rows of section 4** and the **seven holes of section 7** each
have **a parameter, a declared default and the run that will close it**; the only item that cannot be closed from this
repository is section 7.2, which changes the number the 58.8 ALM is compared with, not the RTL.
