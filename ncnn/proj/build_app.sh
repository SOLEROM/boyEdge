#!/usr/bin/env bash
set -euo pipefail

PROJ_DIR="${PROJ_DIR:-/work/proj}"
OUTDIR="${1:-${PROJ_DIR}/out}"

: "${AARCH64_TOOLCHAIN:?AARCH64_TOOLCHAIN env not set}"
: "${NCNN_SRC:?NCNN_SRC env not set}"
: "${NCNN_AARCH64_BUILD:?NCNN_AARCH64_BUILD env not set}"

APP_DIR="${PROJ_DIR}/app"
BUILD_DIR="${PROJ_DIR}/.build-app-aarch64"

mkdir -p "${OUTDIR}/bin"
rm -rf "${BUILD_DIR}"
mkdir -p "${BUILD_DIR}"

echo "[1] Configure (aarch64)"
cmake -S "${APP_DIR}" -B "${BUILD_DIR}" \
  -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="${AARCH64_TOOLCHAIN}" \
  -DNCNN_INCLUDE_DIR="${NCNN_SRC}/src" \
  -DNCNN_BUILD_DIR="${NCNN_AARCH64_BUILD}" \
  -DCMAKE_BUILD_TYPE=Release

echo "[2] Build"
cmake --build "${BUILD_DIR}"

echo "[3] Stage binary"
cp -v "${BUILD_DIR}/edge_yolo_stub" "${OUTDIR}/bin/"

echo "Done."
ls -lah "${OUTDIR}/bin"
