#!/bin/sh
# Run from the repository root. Build for the host architecture.
set -eu
export CARGO_TARGET_DIR="$PWD/target"
cargo build --release --locked
dist="$PWD/target/dist/Linux"
mkdir -p "$dist"
install -m 755 target/release/YozakuraPC "$dist/"
install -m 644 CREDITS.txt README.txt "$dist/"
tar -C target/dist -czf "target/YozakuraPC-Linux-$(uname -m).tar.gz" Linux
