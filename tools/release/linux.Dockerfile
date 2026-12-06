# tools/release/linux.Dockerfile -- the machine tools/release.sh builds the Linux program on
#
# Ubuntu 20.04, glibc 2.31: the program built on it needs glibc 2.29 or later (its newest
# symbols are libm's exp, log and pow), so it runs on Ubuntu 20.04, Debian 11, Fedora 30, RHEL 9
# and later; Debian 10 and RHEL 8 (glibc 2.28) are too old. The compiler is clang 23, as the
# Windows releases' llvm-mingw is (tools/release.sh: the compiler the lockstep checks is the one
# the players run), from apt.llvm.org's packages for 20.04, its key checked by SHA-256. Its C++
# library is GCC 13's, from the Ubuntu toolchain PPA, built for 20.04 (20.04's own GCC 9 has no
# full C++17 library), linked into the program (-static-libstdc++), so the player's system needs
# none.
#
# SDL3 is built here with every backend it can load at run time: X11, Wayland (with libdecor's
# window borders), KMS/DRM, OpenGL/EGL; ALSA and PulseAudio (PipeWire plays through its
# PulseAudio server: 20.04 has no PipeWire 0.3 to build against); D-Bus, IBus, udev. It loads
# each one's library when it starts (dlopen) and uses the ones the system has; it needs none.
# 20.04 has no libdecor: version 0.2 is built from its release, checked by SHA-256, for SDL to
# build against (its header and its library's name; the player's own libdecor is the one loaded).
FROM ubuntu:20.04@sha256:8feb4d8ca5354def3d8fce243717141ce31e2c428701f6682bd2fafe15388214

ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends software-properties-common gpg-agent \
    && add-apt-repository -y ppa:ubuntu-toolchain-r/test \
    && apt-get update && apt-get install -y --no-install-recommends \
       gcc-13 g++-13 cmake make pkg-config ca-certificates curl xz-utils file binutils \
       meson ninja-build \
       libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxss-dev libxfixes-dev \
       libxkbcommon-dev libwayland-dev wayland-protocols libcairo2-dev libpango1.0-dev \
       libdrm-dev libgbm-dev libegl-dev libgl-dev libgles-dev \
       libasound2-dev libpulse-dev libdbus-1-dev libibus-1.0-dev libudev-dev \
    && rm -rf /var/lib/apt/lists/*

ARG LLVM=23
ARG LLVM_KEY_SHA=8b2a587ffd672c4687e7581dad4b2f6c1bb2ad6b480cd9771ba2ff48e0b8c75d
RUN curl -sSL -o /etc/apt/trusted.gpg.d/apt.llvm.org.asc https://apt.llvm.org/llvm-snapshot.gpg.key \
    && echo "$LLVM_KEY_SHA  /etc/apt/trusted.gpg.d/apt.llvm.org.asc" | sha256sum -c - \
    && echo "deb http://apt.llvm.org/focal/ llvm-toolchain-focal-$LLVM main" > /etc/apt/sources.list.d/llvm.list \
    && apt-get update && apt-get install -y --no-install-recommends clang-$LLVM \
    && rm -rf /var/lib/apt/lists/*
ENV CC=clang-$LLVM CXX=clang++-$LLVM

ARG LIBDECOR=0.2.4
ARG LIBDECOR_SHA=b17cf420e8dcb526bf82da5d36f8443a91fad0777083fa4ec5c1df8ee877416f
RUN cd /tmp \
    && curl -sSL -o libdecor.tar.xz \
       https://gitlab.freedesktop.org/-/project/18349/uploads/c4b2f36c2c18c4fc4f6042b3cd517320/libdecor-$LIBDECOR.tar.xz \
    && echo "$LIBDECOR_SHA  libdecor.tar.xz" | sha256sum -c - \
    && tar xf libdecor.tar.xz \
    && meson setup libdecor-build libdecor-$LIBDECOR --prefix=/usr/local --libdir=lib --buildtype=release \
       -Ddemo=false -Dgtk=disabled -Ddbus=disabled \
    && ninja -C libdecor-build install \
    && ldconfig \
    && rm -rf /tmp/*
