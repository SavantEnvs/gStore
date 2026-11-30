// Shared setup for the gStore harnesses: gStore's Util reads conf/conf.ini + a log4cplus
// properties file relative to the CWD and creates dbhome/ logs/ ... there, so every harness first
// moves into a fresh scratch dir under $TMPDIR (default /tmp) holding a copy of upstream's
// conf/conf.ini (logging routed to a NullAppender so fuzzing does not fill the disk).
#pragma once
#include <cstdio>
#include <cstdlib>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>

static const char kGsConfIni[] = R"INI([server]
port=9000
thread_num=1
max_database_num=100
max_user_num=1000
deamon=off
ip_allow_path=
ip_deny_path="./conf/ipDeny.config"
[system]
min_memory=1
min_million_disk=0
min_million_memory=0
resource_check=off
root_username="root"
root_password="123456"
system_username="system"
check_point=on
build_multi_thread=off
[log]
log_mode="./conf/slog.properties"
querylog_mode=0
querylog_path="logs/endpoint/"
querylog_days=30
accesslog_mode=0
accesslog_path="logs/ipaccess/"
accesslog_days=30
[backup]
backup_path="./backups/"
max_backups=3
[upload]
upload_path = "./upload/"
upload_max_body_size = 1073741824
upload_allow_extensions = "nt|ttl|n3|rdf|txt"
upload_allow_compress_packages = "zip"
)INI";

static const char kGsSlog[] =
    "log4cplus.rootLogger=FATAL, NULLAPP\n"
    "log4cplus.appender.NULLAPP=log4cplus::NullAppender\n";

static void gs_write_file(const std::string &path, const char *data, size_t n) {
  FILE *f = fopen(path.c_str(), "wb");
  if (!f) { perror(path.c_str()); abort(); }
  if (n && fwrite(data, 1, n, f) != n) abort();
  fclose(f);
}

// Creates and enters the scratch working directory; returns its absolute path.
static std::string gs_enter_workdir() {
  const char *t = getenv("TMPDIR");
  std::string tmpl = std::string((t && *t) ? t : "/tmp") + "/gstore-fuzz-XXXXXX";
  if (!mkdtemp(&tmpl[0])) { perror("mkdtemp"); abort(); }
  if (chdir(tmpl.c_str()) != 0) { perror("chdir"); abort(); }
  mkdir("conf", 0700);
  gs_write_file("conf/conf.ini", kGsConfIni, sizeof(kGsConfIni) - 1);
  gs_write_file("conf/slog.properties", kGsSlog, sizeof(kGsSlog) - 1);
  gs_write_file("conf/ipDeny.config", "", 0);
  return tmpl;
}

// gStore prints progress bars and answers to stdout; libFuzzer reports on stderr.
static void gs_silence_stdout() {
  fflush(stdout);
  int fd = open("/dev/null", O_WRONLY);
  if (fd >= 0) { dup2(fd, 1); close(fd); }
}

// Util::configure() runs gs::StringUtil::append(path, '/') on global_config["queryresult_path"],
// a key no INI setting fills, so on an empty string it reads str[-1] (UBSan pointer-overflow at
// src/Util/StringUtil.cpp:104 on EVERY start-up, before any input). Pre-set the key so the
// harnesses get past start-up; the bug itself is reported in the integration PR.
#include "Util/GlobalTypedef.h"
static void gs_preset_config() {
  GlobalTypedef::global_config["queryresult_path"] = "logs/queryresult/";
}
