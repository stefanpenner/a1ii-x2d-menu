#!/usr/bin/env bash
set -euo pipefail

# Build and package VoidSony.app for macOS with embedded Sparkle 2, .zip, and .dmg.
#
# Usage:
#   scripts/bundle-macos.sh [OPTIONS]
#
# Options:
#   --fetch-sparkle             Download & embed Sparkle 2 framework (cached in .cache/sparkle/)
#   --sparkle <path>            Embed an existing local Sparkle.framework
#   --sparkle-version <ver>     Sparkle release version (default: 2.7.0)
#   --version <semver>          CFBundleShortVersionString (default: app/Cargo.toml version)
#   --build-number <int>        CFBundleVersion (default: git commit count, or 1)
#   --feed-url <https://...>    Sparkle SUFeedURL (default: GitHub latest release appcast.xml)
#   --ed-key <base64>           Sparkle SUPublicEDKey (or env SPARKLE_PUBLIC_ED_KEY)
#   --sign <identity>           codesign identity (default: auto-detected Developer ID, else "-" ad-hoc)
#   --notarize <profile>        Notarize & staple .app and .dmg via xcrun notarytool keychain profile
#   --target <triple>           Rust target triple (default: host target)
#   --zip                       Also create dist/VoidSony-<version>-macos-<arch>.zip (for Sparkle updates)
#   --dmg                       Also create dist/VoidSony-<version>-macos-<arch>.dmg (drag-to-Applications)
#   -h, --help                  Show this help

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
APP_NAME="VoidSony.app"
DIST_DIR="$ROOT_DIR/dist"
APP_DIR="$DIST_DIR/$APP_NAME"
BIN_PATH="$APP_DIR/Contents/MacOS/voidsony-app"

DEFAULT_VERSION="$(sed -n 's/^version = "\([^"]*\)"/\1/p' "$ROOT_DIR/app/Cargo.toml" | head -n1)"
APP_VERSION="${APP_VERSION:-${DEFAULT_VERSION:-0.1.0}}"
DEFAULT_BUILD_NUMBER="$(git -C "$ROOT_DIR" rev-list --count HEAD 2>/dev/null || echo 1)"
BUILD_NUMBER="${BUILD_NUMBER:-${DEFAULT_BUILD_NUMBER:-1}}"
SPARKLE_VERSION="${SPARKLE_VERSION:-2.7.0}"
FETCH_SPARKLE=0
SPARKLE_FRAMEWORK="${SPARKLE_FRAMEWORK:-}"
FEED_URL="${SPARKLE_FEED_URL:-https://github.com/stefanpenner/void-sony/releases/latest/download/appcast.xml}"
ED_KEY="${SPARKLE_PUBLIC_ED_KEY:-}"
SIGN_IDENTITY="${CODESIGN_IDENTITY:-}"
NOTARY_PROFILE="${NOTARY_PROFILE:-}"
RUST_TARGET=""
MAKE_ZIP=0
MAKE_DMG=0

while [[ $# -gt 0 ]]; do
    case "$1" in
        --fetch-sparkle) FETCH_SPARKLE=1; shift ;;
        --sparkle) SPARKLE_FRAMEWORK="$2"; shift 2 ;;
        --sparkle-version) SPARKLE_VERSION="$2"; shift 2 ;;
        --version) APP_VERSION="$2"; shift 2 ;;
        --build-number) BUILD_NUMBER="$2"; shift 2 ;;
        --feed-url) FEED_URL="$2"; shift 2 ;;
        --ed-key) ED_KEY="$2"; shift 2 ;;
        --sign) SIGN_IDENTITY="$2"; shift 2 ;;
        --notarize) NOTARY_PROFILE="$2"; shift 2 ;;
        --target) RUST_TARGET="$2"; shift 2 ;;
        --zip) MAKE_ZIP=1; shift ;;
        --dmg) MAKE_DMG=1; shift ;;
        -h|--help)
            sed -n '4,22p' "$0" | sed 's/^# \{0,1\}//'
            exit 0
            ;;
        *)
            echo "error: unknown option '$1'" >&2
            exit 2
            ;;
    esac
done

if [[ -z "$SIGN_IDENTITY" ]]; then
    SIGN_IDENTITY="$(security find-identity -v -p codesigning 2>/dev/null \
        | sed -n 's/.*"\(Developer ID Application: [^"]*\)".*/\1/p' \
        | head -n1 || true)"
    if [[ -z "$SIGN_IDENTITY" ]]; then
        SIGN_IDENTITY="-"
    fi
fi

if [[ "$FETCH_SPARKLE" -eq 1 && -z "$SPARKLE_FRAMEWORK" ]]; then
    SPARKLE_CACHE="$ROOT_DIR/.cache/sparkle/Sparkle-$SPARKLE_VERSION"
    if [[ ! -d "$SPARKLE_CACHE/Sparkle.framework" ]]; then
        echo "Fetching Sparkle $SPARKLE_VERSION into $SPARKLE_CACHE..."
        mkdir -p "$SPARKLE_CACHE"
        SPARKLE_TAR="$SPARKLE_CACHE/Sparkle-$SPARKLE_VERSION.tar.xz"
        curl -fL "https://github.com/sparkle-project/Sparkle/releases/download/${SPARKLE_VERSION}/Sparkle-${SPARKLE_VERSION}.tar.xz" \
            -o "$SPARKLE_TAR"
        tar -xJf "$SPARKLE_TAR" -C "$SPARKLE_CACHE"
        rm -f "$SPARKLE_TAR"
    fi
    SPARKLE_FRAMEWORK="$SPARKLE_CACHE/Sparkle.framework"
fi

if [[ -n "$SPARKLE_FRAMEWORK" && ! -d "$SPARKLE_FRAMEWORK" ]]; then
    echo "error: Sparkle.framework not found at $SPARKLE_FRAMEWORK" >&2
    exit 1
fi

if [[ "$(uname -s)" == "Darwin" && -x /usr/bin/clang ]]; then
    export CC="${CC:-/usr/bin/clang}"
    export CXX="${CXX:-/usr/bin/clang++}"
    export SDKROOT="${SDKROOT:-$(xcrun --show-sdk-path 2>/dev/null || true)}"
fi

echo "Building VoidSony release binary..."
CARGO_ARGS=(build --release -p voidsony-app --manifest-path "$ROOT_DIR/Cargo.toml")
if [[ -n "$RUST_TARGET" ]]; then
    CARGO_ARGS+=(--target "$RUST_TARGET")
fi
MACOSX_DEPLOYMENT_TARGET="${MACOSX_DEPLOYMENT_TARGET:-12.0}" cargo "${CARGO_ARGS[@]}"

TARGET_DIR="$(cargo metadata --manifest-path "$ROOT_DIR/Cargo.toml" --format-version 1 --no-deps | sed -n 's/.*"target_directory":"\([^"]*\)".*/\1/p')"
if [[ -n "$RUST_TARGET" ]]; then
    BUILT_BIN="$TARGET_DIR/$RUST_TARGET/release/voidsony-app"
    ARCH_LABEL="${RUST_TARGET%%-*}"
else
    BUILT_BIN="$TARGET_DIR/release/voidsony-app"
    ARCH_LABEL="$(uname -m)"
fi

rm -rf "$APP_DIR"
mkdir -p "$APP_DIR/Contents/MacOS" "$APP_DIR/Contents/Resources"
cp "$BUILT_BIN" "$BIN_PATH"
chmod +x "$BIN_PATH"

if [[ -n "$SPARKLE_FRAMEWORK" ]]; then
    echo "Embedding Sparkle.framework..."
    mkdir -p "$APP_DIR/Contents/Frameworks"
    cp -R "$SPARKLE_FRAMEWORK" "$APP_DIR/Contents/Frameworks/Sparkle.framework"
    if ! otool -l "$BIN_PATH" | grep -q "@executable_path/../Frameworks"; then
        install_name_tool -add_rpath "@executable_path/../Frameworks" "$BIN_PATH"
    fi
fi

if [[ -f "$ROOT_DIR/assets/AppIcon.icns" ]]; then
    cp "$ROOT_DIR/assets/AppIcon.icns" "$APP_DIR/Contents/Resources/AppIcon.icns"
fi

printf 'APPL????' > "$APP_DIR/Contents/PkgInfo"

if [[ -n "$ED_KEY" ]]; then
    SPARKLE_PLIST_BLOCK=$(cat <<PLIST
    <key>SUFeedURL</key>
    <string>${FEED_URL}</string>
    <key>SUPublicEDKey</key>
    <string>${ED_KEY}</string>
    <key>SUEnableAutomaticChecks</key>
    <true/>
    <key>SUScheduledCheckInterval</key>
    <integer>86400</integer>
PLIST
)
else
    SPARKLE_PLIST_BLOCK=$(cat <<PLIST
    <key>SUFeedURL</key>
    <string>${FEED_URL}</string>
    <key>SUPublicEDKey</key>
    <string>VOIDSONY_SPARKLE_PUBLIC_ED_KEY_PLACEHOLDER</string>
    <key>SUEnableAutomaticChecks</key>
    <false/>
    <key>SUScheduledCheckInterval</key>
    <integer>86400</integer>
PLIST
)
fi

cat > "$APP_DIR/Contents/Info.plist" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleDevelopmentRegion</key>
    <string>en</string>
    <key>CFBundleDisplayName</key>
    <string>VoidSony</string>
    <key>CFBundleExecutable</key>
    <string>voidsony-app</string>
    <key>CFBundleIconFile</key>
    <string>AppIcon</string>
    <key>CFBundleIdentifier</key>
    <string>com.stefanpenner.voidsony</string>
    <key>CFBundleInfoDictionaryVersion</key>
    <string>6.0</string>
    <key>CFBundleName</key>
    <string>VoidSony</string>
    <key>CFBundlePackageType</key>
    <string>APPL</string>
    <key>CFBundleShortVersionString</key>
    <string>${APP_VERSION}</string>
    <key>CFBundleVersion</key>
    <string>${BUILD_NUMBER}</string>
    <key>LSApplicationCategoryType</key>
    <string>public.app-category.photography</string>
    <key>LSMinimumSystemVersion</key>
    <string>12.0</string>
    <key>NSHighResolutionCapable</key>
    <true/>
    <key>NSRequiresAquaSystemAppearance</key>
    <false/>
    <key>NSCameraUsageDescription</key>
    <string>VoidSony uses your Mac camera as an optional live viewfinder inside the interactive camera emulator.</string>
${SPARKLE_PLIST_BLOCK}
</dict>
</plist>
EOF

echo "Code-signing VoidSony.app (identity: $SIGN_IDENTITY)..."
SIGN_ARGS=(--force --sign "$SIGN_IDENTITY")
if [[ "$SIGN_IDENTITY" != "-" ]]; then
    SIGN_ARGS+=(--options runtime --timestamp)
fi

if [[ -d "$APP_DIR/Contents/Frameworks/Sparkle.framework" ]]; then
    SP_FW="$APP_DIR/Contents/Frameworks/Sparkle.framework"
    for item in \
        "$SP_FW/Versions/B/XPCServices/Installer.xpc" \
        "$SP_FW/Versions/B/XPCServices/Downloader.xpc" \
        "$SP_FW/Versions/B/Updater.app" \
        "$SP_FW/Versions/B/Autoupdate" \
        "$SP_FW"; do
        if [[ -e "$item" ]]; then
            codesign "${SIGN_ARGS[@]}" "$item"
        fi
    done
fi
codesign "${SIGN_ARGS[@]}" "$APP_DIR"
codesign --verify --deep --strict --verbose=2 "$APP_DIR"

if [[ -n "$NOTARY_PROFILE" ]]; then
    if [[ "$SIGN_IDENTITY" == "-" ]]; then
        echo "error: --notarize requires a Developer ID Application signing identity (not ad-hoc '-')" >&2
        exit 1
    fi
    echo "Notarizing VoidSony.app with Apple (profile: $NOTARY_PROFILE)..."
    TMP_NOTARY_DIR="$(mktemp -d "${TMPDIR:-/tmp}/voidsony-notary.XXXXXX")"
    TMP_NOTARY_ZIP="$TMP_NOTARY_DIR/VoidSony.zip"
    ditto -c -k --keepParent "$APP_DIR" "$TMP_NOTARY_ZIP"
    xcrun notarytool submit "$TMP_NOTARY_ZIP" --keychain-profile "$NOTARY_PROFILE" --wait
    rm -rf "$TMP_NOTARY_DIR"
    echo "Stapling notarization ticket to VoidSony.app..."
    xcrun stapler staple "$APP_DIR"
    xcrun stapler validate "$APP_DIR"
    spctl --assess --type execute --verbose=4 "$APP_DIR"
fi

echo "Built: $APP_DIR"

if [[ "$MAKE_ZIP" -eq 1 ]]; then
    ZIP_PATH="$DIST_DIR/VoidSony-${APP_VERSION}-macos-${ARCH_LABEL}.zip"
    rm -f "$ZIP_PATH"
    ditto -c -k --sequesterRsrc --keepParent "$APP_DIR" "$ZIP_PATH"
    echo "Packaged: $ZIP_PATH"
fi

if [[ "$MAKE_DMG" -eq 1 ]]; then
    DMG_PATH="$DIST_DIR/VoidSony-${APP_VERSION}-macos-${ARCH_LABEL}.dmg"
    STAGE_DIR="$(mktemp -d "${TMPDIR:-/tmp}/voidsony-dmg.XXXXXX")"
    cp -R "$APP_DIR" "$STAGE_DIR/"
    ln -s /Applications "$STAGE_DIR/Applications"
    rm -f "$DMG_PATH"
    hdiutil create -volname "VoidSony" -srcfolder "$STAGE_DIR" -ov -format UDZO "$DMG_PATH" >/dev/null
    rm -rf "$STAGE_DIR"
    if [[ "$SIGN_IDENTITY" != "-" ]]; then
        echo "Code-signing DMG..."
        codesign --force --sign "$SIGN_IDENTITY" --timestamp "$DMG_PATH"
    fi
    if [[ -n "$NOTARY_PROFILE" ]]; then
        echo "Notarizing DMG with Apple (profile: $NOTARY_PROFILE)..."
        xcrun notarytool submit "$DMG_PATH" --keychain-profile "$NOTARY_PROFILE" --wait
        echo "Stapling notarization ticket to DMG..."
        xcrun stapler staple "$DMG_PATH"
        xcrun stapler validate "$DMG_PATH"
        spctl --assess --type open --context context:primary-signature --verbose=4 "$DMG_PATH"
    fi
    echo "Packaged: $DMG_PATH"
fi
