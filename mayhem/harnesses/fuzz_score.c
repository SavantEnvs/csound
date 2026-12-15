/* Score language: csoundEventString() before csoundStart() — the score preprocessor
 * (macros, loops, carry), sread, sort, tempo warping and score event dispatch. A fixed
 * orchestra whose instruments read their p-fields is compiled with csoundCompileOrc(); the
 * whole input is then queued as score text (include/csound.h: calls before csoundStart()
 * are pre-processed and sorted as score) and performed for a bounded number of k-cycles.
 * No input is filtered: a NUL byte simply ends the C string early. */
#include "common.h"

static const char kOrc[] =
  "sr = 8000\nksmps = 16\nnchnls = 1\n0dbfs = 1\n"
  "instr 1\n i1 = p4\n i2 = p5\n a1 oscili 0.1, 440 + i1\n out a1\nendin\n"
  "instr 2\n S1 = \"x\"\n k1 line p4, p3, p5\nendin\n"
  "instr 3\n print p1, p2, p3\nendin\n";

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  CSOUND *cs = harness_create();
  if (csoundCompileOrc(cs, kOrc, 0) == 0) {
    char *sco = harness_cstr(data, size);
    csoundEventString(cs, sco, 0);
    harness_perform(cs, 64);
    free(sco);
  }
  csoundDestroy(cs);
  return 0;
}
