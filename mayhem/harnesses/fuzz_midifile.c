/* Standard MIDI File reader (InOut/midifile.c: MThd/MTrk chunks, tempo map, running status,
 * sysex/meta events) via the --midifile option, with MIDI events dispatched to an
 * instrument (midirecv.c) during a bounded performance. */
#include "common.h"

static const char kOrc[] =
  "sr = 8000\nksmps = 16\nnchnls = 1\n0dbfs = 1\n"
  "massign 0, 1\n"
  "instr 1\n inum notnum\n ivel veloc\n kbend pchbend\n kc ctrl7 1, 1, 0, 1\n"
  " a1 oscili ivel / 127, cpsmidinn(inum)\n out a1\nendin\n";

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  const char *path = harness_write_file("input.mid", data, size);
  char opt[4300];
  snprintf(opt, sizeof opt, "--midifile=%s", path);
  CSOUND *cs = harness_create();
  csoundSetOption(cs, opt);
  csoundSetOption(cs, "-T");
  if (csoundCompileOrc(cs, kOrc, 0) == 0) {
    csoundEventString(cs, "f0 2\n", 0);
    harness_perform(cs, 256);
  }
  csoundDestroy(cs);
  return 0;
}
