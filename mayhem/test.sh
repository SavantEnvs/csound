#!/usr/bin/env bash
#
# mayhem/test.sh — RUN this repo's OWN functional test suite (already built by mayhem/build.sh).
# exit 0 = pass. EDIT per repo. PATCH-grade oracle: after an agent patches the source, the grader
# rebuilds (build.sh) then runs this. DELETE this file if the repo has no meaningful tests.
#
# IMPORTANT:
#  * Must assert BEHAVIOR/OUTPUT, not just exit status. The oracle has to check asserted values /
#    golden-output diffs / known-answer results — so a PATCH that "fixes" a bug by making the program
#    exit(0) (or any no-op) FAILS here. Running inputs and checking only "exit 0 / didn't crash" is
#    NOT a functional test (it's trivially reward-hackable) — use the project's real assertion suite.
#  * Do NOT build here — mayhem/build.sh already compiled the test suite (with the project's normal
#    flags). This script only RUNS the pre-built tests and reports counts. If the test runner is
#    missing, that's a build.sh bug — fail loudly rather than silently rebuilding.
#  * REQUIRED OUTPUT — a CTRF (https://ctrf.io) summary so Mayhem/the PATCH grader reads the counts:
#      - writes a CTRF JSON report to ${CTRF_REPORT:-$SRC/ctrf-report.json}, and
#      - prints a one-line `CTRF {...}` marker to stdout (same JSON, compact).
#    Only `results.summary` (with tests/passed/failed/pending/skipped/other) is required.
#    Use the emit_ctrf helper below; it computes tests = passed+failed+skipped and sets the exit
#    code (0 iff failed==0). Map your framework's output to passed/failed/skipped.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${MAYHEM_JOBS:=$(nproc)}"   # build parallelism; env-overridable, falls back to nproc (use -j"$MAYHEM_JOBS")
cd "$SRC"

# emit_ctrf <tool> <passed> <failed> [skipped] [pending] [other]
# Writes a CTRF report (file + stdout `CTRF {...}` marker) and returns non-zero iff failed>0.
emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

# Three suites, all on the normal-flags build that build.sh left in mayhem/build-test; their
# counts are summed into one CTRF report.
#  1) tests/commandline/test.py — upstream's csound-CLI suite: every .csd under tests/commandline
#     declares its expected exit status and output in a <CsTest> block, and test.py checks it.
#     test.py skips only what upstream marks `skip` (the manual impulse-response workflow and the
#     wasmtime fixtures, which need a wasm toolchain).
#  2) ctest — upstream's gtest unit tests (tests/c, gtest_discover_tests) and its python checks
#     (tests/python). A test that calls GTEST_SKIP for a missing host feature counts as skipped.
#  3) mayhem/tests — known-answer probes: each <name>.csd prints marker lines (arithmetic, strings,
#     arrays, UDO recursion, GEN tables, score macros/loops, k-rate performance, MP3 length) that
#     must equal mayhem/tests/<name>.expected exactly.
BUILD="$SRC/mayhem/build-test"
CSOUND_BIN="$BUILD/csound"
for f in "$CSOUND_BIN" "$BUILD/tests/c/unittests" "$BUILD/libstdutil.so" "$BUILD/CTestTestfile.cmake"; do
  if [ ! -e "$f" ]; then
    echo "missing $f — run mayhem/build.sh first" >&2
    emit_ctrf csound-tests 0 1 0
    exit 1
  fi
done
passed=0; failed=0; skipped=0
WORK="$(mktemp -d "${TMPDIR:-/tmp}/csound-test.XXXXXX")"
trap 'rm -rf "$WORK"' EXIT

# 1) Upstream CLI suite. It copies tests/commandline to a temp dir per run and writes results.txt
# to its cwd, so run it from $WORK to keep the tree clean. --opcode7dir64 points at the stdutil
# plugin (deconv, the named deconv GEN), as upstream's csdtests target does.
( cd "$WORK" && python3 "$SRC/tests/commandline/test.py" --csound-executable="$CSOUND_BIN" \
    --opcode7dir64="$BUILD" --workers="$MAYHEM_JOBS" --timeout=300 ) > "$WORK/commandline.log" 2>&1
cl_rc=$?
grep -E '^\[FAILED\]|^\[skip\]' "$WORK/commandline.log" || true
cl_pass=$(sed -n 's/^Tests Passed: \([0-9]*\)$/\1/p' "$WORK/commandline.log")
cl_fail=$(sed -n 's/^Tests Failed: \([0-9]*\)$/\1/p' "$WORK/commandline.log")
cl_skip=$(sed -n 's/^Tests Skipped: \([0-9]*\)$/\1/p' "$WORK/commandline.log")
if [ -z "$cl_pass" ] || [ -z "$cl_fail" ] || [ -z "$cl_skip" ]; then
  echo "FAIL tests/commandline/test.py printed no summary (exit $cl_rc):" >&2
  tail -40 "$WORK/commandline.log" >&2
  cl_pass=0; cl_fail=1; cl_skip=0
elif [ "$cl_rc" -ne 0 ] && [ "$cl_fail" -eq 0 ]; then
  echo "FAIL tests/commandline/test.py exited $cl_rc with no failed test" >&2; cl_fail=1
fi
echo "tests/commandline: passed=$cl_pass failed=$cl_fail skipped=$cl_skip"
passed=$((passed + cl_pass)); failed=$((failed + cl_fail)); skipped=$((skipped + cl_skip))

# 2) ctest: count each test's final status line.
( cd "$BUILD" && ctest -j"$MAYHEM_JOBS" --timeout 300 --output-on-failure ) > "$WORK/ctest.log" 2>&1
ct_rc=$?
ct_total=$(sed -n 's/.* tests failed out of \([0-9]*\)$/\1/p' "$WORK/ctest.log")
ct_skip=$(grep -cE '^ *[0-9]+/[0-9]+ Test +#[0-9]+: .*\*\*\*Skipped' "$WORK/ctest.log")
ct_fail=$(grep -cE '^ *[0-9]+/[0-9]+ Test +#[0-9]+: .*(\*\*\*Failed|\*\*\*Timeout|\*\*\*Exception|Not Run|SEGFAULT|Subprocess)' "$WORK/ctest.log")
grep -E '^ *[0-9]+/[0-9]+ Test +#[0-9]+: .*(\*\*\*|Not Run|SEGFAULT|Subprocess)' "$WORK/ctest.log" || true
if [ -z "$ct_total" ]; then
  echo "FAIL ctest printed no summary (exit $ct_rc):" >&2
  tail -40 "$WORK/ctest.log" >&2
  ct_total=1; ct_fail=1; ct_skip=0
elif [ "$ct_rc" -ne 0 ] && [ "$ct_fail" -eq 0 ]; then
  echo "FAIL ctest exited $ct_rc with no failed test:" >&2
  grep -A20 'tests failed out of' "$WORK/ctest.log" >&2; ct_fail=1
fi
ct_pass=$((ct_total - ct_fail - ct_skip))
[ "$ct_pass" -ge 0 ] || ct_pass=0
echo "ctest: passed=$ct_pass failed=$ct_fail skipped=$ct_skip"
grep -A20 'tests failed out of' "$WORK/ctest.log" | grep -E '\(Failed|Timeout|Not Run|SEGFAULT|Subprocess' || true
passed=$((passed + ct_pass)); failed=$((failed + ct_fail)); skipped=$((skipped + ct_skip))

# 3) Known-answer probes.
cd "$SRC/mayhem/tests"
for csd in *.csd; do
  name="${csd%.csd}"
  out="$("$CSOUND_BIN" "$csd" 2>&1 | grep -E '^(ARITH|ARR|GEN|MP3|PERF|SCO|STR|UDO) ' || true)"
  if [ "$out" = "$(cat "$name.expected")" ]; then
    echo "PASS $name"; passed=$((passed + 1))
  else
    echo "FAIL $name: got [$out] expected [$(cat "$name.expected")]"; failed=$((failed + 1))
  fi
done
cd "$SRC"
emit_ctrf csound-tests "$passed" "$failed" "$skipped"
