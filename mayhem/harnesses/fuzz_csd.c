/* Whole CSD document: the <CsoundSynthesizer> container reader, <CsOptions> option parser,
 * orchestra compiler, score preprocessor, then init + a bounded performance of every opcode
 * and GEN routine the document uses — csoundCompileCSD(mode=1 text) + csoundStart +
 * csoundPerformKsmps. Audio output is forced off (-n) after the document's own options. */
#include "common.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  CSOUND *cs = harness_create();
  char *csd = harness_cstr(data, size);
  if (csoundCompileCSD(cs, csd, 1, 0) == 0) {
    csoundSetOption(cs, "-n");
    harness_perform(cs, 64);
  }
  free(csd);
  csoundDestroy(cs);
  return 0;
}
