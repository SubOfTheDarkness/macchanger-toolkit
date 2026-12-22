#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
VERSION="${1:-$(tr -d '[:space:]' < "$ROOT_DIR/VERSION")}"
DIST_DIR="$ROOT_DIR/dist/release-v$VERSION"
PACKAGE_RELEASE="${MACCHANGER_PACKAGE_RELEASE:-1}"

DEB_FILE="$(find "$DIST_DIR" -maxdepth 1 -type f -name 'macchanger-toolkit_*.deb' -print -quit)"
RPM_FILE="$(find "$DIST_DIR" -maxdepth 1 -type f -name 'macchanger-toolkit-*.rpm' -print -quit)"
ARCH_FILE="$(find "$DIST_DIR" -maxdepth 1 -type f -name 'macchanger-toolkit-*.pkg.tar.zst' -print -quit)"
APPIMAGE_FILE="$(find "$DIST_DIR" -maxdepth 1 -type f -name 'macchanger-toolkit-*.AppImage' -print -quit)"

for artifact in "$DEB_FILE" "$RPM_FILE" "$ARCH_FILE" "$APPIMAGE_FILE"; do
    if [[ -z "$artifact" || ! -f "$artifact" ]]; then
        echo "Error: expected release artifact is missing." >&2
        exit 1
    fi
done

echo "Checking DEB metadata and installed files..."
test "$(dpkg-deb -f "$DEB_FILE" Package)" = "macchanger-toolkit"
test "$(dpkg-deb -f "$DEB_FILE" Version)" = "$VERSION-$PACKAGE_RELEASE"
test "$(dpkg-deb -f "$DEB_FILE" Architecture)" = "amd64"
DEB_DEPENDS="$(dpkg-deb -f "$DEB_FILE" Depends)"
for dependency in libqt6widgets6 libqt6gui6 libqt6network6 iproute2 iputils-ping policykit-1; do
    grep -Fq "$dependency" <<< "$DEB_DEPENDS"
done
DEB_CONTENTS="$(dpkg-deb -c "$DEB_FILE")"
grep -Fq "usr/bin/macchanger-toolkit" <<< "$DEB_CONTENTS"
grep -Fq "usr/share/applications/macchanger.desktop" <<< "$DEB_CONTENTS"
grep -Fq "usr/share/pixmaps/macchanger-toolkit.png" <<< "$DEB_CONTENTS"
grep -Fq "usr/share/licenses/macchanger-toolkit/LICENSE" <<< "$DEB_CONTENTS"

echo "Checking RPM metadata and dependencies..."
test "$(rpm -qp --qf '%{NAME}' "$RPM_FILE")" = "macchanger-toolkit"
test "$(rpm -qp --qf '%{VERSION}' "$RPM_FILE")" = "$VERSION"
test "$(rpm -qp --qf '%{RELEASE}' "$RPM_FILE")" = "$PACKAGE_RELEASE"
test "$(rpm -qp --qf '%{ARCH}' "$RPM_FILE")" = "x86_64"
RPM_DEPENDS="$(rpm -qp --requires "$RPM_FILE")"
for dependency in libQt6Widgets.so.6 libQt6Network.so.6 iproute iputils polkit; do
    grep -Fq "$dependency" <<< "$RPM_DEPENDS"
done
RPM_FILES="$(rpm -qlp "$RPM_FILE")"
grep -Fxq "/usr/bin/macchanger-toolkit" <<< "$RPM_FILES"
grep -Fxq "/usr/share/applications/macchanger.desktop" <<< "$RPM_FILES"
grep -Fxq "/usr/share/pixmaps/macchanger-toolkit.png" <<< "$RPM_FILES"

echo "Checking Arch package metadata and contents..."
ARCH_FILES="$(tar --zstd -tf "$ARCH_FILE")"
for required_path in \
    "usr/bin/macchanger-toolkit" \
    "usr/share/applications/macchanger.desktop" \
    "usr/share/pixmaps/macchanger-toolkit.png"; do
    grep -Fxq "$required_path" <<< "$ARCH_FILES"
done
ARCH_INFO="$(tar --zstd -xOf "$ARCH_FILE" .PKGINFO)"
grep -Fq "pkgname = macchanger-toolkit" <<< "$ARCH_INFO"
grep -Fq "pkgver = $VERSION-$PACKAGE_RELEASE" <<< "$ARCH_INFO"
grep -Fq "conflict = macchanger-toolkit-git" <<< "$ARCH_INFO"
grep -Fq "depend = qt6-base" <<< "$ARCH_INFO"
grep -Fq "depend = iproute2" <<< "$ARCH_INFO"
grep -Fq "depend = iputils" <<< "$ARCH_INFO"
grep -Fq "depend = polkit" <<< "$ARCH_INFO"

echo "Checking AppImage contents and bundled executable..."
APPIMAGE_TMP="$(mktemp -d)"
trap 'rm -rf "$APPIMAGE_TMP"' EXIT
(
    cd "$APPIMAGE_TMP"
    APPIMAGE_EXTRACT_AND_RUN=1 "$APPIMAGE_FILE" --appimage-extract >/dev/null
)
APPDIR="$APPIMAGE_TMP/squashfs-root"
test -x "$APPDIR/usr/bin/macchanger-toolkit"
test -f "$APPDIR/usr/share/applications/macchanger.desktop"
test -f "$APPDIR/usr/share/pixmaps/macchanger-toolkit.png"

echo "All release artifacts passed metadata and contents checks."
