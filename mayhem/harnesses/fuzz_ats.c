/* ATS analysis file reader (Opcodes/ugnorman.c: header and byte-order detection, partial and
 * noise-band frames via memfiles.c) through ATSinfo, ATSread, ATSadd, ATSaddnz, ATSsinnoi and
 * ATSbufread on the fuzzed file. */
#include "common.h"

static const char kOrc[] =
  "sr = 44100\nksmps = 64\nnchnls = 1\n0dbfs = 1\n"
  "giSine ftgen 1, 0, 16384, 10, 1\n"
  "instr 1\n"
  " i0 ATSinfo \"@F@\", 0\n i1 ATSinfo \"@F@\", 1\n i2 ATSinfo \"@F@\", 2\n"
  " i3 ATSinfo \"@F@\", 3\n i4 ATSinfo \"@F@\", 4\n i5 ATSinfo \"@F@\", 5\n"
  " i6 ATSinfo \"@F@\", 6\n i7 ATSinfo \"@F@\", 7\n i8 ATSinfo \"@F@\", 8\nendin\n"
  "instr 2\n kt line 0, p3, 1\n kf, ka ATSread kt, \"@F@\", 1\nendin\n"
  "instr 3\n kt line 0, p3, 1\n a1 ATSadd kt, 1, \"@F@\", 1, 2\n out a1\nendin\n"
  "instr 4\n kt line 0, p3, 1\n a1 ATSaddnz kt, \"@F@\", 2\n out a1\nendin\n"
  "instr 5\n kt line 0, p3, 1\n a1 ATSsinnoi kt, 1, 1, 1, \"@F@\", 2\n out a1\nendin\n"
  "instr 6\n kt line 0, p3, 1\n ATSbufread kt, 1, \"@F@\", 2\nendin\n";

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  harness_run_file_orc("input.ats", data, size, kOrc,
                       "i1 0 0.1\ni2 0 0.1\ni3 0 0.1\ni4 0 0.1\ni5 0 0.1\ni6 0 0.1\n", 80);
  return 0;
}
