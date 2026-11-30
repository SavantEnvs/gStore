// RDF data (N-Triples / Turtle) through gStore's RDFParser::parseString -> TurtleParser, the same
// parser Database::build / insert run on uploaded data files. A fresh RDFParser per input, so
// prefixes and blank-node state never carry over.
//
// Array size: RDFParser::parseFile documents that one call stores at most TRIPLE_NUM_PER_GROUP
// (10M) triples, but it only ever writes triples it parsed from the input. Every triple consumes at
// least one byte of input for its object term (a Turtle collection element yields two triples:
// rdf:first + rdf:rest), so 2*size+64 slots bound what any input can produce without allocating
// the 10M-entry (~1 GB) array per execution.
#include "Parser/RDFParser.h"
#include "Util/Util.h"
#include "gstore_env.h"
#include <cstdint>
#include <memory>
#include <string>

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
  gs_enter_workdir();
  gs_silence_stdout();
  gs_preset_config();
  static Util util;
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  std::string s(reinterpret_cast<const char *>(data), size);
  size_t slots = 2 * size + 64;
  std::shared_ptr<TripleWithObjType[]> arr(new TripleWithObjType[slots]);
  int n = 0;
  try {
    RDFParser parser;
    parser.parseString(s, arr, n);
  } catch (...) {
    // TurtleParser::Exception on malformed input.
  }
  if (n < 0 || static_cast<size_t>(n) > slots) abort();
  for (int i = 0; i < n; i++) {
    volatile size_t l = arr[i].getSubject().size() + arr[i].getPredicate().size() +
                        arr[i].getObject().size();
    (void)l;
  }
  return 0;
}
