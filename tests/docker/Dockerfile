# Pinned toolchain for the fork's test suite.
#
# Stages:
#   toolchain  compiler and host tools only; the runner builds SGDK inside it
#   sgdk       toolchain plus SGDK built from the local sources, for consumers
#
# The build context is the directory staged by tests/runner/build.py, so only
# files tracked (or not ignored) by Git reach the image.
#
# Package versions are exact. If the Ubuntu archive drops one, the build fails
# instead of silently changing the toolchain: update the pin and the baseline.
FROM ubuntu:24.04@sha256:c35e29c9450151419d9448b0fd75374fec4fff364a27f176fb458d472dfc9e54 AS toolchain

RUN apt-get update \
 && apt-get install -y --no-install-recommends \
      gcc-13-m68k-linux-gnu=13.3.0-6ubuntu2~24.04cross1 \
      binutils-m68k-linux-gnu=2.42-4ubuntu2.12 \
      openjdk-17-jre-headless=17.0.21.1+2-1~24.04.1 \
      make gcc g++ libc6-dev \
 && ln -s m68k-linux-gnu-gcc-13 /usr/bin/m68k-linux-gnu-gcc \
 && rm -rf /var/lib/apt/lists/*

FROM toolchain AS sgdk
COPY . /input
RUN /input/tests/docker/build-sdk.sh /input /sgdk && rm -rf /input
ENV GDK=/sgdk
ENV SGDK_PREFIX=m68k-linux-gnu-
WORKDIR /m68k
