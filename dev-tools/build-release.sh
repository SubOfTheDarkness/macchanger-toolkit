#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

VERSION_FILE="$ROOT_DIR/VERSION"
IMAGE="${MACCHANGER_RELEASE_IMAGE:-macchanger-toolkit-release:debian12}"

read_version() {
    if [[ ! -f "$VERSION_FILE" ]]; then
        echo "Error: VERSION file not found." >&2
        exit 1
    fi
    tr -d '[:space:]' < "$VERSION_FILE"
}

VERSION="$(read_version)"
if [[ ! "$VERSION" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
    echo "Error: VERSION must contain a numeric MAJOR.MINOR.PATCH version; got '$VERSION'." >&2
    exit 1
fi

if [[ "${MACCHANGER_SKIP_TAG_CHECK:-0}" != "1" ]]; then
    if ! git -C "$ROOT_DIR" rev-parse --is-inside-work-tree >/dev/null 2>&1; then
        echo "Error: release builds must run from a Git working tree." >&2
        exit 1
    fi

    TAG="v$VERSION"
    TAG_COMMIT="$(git -C "$ROOT_DIR" rev-parse --verify "refs/tags/$TAG^{commit}" 2>/dev/null || true)"
    HEAD_COMMIT="$(git -C "$ROOT_DIR" rev-parse HEAD)"
    if [[ -z "$TAG_COMMIT" || "$TAG_COMMIT" != "$HEAD_COMMIT" ]]; then
        echo "Error: HEAD must be tagged '$TAG' and the tag must point to the current commit." >&2
        exit 1
    fi
fi

if [[ "${MACCHANGER_IN_CONTAINER:-0}" != "1" ]]; then
    echo "Building Debian 12 release image: $IMAGE"
    docker build --pull -f "$ROOT_DIR/dev-tools/Dockerfile.release" -t "$IMAGE" "$ROOT_DIR"

    exec docker run --rm \
        -e MACCHANGER_IN_CONTAINER=1 \
        -e MACCHANGER_SKIP_TAG_CHECK=1 \
        -e MACCHANGER_PACKAGE_RELEASE="${MACCHANGER_PACKAGE_RELEASE:-1}" \
        -v "$ROOT_DIR:/workspace" \
        -w /workspace \
        "$IMAGE" /bin/bash /workspace/dev-tools/build-release.sh
fi

if [[ "$(tr -d '[:space:]' < "$VERSION_FILE")" != "$VERSION" ]]; then
    echo "Error: VERSION changed while starting the container build." >&2
    exit 1
fi

PACKAGE_RELEASE="${MACCHANGER_PACKAGE_RELEASE:-1}"
if [[ ! "$PACKAGE_RELEASE" =~ ^[0-9]+$ ]] || (( PACKAGE_RELEASE < 1 )); then
    echo "Error: MACCHANGER_PACKAGE_RELEASE must be a positive integer." >&2
    exit 1
fi
export MACCHANGER_TOOLKIT_VERSION="$VERSION"
export MACCHANGER_TOOLKIT_PACKAGE_RELEASE="$PACKAGE_RELEASE"

BUILD_DIR="$ROOT_DIR/build/release"
STAGE_DIR="$ROOT_DIR/build/release-stage"
APPDIR="$ROOT_DIR/build/release-AppDir"
DIST_DIR="$ROOT_DIR/dist/release-v$VERSION"

rm -rf "$BUILD_DIR" "$STAGE_DIR" "$APPDIR" "$DIST_DIR"
mkdir -p "$DIST_DIR"

echo "Configuring MacChanger Toolkit $VERSION..."
cmake -S "$ROOT_DIR" -B "$BUILD_DIR" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr

cmake --build "$BUILD_DIR" --parallel "$(nproc)"

echo "Installing into release staging directory..."
DESTDIR="$STAGE_DIR" cmake --install "$BUILD_DIR"

for required_file in \
    "$STAGE_DIR/usr/bin/macchanger-toolkit" \
    "$STAGE_DIR/usr/share/applications/macchanger.desktop" \
    "$STAGE_DIR/usr/share/pixmaps/macchanger-toolkit.png" \
    "$STAGE_DIR/usr/share/licenses/macchanger-toolkit/LICENSE"; do
    if [[ ! -f "$required_file" ]]; then
        echo "Error: expected staged file is missing: $required_file" >&2
        exit 1
    fi
done

echo "Creating DEB, RPM and Arch packages with nFPM..."
for packager in deb rpm archlinux; do
    nfpm package --config "$ROOT_DIR/dev-tools/nfpm.yaml" \
        --packager "$packager" --target "$DIST_DIR"
done

echo "Preparing AppDir..."
mkdir -p "$APPDIR"
cp -a "$STAGE_DIR/usr" "$APPDIR/"

export QMAKE="/usr/lib/qt6/bin/qmake6"
export EXTRA_PLATFORM_PLUGINS="libqxcb.so;libqwayland-egl.so;libqwayland-generic.so"
export LINUXDEPLOY_OUTPUT_VERSION="$VERSION"
export LINUXDEPLOY_OUTPUT_APP_NAME="macchanger-toolkit"
export LDAI_OUTPUT="$DIST_DIR/macchanger-toolkit-$VERSION-x86_64.AppImage"
export LDAI_NO_APPSTREAM=1

echo "Bundling Qt runtime dependencies..."
linuxdeploy-x86_64.AppImage \
    --appdir "$APPDIR" \
    --desktop-file "$APPDIR/usr/share/applications/macchanger.desktop" \
    --icon-file "$APPDIR/usr/share/pixmaps/macchanger-toolkit.png" \
    --executable "$APPDIR/usr/bin/macchanger-toolkit" \
    --plugin qt \
    --output appimage

echo "Checking package metadata and AppImage contents..."
bash "$ROOT_DIR/dev-tools/test-release.sh" "$VERSION"

echo
echo "Release artifacts:"
find "$DIST_DIR" -maxdepth 1 -type f -printf '%f\n' | sort
