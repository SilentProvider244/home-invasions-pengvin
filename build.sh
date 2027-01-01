#!/bin/bash
# Builds the mod into dist/home-invasions.
#
# The C++ library goes into the mod, so it has to be one for every processor. That of some systems is not: CachyOS has it with AVX-512, and the mod
# then stops with an illegal instruction where the processor has none. There, set STDCXX_DIR to a folder with the libstdc++.a of Arch's own gcc package.
set -e
cd "$(dirname "$(readlink -f "$0")")"
unset CFLAGS CXXFLAGS CPPFLAGS
RUSTFLAGS="--remap-path-prefix=$HOME=/build" cargo build --release --locked -j4
made=target/release/libhome_invasions.so
! grep -aq "$HOME" $made
if objdump -d --no-show-raw-insn $made | grep -qE '%zmm|%k[0-7]|%[xy]mm(1[6-9]|2[0-9]|3[01])'; then
    echo "AVX-512 in $made: set STDCXX_DIR, see above" >&2
    exit 1
fi
cp $made dist/home-invasions/
cp -r scripts dist/home-invasions/
