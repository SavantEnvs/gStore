// gserver's own HTTP request-body parsers (src/GRPC/grpc_content.cpp), run on every POST before
// authentication: UrlEncode::parse_post_body (application/x-www-form-urlencoded) and
// MultiPartForm::parse_multipart (multipart/form-data, grpc_multipart_parser state machine).
// Input layout: first line = the multipart boundary (as gserver takes it from Content-Type),
// rest = the body. The whole input is also parsed as a urlencoded body. No state across inputs.
#include "GRPC/grpc_content.h"
#include "GRPC/grpc_stringpiece.h"
#include <cstdint>
#include <string>

using namespace grpc;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  std::string in(reinterpret_cast<const char *>(data), size);
  try {
    auto kv = UrlEncode::parse_post_body(in);
    (void)kv;
  } catch (...) {
  }
  size_t nl = in.find('\n');
  if (nl == std::string::npos) return 0;
  std::string boundary = in.substr(0, nl);
  std::string body = in.substr(nl + 1);
  try {
    MultiPartForm form;
    form.set_boundary(boundary);
    StringPiece piece(body);
    Form f = form.parse_multipart(piece);
    (void)f;
  } catch (...) {
  }
  return 0;
}
