/* SoundFont 2 reader (Opcodes/sfont.c: RIFF sfbk chunk walk, phdr/pbag/pgen/inst/ibag/igen/shdr
 * tables, preset/layer/split building) via sfload, then the listing opcodes, preset assignment
 * and sample playback (sfplay3 / sfinstr3) on the fuzzed file. */
#include "common.h"

static const char kOrc[] =
  "sr = 44100\nksmps = 64\nnchnls = 2\n0dbfs = 1\n"
  "gisf sfload \"@F@\"\n"
  "sfplist gisf\nsfilist gisf\n"
  "gipre sfpreset 0, 0, gisf, 0\n"
  "sfpassign 10, gisf\n"
  "instr 1\n a1, a2 sfplay3 100, 60, 1, 1, gipre\n outs a1, a2\nendin\n"
  "instr 2\n a1, a2 sfplay3 90, 72, 1, 1, 10\n outs a1, a2\nendin\n"
  "instr 3\n a1, a2 sfinstr3 100, 48, 1, 1, 0, gisf\n outs a1, a2\nendin\n";

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  harness_run_file_orc("input.sf2", data, size, kOrc, "i1 0 0.1\ni2 0 0.1\ni3 0 0.1\n", 64);
  return 0;
}
