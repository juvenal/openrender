#!/usr/bin/env bash
# Install what a GitHub-hosted runner needs to build and test openRender.
# Ubuntu 24.04 is the supported Linux baseline; macOS takes the build tools from Homebrew
# and the libraries from vcpkg (setup-vcpkg.sh).
set -euo pipefail

if [ "$(uname -s)" = Darwin ]; then
    brew install ccache pkg-config flex bison lua
    exit 0
fi

sudo apt-get update
sudo DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    build-essential clang cmake ccache pkg-config git flex bison \
    libtiff-dev libpng-dev zlib1g-dev libopenexr-dev llvm-18-dev \
    libx11-dev libwayland-dev libwayland-bin wayland-protocols libdecor-0-dev \
    libgtk-4-dev libadwaita-1-dev libepoxy-dev \
    python3 lua5.4
