# syntax=docker/dockerfile:1
FROM ubuntu:22.04

ENV DEBIAN_FRONTEND=noninteractive \
    LC_ALL=C.UTF-8 \
    LANG=C.UTF-8

# i386 enable for libc6-i386, lib32stdc++6, zlib1g:i386
RUN dpkg --add-architecture i386

RUN apt-get update && apt-get install -y --no-install-recommends \
      ca-certificates \
      wget \
      xz-utils \
      git \
      lzop \
      build-essential \
      gcc \
      bc \
      libncurses5-dev \
      libc6-i386 \
      lib32stdc++6 \
      zlib1g:i386 \
      p7zip-full \
      p7zip-rar \
      \
      # Common kernel host-build deps (fixes many "make scripts"/dtc failures)
      flex \
      bison \
      libfl-dev \
      pkg-config \
      perl \
      python3 \
      python-is-python3 \
      file \
      rsync \
      libssl-dev \
      libelf-dev \
      \
    && rm -rf /var/lib/apt/lists/*

# --- toolchain ---
ARG TOOLCHAIN_URL="https://releases.linaro.org/components/toolchain/binaries/6.3-2017.05/aarch64-linux-gnu/gcc-linaro-6.3.1-2017.05-x86_64_aarch64-linux-gnu.tar.xz"
RUN mkdir -p /opt/toolchains && \
    wget -qO /tmp/toolchain.tar.xz "${TOOLCHAIN_URL}" && \
    tar -xJf /tmp/toolchain.tar.xz -C /opt/toolchains/ && \
    rm -f /tmp/toolchain.tar.xz

ENV ARCH=arm64 \
    CROSS_COMPILE=aarch64-linux-gnu- \
    PATH=/opt/toolchains/gcc-linaro-6.3.1-2017.05-x86_64_aarch64-linux-gnu/bin:${PATH}


WORKDIR /work/linux/out
CMD ["/bin/bash", "-l"]

