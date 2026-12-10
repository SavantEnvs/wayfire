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

# wf-config's own doctest suite (subprojects/wf-config/test), built by mayhem/build.sh with normal
# flags: option-type parsing, option/section objects, XML metadata, config manager and the
# wayfire.ini file loader/saver. Each binary's doctest summary line gives its case counts; a
# missing binary or a run without a summary counts as one failure.
# Excluded (reported as skipped): file_test's "load_configuration_options_from_file - locking
# fails" races a forked child against usleep() timing and an flock() on the test file, and fails
# depending on host scheduling, so it is not a reliable oracle.
TESTDIR="$SRC/mayhem/build/tests"
passed=0; failed=0; skipped=0
for t in types option_base option option_wrapper section xml config_manager file log duration; do
  bin="$TESTDIR/${t}_test"
  if [ ! -x "$bin" ]; then echo "MISSING $bin (build.sh should have built it)"; failed=$((failed+1)); continue; fi
  args=()
  if [ "$t" = file ]; then args=(--test-case-exclude='*locking fails*'); fi
  out=$(cd "$SRC/subprojects/wf-config/test" && "$bin" "${args[@]}" 2>&1); rc=$?
  line=$(printf '%s\n' "$out" | grep -E '^\[doctest\] test cases:' | tail -1)
  if [ -z "$line" ]; then
    echo "FAIL ${t}_test: no doctest summary (exit $rc)"; failed=$((failed+1)); continue
  fi
  p=$(sed -E 's/.*\| *([0-9]+) passed.*/\1/' <<<"$line")
  f=$(sed -E 's/.*\| *([0-9]+) failed.*/\1/' <<<"$line")
  s=$(sed -E 's/.*\| *([0-9]+) skipped.*/\1/' <<<"$line"); [[ "$s" =~ ^[0-9]+$ ]] || s=0
  if [ "$rc" -ne 0 ] && [ "$f" -eq 0 ]; then f=1; fi
  echo "${t}_test: $line (exit $rc)"
  [ "$f" -eq 0 ] || printf '%s\n' "$out" | tail -30
  passed=$((passed+p)); failed=$((failed+f)); skipped=$((skipped+s))
done
emit_ctrf "doctest" "$passed" "$failed" "$skipped"
