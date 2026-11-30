// Reasoning-rule JSON, as the HTTP `reasonManage` API receives it: the rule document is stored with
// ReasonHelper::saveReasonRuleInfo, then compiled by ReasonHelper::compileReasonRule (rule JSON ->
// generated SPARQL insert/delete/select/check strings, each run through gs::SparqlUtil::validate),
// read back by getCheckSparql/getReasonInfo/getReasonRuleList, and removed again.
// The rule name is forced to a fixed value (the API stores rules under db_path/<rulename>.json);
// no state survives an input: the rule file is removed after each run.
#include "Reason/Reason.h"
#include "Util/Util.h"
#include "gstore_env.h"
#include <cstdint>
#include <string>

static std::string g_dbpath;

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
  g_dbpath = gs_enter_workdir() + "/rule.db";
  gs_silence_stdout();
  gs_preset_config();
  static Util util;
  mkdir(g_dbpath.c_str(), 0700);
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  std::string s(reinterpret_cast<const char *>(data), size);
  nlohmann::json j = nlohmann::json::parse(s, nullptr, /*allow_exceptions=*/false);
  if (j.is_discarded() || !j.is_object()) return 0;
  j["rulename"] = "fuzzrule";
  try {
    ReasonHelper::saveReasonRuleInfo(j, g_dbpath);
    ReasonHelper::compileReasonRule("fuzzrule", g_dbpath);
    ReasonHelper::getCheckSparql("fuzzrule", g_dbpath);
    ReasonHelper::getReasonInfo("fuzzrule", g_dbpath);
    ReasonHelper::getReasonRuleList(g_dbpath);
  } catch (...) {
    // nlohmann::json throws type_error/out_of_range on rule documents of the wrong shape.
  }
  ReasonHelper::removeReasonRule("fuzzrule", g_dbpath);
  std::string f = g_dbpath + "/reason_rule_files/fuzzrule.json";
  unlink(f.c_str());
  return 0;
}
