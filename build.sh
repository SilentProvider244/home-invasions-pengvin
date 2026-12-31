#!/bin/bash
# Builds the mod into dist/home-invasions.
set -e
cd "$(dirname "$(readlink -f "$0")")"
RUSTFLAGS="--remap-path-prefix=$HOME=/build" cargo build --release --locked -j4
cp target/release/libhome_invasions.so dist/home-invasions/
! grep -aq "$HOME" dist/home-invasions/libhome_invasions.so
