#!/usr/bin/env bash
# mic-test (PS2 homebrew): builds the IOP driver, the EE program and out/Mic Test.iso. Run in WSL.
#   MICTEST_VERSION=00.01 homebrew/mic-test/build.sh
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
export PS2DEV="${PS2DEV:-$HOME/ps2dev}" PS2SDK="${PS2SDK:-$HOME/ps2dev/ps2sdk}"
export PATH="$PS2DEV/bin:$PS2DEV/ee/bin:$PS2DEV/iop/bin:$PS2SDK/bin:$PATH"
V="${MICTEST_VERSION:-00.00}"
make -s -C "$HERE/iop" clean all 2>&1 | grep -iE "error|undefined" || true
make -s -C "$HERE/ee" clean
make -s -C "$HERE/ee" MICTEST_VERSION="$V" 2>&1 | grep -iE "error|undefined" || true
mips64r5900el-ps2-elf-strip -o "$HERE/ee/mictest-stripped.elf" "$HERE/ee/mictest.elf"
mkdir -p "$HERE/out"
"$PS2DEV/isovenv/bin/python" "$HERE/make-iso.py" "$HERE/ee/mictest-stripped.elf" "$HERE/out/Mic Test.iso"
ls -la "$HERE/out/Mic Test.iso"
