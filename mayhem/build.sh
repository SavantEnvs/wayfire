#!/usr/bin/env bash
#
# mayhem/build.sh — build wayfire's fuzz harnesses and the wf-config test suite.
#
# The harnesses fuzz the parsers wayfire vendors as git submodules (subprojects/wf-config,
# wf-json, wf-utils): config-file text, plugin-metadata XML, option values, IPC JSON and the
# window-rule language. Those libraries are compiled from source here with $SANITIZER_FLAGS and
# $DEBUG_FLAGS (DWARF 3) and linked into each harness; the system libraries they use (libxml2,
# libevdev, yyjson) come from apt and stay uninstrumented.
#
# Outputs (gitignored, see mayhem/.gitignore):
#   mayhem/out/<fuzzer>             libFuzzer binaries (Mayhem targets)
#   mayhem/out/<fuzzer>-standalone  run-once reproducers
#   mayhem/build/tests/<test>       wf-config's own doctest suite, built with normal flags
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
S="$SRC/subprojects"
for d in wf-config/src wf-json/src wf-utils/wayfire; do
  [ -d "$S/$d" ] || { echo "missing $S/$d: check out the git submodules" >&2; exit 1; }
done

PKGS="libxml-2.0 libevdev yyjson"
PKG_CFLAGS=$(pkg-config --cflags $PKGS)
PKG_LIBS=$(pkg-config --libs $PKGS)
INCS="-I$S/wf-config/include -I$S/wf-json -I$S/wf-utils"
STD="-std=c++17 -Wno-deprecated-declarations"

LIB_SRCS=$(ls "$S"/wf-config/src/*.cpp "$S"/wf-json/src/*.cpp; find "$S/wf-utils/wayfire" -name '*.cpp' | LC_ALL=C sort)

# compile_objs <objdir> <flags...>: compile every library source into <objdir> in parallel.
compile_objs() {
  local objdir="$1"; shift
  mkdir -p "$objdir"
  local flags="$*"
  printf '%s\n' $LIB_SRCS | OBJDIR="$objdir" FLAGS="$flags" S="$S" xargs -P "$MAYHEM_JOBS" -I{} bash -c '
    src="{}"; rel="${src#$S/}"; obj="$OBJDIR/${rel//\//_}.o"
    $CXX $FLAGS -c "$src" -o "$obj"' 
}

# 1) the libraries, instrumented
# -fsanitize=fuzzer-no-link: SanCov edge instrumentation on the libraries and harnesses
FUZZ_FLAGS="$STD $SANITIZER_FLAGS $DEBUG_FLAGS -O1 -fsanitize=fuzzer-no-link $INCS $PKG_CFLAGS"
compile_objs mayhem/build/fuzz-objs $FUZZ_FLAGS
LIB_OBJS=$(ls mayhem/build/fuzz-objs/*.o)

# 2) the harnesses, twice each: libFuzzer binary and standalone reproducer
mkdir -p mayhem/out
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o mayhem/build/lsan_off.o
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o mayhem/build/standalone_main.o
for h in fuzz_config_ini fuzz_json fuzz_rule_parser fuzz_xml_metadata fuzz_option_types; do
  $CXX $FUZZ_FLAGS -c "mayhem/harnesses/$h.cpp" -o "mayhem/build/$h.o"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "mayhem/build/$h.o" $LIB_OBJS \
    mayhem/build/lsan_off.o $PKG_LIBS -o "mayhem/out/$h"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "mayhem/build/$h.o" mayhem/build/standalone_main.o $LIB_OBJS \
    mayhem/build/lsan_off.o $PKG_LIBS -o "mayhem/out/$h-standalone"
done

# 3) wf-config's own doctest suite, with normal flags (functional oracle for mayhem/test.sh)
TEST_FLAGS="$STD -O1 $COVERAGE_FLAGS $INCS $PKG_CFLAGS"
LIB_SRCS=$(ls "$S"/wf-config/src/*.cpp)
compile_objs mayhem/build/test-objs $TEST_FLAGS
TEST_OBJS=$(ls mayhem/build/test-objs/*.o)
mkdir -p mayhem/build/tests
for t in types option_base option option_wrapper section xml config_manager file log duration; do
  $CXX $TEST_FLAGS -I"$S/wf-config/src" -DTEST_SOURCE="\"$S/wf-config/test\"" \
    "$S/wf-config/test/${t}_test.cpp" $TEST_OBJS $COVERAGE_FLAGS $PKG_LIBS -o "mayhem/build/tests/${t}_test"
done
echo "build.sh: done"
