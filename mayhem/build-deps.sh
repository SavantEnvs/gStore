#!/usr/bin/env bash
# Builds gStore's bundled third-party libraries (3rdparty/*.tar.gz, the same tarballs upstream's
# `make pre` / 3rdparty/init.sh unpacks) ONCE at image-build time into
#   /opt/toolchains/deps/gstore-3rdparty/{src,include,lib}
# (SPEC §6.2 item 19): static, uninstrumented, -g -gdwarf-3, debug paths mapped to .../src.
# Usage (as root, from the repo root): bash mayhem/build-deps.sh
set -euo pipefail
D=/opt/toolchains/deps/gstore-3rdparty
T=$(pwd)/3rdparty
B=/tmp/gstore-deps-build
rm -rf "$B" && mkdir -p "$D/src" "$D/include" "$D/lib" "$B"
for t in antlr4-cpp-runtime-4 indicators workflow-0.10.3 log4cplus-2.0.8 zlib-1.3; do
  tar -xzf "$T/$t.tar.gz" -C "$D/src"
done
cp -a "$D/src/." "$B/"
F="-O2 -g -gdwarf-3 -fPIC -fdebug-prefix-map=$B=$D/src"
export CC=clang CXX=clang++ CFLAGS="$F" CXXFLAGS="$F"
J=$(nproc)
# antlr4 runtime
cmake -S "$B/antlr4-cpp-runtime-4" -B "$B/antlr4-b" -DCMAKE_BUILD_TYPE=None -DANTLR_BUILD_CPP_TESTS=OFF -DWITH_LIBCXX=OFF \
  -DWITH_DEMO=OFF >/dev/null
make -C "$B/antlr4-b" -j"$J" antlr4_static >/dev/null
find "$B/antlr4-cpp-runtime-4" "$B/antlr4-b" -name 'libantlr4-runtime.a' -exec cp {} "$D/lib/" \; -quit
mkdir -p "$D/include/antlr4" && cp -r "$B/antlr4-cpp-runtime-4/runtime/src/." "$D/include/antlr4/"
# sogou workflow
(cd "$B/workflow" && make -j"$J" >/dev/null)
cp "$B/workflow/_lib/libworkflow.a" "$D/lib/"
mkdir -p "$D/include/workflow" && cp -r "$B/workflow/_include/workflow/." "$D/include/workflow/"
# log4cplus
(cd "$B/log4cplus" && ./configure --enable-static --disable-shared >/dev/null && make -j"$J" >/dev/null)
cp "$B/log4cplus/.libs/liblog4cplus.a" "$D/lib/"
mkdir -p "$D/include/log4cplus" && cp -r "$B/log4cplus/include/log4cplus/." "$D/include/log4cplus/"
# zlib + minizip
(cd "$B/zlib-1.3" && ./configure --static >/dev/null && make -j"$J" >/dev/null && cd contrib/minizip \
  && for c in ioapi mztools unzip zip; do clang $F -I../.. -c $c.c -o $c.o; done \
  && ar rcs libminizip.a ioapi.o mztools.o unzip.o zip.o ../../*.o)
mkdir -p "$D/include/minizip"
cp "$B"/zlib-1.3/*.h "$B"/zlib-1.3/contrib/minizip/*.h "$D/include/minizip/"
cp "$B/zlib-1.3/contrib/minizip/libminizip.a" "$D/lib/"
# indicators (header-only)
mkdir -p "$D/include/indicators" && cp -r "$B/indicators/." "$D/include/indicators/"
rm -rf "$B"
chmod -R a+rX "$D"
ls -l "$D/lib"
