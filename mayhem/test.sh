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

# Upstream's scripts/test/basic_test.sh (expected answer counts for the bbug/num/small datasets),
# run through the Database API by mayhem/out/gstore_basic_test (built by build.sh, normal flags).
RUNNER="$SRC/mayhem/out/gstore_basic_test"
[ -x "$RUNNER" ] || { echo "missing $RUNNER (build.sh should have built it)" >&2; emit_ctrf gstore-basic-test 0 1; exit 1; }
D="$SRC/data"
passed=0; failed=0
check() {  # <label> <expected> <actual>
  if [ "$2" = "$3" ]; then passed=$((passed+1)); echo "PASS $1 = $3";
  else failed=$((failed+1)); echo "FAIL $1: expected $2, got '${3}'"; fi
}
run_db() {  # <db> <expected triples> <expected answers (space list)> <sql files...>
  local db="$1" et="$2" ea=($3); shift 3
  local out; out=$(cd "${TMPDIR:-/tmp}" && "$RUNNER" "$db" "$D/$db/$db.nt" "$@" 2>/dev/null)
  check "$db triples" "$et" "$(awk '$1=="TRIPLES"{print $2}' <<<"$out")"
  local i=0 q
  for q in "$@"; do
    check "$db $(basename "$q")" "${ea[$i]}" "$(awk -v f="$q" '$1=="ANS" && $2==f {print $3}' <<<"$out")"
    i=$((i+1))
  done
}
run_db bbug 1988 "0 2 298 10 2 30 12 294" "$D"/bbug/bbug0d.sql "$D"/bbug/bbug{0,1,2,3,4,5,6}.sql
# num0-2 write "PREFIX<TAB>:" which gStore's SPARQL grammar rejects (syntax error, -2 here); upstream's
# HTTP test reads the missing AnsNum of that error reply as 0.
run_db num 29 "-2 -2 -2 1" "$D"/num/num{0,1,2,3}.sql
run_db small 25 "2 2 1 27 1 1 1 4 1 5 5" "$D"/small/small_dist.sql "$D"/small/small_p{0,1,2,3}.sql \
  "$D"/small/small_q{0,1,2,3}.sql "$D"/small/small_s{0,1}.sql
emit_ctrf gstore-basic-test "$passed" "$failed"
