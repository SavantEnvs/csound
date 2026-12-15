# Hang in `pvsynth` phase wrapping (`OOps/pvsanal.c:887-888`)

`process_frame` wraps each bin's phase with

    while(the_phase >= TWOPI) the_phase = (cs_float)(the_phase - TWOPI);
    while(the_phase < 0) the_phase = (cs_float)(the_phase + TWOPI);

The phase comes from the frequency in the PVOC-EX frame, so a file with a huge (or
infinite) frequency value makes the loop run for minutes, or forever once subtracting
`TWOPI` no longer changes the double. An upstream defect: a malformed analysis file
hangs any orchestra that resynthesizes it.

Both `hang-*.pvx` came out of the `pvoc` target while it still fed `pvsdiskin`/`pvsfread`
output into `pvsynth`. Under libFuzzer they stop in `process_frame` at line 887 or 888.
The hangs pulled Mayhem's `pvoc` runs down to ~1 exec/s, so `fuzz_pvoc` no longer calls
`pvsynth` (see the comment in `mayhem/harnesses/fuzz_pvoc.c`). They are kept out of
`testsuite/` for that reason.

Reproduce with the csound CLI that `mayhem/build.sh` builds (it hangs; the seed
`mayhem/pvoc/testsuite/test_pvsdiskin_single.pvx` finishes at once):

    cd "$(mktemp -d)" && cp /mayhem/mayhem/pvoc/known-findings/pvsynth-phase-wrap-hang/hang-1.pvx input.pvx
    timeout 30 /mayhem/mayhem/build-test/csound /mayhem/mayhem/pvoc/known-findings/pvsynth-phase-wrap-hang/hang.csd; echo $?   # 124
