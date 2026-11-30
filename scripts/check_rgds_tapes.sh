#!/usr/bin/env bash
# The ARM64 build against the desktop build: every play tape, compiled mode,
# same frame and WRAM hashes at one frame. The ARM64 host runs under qemu-user.
#
# usage: scripts/check_rgds_tapes.sh [-f FRAME] [-j JOBS] [-d TAPEDIR] [-r ROM]
# Needs build/tlk_headless (./build.sh) and build-rgds/game/tlk_headless
# (scripts/build_rgds.sh game). Prints one line per tape; exit 0 iff all MATCH.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
if [ "${1:-}" = --one ]; then   # internal: --one TAPE
    t=$2; n=$(basename "$t" .tape)
    inp=--input; case $t in *.polled.tape|*.read.tape) inp=--input-polled ;; esac
    hashes() { awk -F= '/^frame_sha256=/{f=substr($2,1,16)} /^wram_sha256=/{w=substr($2,1,16)} /^result=/{r=$2}
                        END{print (f?f:"none"), (w?w:"none"), r}'; }
    x=$("$ROOT/build/tlk_headless" --rom "$ROM" --frames "$FRAME" $inp "$t" 2>&1 | hashes)
    a=$(qemu-aarch64 -L /usr/aarch64-linux-gnu "$ROOT/build-rgds/game/tlk_headless" --rom "$ROM" --frames "$FRAME" $inp "$t" 2>&1 | hashes)
    res=MATCH; { [ "$x" = "$a" ] && [ "${x%% *}" != none ]; } || res=MISMATCH
    printf '%-18s %-8s x86_64 %s | arm64 %s\n' "$n" "$res" "$x" "$a"
    exit 0
fi
FRAME=5000; JOBS=$(nproc); DIR="$ROOT/build/playtapes"; ROM="$ROOT/roms/Lion King, The (USA).sfc"
while getopts "f:j:d:r:" opt; do
    case $opt in f) FRAME=$OPTARG ;; j) JOBS=$OPTARG ;; d) DIR=$OPTARG ;; r) ROM=$OPTARG ;;
        *) sed -n '2,8p' "$0"; exit 2 ;; esac
done
export ROM FRAME
out=$(printf '%s\n' "$DIR"/*.tape | xargs -d '\n' -P "$JOBS" -n 1 "$0" --one | sort)
printf '%s\n' "$out"
ok=$(printf '%s\n' "$out" | grep -c ' MATCH ' || true); bad=$(printf '%s\n' "$out" | grep -c MISMATCH || true)
echo "arm64 vs x86_64 @f$FRAME: $ok MATCH, $bad MISMATCH"
[ "$bad" = 0 ] && [ "$ok" != 0 ]
