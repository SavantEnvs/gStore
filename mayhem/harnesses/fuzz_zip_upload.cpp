// Uploaded .zip data packages (gserver build/batchInsert with a zipped data file):
// CompressUtil::FileHelper::foreachZip and CompressUtil::UnCompressZip::unCompress over the bundled minizip.
// Each input is written to a scratch zip and extracted into a fresh directory that is removed
// afterwards, so nothing carries over between inputs.
#include "Util/CompressFileUtil.h"
#include "Util/Util.h"
#include "gstore_env.h"
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

static std::string g_root;

extern "C" int LLVMFuzzerInitialize(int *, char ***) {
  g_root = gs_enter_workdir();
  gs_silence_stdout();
  gs_preset_config();
  static Util util;
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  const std::string zip = g_root + "/input.zip";
  const std::string out = g_root + "/unzip";
  gs_write_file(zip, reinterpret_cast<const char *>(data), size);
  try {
    CompressUtil::FileHelper::foreachZip(zip, [](std::string) { return true; });
  } catch (...) {
  }
  try {
    CompressUtil::UnCompressZip unz(zip, out);
    unz.unCompress();
    std::vector<std::string> files;
    unz.getFileList(files, "");
    std::map<std::string, unsigned long long> info;
    unz.getFileList(info);
  } catch (...) {
  }
  std::error_code ec;
  std::filesystem::remove_all(out, ec);
  return 0;
}
