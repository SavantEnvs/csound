/* Orchestra compiler: preprocessor, lexer/parser, semantic checks, type system (structs,
 * UDOs), expression expansion, optimizer and instrument compilation — csoundCompileOrc().
 * No csoundStart(), so no opcode runs. */
#include "common.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  CSOUND *cs = harness_create();
  char *orc = harness_cstr(data, size);
  csoundCompileOrc(cs, orc, 0);
  free(orc);
  csoundDestroy(cs);
  return 0;
}
