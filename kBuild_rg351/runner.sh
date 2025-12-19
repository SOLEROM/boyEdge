#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
DOCKERFILE="${SCRIPT_DIR}/Dockerfile"
IMAGE_NAME="arkos-kerenl:rg351"

# Host paths
HOST_OUTPUT_DIR="${SCRIPT_DIR}/output"
HOST_KERNEL_DIR="${HOST_OUTPUT_DIR}/linux"

# Kernel repo defaults (override via env if needed)
KERNEL_REPO_DEFAULT="https://github.com/christianhaitian/linux.git"
KERNEL_BRANCH_DEFAULT="rg351"

# Container paths
CONTAINER_WORKDIR="/work/linux"

usage() {
  cat <<'EOF'
Usage:
  ./runner.sh build
  ./runner.sh run
  ./runner.sh help

Commands:
  build   Build Docker image AND ensure kernel source is cloned into ./output/linux
  run     Run interactive container using existing kernel source
  help    Show this help


Inside the container (in-place build):
  aarch64-linux-gnu-gcc -v
  make  rg351p_tweaked_defconfig
  make -j"$(nproc)"
  mkdir -p installModules
  make modules_install ARCH=arm64 INSTALL_MOD_PATH="$PWD/installModules"

Notes:
  - Kernel source is located at ./output/linux (bind-mounted to /work/linux).
  - run will FAIL if the kernel source is missing; use build first.
EOF
}

ensure_kernel_src() {
  local repo="${KERNEL_REPO:-$KERNEL_REPO_DEFAULT}"
  local branch="${KERNEL_BRANCH:-$KERNEL_BRANCH_DEFAULT}"

  mkdir -p "${HOST_OUTPUT_DIR}"

  if [[ -d "${HOST_KERNEL_DIR}/.git" ]]; then
    echo "Kernel source already present: ${HOST_KERNEL_DIR}"
    echo "Updating submodules (no branch change)..."
    git -C "${HOST_KERNEL_DIR}" submodule update --init --recursive
    return 0
  fi

  echo "Cloning kernel source into: ${HOST_KERNEL_DIR}"
  echo "  repo  : ${repo}"
  echo "  branch: ${branch}"

  git clone --depth 1 --recurse-submodules -b "${branch}" \
    "${repo}" "${HOST_KERNEL_DIR}"
}

cmd_build() {
  if [[ ! -f "${DOCKERFILE}" ]]; then
    echo "ERROR: Dockerfile not found: ${DOCKERFILE}" >&2
    exit 1
  fi

  echo "Ensuring kernel source (host side)…"
  ensure_kernel_src

  echo "Building Docker image: ${IMAGE_NAME}"
  docker build \
    -f "${DOCKERFILE}" \
    -t "${IMAGE_NAME}" \
    "${SCRIPT_DIR}"
}

cmd_run() {
  if [[ ! -d "${HOST_KERNEL_DIR}/.git" ]]; then
    echo "ERROR: kernel source not found at ${HOST_KERNEL_DIR}" >&2
    echo "Run: ./runner.sh build" >&2
    exit 1
  fi

  echo "Running container from image: ${IMAGE_NAME}"
  echo "Mounting:"
  echo "  ${HOST_KERNEL_DIR} -> ${CONTAINER_WORKDIR}"
  echo

  docker run --rm -it \
    -v "${HOST_KERNEL_DIR}:${CONTAINER_WORKDIR}" \
    -w "${CONTAINER_WORKDIR}" \
    "${IMAGE_NAME}"
}

main() {
  local cmd="${1:-help}"
  case "${cmd}" in
    build) cmd_build ;;
    run)   cmd_run ;;
    help|-h|--help) usage ;;
    *)
      echo "ERROR: unknown command: ${cmd}" >&2
      usage
      exit 2
      ;;
  esac
}

main "$@"

