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

# 1) evox's own test suite (external/evox/tests, built by build.sh with normal flags). It prints
#    "TEST FAILED ..." / "FAILED: <name>" per failure and a final "<P>/<T> tests passed (<F> failed)".
EVOX_TESTS="$SRC/mayhem/out/evox_tests"
OFBX_CHECK="$SRC/mayhem/out/ofbx_check"
for b in "$EVOX_TESTS" "$OFBX_CHECK"; do
  [ -x "$b" ] || { echo "missing test binary $b (build.sh must build it)" >&2; emit_ctrf evox-tests 0 1; exit 1; }
done
log=$(mktemp)
(cd "$SRC/external/evox" && "$EVOX_TESTS") >"$log" 2>&1
rc=$?
tail -n 3 "$log"
line=$(grep -E '^[0-9]+/[0-9]+ tests passed \([0-9]+ failed\)' "$log" | tail -n 1)
passed=0; failed=1
if [ -n "$line" ]; then
  passed=$(echo "$line" | sed -E 's|^([0-9]+)/([0-9]+).*|\1|')
  total=$(echo "$line" | sed -E 's|^([0-9]+)/([0-9]+).*|\2|')
  failed=$(( total - passed ))
  [ "$rc" -eq 0 ] || [ "$failed" -gt 0 ] || failed=1
  [ "$total" -gt 0 ] || failed=1
else
  echo "evox tests produced no summary line (rc=$rc)" >&2
fi
rm -f "$log"

# 2) OpenFBX known-answer checks: each model's mesh/vertex/triangle counts and position sum
#    must match mayhem/ofbx_golden.txt.
while read -r model expected; do
  got=$("$OFBX_CHECK" "$SRC/data/models/$model.fbx" 2>&1)
  if [ "$got" = "$expected" ]; then passed=$((passed + 1)); else
    echo "ofbx $model: expected '$expected' got '$got'" >&2; failed=$((failed + 1)); fi
done < "$SRC/mayhem/ofbx_golden.txt"

emit_ctrf evox-tests+ofbx-golden "$passed" "$failed" 0
