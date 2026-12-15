/* Legacy analysis files loaded through memfiles.c: hetro breakpoint sets (adsyn), LPC files
 * (lpread/lpreson: LPHEADER, poles/coefficients) and cvanal impulse responses (convolve).
 * The first input byte selects the reader; the rest is the file. */
#include "common.h"

static const char kHet[] =
  "sr = 44100\nksmps = 64\nnchnls = 1\n0dbfs = 1\n"
  "instr 1\n a1 adsyn 1, 1, 1, \"@F@\"\n out a1\nendin\n";
static const char kLpc[] =
  "sr = 44100\nksmps = 64\nnchnls = 1\n0dbfs = 1\n"
  "instr 1\n kt line 0, p3, 1\n krmsr, krmso, kerr, kcps lpread kt, \"@F@\"\n"
  " a0 buzz krmso, kcps, 20, -1\n a1 lpreson a0\n out a1\nendin\n";
static const char kCv[] =
  "sr = 44100\nksmps = 64\nnchnls = 1\n0dbfs = 1\n"
  "instr 1\n a0 rand 0.5\n a1 convolve a0, \"@F@\"\n out a1\nendin\n";

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  if (size < 1) return 0;
  switch (data[0] % 3) {
  case 0: harness_run_file_orc("input.het", data + 1, size - 1, kHet, "i1 0 0.1\n", 80); break;
  case 1: harness_run_file_orc("input.lpc", data + 1, size - 1, kLpc, "i1 0 0.1\n", 80); break;
  default: harness_run_file_orc("input.cv", data + 1, size - 1, kCv, "i1 0 0.1\n", 80); break;
  }
  return 0;
}
