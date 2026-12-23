#!/usr/bin/env bash
# Install openRender from ./packages on a machine without its build tools, and render with it.
#   smoke-test.sh deb|tar|pkg
#   PRERELEASE  the version marker the package must report, when one was given to package.sh
set -euo pipefail

kind="${1:?usage: smoke-test.sh deb|tar|pkg}"
packages="${PWD}/packages"
work="$(mktemp -d)"
sudo=""; [ "$(id -u)" = 0 ] || sudo=sudo

fail() { echo "smoke-test.sh: $*" >&2; exit 1; }
only() { { [ $# = 1 ] && [ -e "$1" ]; } || fail "expected one package, got: $*"; echo "$1"; }
install_apt() { ${sudo} env DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends "$@"; }
# No library of a program may be missing.
resolves() {
    ldd "$1" > "${work}/ldd.txt"
    if grep 'not found' "${work}/ldd.txt"; then fail "$1 has missing libraries"; fi
}

case "${kind}" in
    deb)
        package="$(only "${packages}"/openrender_*.deb)"
        ${sudo} apt-get update -qq
        install_apt "${package}"
        bin=/usr/bin home=/usr/share/openRender
        ;;
    tar)
        package="$(only "${packages}"/openrender-[0-9]*-linux-"$(uname -m)".tar.gz)"
        tar -C "${work}" -xzf "${package}"
        home="$(only "${work}"/openrender-*)"; bin="${home}/bin"
        export ORENDERHOME="${home}"
        resolves "${bin}/orender"
        grep -q "/lib/runtime/libstdc++" "${work}/ldd.txt" || fail "orender does not use the archive's C++ runtime"
        ;;
    pkg)
        package="$(only "${packages}"/openrender-*.pkg)"
        ${sudo} installer -pkg "${package}" -target /
        home=/opt/openrender bin=/opt/openrender/bin
        export ORENDERHOME="${home}"
        ;;
    *) fail "unknown kind '${kind}'" ;;
esac

"${bin}/orender" -v | tee "${work}/version.txt"
[ -z "${PRERELEASE:-}" ] || grep -qF -- "-${PRERELEASE}" "${work}/version.txt" || fail "the version does not carry ${PRERELEASE}"

# render <name> <rslo|slo> <light intensity>: the shader directory holds one format only, so a render cannot fall back
# to the other one.
render() {
    local dir="${work}/$1"
    mkdir -p "${dir}/shaders"
    cp "${home}"/shaders/{plastic,pointlight,defaultsurface,defaultlight}."$2" "${dir}/shaders/"
    cat > "${dir}/scene.rib" <<RIB
Option "searchpath" "shader" ["${dir}/shaders"]
Option "shaderformat" "default" ["$2"]
Display "out.tif" "file" "rgba"
Format 160 120 1
Projection "perspective" "fov" 40
Translate 0 0 5
WorldBegin
LightSource "pointlight" 1 "from" [-3 3 -4] "intensity" [$3]
Color [0.8 0.4 0.2]
Surface "plastic"
Sphere 1 -1 1 360
WorldEnd
RIB
    # -t:1: 1.0 predates spec 039's sampler, so a multithreaded render differs from run to run in a few pixels;
    # one thread renders the same bytes every time, and the two formats agree byte for byte.
    (cd "${dir}" && "${bin}/orender" -t:1 scene.rib) 2>&1 | tee "${dir}/log.txt"
    if grep -iE 'error|failed|not found|unable' "${dir}/log.txt"; then fail "the $1 render reported a problem"; fi
    [ -s "${dir}/out.tif" ] || fail "the $1 render wrote no image"
}
render rslo rslo 30
render slo slo 30
render dark rslo 0
cmp "${work}/rslo/out.tif" "${work}/slo/out.tif" || fail "the .rslo and .slo images differ"
if cmp -s "${work}/rslo/out.tif" "${work}/dark/out.tif"; then fail "the light has no effect on the image"; fi

# The shader compiler of the package, in both formats.
cp "${home}/shaders/plastic.sl" "${work}/plastic.sl"
(cd "${work}" && "${bin}/oshader" plastic.sl && "${bin}/oshader" --jit plastic.sl)
{ [ -s "${work}/plastic.rslo" ] && [ -s "${work}/plastic.slo" ]; } || fail "oshader wrote no shader"

# The desktop programs need a display to run, so check only that every library they need is there.
case "${kind}" in
    deb)
        package="$(only "${packages}"/openrender-desktop_*.deb)"
        install_apt "${package}"
        resolves /usr/bin/orender-fb
        resolves /usr/bin/orender-wire
        ;;
    tar)
        package="$(only "${packages}"/openrender-desktop-*-linux-"$(uname -m)".tar.gz)"
        ${sudo} apt-get update -qq
        install_apt libgtk-4-1
        tar -C "${work}" -xzf "${package}"
        resolves "${bin}/orender-fb"
        resolves "${bin}/orender-wire"
        ;;
esac
echo "smoke-test.sh: the ${kind} package works"
