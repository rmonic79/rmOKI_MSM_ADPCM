# 06 - The step table, measured at the pins

> The step table and the law that walks it are not in the data books (docs/00-sources.md section 9). Here they come
> **from measurement**, extracted separately from two black-box references, after the cycle gates of the bench notes.
> Tags: `[MEASURED]` read at the pins; `[COMPUTED]` calculated from measured values; `[ASSUMED]` declared.

## Summary of the result

| Item | Result | From |
|---|---|---|
| Number of entries | **49** | climb B, the same on 5205 and 6258 |
| Steps | 16, 17, 19 ... 1552: one integer per entry, increasing | analysis R, "per term" rule |
| Increment | `q = (-1)^B3 * ( B2*S + B1*(S>>1) + B0*(S>>2) + (S>>3) )` | analysis R; sign from A |
| Index jump for magnitude 0..7 | -1 -1 -1 -1 +2 +4 +6 +8, independent of the sign | A, confirmed by T, S and V |
| Index limits | held at 0 at the bottom, held at 48 at the top | climb B; `[COMPUTED]` at the bottom |
| State after reset | index 0 (S = 16) in the 5205; in the 6258 index 0 after a first code 0 | A and B |
| 5205 against 6258 | **identical tables**, 49 vectors out of 49 | runs on the two references |
| Manufacturer gate (5 mV) | CONFORMING on both | minimum state: +2 / -2 |
| 3-bit mode, 2:1 ratio | NOT MEASURABLE | neither reference has the 4B/3B input |

**What matters for the area.** The table is made of **49 step values**, not of increments: 49 x 11 bits = 539 bits
of constants, plus a 6-bit index. The increment takes four shifts and one sum.

## Extraction runs

The extraction used the two black-box references, outside this repository: the first models the MSM5205 (1284 runs),
the second the MSM6258 (1300 runs). Invariants I1 (identical runs, identical readings) and I2 (readings independent of
the codes that follow) held on both. Each run is aligned to the edges of its reference: on the 5205 the nibble changes
half a period after each VCK pulse and each sample is read in the middle of the next period; on the 6258 the grid
restarts at START, and a declared calibration gave byte 0 serving samples 0 and 1, low nibble first, CONFORMING to
`[94]` p. 467. These probes cannot be rerun from this repository; the table is confirmed independently by the
manufacturer sine sequences (docs/07-sine-gate.md) and by the public bench (`sim/`, gate G13).

## Which probe gives the number of entries

The number was declared, before the run, as the **result of climb B**, with only an interval expected: [2, 32].

**How the climb works.** `[0]` followed by `U = [4, 0]` repeated k times: U goes up by +2 and down by -1, so it nets
+1 (the jumps per magnitude come from closure A). At each rung the vector of the 8 increments of codes 8..15 is
measured, with probes that move away from full scale. The vector changes at every rung up to rung 47, then stays
still: the plateau. One more +8 reaches the top, with a new vector; another +8 leaves it still. **Result:** 48
distinct vectors up to the plateau, plus the top = **49**, identical on the two references.

**The ceiling of 32 does not hold**: it was deduced from P0-P4 ("initial pointers", `[94]` p. 479), five bits that
choose the **starting** state among 32, not the length of the table. The measurement came out of the interval and wins.

**Clean room.** The 49 coincides with one of the two array sizes exposed by the synthesis notes of one reference
(recorded in the development notes, not in this repository). It does not come from there: it comes out of climb B,
reproducible from the log and the bench, and it would have been written the same had it been different.

## How it was measured

1. **A - clean closure.** Signature of a state: the 6 increments of the tail 0,8,0,8,0,8. From the reset state every
   code 0..15 is tried, until no new signatures appear. Only runs with every reading strictly inside (-2048, +2047)
   count: a reading at full scale may be saturated (both references saturate) and discards the measurement. 45
   states found (5205) and 46 (6258: one more, for the first sample after START). The count of A is a minimum: the
   half-step signature does not separate indices 0-4, which all have half step 2.
2. **B - climb.** As described above.
3. **T - mapping A onto B, and transparency test of saturation.** All 45 regular states of A are recognised, one by
   one and without ambiguity, in a rung of B, by comparing the clean increments with the vector of the rung. 22 of
   them lie on rungs that B reached **through** full scale, and they come back identical: saturation alters neither
   the index nor the stored value. With the true ranks, the jumps of A give 12 discrepancies out of 699, all
   transitions towards indices 1-4, which A confuses with index 0: from rung 0 codes 4 and 5 (+2, +4) with their
   negatives = 4; from rung 5 codes 0-3 (-1) with their negatives = 8. Total 12 `[COMPUTED]`.
4. **S - jumps from the rungs that A does not cover** (indices 1-4): 32 comparisons, 0 discrepancies.
5. **V - check of the model of B.** At each rung, sequences 8..15 and 15..8 compared with the predictions: 561
   increments, **0 discrepancies** on both references.
6. **R - analysis of the arithmetic, downstream and outside the criteria of the bench.** **Deviation from the line**
   (L + 1/2) x nearest real step: maximum 1.17 units, distribution -1: 80, 0: 295, +1: 17. **Family of integer
   rules**, declared beforehand and derived entirely from the printed formula `qn = 4ΔB2 + 2ΔB1 + ΔB0 + Δ/2` (`[87]`
   p. 11): for each rung, all integers S = 0..65535 that reproduce the 8 measured increments are searched:

| Rule | Rungs reproduced | S unique and increasing |
|---|---|---|
| single truncation `floor((2L+1)·S / 2^b)`, b = 1, 2, 3, 4 | 12, 18, 26, 32 out of 49 | no |
| per term `B2·(S>>a) + B1·(S>>(a+1)) + B0·(S>>(a+2)) + (S>>(a+3))`, a = 0 | **49 out of 49** | **yes, interval of width 0 on every rung** |
| per term, a = 1 and a = 2 | 49 out of 49 | yes, but S not unique (total widths 49 and 147) |

The "per term, a = 0" rule is the printed formula with Δ = S/4 and **each term truncated on its own**: 4Δ = S,
2Δ = S>>1, Δ = S>>2, Δ/2 = S>>3. The "per term" form is also known from the general ADPCM literature; for this reason
the family was declared whole before the run, and the result counts only as a measurement.

## The table `[MEASURED]`

Index i = 0..48, step value S (identical on 5205 and 6258); the increments measured for each index and each code
8..15 are all reproduced exactly by the rule:

```
 i :  0   1   2   3   4   5   6   7   8   9  10  11  12  13  14  15
 S : 16  17  19  21  23  25  28  31  34  37  41  45  50  55  60  66

 i : 16  17  18  19  20  21  22  23  24  25  26  27  28  29  30  31
 S : 73  80  88  97 107 118 130 143 157 173 190 209 230 253 279 307

 i : 32  33  34  35  36  37  38  39  40  41  42  43  44  45  46  47  48
 S :337 371 408 449 494 544 598 658 724 796 876 963 1060 1166 1282 1411 1552
```

**Complete law of the sample `[MEASURED]`**, for the code L = {B3, B2, B1, B0}:

- `q = B2·S[i] + B1·(S[i]>>1) + B0·(S[i]>>2) + (S[i]>>3)`, with a minus sign if B3 = 1. In the 5205 the symmetry is
  exact: 343 comparisons, 0 discrepancies.
- `i' = i + {-1,-1,-1,-1,+2,+4,+6,+8}[B2B1B0]`, held at 0 and at 48. The jumps do not depend on the sign: 342 and 350
  comparisons, 0 discrepancies.
- In the 5205, after reset, the index is 0. In the 6258, after a first code 0, the index is 0; the transitions from
  the special first sample with the other codes were **not** verified: that state does not map onto any rung.

## Differences not to replicate

| Reference | Difference | Result |
|---|---|---|
| 6258 | **First sample after START:** codes 0..7 -> 0, 4, 8 ... 28; codes 8..15 -> -4, -8 ... -32. No half step and asymmetric sign. The 8 symmetry discrepancies of the 6258 **all** fall in this state (empty prefix), none elsewhere. The data book provides no special sample. | DIVERGENT: not replicated |
| 5205 and 6258 | They saturate at full scale. For the 5205 the data book says the output goes back to zero; for the 6258 a protection is declared. | overflow: from the data book for the 5205 |

## Three witnesses on the same table

1. The two black-box references, independent implementations in two languages, give **the same 49 values** and jump law.
2. They give **the same minimum step** (4.883 mV every 2 samples), as the data books state (`[94]` p. 429 for the
   5218, `[87]` p. 193 for the 5205).
3. The manufacturer declares the ADPCM block of the 5218 and of the 6258 identical (`[87]` p. 115, `[94]` p. 438).

This is the argument for using **one table on all variants**; on the 5218, 6295 and 6585 it remains a motivated,
unmeasured extension. The 6295 declares its data compatible with those analysed by the 5218 and 6258 (`[87]` p. 46).

## What stays open

- **3-bit mode.** Neither reference has the 4B/3B input: the 3-bit scaling stays from the data book (2:1 ratio of the
  minimum step); the use of the same table is `[ASSUMED]`.
- **6295.** Table not extracted from a 6295 reference: its output passes through channels and attenuation, and the
  cycle gate found its timing divergent.
