#!/usr/bin/env bash
set -euo pipefail
trap 'rm -rf "${HOME}/.cache/nix"' EXIT

system="$1"
shift

rev="$(nix eval --raw --impure --expr '(builtins.fromJSON (builtins.readFile /tmp/zalos-nix/flake.lock)).nodes.nixpkgs.locked.rev')"
hash="$(nix eval --raw --impure --expr '(builtins.fromJSON (builtins.readFile /tmp/zalos-nix/flake.lock)).nodes.nixpkgs.locked.narHash')"

for attr in "$@"; do
  nix-build --no-out-link --option max-jobs 0 -E "let pkgs = import (builtins.fetchTarball { url = \"https://github.com/NixOS/nixpkgs/archive/${rev}.tar.gz\"; sha256 = \"${hash}\"; }) { system = \"${system}\"; }; in ${attr}"
done
