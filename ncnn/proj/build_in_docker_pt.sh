#!/usr/bin/env bash
# build_in_docker_pt.sh
#
# Usage (inside container):
#   ./build_in_docker_pt.sh /work/proj/yolov5 /work/proj/out yolov5s
#
# Expects:
#   - YOLOv5 repo at <YOLO_DIR> with export.py + requirements.txt
#   - weights at <YOLO_DIR>/<NAME>.pt   (e.g., yolov5s.pt)
# Produces:
#   - <OUTDIR>/models/<NAME>.opt.param
#   - <OUTDIR>/models/<NAME>.opt.bin
#
# Notes:
#   - Exports TorchScript from weights (if needed)
#   - Converts TorchScript -> NCNN via pnnx
#   - Optimizes via ncnnoptimize
#
set -euo pipefail

YOLO_DIR="${1:?need YOLOv5 repo dir (contains export.py)}"
OUTDIR="${2:-/work/proj/out}"
NAME="${3:-yolov5s}"

# Require envs from your Docker image (as you defined)
: "${NCNN_HOST_BUILD:?NCNN_HOST_BUILD env not set}"
OPTIMIZE="${NCNN_HOST_BUILD}/tools/ncnnoptimize"

mkdir -p "${OUTDIR}/models"

echo "[0] Inputs"
echo "  YOLO_DIR = ${YOLO_DIR}"
echo "  OUTDIR   = ${OUTDIR}"
echo "  NAME     = ${NAME}"

# Basic repo checks
if [[ ! -f "${YOLO_DIR}/export.py" ]]; then
  echo "ERROR: export.py not found in YOLO_DIR=${YOLO_DIR}" >&2
  exit 2
fi
if [[ ! -f "${YOLO_DIR}/requirements.txt" ]]; then
  echo "ERROR: requirements.txt not found in YOLO_DIR=${YOLO_DIR}" >&2
  exit 2
fi

WEIGHTS="${YOLO_DIR}/${NAME}.pt"
if [[ ! -f "${WEIGHTS}" ]]; then
  echo "ERROR: weights not found: ${WEIGHTS}" >&2
  echo "Tip: place ${NAME}.pt inside ${YOLO_DIR}/" >&2
  exit 2
fi

echo "[1] Sanity: pnnx availability"
python3 -c "import pnnx; print('pnnx python package OK')"

echo "[2] Ensure YOLOv5 python deps"
python3 -m pip install --no-cache-dir -r "${YOLO_DIR}/requirements.txt"

# If TorchScript already exists, reuse it; else export.
# YOLOv5 export usually creates something like:
#   yolov5s.torchscript or yolov5s.torchscript.pt
# We accept any file containing "torchscript" and starting with NAME.
echo "[3] Export TorchScript (if missing)"
TS_MODEL="$(ls -t "${YOLO_DIR}/${NAME}"*torchscript* 2>/dev/null | head -n1 || true)"

if [[ -n "${TS_MODEL}" && -f "${TS_MODEL}" ]]; then
  echo "  Found existing TorchScript: ${TS_MODEL}"
else
  echo "  Running export.py to generate TorchScript..."
  ( cd "${YOLO_DIR}" && \
    python3 export.py --weights "${WEIGHTS}" --img 640 --batch 1 --include torchscript )

  TS_MODEL="$(ls -t "${YOLO_DIR}/${NAME}"*torchscript* 2>/dev/null | head -n1 || true)"
  if [[ -z "${TS_MODEL}" || ! -f "${TS_MODEL}" ]]; then
    echo "ERROR: TorchScript export did not produce a *torchscript* file for ${NAME} in ${YOLO_DIR}" >&2
    echo "Directory listing:" >&2
    ls -lah "${YOLO_DIR}" >&2
    exit 3
  fi
  echo "  TorchScript generated: ${TS_MODEL}"
fi

# Validate TorchScript looks like a TorchScript archive (zip)
# Some variants may still pass, but this catches obvious mistakes.
if ! file -b "${TS_MODEL}" | grep -qi "zip archive"; then
  echo "WARNING: TorchScript file does not look like a zip archive. file(1) says:" >&2
  file "${TS_MODEL}" >&2
  echo "Proceeding anyway..." >&2
fi

echo "[4] Convert TorchScript -> NCNN via PNNX"
# PNNX outputs next to input:
#   <NAME>.ncnn.param, <NAME>.ncnn.bin (and .pnnx.* intermediates)
pnnx "${TS_MODEL}" inputshape="[1,3,640,640]" optlevel=2 fp16=0 device=cpu target=ncnn

NCNN_PARAM="$(ls -t "${YOLO_DIR}/${NAME}"*.ncnn.param 2>/dev/null | head -n1 || true)"
NCNN_BIN="$(ls -t "${YOLO_DIR}/${NAME}"*.ncnn.bin   2>/dev/null | head -n1 || true)"

if [[ -z "${NCNN_PARAM}" || -z "${NCNN_BIN}" || ! -f "${NCNN_PARAM}" || ! -f "${NCNN_BIN}" ]]; then
  echo "ERROR: PNNX did not produce .ncnn.param/.ncnn.bin in ${YOLO_DIR}" >&2
  echo "Directory listing:" >&2
  ls -lah "${YOLO_DIR}" >&2
  exit 4
fi

cp -v "${NCNN_PARAM}" "${OUTDIR}/models/${NAME}.param"
cp -v "${NCNN_BIN}"   "${OUTDIR}/models/${NAME}.bin"

echo "[5] Optimize NCNN model"
if [[ ! -x "${OPTIMIZE}" ]]; then
  echo "ERROR: ncnnoptimize not found/executable at: ${OPTIMIZE}" >&2
  exit 5
fi

"${OPTIMIZE}" \
  "${OUTDIR}/models/${NAME}.param" "${OUTDIR}/models/${NAME}.bin" \
  "${OUTDIR}/models/${NAME}.opt.param" "${OUTDIR}/models/${NAME}.opt.bin" \
  0

echo "[6] Outputs"
ls -lah "${OUTDIR}/models/${NAME}.opt.param" "${OUTDIR}/models/${NAME}.opt.bin"
echo "Done."
