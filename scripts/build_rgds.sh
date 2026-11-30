#!/usr/bin/env bash
# Build The Lion King for the Anbernic RG DS Plus (ARM64 Linux, BananaOS) and
# pack it as a port in dist/.
#
# usage: scripts/build_rgds.sh [sysroot|sdl|game|package|all]   (default: all)
#
#   sysroot  arm64 headers and libraries SDL3 is built against, unpacked from
#            Ubuntu .debs into build-rgds/sysroot (no multiarch change to the host)
#   sdl      the pinned SDL3 release, static, with only the handheld's backends:
#            KMSDRM + OpenGL ES video, ALSA audio, evdev input
#   game     tlk_headless and tlk_sdl in build-rgds/game
#   package  dist/lionking-ds/ and dist/lionking-ds-<commit>.zip
#
# Needs gcc-aarch64-linux-gnu, g++-aarch64-linux-gnu, cmake, ninja, curl,
# dpkg-deb, xz, zip, and generated/ already made from your ROM
# (python3 scripts/generate_snesrecomp.py --rom PATH). qemu-user runs the tests.
# The ROM and everything generated from it stay out of the package.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
STEP="${1:-all}"
B="$ROOT/build-rgds"
SYSROOT="$B/sysroot"
SDL_PREFIX="$B/sdl3"
TOOLCHAIN="$ROOT/cmake/aarch64-linux-gnu.cmake"
export TLK_RGDS_SYSROOT="$SYSROOT" TLK_RGDS_SDL3="$SDL_PREFIX"

# Ubuntu release whose arm64 packages fill the sysroot. Its glibc is not used
# (the cross compiler brings its own); only SDL's optional libraries come from here.
SUITE=noble
MIRROR=http://ports.ubuntu.com/ubuntu-ports
PKGS="libdrm2 libdrm-dev libgbm1 libgbm-dev libegl1 libegl-dev libgles2 libgles-dev
      libgl1 libgl-dev libglx0 libglx-dev libglvnd0 libopengl0 libopengl-dev
      libasound2t64 libasound2-dev libudev1 libudev-dev"

do_sysroot() {
    [ -f "$SYSROOT/.done" ] && return 0
    mkdir -p "$SYSROOT/debs"
    local idx="$SYSROOT/debs/Packages"
    : > "$idx"
    for pocket in "$SUITE" "$SUITE-updates"; do
        for comp in main universe; do
            curl -fsSL "$MIRROR/dists/$pocket/$comp/binary-arm64/Packages.xz" | xz -dc >> "$idx"
        done
    done
    for p in $PKGS; do
        # the newest listed version of the package
        local path
        path=$(awk -v p="$p" '
            /^Package: /{name=$2} /^Version: /{ver=$2} /^Filename: /{file=$2}
            /^$/{ if (name==p) print ver, file; name="" }' "$idx" | sort -V | tail -1 | cut -d" " -f2)
        [ -n "$path" ] || { echo "sysroot: package $p not found" >&2; exit 1; }
        local f="$SYSROOT/debs/$(basename "$path")"
        [ -f "$f" ] || curl -fsSL -o "$f" "$MIRROR/$path"
        dpkg-deb -x "$f" "$SYSROOT"
    done
    rm -f "$idx"
    touch "$SYSROOT/.done"
}

sdl_pin() {   # version and sha256 come from snesrecomp's own pin
    sed -n "s/.*$1 \"\([^\"]*\)\".*/\1/p; /$1\$/{n;s/.*\"\([^\"]*\)\".*/\1/p}" \
        "$ROOT/snesrecomp/runner/runner.cmake" | head -1
}

do_sdl() {
    [ -f "$SDL_PREFIX/lib/libSDL3.a" ] && return 0
    local ver sha src="$B/sdl3-src"
    ver=$(sdl_pin SNESRECOMP_SDL3_FETCH_VERSION)
    sha=$(sdl_pin SNESRECOMP_SDL3_FETCH_SHA256)
    mkdir -p "$B"
    if [ ! -f "$src/CMakeLists.txt" ]; then
        local tgz="$B/SDL3-$ver.tar.gz"
        [ -f "$tgz" ] || curl -fsSL --http1.1 -o "$tgz" \
            "https://github.com/libsdl-org/SDL/releases/download/release-$ver/SDL3-$ver.tar.gz"
        echo "$sha  $tgz" | sha256sum -c -
        mkdir -p "$src" && tar -xzf "$tgz" -C "$src" --strip-components=1
    fi
    PKG_CONFIG_LIBDIR="$SYSROOT/usr/lib/aarch64-linux-gnu/pkgconfig:$SYSROOT/usr/share/pkgconfig" \
    PKG_CONFIG_SYSROOT_DIR="$SYSROOT" \
    cmake -S "$src" -B "$B/sdl3-build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_TOOLCHAIN_FILE="$TOOLCHAIN" -DCMAKE_INSTALL_PREFIX="$SDL_PREFIX" \
        -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF -DSDL_TEST_LIBRARY=OFF \
        -DSDL_X11=OFF -DSDL_WAYLAND=OFF -DSDL_PIPEWIRE=OFF -DSDL_PULSEAUDIO=OFF -DSDL_JACK=OFF \
        -DSDL_SNDIO=OFF -DSDL_DBUS=OFF -DSDL_IBUS=OFF -DSDL_LIBURING=OFF -DSDL_VULKAN=OFF \
        -DSDL_OPENVR=OFF -DSDL_CAMERA=OFF -DSDL_ROCKCHIP=OFF -DSDL_RPI=OFF -DSDL_VIVANTE=OFF \
        -DSDL_KMSDRM=ON -DSDL_KMSDRM_SHARED=ON -DSDL_OPENGLES=ON -DSDL_OPENGL=ON \
        -DSDL_ALSA=ON -DSDL_ALSA_SHARED=ON -DSDL_LIBUDEV=ON -DSDL_HIDAPI=ON \
        -DSDL_OFFSCREEN=ON -DSDL_DUMMYVIDEO=ON -DSDL_UNIX_CONSOLE_BUILD=ON
    cmake --build "$B/sdl3-build"
    cmake --install "$B/sdl3-build" >/dev/null
}

do_game() {
    ls "$ROOT"/generated/snesrecomp/*.c >/dev/null 2>&1 || {
        echo "generated/ is empty: run python3 scripts/generate_snesrecomp.py --rom PATH first" >&2; exit 1; }
    # No libOpenGL on the device: link do-nothing stand-ins for the few GL calls
    # the binary names (cmake/rgds_gl_stub.c), so it needs no OpenGL library.
    mkdir -p "$B/glstub"
    aarch64-linux-gnu-gcc -O2 -c "$ROOT/cmake/rgds_gl_stub.c" -o "$B/glstub/gl_stub.o"
    aarch64-linux-gnu-ar rcs "$B/glstub/libtlkglstub.a" "$B/glstub/gl_stub.o"
    cmake -S "$ROOT" -B "$B/game" -G Ninja -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_TOOLCHAIN_FILE="$TOOLCHAIN" -DSNESRECOMP_SDL3_FETCH=OFF \
        -DOpenGL_GL_PREFERENCE=LEGACY -DOPENGL_gl_LIBRARY="$B/glstub/libtlkglstub.a" \
        -DOPENGL_opengl_LIBRARY=OPENGL_opengl_LIBRARY-NOTFOUND -DOPENGL_glx_LIBRARY=OPENGL_glx_LIBRARY-NOTFOUND
    cmake --build "$B/game" --target snesrecomp_game tlk_headless tlk_sdl
}

do_package() {
    local DIST="$ROOT/dist" PORT=lionking-ds SRC="$ROOT/packaging/bananaos"
    local P="$DIST/$PORT"
    rm -rf "$P" "$DIST/The Lion King DS.sh" "$DIST/README.txt"
    mkdir -p "$P/assets/fonts"
    cp "$B/game/tlk_sdl" "$P/lionking.ds"
    aarch64-linux-gnu-strip --strip-debug "$P/lionking.ds"
    cp "$ROOT/recomp-ui/assets/common/fonts/LatoLatin-Regular.ttf" "$P/assets/fonts/"
    # Shipped as a default: the launcher copies it to tlk_sdl.ini only when that
    # file is missing, so unzipping a newer package keeps the player's settings.
    cp "$SRC/tlk_sdl.ini" "$P/tlk_sdl.ini.default"
    cp "$ROOT/packaging/LICENSE-NOTES.txt" "$ROOT/packaging/LICENSE-imgui.txt" "$ROOT/packaging/LICENSE-Lato.txt" "$P/"
    cp "$B/sdl3-src/LICENSE.txt" "$P/LICENSE-SDL3.txt"
    cp "$SRC/The Lion King DS.sh" "$SRC/README.txt" "$DIST/"
    chmod +x "$P/lionking.ds" "$DIST/The Lion King DS.sh"
    if find "$DIST" -iname '*.sfc' -o -iname '*.smc' -o -name '*.c' -o -name '*.h' | grep -q .; then
        echo "ROM or source file in package" >&2; exit 1
    fi
    local rev; rev="$(git -C "$ROOT" rev-parse --short HEAD)"
    rm -f "$DIST"/$PORT-*.zip
    (cd "$DIST" && zip -qr "$PORT-$rev.zip" README.txt "The Lion King DS.sh" "$PORT")
    ls -l "$DIST" "$P"
}

case "$STEP" in
    sysroot) do_sysroot ;;
    sdl)     do_sysroot; do_sdl ;;
    game)    do_sysroot; do_sdl; do_game ;;
    package) do_package ;;
    all)     do_sysroot; do_sdl; do_game; do_package ;;
    *) sed -n '2,16p' "$0"; exit 2 ;;
esac
