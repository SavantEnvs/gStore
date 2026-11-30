// SPARQL text through gStore's parse-only entry points: gs::SparqlUtil::validate (what the HTTP
// API runs on every query) and QueryParser::SPARQLParse into a QueryTree (what
// GeneralEvaluation::parseQuery does before evaluation). No database needed. No state is kept
// across inputs.
// Util.h first: the generated SPARQLLexer.h #undefs EOF, which nlohmann/json (via Util.h) needs.
#include "Util/Util.h"
#include "Util/SparqlUtil.h"
#include "Parser/QueryParser.h"
#include "Query/QueryTree.h"
#include "gstore_env.h"
#include <cstdint>
#include <string>

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
  gs_enter_workdir();
  gs_silence_stdout();
  gs_preset_config();
  static Util util;
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  std::string q(reinterpret_cast<const char *>(data), size);
  std::string msg;
  try {
    gs::SparqlUtil::validate(q, msg);
  } catch (...) {
  }
  try {
    QueryTree qt;
    QueryParser qp;
    qp.setQueryTree(&qt);
    qp.SPARQLParse(q);
  } catch (...) {
    // QueryParser throws on syntax / semantic errors.
  }
  return 0;
}
