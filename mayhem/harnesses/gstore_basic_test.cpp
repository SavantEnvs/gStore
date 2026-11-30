// Oracle driver for mayhem/test.sh (built with normal flags, no sanitizers): upstream's
// scripts/test/basic_test.sh through the Database API instead of a running gserver.
//   gstore_basic_test <dbname> <data.nt> <query.sql>...
// builds <dbname> from <data.nt> in a scratch dir, loads it, prints "TRIPLES <n>" and then
// "ANS <query.sql> <answer count>" per query. test.sh compares against upstream's expected values.
#include "Database/Database.h"
#include "Util/Util.h"
#include "gstore_env.h"
#include <fstream>
#include <iostream>
#include <sstream>

int main(int argc, char **argv) {
  if (argc < 3) { std::cerr << "usage: " << argv[0] << " db data.nt [q.sql...]\n"; return 2; }
  int real_stdout = dup(1);
  gs_enter_workdir();
  gs_silence_stdout();
  gs_preset_config();
  Util util;
  FILE *out = fdopen(real_stdout, "w");
  {
    Database b(argv[1]);
    if (!b.build({argv[2]})) { fprintf(out, "BUILD_FAILED\n"); return 1; }
  }
  Database db(argv[1]);
  if (!db.load(true)) { fprintf(out, "LOAD_FAILED\n"); return 1; }
  fprintf(out, "TRIPLES %llu\n", (unsigned long long)db.getTripleNum());
  FILE *devnull = fopen("/dev/null", "w");
  for (int i = 3; i < argc; i++) {
    std::ifstream f(argv[i]);
    std::stringstream ss; ss << f.rdbuf();
    ResultSet rs;
    long long ans = -1;
    try {
      // update_flag=true: upstream's sequence includes DELETE/INSERT queries (answer count 0).
      int ret = db.query(ss.str(), rs, devnull, true);
      // SELECT/ASK return -100 (answers in rs); updates return the number of triples changed.
      ans = (ret == -100) ? rs.ansNum : (ret >= 0 ? ret : -1);
    } catch (const std::string &e) { fprintf(stderr, "%s: %s\n", argv[i], e.c_str()); ans = -2;
    } catch (const std::exception &e) { fprintf(stderr, "%s: %s\n", argv[i], e.what()); ans = -2;
    } catch (...) { ans = -2; }
    fprintf(out, "ANS %s %lld\n", argv[i], ans);
  }
  fflush(out);
  return 0;
}
