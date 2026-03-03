#!/bin/bash
# mount_kmod.sh — load nyfs.ko and mount a directory
#
# Usage: ./scripts/mount_kmod.sh <lower_dir> <mount_point> [options]
# Example: ./scripts/mount_kmod.sh ~/.nyfs/data ~/nyfs
# Example: ./scripts/mount_kmod.sh ~/.nyfs/data ~/nyfs ro,no_trash
#
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"
KMOD="$PROJECT_DIR/kmod/nyfs.ko"

LOWER_DIR="${1:?Usage: $0 <lower_dir> <mount_point> [mount_options]}"
MOUNT_POINT="${2:?Usage: $0 <lower_dir> <mount_point> [mount_options]}"
MOUNT_OPTS="${3:-}"

# Expand ~ to $HOME
LOWER_DIR="${LOWER_DIR/#\~/$HOME}"
MOUNT_POINT="${MOUNT_POINT/#\~/$HOME}"

# Create directories if needed
mkdir -p "$LOWER_DIR"
mkdir -p "$MOUNT_POINT"

# Build the module if it doesn't exist
if [[ ! -f "$KMOD" ]]; then
    echo "Building nyfs.ko..."
    make -C "$PROJECT_DIR/kmod"
fi

# Load the module if not already loaded
if ! lsmod | grep -q "^nyfs "; then
    echo "Loading nyfs.ko..."
    sudo insmod "$KMOD"
fi

# Verify it registered
if ! grep -q "nyfs" /proc/filesystems; then
    echo "ERROR: nyfs not found in /proc/filesystems after insmod"
    exit 1
fi

# Mount
echo "Mounting $LOWER_DIR → $MOUNT_POINT"
if [[ -n "$MOUNT_OPTS" ]]; then
    sudo mount -t nyfs "$LOWER_DIR" "$MOUNT_POINT" -o "$MOUNT_OPTS"
else
    sudo mount -t nyfs "$LOWER_DIR" "$MOUNT_POINT"
fi

echo "Done. Verify with:"
echo "  df -T $MOUNT_POINT"
echo "  cat $MOUNT_POINT/.nyfs_status"
