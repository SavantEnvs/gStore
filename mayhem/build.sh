#!/usr/bin/env bash
# mayhem/build.sh — gStore: sanitized static libs + libFuzzer harnesses, and a normal-flags
# oracle build for test.sh. Third-party libs (antlr4 runtime, sogou workflow, log4cplus,
# minizip) come prebuilt from /opt/toolchains/deps/gstore-3rdparty (mayhem/build-deps.sh, run by the
# Dockerfile from the checkout's own 3rdparty/*.tar.gz). Build trees live in mayhem/out/ (gitignored).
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

DEPS=/opt/toolchains/deps/gstore-3rdparty
OUT="$SRC/mayhem/out"
DEPINC="-I$DEPS/include -I$DEPS/include/antlr4 -I$DEPS/include/workflow -I$DEPS/include/log4cplus -I$DEPS/include/indicators"
INC="-I$SRC/src -I$SRC/include -I$SRC/include/nlohmann $DEPINC -I$OUT/gen -I$SRC/mayhem/harnesses"
LIBS_GS="api database rpc kvstore parser query server stringindex util reason pfn httputil signature trie"
SYSLIBS="-L$DEPS/lib -lworkflow -lantlr4-runtime -llog4cplus -lminizip -lz \
 -lboost_thread -lboost_system -lboost_regex -lcurl -lssl -lcrypto -luuid -ldl -lpthread -fopenmp"

mkdir -p "$OUT/gen"
{ printf 'R"GSTORESEED('; cat "$SRC/mayhem/harnesses/seed_graph.ntriples"; printf ')GSTORESEED"\n'; } > "$OUT/gen/seed_graph.inc.tmp"
cmp -s "$OUT/gen/seed_graph.inc.tmp" "$OUT/gen/seed_graph.inc" 2>/dev/null || mv "$OUT/gen/seed_graph.inc.tmp" "$OUT/gen/seed_graph.inc"
rm -f "$OUT/gen/seed_graph.inc.tmp"

# Upstream CMake splices $ENV{CXXFLAGS} into its fixed flags (-O2 -fopenmp -std=c++17); only the
# library targets are built (gconsole/gserver link jemalloc/gcov and are not fuzzed here).
cmake_libs() {  # <builddir> <cxxflags>
  CXXFLAGS="$2" cmake -S "$SRC" -B "$1" >/dev/null
  # shellcheck disable=SC2086
  make -C "$1" -j"$MAYHEM_JOBS" $LIBS_GS 2>&1 | grep -E "error|Error" || true; test "${PIPESTATUS[0]}" = 0
}
group() {  # <builddir>
  local a="" l; for l in $LIBS_GS; do a="$a $1/lib/lib$l.a"; done
  echo "-Wl,--start-group $a -Wl,--end-group"
}

# 1) Sanitized + coverage-instrumented project libraries.
# -Wno-non-pod-varargs: clang (not gcc) rejects src/Api/HttpUtil.cpp passing std::string through varargs.
CLANG_FIX="-Wno-non-pod-varargs"
# UBSan "bool" check relaxed (only this one; ASan and the rest of UBSan stay halting): KVstore::open
# copies an IVArray whose bool members are uninitialised (src/KVstore/KVstore.cpp:4866), so every
# Database::build aborts before the first input. Applied only when sanitizers are on.
UB_RELAX=""; case "$SANITIZER_FLAGS" in *undefined*) UB_RELAX="-fno-sanitize=bool";; esac
FUZZ_CXX="$SANITIZER_FLAGS $UB_RELAX $DEBUG_FLAGS -fsanitize=fuzzer-no-link $CLANG_FIX $DEPINC"
cmake_libs "$OUT/build-fuzz" "$FUZZ_CXX"

# 2) Harnesses: libFuzzer binary + standalone reproducer each.
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/lsan_off.cc" -o "$OUT/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OUT/standalone_main.o"
HFLAGS="-std=c++17 -O1 -pthread -fopenmp -D_GLIBCXX_USE_CXX17_ABI=1 $SANITIZER_FLAGS $UB_RELAX $DEBUG_FLAGS"
for h in fuzz_sparql_query fuzz_sparql_parse fuzz_rdf_parse fuzz_http_body fuzz_zip_upload fuzz_reason_rule; do
  # shellcheck disable=SC2086,SC2046
  $CXX $HFLAGS $INC -c "$SRC/mayhem/harnesses/$h.cpp" -o "$OUT/$h.o"
  # shellcheck disable=SC2086,SC2046
  $CXX $HFLAGS $LIB_FUZZING_ENGINE "$OUT/$h.o" "$OUT/lsan_off.o" $(group "$OUT/build-fuzz") $SYSLIBS -o "$SRC/$h"
  # shellcheck disable=SC2086,SC2046
  $CXX $HFLAGS "$OUT/$h.o" "$OUT/standalone_main.o" "$OUT/lsan_off.o" $(group "$OUT/build-fuzz") $SYSLIBS -o "$SRC/$h-standalone"
done

# 3) Oracle build (normal upstream flags, no sanitizers) for mayhem/test.sh.
cmake_libs "$OUT/build-test" "$CLANG_FIX $DEPINC $COVERAGE_FLAGS"
# shellcheck disable=SC2086,SC2046
$CXX -std=c++17 -O2 -pthread -fopenmp -D_GLIBCXX_USE_CXX17_ABI=1 $COVERAGE_FLAGS $INC \
  "$SRC/mayhem/harnesses/gstore_basic_test.cpp" $(group "$OUT/build-test") $SYSLIBS -o "$OUT/gstore_basic_test"
echo "build.sh: done"
