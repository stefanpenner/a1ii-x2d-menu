#!/bin/sh
# VoidSony installer (macOS & Linux)
# Usage: curl -fsSL https://iamstef.net/void-sony/install.sh | sh
set -eu

REPO="stefanpenner/void-sony"
BIN="voidsony"

OS="$(uname -s)"
ARCH="$(uname -m)"

case "$OS" in
  Darwin)
    case "$ARCH" in
      arm64|aarch64) TARGET="aarch64-apple-darwin" ;;
      x86_64)        TARGET="x86_64-apple-darwin" ;;
      *)             echo "Unsupported macOS architecture: $ARCH" >&2; exit 1 ;;
    esac
    ;;
  Linux)
    case "$ARCH" in
      x86_64|amd64)  TARGET="x86_64-unknown-linux-gnu" ;;
      aarch64|arm64) TARGET="aarch64-unknown-linux-gnu" ;;
      *)             echo "Unsupported Linux architecture: $ARCH" >&2; exit 1 ;;
    esac
    ;;
  *)
    echo "Unsupported OS: $OS (on Windows, run: irm https://iamstef.net/void-sony/install.ps1 | iex)" >&2
    exit 1
    ;;
esac

ARCHIVE="${BIN}-${TARGET}.tar.gz"
BASE_URL="https://github.com/${REPO}/releases/latest/download"
if [ -n "${VOIDSONY_VERSION:-}" ]; then
  BASE_URL="https://github.com/${REPO}/releases/download/${VOIDSONY_VERSION}"
fi

TMP_DIR="$(mktemp -d)"
trap 'rm -rf "$TMP_DIR"' EXIT

echo "Downloading ${ARCHIVE}..."
curl -fsSL "${BASE_URL}/${ARCHIVE}" -o "${TMP_DIR}/${ARCHIVE}"
curl -fsSL "${BASE_URL}/SHA256SUMS.txt" -o "${TMP_DIR}/SHA256SUMS.txt"

EXPECTED="$(grep " ${ARCHIVE}\$" "${TMP_DIR}/SHA256SUMS.txt" | awk '{print $1}')"
if [ -z "$EXPECTED" ]; then
  echo "ERROR: ${ARCHIVE} not found in SHA256SUMS.txt" >&2
  exit 1
fi

if command -v shasum >/dev/null 2>&1; then
  ACTUAL="$(shasum -a 256 "${TMP_DIR}/${ARCHIVE}" | awk '{print $1}')"
elif command -v sha256sum >/dev/null 2>&1; then
  ACTUAL="$(sha256sum "${TMP_DIR}/${ARCHIVE}" | awk '{print $1}')"
else
  echo "ERROR: neither shasum nor sha256sum found to verify download" >&2
  exit 1
fi

if [ "$ACTUAL" != "$EXPECTED" ]; then
  echo "ERROR: SHA-256 mismatch for ${ARCHIVE} (got ${ACTUAL}, expected ${EXPECTED})" >&2
  exit 1
fi
echo "Verified SHA-256: ${ACTUAL}"

tar -xzf "${TMP_DIR}/${ARCHIVE}" -C "${TMP_DIR}"

if [ -n "${VOIDSONY_INSTALL_DIR:-}" ]; then
  INSTALL_DIR="$VOIDSONY_INSTALL_DIR"
elif [ -w "/usr/local/bin" ]; then
  INSTALL_DIR="/usr/local/bin"
else
  INSTALL_DIR="${HOME}/.local/bin"
fi

mkdir -p "$INSTALL_DIR"
install -m 755 "${TMP_DIR}/${BIN}" "${INSTALL_DIR}/${BIN}"

# Clear macOS quarantine attribute if present
if [ "$OS" = "Darwin" ] && command -v xattr >/dev/null 2>&1; then
  xattr -d com.apple.quarantine "${INSTALL_DIR}/${BIN}" 2>/dev/null || true
fi

echo ""
echo "Installed ${BIN} to ${INSTALL_DIR}/${BIN}"
case ":${PATH}:" in
  *":${INSTALL_DIR}:"*) ;;
  *)
    echo ""
    echo "Add it to your PATH (or run it directly via ${INSTALL_DIR}/${BIN}):"
    echo "  export PATH=\"${INSTALL_DIR}:\$PATH\""
    ;;
esac

echo ""
echo "Next steps (Sony a1 II / a1 / a7R V Ver. 4.00, USB Mass Storage mode):"
echo "  voidsony bodies                        # list supported bodies & readiness"
echo "  voidsony install --body all --dry-run  # preview on simulated cameras"
echo "  voidsony check --body a1               # strictly read-only check first"
echo "  voidsony install --body a1             # load into RAM (zero flash writes)"
echo "  voidsony revert --body a1              # restore stock in RAM (or pull battery 10s)"
