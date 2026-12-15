/* MP3 file reader: the bundled libmpadec (InOut/libmpadec: header/Xing/ID3 parsing, layer
 * I/II/III decoding) reached through the mp3len and mp3in opcodes on the fuzzed file. */
#include "common.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  const char *path = harness_write_file("input.mp3", data, size);
  char orc[8192];
  snprintf(orc, sizeof orc,
           "sr = 44100\nksmps = 64\nnchnls = 2\n0dbfs = 1\n"
           "instr 1\n ilen mp3len \"%s\"\n print ilen\nendin\n"
           "instr 2\n a1, a2 mp3in \"%s\"\n outs a1, a2\nendin\n",
           path, path);
  CSOUND *cs = harness_create();
  if (csoundCompileOrc(cs, orc, 0) == 0) {
    csoundEventString(cs, "i1 0 0.01\ni2 0 1\n", 0);
    harness_perform(cs, 32);
  }
  csoundDestroy(cs);
  return 0;
}
