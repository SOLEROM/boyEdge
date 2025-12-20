#!/usr/bin/env bash
set -euo pipefail

# Expected layout (on mounted /work):
#   /work/app                -> your inference app sources
#   /work/in/model.onnx      -> your ONNX model
#   /work/out/               -> output artifacts

ONNX_IN="${1:-/work/in/model.onnx}"
OUTDIR="${2:-/work/out}"
NAME="${3:-model}"

mkdir -p "${OUTDIR}/bin" "${OUTDIR}/models"

ONNX2NCNN="${NCNN_HOST_BUILD}/tools/onnx/onnx2ncnn"
OPTIMIZE="${NCNN_HOST_BUILD}/tools/ncnnoptimize"

if [[ ! -f "${ONNX_IN}" ]]; then
  echo "ERROR: missing ONNX: ${ONNX_IN}" >&2
  exit 2
fi

echo "[1] Convert ONNX -> NCNN"
"${ONNX2NCNN}" "${ONNX_IN}" \
  "${OUTDIR}/models/${NAME}.param" \
  "${OUTDIR}/models/${NAME}.bin"

echo "[2] Optimize NCNN"
"${OPTIMIZE}" \
  "${OUTDIR}/models/${NAME}.param" "${OUTDIR}/models/${NAME}.bin" \
  "${OUTDIR}/models/${NAME}.opt.param" "${OUTDIR}/models/${NAME}.opt.bin" \
  0

echo "[3] Build inference app for aarch64"
cmake -S /work/app -B /work/build-app-aarch64 \
  -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="${AARCH64_TOOLCHAIN}" \
  -DNCNN_INCLUDE_DIR="${NCNN_SRC}/src" \
  -DNCNN_BUILD_DIR="${NCNN_AARCH64_BUILD}" \
  -DCMAKE_BUILD_TYPE=Release

cmake --build /work/build-app-aarch64

cp -v /work/build-app-aarch64/edge_yolo_stub "${OUTDIR}/bin/"

echo "Done."
ls -lah "${OUTDIR}/bin" "${OUTDIR}/models"

