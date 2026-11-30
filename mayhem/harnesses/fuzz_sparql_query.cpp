// SPARQL query against a small prebuilt database through gStore's public Database API:
// Database::query(sparql, ResultSet&, FILE*, update_flag=false). Reaches the ANTLR SPARQL parser,
// QueryParser, Optimizer/Executor, GeneralEvaluation, EvalMultitypeValue (FILTER/BIND/ORDER BY),
// path functions (CSR loaded) and ResultSet output.
// State kept on purpose: the database built once in LLVMFuzzerInitialize. update_flag=false makes
// gStore reject every update before it touches the store, so the store is read-only across inputs;
// the query cache is cleared before each input so results depend only on that input.
#include "Database/Database.h"
#include "Util/Util.h"
#include "gstore_env.h"
#include <cstdint>
#include <memory>
#include <string>

#include <cstring>
#include <dlfcn.h>

// Environment mock (libc-level): every SELECT that yields answers calls
// gs::ResourceUtil::memoryLeft() (src/Util/ResourceUtil.cpp:89), which fscanf()s /proc/meminfo with
// "%s%u%s" into char tail[3]; the kernel's 2-field "HugePages_Total: 0" lines make it write the
// next line's name into tail -> stack-buffer-overflow on every host, before the fuzzed input matters.
// The harness serves that one file from a fixed 3-field copy so fuzzing reaches the query engine;
// the bug itself is reported in the integration PR. All other paths go to the real fopen.
extern "C" FILE *fopen(const char *__restrict path, const char *__restrict mode) {
  using fopen_t = FILE *(*)(const char *, const char *);
  static fopen_t real = reinterpret_cast<fopen_t>(dlsym(RTLD_NEXT, "fopen"));
  if (path && strcmp(path, "/proc/meminfo") == 0) {
    static const char kMem[] = "MemTotal: 8388608 kB\nMemFree: 4194304 kB\n"
                               "MemAvailable: 4194304 kB\nBuffers: 0 kB\nCached: 0 kB\n";
    return fmemopen(const_cast<char *>(kMem), sizeof(kMem) - 1, "r");
  }
  return real(path, mode);
}

static const char kGraph[] =
#include "seed_graph.inc"
    ;

static Database *g_db;
static FILE *g_devnull;

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
  gs_enter_workdir();
  gs_silence_stdout();
  gs_preset_config();
  static Util util;
  gs_write_file("seed.nt", kGraph, sizeof(kGraph) - 1);
  {
    Database builder("fuzzdb");
    if (!builder.build({"seed.nt"})) { fprintf(stderr, "seed DB build failed\n"); abort(); }
  }
  g_db = new Database("fuzzdb");
  if (!g_db->load(true)) { fprintf(stderr, "seed DB load failed\n"); abort(); }
  g_devnull = fopen("/dev/null", "w");
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  std::string q(reinterpret_cast<const char *>(data), size);
  if (auto c = g_db->getQueryCache()) c->clear();
  ResultSet rs;
  try {
    g_db->query(q, rs, g_devnull, /*update_flag=*/false);
  } catch (...) {
    // gStore reports malformed / refused queries by throwing (strings, runtime_error, ...).
  }
  return 0;
}
