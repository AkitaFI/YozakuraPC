#!/bin/bash
# Run from the repository root on macOS with Xcode tools and rustup.
set -euo pipefail
export MACOSX_DEPLOYMENT_TARGET=11.0
export CARGO_TARGET_DIR="$PWD/target"
for target in aarch64-apple-darwin x86_64-apple-darwin; do
    rustup target add "$target"
    cargo build --locked --release --target "$target"
done
dist="$PWD/target/dist/macOS"
app="$dist/YozakuraPC.app"
iconset="$PWD/target/YozakuraPC.iconset"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources" "$iconset"
cp README.txt CREDITS.txt "$dist/"
lipo -create target/{aarch64,x86_64}-apple-darwin/release/YozakuraPC -output "$app/Contents/MacOS/YozakuraPC"
lipo "$app/Contents/MacOS/YozakuraPC" -verify_arch x86_64 arm64
for n in 16 32 128 256 512; do
    sips -z "$n" "$n" assets/emblem.png --out "$iconset/icon_${n}x${n}.png" >/dev/null
    sips -z "$((2*n))" "$((2*n))" assets/emblem.png --out "$iconset/icon_${n}x${n}@2x.png" >/dev/null
done
iconutil -c icns "$iconset" -o "$app/Contents/Resources/YozakuraPC.icns"
version=$(awk -F'"' '/^version = / {print $2; exit}' Cargo.toml)
cat > "$app/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleIdentifier</key><string>io.github.akitafi.yozakurapc</string>
<key>CFBundleName</key><string>YozakuraPC</string>
<key>CFBundleExecutable</key><string>YozakuraPC</string>
<key>CFBundleDisplayName</key><string>Mission: Yozakura Family</string>
<key>CFBundleIconFile</key><string>YozakuraPC</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>$version</string>
<key>CFBundleVersion</key><string>$version</string>
<key>LSMinimumSystemVersion</key><string>$MACOSX_DEPLOYMENT_TARGET</string>
<key>NSHighResolutionCapable</key><true/>
</dict></plist>
PLIST
plutil -lint "$app/Contents/Info.plist"
codesign --force --sign - "$app"
codesign --verify --strict --verbose "$app"
ditto -c -k --keepParent "$dist" target/YozakuraPC-macOS-Universal.zip
