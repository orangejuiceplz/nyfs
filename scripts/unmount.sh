#!/usr/bin/env bash
set -euo pipefail

MOUNT="${1:-$HOME/nyfs}"
fusermount3 -u "$MOUNT"
echo "unmounted $MOUNT"
