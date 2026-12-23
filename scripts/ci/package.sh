#!/usr/bin/env bash
# Build one kind of openRender package into ./packages.
#   package.sh deb    Linux: openrender and openrender-desktop .deb, on the distribution's libraries (LLVM included)
#   package.sh tar    Linux: the self-contained archive, and the desktop archive that unpacks over it
#   package.sh macos  macOS: the self-contained archive and the installer
# tar and macos need the vcpkg libraries (.github/actions/vcpkg). It wants a clean checkout: ./build-package and
# ./packages must not exist yet.
#   PRERELEASE  version marker such as nightly.20261219; unset or empty keeps the one in CMakeLists.txt
#   JOBS        parallel compile jobs; every core when unset
set -euo pipefail

kind="${1:?usage: package.sh deb|tar|macos}"
out="${PWD}/packages"
mkdir build-package "${out}"
stage="$(mktemp -d)"

args=(-S . -B build-package -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release)
[ -z "${PRERELEASE:-}" ] || args+=(-DOPENRENDER_VERSION_PRERELEASE="${PRERELEASE}")
case "${kind}" in
    deb)
        unset VCPKG_ROOT VCPKG_INSTALLED_DIR
        args+=(-DINSTALL_SELFCONTAINED=OFF -DCMAKE_INSTALL_PREFIX=/usr -DOPENRENDER_LLVM_SHARED=ON
            -DLLVM_DIR="$(/usr/lib/llvm-18/bin/llvm-config --cmakedir)")
        ;;
    tar | macos)
        export VCPKG_ROOT="${VCPKG_ROOT:-${HOME}/.vcpkg}"
        export VCPKG_INSTALLED_DIR="${VCPKG_INSTALLED_DIR:-${HOME}/.cache/vcpkg-installed}"
        args+=(-DINSTALL_SELFCONTAINED=ON -DCMAKE_INSTALL_PREFIX=/opt/openrender -DVCPKG_MANIFEST_INSTALL=OFF)
        ;;
    *) echo "package.sh: unknown kind '${kind}'" >&2; exit 2 ;;
esac
if [ "$(uname -s)" = Darwin ]; then
    brew_prefix="$(brew --prefix)"
    export PATH="${brew_prefix}/opt/bison/bin:${brew_prefix}/opt/flex/bin:${PATH}"
    cores="${JOBS:-$(sysctl -n hw.ncpu)}"
else
    cores="${JOBS:-$(nproc)}"
fi

cmake "${args[@]}" | tee build-package/configure.log
grep -q 'Found LLVM .* -- JIT shader path enabled' build-package/configure.log ||
    { echo "package.sh: LLVM was not found, so the package would have no .slo shaders" >&2; exit 1; }
if [ "${kind}" != deb ]; then
    llvm_dir="$(sed -n 's/^LLVM_DIR:[A-Z]*=//p' build-package/CMakeCache.txt)"
    case "${llvm_dir}" in
        "${VCPKG_INSTALLED_DIR}"/*) ;;
        *) echo "package.sh: LLVM came from '${llvm_dir}', not from vcpkg" >&2; exit 1 ;;
    esac
fi
# -k: report every error of a failed build, not only the first
cmake --build build-package --parallel "${cores}" -- -k
version="$(build-package/src/orender/orender -v | grep -oE '[0-9]+\.[0-9]+\.[0-9]+[-+.0-9A-Za-z]*' | head -1)"
[ -n "${version}" ] || { echo "package.sh: cannot read the version" >&2; exit 1; }
root="openrender-${version}"

# Every shared library an ELF file asks for, one per line
needed() { readelf -d "$1" 2>/dev/null | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p'; }
# The libraries a program loads, as "name path"
loaded() { ldd "$1" | sed -nE 's/^\s*(\S+) => (\/\S+) .*/\1 \2/p'; }

case "${kind}" in
deb)
    (cd build-package && cpack -G DEB)
    mv build-package/*.deb "${out}/"
    for deb in "${out}"/*.deb; do
        echo "== ${deb##*/}"
        dpkg-deb -f "${deb}" Package Version Architecture Depends
    done
    base_depends="$(dpkg-deb -f "${out}"/openrender_*.deb Depends)"
    grep -qi 'libllvm' <<< "${base_depends}" ||
        { echo "package.sh: the .deb does not depend on the distribution's LLVM" >&2; exit 1; }
    if grep -qE 'libgtk|libx11|libwayland' <<< "${base_depends}"; then
        echo "package.sh: the base .deb depends on a desktop library" >&2; exit 1
    fi
    ;;
tar)
    # One tree per archive: the renderer with its development files, and the desktop programs.
    DESTDIR="${stage}/main" cmake --install build-package --component Development > /dev/null
    DESTDIR="${stage}/main" cmake --install build-package --component Unspecified > /dev/null
    DESTDIR="${stage}/desktop" cmake --install build-package --component desktop > /dev/null
    mv "${stage}/main/opt/openrender" "${stage}/main/${root}"
    mv "${stage}/desktop/opt/openrender" "${stage}/desktop/${root}"
    main="${stage}/main/${root}" desktop="${stage}/desktop/${root}"

    # The C++ runtime, for the command-line programs only. The desktop programs use the system's: the system's
    # graphics drivers load into them and may need a newer one than ours.
    mkdir -p "${main}/lib/runtime"
    LD_LIBRARY_PATH="${main}/lib" loaded "${main}/bin/orender" | while read -r name path; do
        case "${name}" in libstdc++.so.* | libgcc_s.so.*) cp -L "${path}" "${main}/lib/runtime/${name}" ;; esac
    done
    ls "${main}"/lib/runtime/libstdc++.so.* > /dev/null
    find "${main}/bin" -type f | while read -r program; do
        # shellcheck disable=SC2016 # $ORIGIN is the loader's, not the shell's
        patchelf --set-rpath '$ORIGIN/../lib:$ORIGIN/../lib/runtime' "${program}"
    done

    # Self-contained: nothing but glibc and what the archive holds.
    find "${main}" -type f | while read -r file; do
        for name in $(needed "${file}"); do
            case "${name}" in
                libc.so.* | libm.so.* | libdl.so.* | libpthread.so.* | librt.so.* | ld-linux*) continue ;;
            esac
            [ -n "$(find "${main}/lib" -name "${name}" -print -quit)" ] ||
                echo "${file#"${main}"/} needs ${name}"
        done
    done > "${stage}/outside.txt"
    if [ -s "${stage}/outside.txt" ]; then
        echo "package.sh: libraries missing from the archive:" >&2
        cat "${stage}/outside.txt" >&2
        exit 1
    fi

    # The desktop archive assumes the system has GTK 4. It adds only the libraries GTK 4 does not bring.
    gtk="$(ldconfig -p | sed -n 's/.*libgtk-4\.so\.1 .*=> //p' | head -1)"
    { echo libgtk-4.so.1; loaded "${gtk}" | cut -d' ' -f1; } | sort -u > "${stage}/with-gtk.txt"
    mkdir -p "${desktop}/lib"
    for program in orender-fb-linux orender-wire; do
        [ -x "${desktop}/libexec/${program}" ] || { echo "package.sh: ${program} was not built" >&2; exit 1; }
        LD_LIBRARY_PATH="${main}/lib" loaded "${desktop}/libexec/${program}"
    done | sort -u | while read -r name path; do
        case "${name}" in
            libstdc++.so.* | libgcc_s.so.* | libc.so.* | libm.so.* | libdl.so.* | libpthread.so.* | librt.so.* | libresolv.so.*) continue ;;
            libX*.so.* | libxcb*.so.* | libwayland-*.so.* | libGL*.so.* | libEGL.so.* | libOpenGL.so.*) continue ;;
        esac
        case "${path}" in "${main}"/*) continue ;; esac
        if grep -qxF "${name}" "${stage}/with-gtk.txt"; then continue; fi
        echo "desktop archive: ${name}"
        cp -L "${path}" "${desktop}/lib/${name}"
        # shellcheck disable=SC2016
        patchelf --set-rpath '$ORIGIN' "${desktop}/lib/${name}"
    done

    arch="$(uname -m)"
    tar -C "${stage}/main" --owner=0 --group=0 -czf "${out}/openrender-${version}-linux-${arch}.tar.gz" "${root}"
    tar -C "${stage}/desktop" --owner=0 --group=0 -czf "${out}/openrender-desktop-${version}-linux-${arch}.tar.gz" "${root}"
    ;;
macos)
    DESTDIR="${stage}" cmake --install build-package > /dev/null
    tree="${stage}/opt/openrender"
    # Self-contained: macOS's own libraries and what the package holds. otool's first line is the file name.
    find "${tree}" -type f \( -perm -u+x -o -name '*.dylib' -o -name '*.dsply' \) | while read -r file; do
        file -b "${file}" | grep -q Mach-O || continue
        if otool -L "${file}" | tail -n +2 | grep -vE '^[[:space:]]+(/usr/lib/|/System/|@rpath/|@loader_path/|@executable_path/)'; then
            echo "package.sh: ${file#"${tree}"/} needs a library outside the package" >&2; exit 1
        fi
    done
    # Without this, the installer would put an app bundle over any copy of it found elsewhere on the disk.
    pkgbuild --analyze --root "${tree}" "${stage}/components.plist"
    python3 - "${stage}/components.plist" <<'PY'
import plistlib, sys
with open(sys.argv[1], "rb") as f:
    bundles = plistlib.load(f)
for bundle in bundles:
    bundle["BundleIsRelocatable"] = False
with open(sys.argv[1], "wb") as f:
    plistlib.dump(bundles, f)
PY
    pkgbuild --root "${tree}" --component-plist "${stage}/components.plist" --identifier com.openrender.renderer --version "${version}" \
        --install-location /opt/openrender "${out}/openrender-${version}-macos-arm64.pkg"
    mv "${tree}" "${stage}/${root}"
    tar -C "${stage}" -czf "${out}/openrender-${version}-macos-arm64.tar.gz" "${root}"
    ;;
esac
ls -l "${out}"
