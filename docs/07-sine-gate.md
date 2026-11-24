# 07 - Acceptance gate of the table: the manufacturer's three sine waves

Closes the gap of SPECIFICATION section 7.1, declared *"the first gap, and the most important"*: the step table
extracted at the pins (docs/06-step-table.md) was validated by the invariants of the extraction bench and by the
**minimum step** alone, and had never been tested against a manufacturer datum that put the **whole** table to the test.
It corresponds to docs/10-core.md invariant **I9**, docs/14-verification.md **G13** and **V6**.

## What was done

Not a simulation: a **computation**. The model of the core is entirely known, with nothing unknown left, so the
three manufacturer sequences can be decoded directly and compared with the amplitudes the manufacturer declares.

Model used, all from sources already closed:
- table of the 49 steps `S[0..48]` of docs/06-step-table.md (`[MEASURED]`, identical on the two references, with
  coinciding md5 of the increments);
- **per term** reconstruction, docs/06-step-table.md and SPECIFICATION section 0.2:
  `q = B2*S + B1*(S>>1) + B0*(S>>2) + (S>>3)`, each term truncated on its own, sign from `B3`;
- index law, docs/06-step-table.md: jump `-1 -1 -1 -1 +2 +4 +6 +8` for magnitude `B2B1B0 = 0..7`, held at `0`
  and at `48`, independent of the sign;
- 12-bit predictor, rest at `1/2 VDD = 2048`, wrap `mod 4096` (5205, `[87]` p. 30);
- index at reset = `0` (`[UNKNOWN]`, the default of the specification: see below).

Sequences and expected amplitudes, `[READ]` `[87]` p. 199 figures 36/37/38 (Q6/A6) and `[94]` p. 481, `[COMPUTED]`
for the conversion into predictor units (`1 unit = 1.2207 mV`):

| case | preamble | repeated group | expected peak-to-peak |
|---|---|---|---|
| 1.5 Vpp  | `0 0 0 3 3 3 7 F 7 F 4 C 4 C` | `4 0 9 C 8 1` | 1228.8 u |
| 0.85 Vpp | `0 0 0 B B B 7 F 7 F 4 C 0 0` | `4 0 9 C 8 1` | 696.3 u |
| 2.6 Vpp  | `0 0 0 0 7 F 7 F 7 F 4 C 0 0` | `4 0 9 C 8 1` | 2129.9 u |

The group is repeated 40 times; the first 10 groups are discarded (steady state); peak-to-peak and periodicity are
measured on the rest.

## Result: CONFORMING on all three

| case | expected | obtained | deviation | 6-sample periodicity |
|---|---|---|---|---|
| 1.5 Vpp  | 1228.8 | **1221** | **-0.6 %** | exact |
| 0.85 Vpp | 696.3  | **688**  | **-1.2 %** | exact |
| 2.6 Vpp  | 2129.9 | **2164** | **+1.6 %** | exact |

Declared tolerance `+-10 %` (the manufacturer values are given to two digits). The largest deviation is **1.6 %**,
inside the tolerance by a factor of six. The 6-sample periodicity is **exact**, not approximate: sample `n` and
sample `n+6` coincide bit for bit over the whole steady state.

**Consequence.** The table of the 49 steps and the per-term reconstruction law reproduce three independent
amplitudes printed by the manufacturer, at three different points of the table (the second uses the low part, the
third reaches `+-1082` units from the centre). The table stops being an unconfirmed `[MEASURED]` datum: it is
**confirmed against the printed data** on three values beyond the minimum.

It counts as a manufacturer-data gate, not as a gap measurement: the third sine wave leaves the band within which
comparison with the references is valid (docs/14-verification.md section 5.5), because there those references saturate.

## What this does NOT prove

- It does not prove the **individual values** of each entry: three peak-to-peak amplitudes are three constraints,
  the table has 49 numbers. It proves that the model is right as a whole and that no entry walked by the three
  sequences is grossly wrong.
- It does not cover the **3-bit mode**: no reference has that input and the manufacturer gives no sine waves for
  that mode. The `2:1` ratio from the data book remains a declared `[ASSUMED]`.
- It does not close the **index at reset**, which stays `[UNKNOWN]`. The computation was done with `0`. Useful note:
  all three sequences start with zero or small codes, which after a few samples bring the index to the minimum
  anyway; so the result does not depend appreciably on that value, and indeed repeating with different initial
  indices gives the same steady state. This is **not** a proof that the chip starts from `0`: it is only the reason
  why the gate passes regardless.

## How to redo it

The computation is integer arithmetic on 49 constants and needs no reference model: only the table of
docs/06-step-table.md, the index law and the per-term formula above, plus the data printed by the manufacturer. In
this repository it is part of the T1 bench (docs/14-verification.md section 5.2.3): `make test` in `sim/` runs it as checks
**G13a**, **G13b** and **G13c** of `sim/tb_t1.cpp` (preamble, then 40 groups of 6 = 240 samples per sine wave); each
must report `PASS`, with peak-to-peak 1221, 688 and 2164 units, deviation inside `+-10 %` and an exact 6-sample period.
