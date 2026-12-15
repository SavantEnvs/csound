/* PVOC-EX analysis file reader (OOps/pvfileio.c WAVE_EX/PVOCDATA header parsing, memfiles.c
 * PVOCEX_LoadFile) through pvsfread/pvsinfo, pvsdiskin, pvread and pvoc on the fuzzed file.
 * ksmps is small so typical analysis overlaps (>= ksmps) use the non-sliding pvs path.
 *
 * The fsigs that pvsfread/pvsdiskin produce are not fed to pvsynth. pvsynth's
 * process_frame (OOps/pvsanal.c:887-888) wraps the phase with
 * `while (the_phase >= TWOPI) the_phase -= TWOPI`, so a frame with a huge frequency
 * value loops for minutes, or forever once subtracting TWOPI no longer changes the
 * double. That upstream hang is recorded, with reproducers, in
 * mayhem/pvoc/known-findings/pvsynth-phase-wrap-hang/. With pvsynth in this target,
 * the corpus drifted toward such inputs and Mayhem ran ~1 exec/s on the file parser.
 * pvsynth is a synthesis opcode, not a file reader, so taking it out narrows nothing
 * the target is for: the readers still run every k-cycle. */
#include "common.h"

static const char kOrc[] =
  "sr = 44100\nksmps = 8\nnchnls = 1\n0dbfs = 1\n"
  "instr 1\n kt line 0, p3, 1\n fs pvsfread kt, \"@F@\"\n"
  " i1, i2, i3, i4 pvsinfo fs\nendin\n"
  "instr 2\n fs pvsdiskin \"@F@\", 1, 1\nendin\n"
  "instr 3\n kt line 0, p3, 1\n kf, ka pvread kt, \"@F@\", 3\nendin\n"
  "instr 4\n kt line 0, p3, 1\n a1 pvoc kt, 1, \"@F@\"\n out a1\nendin\n";

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  harness_run_file_orc("input.pvx", data, size, kOrc,
                       "i1 0 0.1\ni2 0 0.1\ni3 0 0.1\ni4 0 0.1\n", 400);
  return 0;
}
