# syntax=docker/dockerfile:1.7
# gStore commit image (small form, on the org base). See mayhem/build.sh for the build.
FROM ghcr.io/savantenvs/base:20261023

ARG COMMIT
ARG REPO_URL
ARG SOURCE_DATE_EPOCH
ARG SANITIZER_FLAGS
ARG COVERAGE_FLAGS=
ARG MAYHEM_JOBS=

# System -dev packages upstream's build expects installed (README / Dockerfile); libomp for -fopenmp.
USER root
RUN [ -n "$SOURCE_DATE_EPOCH" ] && repro-sources-list.sh || true ; \
    apt-get update && apt-get install -yq --no-install-recommends \
      libboost-regex-dev libboost-system-dev libboost-thread-dev libcurl4-openssl-dev \
      uuid-dev libreadline-dev libomp-19-dev pkg-config zlib1g-dev \
 && rm -rf /var/lib/apt/lists/*

# Bundled third-party libraries (antlr4 runtime, sogou workflow, log4cplus, zlib/minizip, indicators),
# built once from the checkout's own pinned tarballs into /opt/toolchains/deps (SPEC §6.2 item 19).
COPY --chown=0:0 3rdparty/ /tmp/gstore-src/3rdparty/
COPY --chown=0:0 mayhem/build-deps.sh /tmp/gstore-src/mayhem/build-deps.sh
RUN cd /tmp/gstore-src && bash mayhem/build-deps.sh && rm -rf /tmp/gstore-src

USER mayhem
WORKDIR /mayhem
COPY --chown=2000:2000 . /mayhem

RUN if [ -x /opt/mayhem/ccache/prefill ]; then /opt/mayhem/ccache/prefill bash mayhem/build.sh; \
    else bash mayhem/build.sh; fi

RUN if [ -f mayhem/test.sh ]; then bash mayhem/test.sh; else echo "no mayhem/test.sh — repo ships no functional tests"; fi

LABEL org.opencontainers.image.source="${REPO_URL}" \
      org.opencontainers.image.revision="${COMMIT}" \
      rlenv.tier="commit" \
      rlenv.source_date_epoch="${SOURCE_DATE_EPOCH}" \
      rlenv.user="mayhem"

USER mayhem
WORKDIR /mayhem
