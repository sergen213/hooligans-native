#!/usr/bin/env bash
# Starts an AppImage in a clean system that has none of the bundled libraries, only what a desktop provides.
#
# Usage: packaging/smoke-test.sh [options] IMAGE.AppImage
#   --engine podman|docker|bwrap   (default: the first one that is installed)
#   --system ubuntu-24.04|leap-15.6   system in the box (default: ubuntu-24.04). openSUSE Leap 15.6 has glibc 2.38, the
#                   oldest that an image from build-in-container.sh supports
#   --media PATH    your disc image (.cue, .iso), archive or game folder. The test then imports it, verifies the
#                   installation, starts the first mission without a display and saves it. Then it starts the image
#                   again and loads that save, without a new import. See scripts/tests/{save,load}-mission.txt
#   --not-playable  the program on that medium must not run (EU disc, RIP version): its data must be imported, the message
#                   must say so, and the game must refuse to start
#   --upgrade-from OLD.AppImage   import, first mission and save happen with OLD, all later steps with IMAGE
#   --campaign      also win the first missions with the image's program, step for step as recorded (scripts/tests/campaign.sh)
#   --out DIR       where pictures and logs go  (default: build/smoke-test)
#
# Always checked: both programs find their libraries, --version works, and the launcher keeps running on Qt's offscreen
# platform. No window opens and no sound plays.
# bwrap needs one earlier run of build-in-container.sh and keeps the base systems in the same cache. All need network access for the desktop libraries.
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
engine='' media='' playable=1 old='' campaign=0 system=ubuntu-24.04 out=$root/build/smoke-test image=''
while (($#)); do
    case $1 in
        --engine) engine=${2:?}; shift 2 ;;
        --system) system=${2:?}; shift 2 ;;
        --media) media=$(realpath "${2:?}"); shift 2 ;;
        --not-playable) playable=0; shift ;;
        --campaign) campaign=1; shift ;;
        --upgrade-from) old=$(realpath "${2:?}"); shift 2 ;;
        --out) out=$(realpath -m "${2:?}"); shift 2 ;;
        -h | --help) sed -n '2,/^set /{/^set /d;s/^# \{0,1\}//;p}' "$0"; exit 0 ;;
        -*) echo "unknown option: $1 (see --help)" >&2; exit 2 ;;
        *) image=$(realpath "$1"); shift ;;
    esac
done
case $system in # the box must have exactly this glibc, or the test would prove something else
    ubuntu-24.04) glibc=2.39 container=ubuntu:24.04 base=ubuntu-base-24.04.5-base-amd64.tar.gz
        url=https://cdimage.ubuntu.com/ubuntu-base/releases/24.04/release/$base
        sum=e77b6f10c2590cef872b33ee9f635a0e3fd1f57fb074c0e52b5c7f56147a0c86 ;;
    leap-15.6) glibc=2.38 container=registry.opensuse.org/opensuse/leap:15.6
        base=opensuse-leap-image.x86_64-15.6.0-lxc-Build19.146.tar.xz
        url=https://download.opensuse.org/distribution/leap/15.6/appliances/$base
        sum=90e5eaa92ceb86a1f62f06f7400ca5ddd35c12c7768c0bdf72dc9a2d391df084 ;;
    *) echo "smoke-test: --system is ubuntu-24.04 or leap-15.6" >&2; exit 2 ;;
esac
[[ -x $image ]] || { echo "smoke-test: no executable image '$image' (see --help)" >&2; exit 1; }
[[ -z $old || -x $old ]] || { echo "smoke-test: no executable image '$old'" >&2; exit 1; }
[[ -n $media || ( -z $old && $playable$campaign = 10 ) ]] ||
    { echo "smoke-test: --not-playable, --upgrade-from and --campaign need --media" >&2; exit 2; }
[[ $playable$campaign != 01 ]] || { echo "smoke-test: --campaign needs a playable game" >&2; exit 2; }
[[ -z $media || -e $media ]] || { echo "smoke-test: $media does not exist" >&2; exit 1; }
if [[ -z $engine ]]; then
    for engine in podman docker bwrap none; do command -v "$engine" >/dev/null && break; done
fi
rm -rf "$out"
mkdir -p "$out"
cp "$root"/scripts/tests/{save,load}-mission.txt "$out"
if ((campaign)); then # campaign.sh finds its scripts by their place in the source tree
    mkdir -p "$out/source/scripts/tests" "$out/source/tests/saves"
    cp "$root/scripts/tests/campaign.sh" "$out/source/scripts/tests"
    cp -R "$root/tests/saves/scripts" "$out/source/tests/saves"
fi

mounts=("$image:/image.AppImage")
[[ -z $old ]] || mounts+=("$old:/old.AppImage")
in_box=''
if [[ -n $media ]]; then
    in_box=/media/original/$(basename "$media")
    case ${media,,} in
        *.cue | *.iso) mounts+=("$(dirname "$media"):/media/original") ;; # these need the files beside them
        *) mounts+=("$media:$in_box") ;;
    esac
fi

# shellcheck disable=SC2016
inside='
set -eu
media=${1-} playable=$2 glibc=$3
first=/image.AppImage
[ ! -s /old.AppImage ] || first=/old.AppImage
fail() { echo "FAIL $*"; exit 1; }
. /etc/os-release
common="libstdc++6 libxcb1 libwayland-client0 libwayland-cursor0 libwayland-egl1 libfontconfig1 libfreetype6 libdbus-1-3"
if [ "$ID" = ubuntu ]; then
    export DEBIAN_FRONTEND=noninteractive
    apt-get update -qq && apt-get install -y -qq --no-install-recommends $common libgl1 libegl1 libopengl0 \
        libx11-6 libx11-xcb1 fonts-dejavu-core
else
    zypper --non-interactive --gpg-auto-import-keys install --no-recommends $common libglvnd libX11-6 libX11-xcb1 dejavu-fonts
fi >/out/packages.log 2>&1 || { tail -5 /out/packages.log; fail "the desktop libraries could not be installed"; }
unset LD_PRELOAD
export HOME="/tmp/home of a user" QT_QPA_PLATFORM=offscreen SDL_AUDIODRIVER=dummy LANG=C.UTF-8 APPIMAGE_EXTRACT_AND_RUN=1
mkdir -p "$HOME" && cd /tmp
echo "$PRETTY_NAME, $(getconf GNU_LIBC_VERSION)"
[ "$(getconf GNU_LIBC_VERSION)" = "glibc $glibc" ] || fail "expected glibc $glibc"
for tool in wine wine64 unshield 7z unrar innoextract bchunk; do ! command -v $tool || fail "$tool is not expected here"; done
/image.AppImage --appimage-extract >/dev/null
bin=/tmp/squashfs-root/usr/bin
for program in $bin/* /tmp/squashfs-root/usr/lib/qt6/plugins/*/*.so; do
    case $program in *.conf) continue ;; esac
    if ldd "$program" | grep "not found"; then fail "$program"; fi
done
echo "PASS all libraries resolve"
/image.AppImage --version
echo "PASS --version"
status=0
timeout 8 /tmp/squashfs-root/AppRun >/out/launcher.log 2>&1 || status=$?
[ $status = 124 ] || { cat /out/launcher.log; fail "the launcher ended with status $status"; }
echo "PASS launcher keeps running (offscreen)"
if [ -z "$media" ]; then echo "SKIPPED import and game: no --media"; exit 0; fi

data="$HOME/.local/share/hooligans-native"
status=0
$first --import-media "$media" >/out/import.log 2>&1 || status=$?
if [ "$playable" = 0 ]; then
    [ $status = 8 ] || { tail -20 /out/import.log; fail "import, exit status $status instead of 8 (cannot be run)"; }
    grep -E "is copy-protected and cannot be run|was not taken over" /out/import.log || fail "the import does not say why the game cannot run"
    files=$(find "$data/installations" -type f | wc -l)
    [ "$files" -gt 100 ] || fail "only $files files were imported"
    echo "PASS the data was imported ($files files) and the message is clear"
    ! find "$data/installations" -type f -exec sha256sum {} + | grep "^0c90bd036ae9" || fail "a modified program was taken over"
    [ -z "$(find "$data/installations" -iname "inject.exe")" ] || fail "inject.exe was taken over"
    /image.AppImage --list-installations >/out/list.log 2>&1 && grep -q "cannot be run" /out/list.log || fail "the list does not mark the installation"
    echo "PASS it is listed as not playable, without foreign programs"
    folder=$(sed -n "s/^  directory: //p" /out/list.log | head -1)
    refuse() { # name, arguments
        name=$1; shift
        status=0
        timeout 60 /image.AppImage --skip-launcher --headless "$@" >"/out/$name.log" 2>&1 || status=$?
        [ $status = 1 ] || { tail -5 "/out/$name.log"; fail "$name: status $status instead of 1"; }
        ! grep -q "loaded hooligans" "/out/$name.log" || fail "$name: the program was loaded"
        tail -2 "/out/$name.log"
    }
    refuse start-named --game-dir "$folder"
    refuse start
    echo "PASS the game refuses to start"
    exit 0
fi
[ $status = 0 ] || { tail -20 /out/import.log; fail "import, exit status $status"; }
echo "PASS import"
again() { # every call is a new process, as after a restart
    $1 --list-installations >/out/list.log 2>&1 || { cat /out/list.log; fail "--list-installations"; }
    $1 --verify-installation >/out/verify.log 2>&1 || { tail -20 /out/verify.log; fail "--verify-installation"; }
    $1 --validate-assets >/out/validate.log 2>&1 || { tail -20 /out/validate.log; fail "--validate-assets"; }
}
again $first
echo "PASS the installation is listed and verified"
play() {
    status=0
    timeout 300 "$3" --skip-launcher --headless --script "/out/$2-mission.txt" --output "$1" >"$1.log" 2>&1 || status=$?
    [ $status = 0 ] || { tail -20 "$1.log"; fail "the game ended with status $status"; }
    small=$(find "$1" -name "*.png" -size -20k)
    [ -z "$small" ] || fail "empty pictures: $small"
}
mkdir -p /out/first /out/second
play /out/first save $first
[ -n "$(find "$data/saves/save" -iname "*.x13" 2>/dev/null)" ] || fail "the mission was not saved"
echo "PASS the first mission runs and is saved"
state() { find "$data/installations" -type f -printf "%p %s %T@\n" | sort | sha256sum; }
saves() { (cd "$data/saves" && find save Profiles -type f -exec sha256sum {} + | sort -k2); }
before=$(state)
saves >/out/saves-before.txt
again /image.AppImage
if [ $first != /image.AppImage ]; then # the new launcher on the data of the old one
    status=0
    timeout 8 /image.AppImage >/out/launcher-upgraded.log 2>&1 || status=$?
    [ $status = 124 ] || { cat /out/launcher-upgraded.log; fail "the launcher ended with status $status"; }
fi
play /out/second load /image.AppImage
saves >/out/saves-after.txt
cmp /out/saves-before.txt /out/saves-after.txt || fail "the second run changed saves"
[ "$(state)" = "$before" ] || fail "the installation was changed or imported again"
grep -q "game ended with code 0" /out/second.log || fail "the second run did not end normally"
[ $first = /image.AppImage ] || echo "PASS upgrade: the new image used the data of the old one"
echo "PASS a second start loads the save, changes no save and needs no import; compare first/mission.png and second/loaded.png"
[ -d /out/source ] || exit 0
folder=$(sed -n "s/^  directory: //p" /out/list.log | head -1)
bash /out/source/scripts/tests/campaign.sh $bin/hooligans-native "$folder" /out/campaign || fail "the campaign did not end as recorded"
[ "$(state)" = "$before" ] || fail "the campaign changed the installation"
echo "PASS the missions are won exactly as recorded"
'
case $engine in
podman | docker)
    volumes=(-v "$out:/out")
    for mount in "${mounts[@]}"; do volumes+=(-v "$mount:ro"); done
    "$engine" run --rm --security-opt label=disable "${volumes[@]}" "$container" bash -c "$inside" smoke-test "$in_box" $playable $glibc ;;
bwrap)
    base=${HGN_TOOLS_CACHE:-${XDG_CACHE_HOME:-$HOME/.cache}/hooligans-native-packaging}/$base
    preload=$root/build/container/noble/usr/lib/nochown.so
    [[ -f $preload ]] || { echo "smoke-test: run build-in-container.sh --engine bwrap first" >&2; exit 1; }
    echo "$sum  $base" | sha256sum --check --status 2>/dev/null ||
        curl --fail --silent --show-error --location --proto '=https' --retry 3 -o "$base" "$url"
    echo "$sum  $base" | sha256sum --check --quiet
    clean=$(mktemp -d "$root/build/container/smoke.XXXXXX")
    trap 'chmod -R u+w "$clean"; rm -rf "$clean"' EXIT # openSUSE has read-only directories
    tar -xf "$base" -C "$clean" --no-same-owner
    cp "$preload" "$clean/usr/lib/nochown.so"
    [[ ! -d $clean/etc/apt ]] || echo 'APT::Sandbox::User "root";' >"$clean/etc/apt/apt.conf.d/99single-user"
    mkdir -p "$clean/media/original" "$clean/out"
    touch "$clean/image.AppImage" "$clean/old.AppImage"
    volumes=(--bind "$out" /out)
    for mount in "${mounts[@]}"; do volumes+=(--ro-bind "${mount%:/*}" "/${mount##*:/}"); done
    bwrap --unshare-user --unshare-pid --uid 0 --gid 0 --bind "$clean" / --proc /proc --dev /dev --tmpfs /tmp "${volumes[@]}" \
        --clearenv --setenv PATH /usr/sbin:/usr/bin:/sbin:/bin --setenv LD_PRELOAD /usr/lib/nochown.so \
        --ro-bind /etc/resolv.conf /etc/resolv.conf bash -c "$inside" smoke-test "$in_box" $playable $glibc ;;
*) echo "smoke-test: install podman, docker or bubblewrap" >&2; exit 1 ;;
esac
