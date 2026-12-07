# syntax=docker/dockerfile:1
FROM --platform=linux/amd64 docker.io/nixos/nix:latest

LABEL maintainer="Zalos Developers"
LABEL description="Nix (nixos-unstable) build environment for Zalos: pre-warmed store for x86_64 and aarch64"

ENV NIX_CONFIG="experimental-features = nix-command flakes"

COPY flake.lock default.nix /tmp/zalos-nix/
RUN mkdir -p /etc/nix \
    && printf 'experimental-features = nix-command flakes\nextra-platforms = aarch64-linux\nsandbox = false\nfilter-syscalls = false\ndownload-attempts = 10\nconnect-timeout = 15\nstalled-download-timeout = 300\n' >> /etc/nix/nix.conf \
    && NIXPKGS_REV=$(nix eval --raw --impure --expr '(builtins.fromJSON (builtins.readFile /tmp/zalos-nix/flake.lock)).nodes.nixpkgs.locked.rev') \
    && NIXPKGS_HASH=$(nix eval --raw --impure --expr '(builtins.fromJSON (builtins.readFile /tmp/zalos-nix/flake.lock)).nodes.nixpkgs.locked.narHash') \
    && nix-build --no-out-link --option max-jobs 0 -E "let pkgs = import (builtins.fetchTarball { url = \"https://github.com/NixOS/nixpkgs/archive/${NIXPKGS_REV}.tar.gz\"; sha256 = \"${NIXPKGS_HASH}\"; }) { system = \"x86_64-linux\"; }; drv = import /tmp/zalos-nix/default.nix { inherit pkgs; }; in drv.nativeBuildInputs ++ drv.buildInputs ++ [ pkgs.ccache pkgs.pkgsCross.aarch64-multiplatform.buildPackages.gcc ]"

RUN NIXPKGS_REV=$(nix eval --raw --impure --expr '(builtins.fromJSON (builtins.readFile /tmp/zalos-nix/flake.lock)).nodes.nixpkgs.locked.rev') \
    && NIXPKGS_HASH=$(nix eval --raw --impure --expr '(builtins.fromJSON (builtins.readFile /tmp/zalos-nix/flake.lock)).nodes.nixpkgs.locked.narHash') \
    && nix-build --no-out-link --option max-jobs 0 -E "let pkgs = import (builtins.fetchTarball { url = \"https://github.com/NixOS/nixpkgs/archive/${NIXPKGS_REV}.tar.gz\"; sha256 = \"${NIXPKGS_HASH}\"; }) { system = \"aarch64-linux\"; }; drv = import /tmp/zalos-nix/default.nix { inherit pkgs; }; in drv.nativeBuildInputs ++ drv.buildInputs" \
    && rm -rf /tmp/zalos-nix

WORKDIR /workspace

CMD ["/bin/bash"]
