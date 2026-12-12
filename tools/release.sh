#!/bin/sh
# tools/release.sh VERSION -- the release packages, in build/release/
#
# Builds opencol for macOS (one program for Apple silicon and Intel), for Windows, 64-bit
# and 32-bit (cross-compiled with llvm-mingw's clang), and for Linux, 64-bit (x86-64), each with SDL3
# linked in: the download is one program, nothing beside it. Each package holds it, the
# player's README and the licenses of what it contains:
#   opencol-VERSION-macos.zip  opencol-VERSION-windows-x64.zip  opencol-VERSION-windows-x86.zip
#   opencol-VERSION-linux-x64.tar.gz
#
# SDL3 comes from its own release's source, downloaded once into build/release-deps and checked
# by SHA-256, and is built here as a static library for each: macOS 11 and later, universal;
# Windows with the same llvm-mingw cross-compilers as opencol; Linux in a container.
#
# Windows is built with clang, as macOS is and as the gate's build is: the compiler the lockstep
# checks is the one the players run (GCC at -O3 optimizes the 1994 code otherwise: it once made the
# Colonopedia hang on Windows alone). llvm-mingw comes from its own release, downloaded once into
# build/release-deps and checked by SHA-256, as SDL3 is; its runtime is the UCRT, in Windows 10 and
# later.
#
# Linux is built in Docker, on the machine tools/release/linux.Dockerfile describes (Ubuntu 20.04,
# clang 23, as Windows's llvm-mingw), with this folder at the same path inside it: the program
# needs glibc 2.29 or later and nothing else of the system's; SDL3 loads X11 or Wayland, ALSA or
# PulseAudio, when it starts.
# On a Mac, Docker is OrbStack's or Docker Desktop's, running the x86-64 machine with Rosetta.
#
# Where it runs: macOS and Windows are built on a Mac only (ditto, codesign, otool and the macOS
# build of llvm-mingw); Linux wherever Docker runs. The release itself is built by GitHub Actions
# when the tag is pushed (.github/workflows/release.yml), on a Mac runner and a Linux one, so a
# release can be made from any machine; this script is what those runners run, and what you run
# to build the packages yourself. The steps: .claude/skills/release/SKILL.md.
#
# RELEASE_TARGETS chooses which (default: all three; the Linux one needs Docker and a 2 GB image):
#   RELEASE_TARGETS="macos windows"   RELEASE_TARGETS=linux
# First it checks the release is ready (tools/release_check.py VERSION --tagged: the CHANGELOG,
# the notes in docs/releases/, nothing uncommitted, HEAD tagged vVERSION). RELEASE_CHECK=0 skips
# that, for packages to try out that are not a release.
set -e
VERSION=$1
[ -n "$VERSION" ] || {
    echo "usage: [RELEASE_TARGETS=\"macos windows linux\"] [RELEASE_CHECK=0] tools/release.sh VERSION" >&2
    exit 2
}
TARGETS=${RELEASE_TARGETS:-macos windows linux}
for t in $TARGETS; do
    case $t in
    macos | windows | linux) ;;
    *)
        echo "release: RELEASE_TARGETS: no target $t (macos, windows, linux)" >&2
        exit 2
        ;;
    esac
done
want() { case " $TARGETS " in *" $1 "*) return 0 ;; esac; return 1; }
ROOT=$(cd "$(dirname "$0")/.." && pwd)
if [ "${RELEASE_CHECK:-1}" != 0 ]; then
    python3 "$ROOT/tools/release_check.py" "$VERSION" --tagged || {
        echo "release: not ready (RELEASE_CHECK=0 builds packages to try out anyway)" >&2
        exit 1
    }
fi
if { want macos || want windows; } && [ "$(uname -s)" != Darwin ]; then
    echo "release: macOS and Windows are built on a Mac: RELEASE_TARGETS=linux here," >&2
    echo "         or push the tag and let .github/workflows/release.yml build them all" >&2
    exit 2
fi
if want linux && ! docker info > /dev/null 2>&1; then
    echo "release: Linux is built in Docker, which is not running: start it, or leave linux out of" >&2
    echo "         RELEASE_TARGETS and let .github/workflows/release.yml build it" >&2
    exit 2
fi
# SHA-256: shasum (macOS, most Linux), else coreutils' sha256sum
sha256() { if command -v shasum > /dev/null; then shasum -a 256 "$@"; else sha256sum "$@"; fi; }
OUT=$ROOT/build/release
DEPS=$ROOT/build/release-deps
SDL=3.2.24
SDL_SRC_SHA=81cc0fc17e5bf2c1754eeca9af9c47a76789ac5efdd165b3b91cbbe4b90bfb76
URL=https://github.com/libsdl-org/SDL/releases/download/release-$SDL

mkdir -p "$DEPS"
F=SDL3-$SDL.tar.gz
[ -f "$DEPS/$F" ] || curl -sSL -o "$DEPS/$F" "$URL/$F"
echo "$SDL_SRC_SHA  $DEPS/$F" | sha256 -c - > /dev/null || {
    echo "release: $F is not the one expected (SHA-256)" >&2
    rm -f "$DEPS/$F"
    exit 1
}
[ -d "$DEPS/SDL3-$SDL" ] || tar xzf "$DEPS/$F" -C "$DEPS"

# llvm-mingw, for Windows: its bin first on PATH (its clang, windres, strip and objdump)
LLVM_MINGW_TAG=20261020
LLVM_MINGW=llvm-mingw-$LLVM_MINGW_TAG-ucrt-macos-universal
LLVM_MINGW_SHA=e9c13e4ede38e715003ffc674d4d00a1088df8235439d1f0c16188ff0704c17e
if want windows; then
    F=$LLVM_MINGW.tar.xz
    [ -f "$DEPS/$F" ] || curl -sSL -o "$DEPS/$F" \
        "https://github.com/mstorsjo/llvm-mingw/releases/download/$LLVM_MINGW_TAG/$F"
    echo "$LLVM_MINGW_SHA  $DEPS/$F" | sha256 -c - > /dev/null || {
        echo "release: $F is not the one expected (SHA-256)" >&2
        rm -f "$DEPS/$F"
        exit 1
    }
    [ -d "$DEPS/$LLVM_MINGW" ] || tar xJf "$DEPS/$F" -C "$DEPS"
    PATH=$DEPS/$LLVM_MINGW/bin:$PATH
fi

# Linux's commands run in the container, as this user, this folder at the same path
LINUX_IMAGE=opencol-release-linux
linux() {
    docker run --rm --platform linux/amd64 -v "$ROOT:$ROOT" -w "$ROOT" -u "$(id -u):$(id -g)" \
        -e HOME=/tmp "$LINUX_IMAGE" "$@"
}

# SDL3, static, for one target (its source paths -- __FILE__ in its assertions -- relative):
# $1 the install folder's name, then CMake's options for the target; run where $ON says (empty:
# here, linux: in the container)
ON=
sdl3() {
    name=$1
    shift
    [ -f "$DEPS/$name/lib/libSDL3.a" ] && return 0
    $ON cmake -S "$DEPS/SDL3-$SDL" -B "$DEPS/$name-build" -DCMAKE_BUILD_TYPE=Release \
        -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF \
        -DCMAKE_INSTALL_PREFIX="$DEPS/$name" -DCMAKE_INSTALL_LIBDIR=lib \
        -DCMAKE_C_FLAGS="-ffile-prefix-map=$DEPS/=" -DCMAKE_OBJC_FLAGS="-ffile-prefix-map=$DEPS/=" "$@" \
        > "$DEPS/$name-build.log" 2>&1 &&
    $ON cmake --build "$DEPS/$name-build" -j4 >> "$DEPS/$name-build.log" 2>&1 &&
    $ON cmake --install "$DEPS/$name-build" >> "$DEPS/$name-build.log" 2>&1 || {
        tail -20 "$DEPS/$name-build.log" >&2
        exit 1
    }
}
if want macos; then
    sdl3 sdl3-macos -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
fi
if want windows; then
    sdl3 sdl3-llvm-mingw-x86_64 -DCMAKE_TOOLCHAIN_FILE="$ROOT/cmake/mingw-x86_64.cmake"
    sdl3 sdl3-llvm-mingw-i686 -DCMAKE_TOOLCHAIN_FILE="$ROOT/cmake/mingw-i686.cmake"
fi
if want linux; then
    docker build -q --platform linux/amd64 -t "$LINUX_IMAGE" - < "$ROOT/tools/release/linux.Dockerfile" > /dev/null
    ON=linux
    sdl3 sdl3-linux-x64
    ON=
    # each backend built in and loaded when it starts (dlopen), none linked: SDL leaves out the
    # ones whose headers the container lacks, without a word, so the release stops instead
    for d in VIDEO_DRIVER_X11_DYNAMIC VIDEO_DRIVER_WAYLAND_DYNAMIC VIDEO_DRIVER_WAYLAND_DYNAMIC_LIBDECOR \
        VIDEO_DRIVER_KMSDRM_DYNAMIC AUDIO_DRIVER_ALSA_DYNAMIC AUDIO_DRIVER_PULSEAUDIO_DYNAMIC; do
        grep -q "^#define SDL_$d " \
            "$DEPS/sdl3-linux-x64-build/include-config-release/build_config/SDL_build_config.h" || {
            echo "release: the Linux SDL3 has no $d (tools/release/linux.Dockerfile)" >&2
            exit 1
        }
    done
fi

rm -rf "$OUT"
mkdir -p "$OUT"

licenses() {   # $1 the folder
    mkdir -p "$1/licenses"
    cp "$ROOT/LICENSE" "$1/licenses/OpenCol.txt"
    cp "$ROOT/NOTICE.md" "$1/licenses/NOTICE.md"
    cp "$ROOT/third_party/libx86emu/LICENSE" "$1/licenses/libx86emu.txt"
    cp "$ROOT/third_party/ymfm/LICENSE" "$1/licenses/ymfm.txt"
    cp "$ROOT/third_party/lua/LICENSE" "$1/licenses/lua.txt"
    cp "$DEPS/SDL3-$SDL/LICENSE.txt" "$1/licenses/SDL3.txt"
    cp "$ROOT/src/mapedit/LICENSE" "$1/licenses/mapedit.txt"
}

generators() {   # $1 the folder: the bundled map generators (docs/proposals/map-generators.md)
    cp -R "$ROOT/MAPGEN" "$1/MAPGEN"
}

readme() {   # $1 the folder, $2 the program's name, $3 a note for the system
    cat > "$1/README.txt" <<EOF
OpenCol $VERSION -- Sid Meier's Colonization (DOS, version 3.0), rebuilt.

OpenCol plays your own copy of the DOS game: it contains nothing of the game.

To play, start $2. The first time, it asks for the folder of your copy
of the game, the one with VICEROY.EXE (in the GOG version, the COLONIZE folder),
or any folder above it, and remembers it. Started in the game's folder, it plays
that copy without asking.
$3
Your saved games are kept in the saves folder here, your maps in the maps
folder, and the settings (OPENCOL.INI) and the log beside $2: each copy of
OpenCol keeps its own, and may play its own copy of the game. Keep this folder
where you can write to it. OpenCol 0.7 kept its games and maps beside the
program; the first start moves them into saves and maps.
The saved games in the game's folder can still be loaded; the game's folder is
not changed, unless OpenCol itself is in it.
OPENCOL.INI is a text file: each setting is explained in it, and may be changed
while OpenCol is closed.
To choose another copy, delete the "game = " line in OPENCOL.INI, or name it
for one run:
  $2 --game FOLDER [--save FOLDER]

Settings (in the main menu, and in the GAME menu while you play), Display:
  Screen Size  how much of the map you see (320 x 200, the original's, up to
               1280 x 800, or the whole window);
  UI Scale     how big it all is on your screen.
The main menu's Map Editor opens the map editor. --no-sound plays without sound.
F11 or Alt+Enter switches to full screen.

https://github.com/OpenCol/OpenCol
EOF
}

# ---- macOS
if want macos; then
    cmake -S "$ROOT" -B "$ROOT/build/mac-release" -DCMAKE_BUILD_TYPE=Release -DOPENCOL_STATIC_SDL=ON \
        -DOPENCOL_VERSION="$VERSION" \
        -DSDL3_DIR="$DEPS/sdl3-macos/lib/cmake/SDL3" -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" \
        -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 > /dev/null
    cmake --build "$ROOT/build/mac-release" --target opencol -j4 > /dev/null
    P=$OUT/opencol-$VERSION-macos
    mkdir -p "$P"
    cp "$ROOT/build/mac-release/opencol" "$P/"
    strip -x "$P/opencol"
    codesign -s - --force "$P/opencol" 2> /dev/null
    readme "$P" opencol "
macOS asks first: OpenCol is not signed by Apple. Right-click opencol and choose Open,
or run  xattr -dr com.apple.quarantine .  in the folder.
"
    licenses "$P"
    generators "$P"
    (cd "$OUT" && ditto -c -k --norsrc --noextattr --noqtn --keepParent "opencol-$VERSION-macos" "opencol-$VERSION-macos.zip")
fi

# ---- Windows
if want windows; then
    for arch in x86_64:x64 i686:x86; do
        triple=${arch%%:*} name=${arch##*:}
        cmake -S "$ROOT" -B "$ROOT/build/win-clang-$triple" -DCMAKE_BUILD_TYPE=Release -DOPENCOL_STATIC_SDL=ON \
            -DOPENCOL_VERSION="$VERSION" \
            -DCMAKE_TOOLCHAIN_FILE="$ROOT/cmake/mingw-$triple.cmake" \
            -DSDL3_DIR="$DEPS/sdl3-llvm-mingw-$triple/lib/cmake/SDL3" > /dev/null
        cmake --build "$ROOT/build/win-clang-$triple" --target opencol -j4 > /dev/null
        P=$OUT/opencol-$VERSION-windows-$name
        mkdir -p "$P"
        cp "$ROOT/build/win-clang-$triple/opencol.exe" "$P/"
        $triple-w64-mingw32-strip "$P/opencol.exe"
        readme "$P" opencol.exe ""
        licenses "$P"
        generators "$P"
        (cd "$OUT" && zip -qr "opencol-$VERSION-windows-$name.zip" "opencol-$VERSION-windows-$name")
    done
fi

# ---- Linux (in the container)
if want linux; then
    linux cmake -S "$ROOT" -B "$ROOT/build/linux-x64" -DCMAKE_BUILD_TYPE=Release -DOPENCOL_STATIC_SDL=ON \
        -DOPENCOL_VERSION="$VERSION" \
        -DSDL3_DIR="$DEPS/sdl3-linux-x64/lib/cmake/SDL3" > /dev/null
    linux cmake --build "$ROOT/build/linux-x64" --target opencol -j4 > /dev/null
    P=$OUT/opencol-$VERSION-linux-x64
    mkdir -p "$P"
    cp "$ROOT/build/linux-x64/opencol" "$P/"
    linux strip "$P/opencol"
    readme "$P" opencol "
Linux: x86-64, glibc 2.29 or later (Ubuntu 20.04, Debian 11, Fedora 30 and
later), X11 or Wayland. Start it from a terminal (./opencol) or the file manager.
On Linux OpenCol does not ask for the game's folder: put this folder's files into
your game's folder (the one with VICEROY.EXE) and start it there, or start it
with --game FOLDER.
"
    licenses "$P"
    generators "$P"
    # a tar, which keeps the program executable; its files owned by root, not by this machine's user
    linux tar --sort=name --owner=0 --group=0 --numeric-owner -C "$OUT" \
        -czf "$OUT/opencol-$VERSION-linux-x64.tar.gz" "opencol-$VERSION-linux-x64"
fi

# one program, nothing it loads beside it; nothing of this machine in it
if want macos && otool -L "$OUT/opencol-$VERSION-macos/opencol" | grep -q -E '^[[:space:]].*(libSDL|SDL[0-9]*\.framework)'; then
    echo "release: the macOS program still loads SDL from outside" >&2
    exit 1
fi
if want windows; then
    for f in "$OUT"/*/opencol.exe; do
        if x86_64-w64-mingw32-objdump -p "$f" | grep -q -i "DLL Name: SDL"; then
            echo "release: $f still loads an SDL DLL" >&2
            exit 1
        fi
        # clang's alone: GCC leaves its version in what it compiles (and a stale build folder keeps it)
        if strings "$f" | grep -q "GCC: (GNU)"; then
            echo "release: $f has code GCC compiled" >&2
            exit 1
        fi
    done
fi
if want linux; then
    # the C library's parts only, of glibc 2.29 or earlier, as the README says: SDL and the C++
    # runtime inside, the rest SDL loads when it starts
    f=$OUT/opencol-$VERSION-linux-x64/opencol
    glibc=$(linux sh -c "objdump -T '$f' | grep -o 'GLIBC_[0-9.]*' | sort -u -V | tail -1")
    if [ "$(linux sh -c "printf '%s\n' GLIBC_2.29 $glibc | sort -V | tail -1")" != GLIBC_2.29 ]; then
        echo "release: the Linux program needs $glibc, newer than the README's glibc 2.29" >&2
        exit 1
    fi
    # clang's: its version in the program (GCC's is there too, from the C++ library and the C
    # library's start-up files, which GCC compiled)
    if ! linux readelf -p .comment "$f" | grep -q "clang version"; then
        echo "release: $f was not compiled by clang" >&2
        exit 1
    fi
    for lib in $(linux objdump -p "$f" | awk '$1 == "NEEDED" { print $2 }'); do
        case $lib in
        libc.so.6 | libm.so.6 | libdl.so.2 | libpthread.so.0 | librt.so.1 | ld-linux-x86-64.so.2) ;;
        *)
            echo "release: the Linux program needs $lib" >&2
            exit 1
            ;;
        esac
    done
fi
# (llvm-mingw's own libc++abi keeps the paths it was built at, on its project's runner:
# /Users/runner/work/llvm-mingw/..., which on a GitHub Mac runner is under $HOME too; not ours)
for f in "$OUT"/*/opencol "$OUT"/*/opencol.exe; do
    [ -f "$f" ] || continue
    if strings "$f" | grep -v -e /work/llvm-mingw/llvm-mingw/ | grep -q -e "$HOME" -e /private/tmp; then
        echo "release: $f names a local path" >&2
        exit 1
    fi
done
# the packages' SHA-256, printed and in SHA256SUMS.txt (the workflow joins the runners' into one)
(cd "$OUT" && for f in *.zip *.tar.gz; do [ ! -f "$f" ] || sha256 "$f"; done > SHA256SUMS.txt && cat SHA256SUMS.txt)
