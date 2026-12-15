# UBSan signed-integer-overflow in `osckki` (`OOps/ugens2.c:1398`)

Both inputs halt `fuzz_score` with
`OOps/ugens2.c:1398:15: runtime error: signed integer overflow ... in type 'int32_t'`
(an upstream defect in the k-rate oscillator phase accumulation).
Kept out of `testsuite/` so a crashing seed never breaks Mayhem's start-up probe.

Reproduce: `/mayhem/fuzz_score-standalone mayhem/score/known-findings/ugens2-osckki-int-overflow/test30.sco`
