# syntax=docker/dockerfile:1
FROM --platform=linux/amd64 docker.io/nixos/nix:latest

LABEL maintainer="Zalos Developers"
LABEL description="Nix (nixos-unstable) build environment for Zalos: pre-warmed store for x86_64 and aarch64"

ENV NIX_CONFIG="experimental-features = nix-command flakes"

COPY flake.lock /tmp/zalos-nix/
COPY packaging/nix/prewarm-nix.sh /tmp/prewarm-nix.sh
RUN mkdir -p /etc/nix \
    && printf 'experimental-features = nix-command flakes\nextra-platforms = aarch64-linux\nsandbox = false\nfilter-syscalls = false\ndownload-attempts = 10\nconnect-timeout = 15\nstalled-download-timeout = 300\n' >> /etc/nix/nix.conf

RUN bash /tmp/prewarm-nix.sh x86_64-linux pkgs.cmake pkgs.ninja pkgs.mold pkgs.pkg-config pkgs.qt6.wrapQtAppsHook
RUN bash /tmp/prewarm-nix.sh x86_64-linux pkgs.qt6.qtbase
RUN bash /tmp/prewarm-nix.sh x86_64-linux pkgs.qt6.qtdeclarative
RUN bash /tmp/prewarm-nix.sh x86_64-linux pkgs.qt6.qtmultimedia pkgs.qt6.qtwebsockets
RUN bash /tmp/prewarm-nix.sh x86_64-linux pkgs.qt6.qtsvg pkgs.qt6.qtimageformats pkgs.qt6.qtwayland
RUN bash /tmp/prewarm-nix.sh x86_64-linux pkgs.zlib pkgs.openssl pkgs.xz pkgs.zstd pkgs.openh264 pkgs.libopus pkgs.ccache
RUN bash /tmp/prewarm-nix.sh x86_64-linux pkgs.pkgsCross.aarch64-multiplatform.buildPackages.gcc

RUN bash /tmp/prewarm-nix.sh aarch64-linux pkgs.cmake pkgs.ninja pkgs.mold pkgs.pkg-config pkgs.qt6.wrapQtAppsHook
RUN bash /tmp/prewarm-nix.sh aarch64-linux pkgs.qt6.qtbase
RUN bash /tmp/prewarm-nix.sh aarch64-linux pkgs.qt6.qtdeclarative
RUN bash /tmp/prewarm-nix.sh aarch64-linux pkgs.qt6.qtmultimedia pkgs.qt6.qtwebsockets
RUN bash /tmp/prewarm-nix.sh aarch64-linux pkgs.qt6.qtsvg pkgs.qt6.qtimageformats pkgs.qt6.qtwayland
RUN bash /tmp/prewarm-nix.sh aarch64-linux pkgs.zlib pkgs.openssl pkgs.xz pkgs.zstd pkgs.openh264 pkgs.libopus \
    && rm -rf /tmp/zalos-nix /tmp/prewarm-nix.sh

WORKDIR /workspace

CMD ["/bin/bash"]
