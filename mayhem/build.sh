#!/usr/bin/env bash
# mayhem/build.sh — build csound's fuzz harnesses (sanitized static libcsound) and a normal
# csound CLI for mayhem/test.sh. Re-runnable and offline: no network, the CMake build dirs
# (mayhem/build-*) are gitignored and reused.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
export CC CXX

cd "$SRC"

# Options shared by both builds: no external audio/MIDI/network backends, no plugin libraries (opcodes
# compiled into libcsound), no libsamplerate/curl/wasmtime.
COMMON_OPTS=(
  -G Ninja
  -DUSE_LIBSAMPLERATE=OFF -DUSE_CURL=OFF -DUSE_GETTEXT=OFF
  -DUSE_WASMTIME=OFF -DBUILD_PLUGINS=OFF
  -DUSE_COMPILER_OPTIMIZATIONS=OFF -DUSE_GIT_COMMIT=OFF -DUSE_ASA=OFF
  -DUSE_DEFAULT_OPCODEDIR=OFF -DUSE_ALSA=OFF -DUSE_PIPEWIRE=OFF -DUSE_PULSEAUDIO=OFF
  -DUSE_PORTAUDIO=OFF -DUSE_PORTMIDI=OFF -DUSE_IPMIDI=OFF -DUSE_JACK=OFF
  -DBUILD_DOCS=OFF
)

# 1) Sanitized + coverage-instrumented static libcsound for the harnesses.
# UBSan's `function` check is relaxed (only it): csound calls every opcode/module entry point
# through generic SUBR pointer types (int (*)(CSOUND *, void *)) by design, so the check fires
# on the first module init of every input. ASan and the rest of UBSan stay on and halting.
SANITIZER_FLAGS="$SANITIZER_FLAGS -fno-sanitize=function"
FUZZ_CFLAGS="$SANITIZER_FLAGS -fsanitize=fuzzer-no-link $DEBUG_FLAGS -O1"
# No libsndfile here (bundled libmpadec still handles MP3), so every file reader the harnesses
# reach is csound's own code.
cmake -S . -B mayhem/build-fuzz "${COMMON_OPTS[@]}" \
  -DUSE_LIBSNDFILE=OFF -DBUILD_TESTS=OFF -DBUILD_UTILITIES=OFF -DBUILD_PERFTHREAD_CLASS=OFF \
  -DBUILD_MULTI_CORE=OFF \
  -DCMAKE_BUILD_TYPE= -DBUILD_STATIC_LIBRARY=ON \
  -DCMAKE_C_FLAGS="$FUZZ_CFLAGS" -DCMAKE_CXX_FLAGS="$FUZZ_CFLAGS"
cmake --build mayhem/build-fuzz -j"$MAYHEM_JOBS" --target csound64-static
LIB="$SRC/mayhem/build-fuzz/libcsound64.a"
INC=(-I"$SRC/include" -I"$SRC/mayhem/build-fuzz/include" -I"$SRC/mayhem/build-fuzz")
LIBS=(-lm -lpthread -ldl -lstdc++)

"$CXX" $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o mayhem/build-fuzz/lsan_off.o
"$CC" $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o mayhem/build-fuzz/standalone_main.o

for h in fuzz_compile_orc fuzz_csd fuzz_score fuzz_mp3 fuzz_midifile \
         fuzz_sfont fuzz_pvoc fuzz_ats fuzz_analysis; do
  "$CC" $SANITIZER_FLAGS $DEBUG_FLAGS -O1 -fsanitize=fuzzer-no-link "${INC[@]}" \
    -c "mayhem/harnesses/$h.c" -o "mayhem/build-fuzz/$h.o"
  "$CXX" $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "mayhem/build-fuzz/$h.o" \
    mayhem/build-fuzz/lsan_off.o "$LIB" "${LIBS[@]}" -o "/mayhem/$h"
  "$CXX" $SANITIZER_FLAGS $DEBUG_FLAGS "mayhem/build-fuzz/$h.o" mayhem/build-fuzz/standalone_main.o \
    mayhem/build-fuzz/lsan_off.o "$LIB" "${LIBS[@]}" -o "/mayhem/$h-standalone"
done

# 2) Upstream's own test suites, with the project's normal flags, for mayhem/test.sh: the csound
# CLI (tests/commandline/test.py and mayhem/tests) and the gtest unit tests of tests/c (ctest).
# libsndfile is ON here, as in upstream's CI, so the suites' audio-file tests (diskin2, GEN01,
# fout, ...) run; BUILD_TESTS needs the static library and the perf-thread class, and the PARCS
# unit tests need upstream's default multicore build. BUILD_UTILITIES adds the stdutil plugin,
# which carries the deconv opcode and GEN that tests/commandline uses.
cmake -S . -B mayhem/build-test "${COMMON_OPTS[@]}" \
  -DUSE_LIBSNDFILE=ON -DBUILD_TESTS=ON -DBUILD_UTILITIES=ON -DBUILD_PERFTHREAD_CLASS=ON \
  -DBUILD_MULTI_CORE=ON \
  -DCMAKE_BUILD_TYPE=Release -DBUILD_STATIC_LIBRARY=ON \
  -DCMAKE_C_FLAGS="$COVERAGE_FLAGS" -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS" \
  -DCMAKE_EXE_LINKER_FLAGS="$COVERAGE_FLAGS" -DCMAKE_SHARED_LINKER_FLAGS="$COVERAGE_FLAGS"
cmake --build mayhem/build-test -j"$MAYHEM_JOBS"
