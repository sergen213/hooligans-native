#!/usr/bin/env bash
# Builds the two libraries that the distribution compiles with far more than we use:
#   FFmpeg      LGPL parts only: AVI files with Indeo 5, uncompressed video or 16-bit PCM. Three small libraries, no others.
#   libarchive  ZIP, 7z, RAR and ISO 9660 with zlib, bzip2, xz and zstd; no libxml2 (and so no ICU), ACLs or encryption.
#
# Usage: build-libraries.sh PREFIX LICENCE_DIR [DOWNLOAD_DIR]
#
# LICENCE_DIR receives <name>/package.json and the licence texts for bundle_runtime.py. The versions and hashes are
# also in ../sources.json, from which the source archive of a release is made; test_scripts.py compares them.
set -euo pipefail
(($# >= 2)) || { sed -n '2,/^set /{/^set /d;s/^# \{0,1\}//;p}' "$0" >&2; exit 2; }
mkdir -p "$1" "$2"
prefix=$(realpath "$1") licences=$(realpath "$2")
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
downloads=$(realpath -m "${3:-$work}")
mkdir -p "$downloads"
cd "$work"

unpack() { # url sha256 directory
    local file=$downloads/${1##*/}
    echo "$2  $file" | sha256sum --check --status 2>/dev/null ||
        curl --fail --silent --show-error --location --proto '=https' --retry 3 -o "$file" "$1"
    echo "$2  $file" | sha256sum --check --quiet
    mkdir "$3"
    tar -xJf "$file" -C "$3" --strip-components=1 --no-same-owner
}
licence() { # name version licence files...
    mkdir -p "$licences/$1"
    printf '{"name": "%s", "version": "%s", "licence": "%s"}\n' "$1" "$2" "$3" >"$licences/$1/package.json"
    cp "${@:4}" "$licences/$1/"
}

unpack https://ffmpeg.org/releases/ffmpeg-8.1.4.tar.xz \
    8155bdaf6640bfcec206d543a152832d1737a225eb64edf7d9e4f912f0f04bac ffmpeg
ffmpeg_options=(--disable-everything --disable-autodetect --disable-programs --disable-doc --disable-network
    --disable-avdevice --disable-avfilter --disable-swscale --disable-swresample --disable-x86asm --disable-debug
    --enable-shared --disable-static --enable-pic --enable-demuxer=avi --enable-protocol=file
    '--enable-decoder=indeo5,pcm_s16le,rawvideo')
(
    cd ffmpeg
    ./configure --prefix="$prefix" --cc="${CC:-cc}" "${ffmpeg_options[@]}" >configure.log 2>&1 ||
        { tail -20 configure.log ffbuild/config.log >&2; exit 1; }
    grep -q '^License: LGPL version 2.1 or later' configure.log
    make -j"$(nproc)" >make.log 2>&1 || { tail -30 make.log >&2; exit 1; }
    make install >/dev/null
)
printf 'Configured with:\n%s\n' "${ffmpeg_options[*]}" >configuration.txt
licence ffmpeg 8.1.4 LGPL-2.1-or-later ffmpeg/COPYING.LGPLv2.1 ffmpeg/LICENSE.md configuration.txt

unpack https://github.com/libarchive/libarchive/releases/download/v3.8.12/libarchive-3.8.12.tar.xz \
    eee4c0cd98fd69ca77fa1d8aaca8fc5ecbb93551f3f577ab4fa81cee86faa950 libarchive
off=()
for part in OPENSSL MBEDTLS NETTLE LIBB2 LZ4 LZO LIBXML2 EXPAT WIN32_XMLLITE PCREPOSIX PCRE2POSIX ACL XATTR TAR CPIO CAT UNZIP TEST; do
    off+=("-DENABLE_$part=OFF")
done
cmake -S libarchive -B libarchive/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$prefix" \
    -DCMAKE_INSTALL_LIBDIR=lib -DENABLE_WERROR=OFF -DENABLE_ZLIB=ON -DENABLE_BZip2=ON -DENABLE_LZMA=ON -DENABLE_ZSTD=ON \
    "${off[@]}" >/dev/null 2>libarchive.log || { cat libarchive.log >&2; exit 1; }
cmake --build libarchive/build >libarchive.log 2>&1 || { tail -30 libarchive.log >&2; exit 1; }
cmake --install libarchive/build >/dev/null
licence libarchive 3.8.12 BSD-2-Clause libarchive/COPYING
