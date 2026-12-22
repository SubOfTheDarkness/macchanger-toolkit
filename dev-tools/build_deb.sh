#!/usr/bin/env bash
set -euo pipefail

dockerfile=""
cleanup() {
    if [[ -n "$dockerfile" ]]; then
        rm -f "$dockerfile"
    fi
}
trap cleanup EXIT

if ! docker image inspect macchanger-builder &> /dev/null; then
    echo "[*] Creating local Docker build image for MacChanger..."

    dockerfile="$(mktemp "$PWD/.Dockerfile.macchanger-builder.XXXXXX")"
    cat > "$dockerfile" << 'EOF'
FROM ubuntu:24.04
RUN apt-get update -y && \
    apt-get install -y cmake make g++ qt6-base-dev libx11-dev && \
    rm -rf /var/lib/apt/lists/*
EOF

    DOCKER_BUILDKIT=1 docker build -t macchanger-builder -f "$dockerfile" .
    echo "[+] Build image successfully created"
fi

echo "[*] Launching MacChanger compilation pipeline..."

docker run --rm \
    -v "$(pwd)":/workspace \
    macchanger-builder /bin/bash -c "
        cd /workspace && \
        cmake -S . -B build-deb -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr && \
        cd build-deb && \
        make package
    "

echo "======================================================="
echo "[+] MacChanger DEB build completed successfully!"
echo "$(ls build-deb/*.deb 2>/dev/null || echo '[-] Error: Package not found')"
echo "======================================================="
