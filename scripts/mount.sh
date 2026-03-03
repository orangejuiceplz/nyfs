#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
BINARY="${SCRIPT_DIR}/../build/nyfs"
MOUNT="${1:-$HOME/nyfs}"

mkdir -p "$MOUNT"
exec "$BINARY" "$MOUNT" "${@:2}"
