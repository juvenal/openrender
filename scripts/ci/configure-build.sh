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
    # setup-vcpkg.sh built the libraries already; CMakeLists.txt finds them through these variables.
    export VCPKG_ROOT="${HOME}/.vcpkg" VCPKG_INSTALLED_DIR="${HOME}/.cache/vcpkg-installed"
    args+=(-DCMAKE_OSX_DEPLOYMENT_TARGET=13.3 -DVCPKG_MANIFEST_INSTALL=OFF)
    cores="$(sysctl -n hw.ncpu)"
else
    args+=(-DLLVM_DIR="$(/usr/lib/llvm-18/bin/llvm-config --cmakedir)")
    cores="$(nproc)"
fi

ccache --zero-stats
cmake "${args[@]}" | tee configure.log
# A missing LLVM would turn the JIT off quietly and drop its tests, so it is an error here.
if ! grep -q 'Found LLVM .* -- JIT shader path enabled' configure.log; then
    echo "configure-build.sh: LLVM was not found, so the JIT is off" >&2
    exit 1
fi
cmake --build build --parallel "${cores}"
ccache --show-stats
