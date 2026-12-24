#!/usr/bin/env bash
# Builds dist/hooligans-native-linux-x86_64-<version>.AppImage and its .sha256.
#
# Usage: packaging/build-appimage.sh [options]
#   --build-dir DIR    CMake build directory             (default: build/appimage)
#   --bin-dir DIR      package hooligans-native and hooligans-launcher from DIR instead of building
#   --out DIR          where the image goes              (default: dist)
#   --version V        override the version in the file name
#   --originals DIR    media or extracted game for the content gate, repeatable
#                      (default: .local/extracted and .local/original when they exist)
#   --max-glibc V      fail when a bundled file needs a newer glibc than V
#   --max-cxxabi V     the same for the C++ runtime of the host; 1.3.15 came with GCC 14
#   -- ARGS...         extra CMake configure arguments
#
# The image runs on systems whose glibc and libstdc++ are at least as new as this machine's; the script prints that
# floor. For an image to hand out use packaging/build-in-container.sh. Tools are downloaded once, checked by SHA-256
# and kept in ${XDG_CACHE_HOME:-~/.cache}/hooligans-native-packaging (HGN_TOOLS_CACHE overrides).
set -euo pipefail

root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
build=$root/build/appimage out=$root/dist bin_dir='' originals=() version='' max_glibc='' max_cxxabi='' cmake_args=()
while (($#)); do
    case $1 in
        --build-dir) build=$(realpath -m "${2:?}"); shift 2 ;;
        --bin-dir) bin_dir=$(realpath "${2:?}"); shift 2 ;;
        --out) out=$(realpath -m "${2:?}"); shift 2 ;;
        --version) version=${2:?}; shift 2 ;;
        --originals) originals+=("$(realpath "${2:?}")"); shift 2 ;;
        --max-glibc) max_glibc=${2:?}; shift 2 ;;
        --max-cxxabi) max_cxxabi=${2:?}; shift 2 ;;
        --) shift; cmake_args=("$@"); break ;;
        -h | --help) sed -n '2,/^set /{/^set /d;s/^# \{0,1\}//;p}' "$0"; exit 0 ;;
        *) echo "unknown option: $1 (see --help)" >&2; exit 2 ;;
    esac
done
die() { echo "build-appimage: $*" >&2; exit 1; }
if ((!${#originals[@]})); then
    for place in "$root"/.local/{extracted,original}; do [[ ! -d $place ]] || originals+=("$place"); done
fi

app_id=io.github.sergen213.HooligansNative
if [[ -z $version ]]; then
    version=$(sed -nE 's/^project\(hooligans_native VERSION ([0-9.]+).*/\1/p' "$root/CMakeLists.txt")
    [[ -n $version ]] || die "no project version in CMakeLists.txt"
    # HGN_GIT_DESCRIBE: set by build-in-container.sh, where git cannot see the repository.
    describe=${HGN_GIT_DESCRIBE:-$(git -C "$root" describe --tags --match 'v[0-9]*' --always --dirty 2>/dev/null || echo nogit)}
    [[ $describe == "v$version" ]] || version=$version-dev.${describe##*-g}
fi
name=hooligans-native-linux-x86_64-$version.AppImage

# ---- pinned tools ----------------------------------------------------------------------------------------
cache=${HGN_TOOLS_CACHE:-${XDG_CACHE_HOME:-$HOME/.cache}/hooligans-native-packaging}
fetch() { # url sha256 file -> prints the path
    local file=$cache/$3
    if ! echo "$2  $file" | sha256sum --check --status 2>/dev/null; then
        mkdir -p "$cache"
        curl --fail --silent --show-error --location --proto '=https' --retry 3 -o "$file.part" "$1"
        echo "$2  $file.part" | sha256sum --check --quiet >&2 || { rm -f "$file.part"; die "checksum mismatch: $1"; }
        mv "$file.part" "$file"
    fi
    chmod +x "$file"
    echo "$file"
}
appimagetool=$(fetch https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage \
    ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0 appimagetool-1.9.1)
runtime=$(fetch https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64 \
    2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d type2-runtime-20251108)
# Older patchelf versions corrupt libraries that use DT_RELR, which current Arch packages do.
patchelf=$(fetch https://github.com/NixOS/patchelf/releases/download/0.19.2/patchelf-0.19.2-x86_64.tar.gz \
    2abdc34fbe949c995a1baa4ec310896a085588a45a99cd0d726851bdfac2a4bb patchelf-0.19.2.tar.gz)
export APPIMAGE_EXTRACT_AND_RUN=1 # the tools need no FUSE this way (containers, CI)

# ---- programs --------------------------------------------------------------------------------------------
if [[ -z $bin_dir ]]; then
    cmake -S "$root" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DHGN_BUILD_TESTS=OFF "${cmake_args[@]}"
    cmake --build "$build"
fi
mkdir -p "$build" "$out"
appdir=$build/AppDir
rm -rf "$appdir"
for program in hooligans-native hooligans-launcher; do
    if [[ -n $bin_dir ]]; then file=$bin_dir/$program
    else file=$(find "$build/src" -type f -name "$program" -perm -u+x -print -quit); fi
    [[ -x $file ]] || die "$program was not built"
    [[ $(head -c4 "$file" | tr -d '\0') == $'\x7fELF' ]] || die "$file is not a Linux program"
    install -Dm755 "$file" "$appdir/usr/bin/$program"
    strip --strip-unneeded "$appdir/usr/bin/$program"
done
tar --no-same-owner -xzf "$patchelf" -C "$build" ./bin/patchelf
PATCHELF=$build/bin/patchelf python3 "$root/packaging/bundle_runtime.py" "$appdir"

# ---- desktop files, icon, notices ------------------------------------------------------------------------
install -m755 "$root/packaging/AppRun" "$appdir/AppRun"
install -Dm644 "$root/packaging/hooligans-native.desktop" "$appdir/usr/share/applications/hooligans-native.desktop"
install -Dm644 "$root/packaging/$app_id.metainfo.xml" "$appdir/usr/share/metainfo/$app_id.appdata.xml"
icon=$root/packaging/icon/hooligans-native.svg
install -Dm644 "$icon" "$appdir/usr/share/icons/hicolor/scalable/apps/hooligans-native.svg"
ln -s usr/share/applications/hooligans-native.desktop "$appdir/hooligans-native.desktop"
if command -v rsvg-convert >/dev/null; then # many file managers show only PNG thumbnails
    mkdir -p "$appdir/usr/share/icons/hicolor/256x256/apps"
    rsvg-convert -w 256 -h 256 "$icon" -o "$appdir/usr/share/icons/hicolor/256x256/apps/hooligans-native.png"
    ln -s usr/share/icons/hicolor/256x256/apps/hooligans-native.png "$appdir/hooligans-native.png"
    ln -s hooligans-native.png "$appdir/.DirIcon"
else
    ln -s usr/share/icons/hicolor/scalable/apps/hooligans-native.svg "$appdir/hooligans-native.svg"
    ln -s hooligans-native.svg "$appdir/.DirIcon"
fi
licences=$appdir/usr/share/licenses
install -Dm644 "$root/LICENSE" "$licences/hooligans-native/LICENSE"
install -Dm644 -t "$licences/compiled-in" "$root"/packaging/licences/compiled-in/*.txt
install -Dm644 -t "$licences/appimage-runtime" "$root"/packaging/licences/appimage-runtime/*.txt
install -Dm644 -t "$appdir/usr/share/doc/hooligans-native" "$root"/{THIRD_PARTY_NOTICES,README}.md

# ---- checks ----------------------------------------------------------------------------------------------
if command -v desktop-file-validate >/dev/null; then desktop-file-validate "$root/packaging/hooligans-native.desktop"; fi
if command -v appstreamcli >/dev/null; then appstreamcli validate --no-net "$root/packaging/$app_id.metainfo.xml" >&2; fi
for program in hooligans-native hooligans-launcher; do # the loader must accept the patched files
    if ldd "$appdir/usr/bin/$program" | grep 'not found' >&2; then die "$program has unresolved libraries"; fi
done
mapfile -t elf < <(find "$appdir/usr" -type f \( -path '*/bin/*' -o -name '*.so*' \) ! -name '*.conf')
floor() { objdump -T "${elf[@]}" 2>/dev/null | grep -oE "\($1_[0-9.]+\)" | tr -d '()' | sort -uV | tail -1; }
glibc=$(floor GLIBC) glibcxx=$(floor GLIBCXX) cxxabi=$(floor CXXABI)
isa=$(readelf -nW "${elf[@]}" 2>/dev/null | grep -oE 'x86 ISA needed: .*' | grep -oE 'x86-64-(baseline|v[234])' | sort -u | tail -1 || true)
echo "floor: ${glibc:-none} ${glibcxx:-none} ${cxxabi:-none} cpu ${isa:-unmarked}"
if [[ -n $max_glibc && $(printf '%s\n' "$max_glibc" "${glibc#GLIBC_}" | sort -V | tail -1) != "$max_glibc" ]]; then
    die "needs $glibc, more than the allowed $max_glibc"
fi
if [[ -n $max_cxxabi && $(printf '%s\n' "$max_cxxabi" "${cxxabi#CXXABI_}" | sort -V | tail -1) != "$max_cxxabi" ]]; then
    die "needs $cxxabi, more than the allowed $max_cxxabi"
fi
gate=(python3 "$root/packaging/content_gate.py")
for place in "${originals[@]}"; do gate+=(--originals "$place"); done
"${gate[@]}" "$appdir"

# ---- image -----------------------------------------------------------------------------------------------
work=$build/$name
rm -f "$work" "$out/$name" "$out/$name.sha256"
ARCH=x86_64 VERSION=$version "$appimagetool" --no-appstream --runtime-file "$runtime" "$appdir" "$work" >"$build/appimagetool.log" 2>&1 ||
    { cat "$build/appimagetool.log" >&2; die "appimagetool failed"; }
"${gate[@]}" "$work" # the finished file, not only the directory it was made from
mv "$work" "$out/$name"
(cd "$out" && sha256sum "$name" >"$name.sha256")
echo "$out/$name ($(du -h "$out/$name" | cut -f1))"
