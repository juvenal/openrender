#!/usr/bin/env bash
# Configure and build ./build on a GitHub-hosted runner.
#   COMPILER    gcc, clang or apple-clang
#   BUILD_TYPE  Release or Debug
set -euo pipefail

build_type="${BUILD_TYPE:?}"
export CCACHE_DIR="${HOME}/.cache/ccache" CCACHE_MAXSIZE=1G

case "${COMPILER:?}" in
    gcc) export CC=gcc CXX=g++ ;;
    clang) export CC=clang CXX=clang++ ;;
    apple-clang) ;;
    *) echo "configure-build.sh: unknown compiler '${COMPILER}'" >&2; exit 2 ;;
esac

# Unix Makefiles: some tests read flags.make and link.txt.
args=(
    -S . -B build -G "Unix Makefiles"
    -DCMAKE_BUILD_TYPE="${build_type}"
    -DCMAKE_INSTALL_PREFIX=/opt/openrender
    -DCMAKE_C_COMPILER_LAUNCHER=ccache
    -DCMAKE_CXX_COMPILER_LAUNCHER=ccache
)
if [ "$(uname -s)" = Darwin ]; then
    brew_prefix="$(brew --prefix)"
    export PATH="${brew_prefix}/opt/bison/bin:${brew_prefix}/opt/flex/bin:${PATH}"
    llvm_config="${brew_prefix}/opt/llvm/bin/llvm-config"
    args+=(-DCMAKE_OSX_DEPLOYMENT_TARGET=13.3)
    cores="$(sysctl -n hw.ncpu)"
else
    llvm_config=/usr/lib/llvm-18/bin/llvm-config
    cores="$(nproc)"
fi
# A missing LLVM would turn the JIT off quietly and drop its tests, so it is an error here.
args+=(-DLLVM_DIR="$("${llvm_config}" --cmakedir)")

ccache --zero-stats
cmake "${args[@]}"
if ! grep -q '^OPENRENDER_ENABLE_JIT:BOOL=ON$' build/CMakeCache.txt; then
    echo "configure-build.sh: the JIT was turned off" >&2
    exit 1
fi
cmake --build build --parallel "${cores}"
ccache --show-stats
