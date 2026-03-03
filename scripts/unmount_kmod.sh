#!/bin/bash
# unmount_kmod.sh — unmount an nyfs mount and optionally unload the module
#
# Usage: ./scripts/unmount_kmod.sh <mount_point> [--rmmod]
# Example: ./scripts/unmount_kmod.sh ~/nyfs
# Example: ./scripts/unmount_kmod.sh ~/nyfs --rmmod
#
set -euo pipefail

MOUNT_POINT="${1:?Usage: $0 <mount_point> [--rmmod]}"
DO_RMMOD="${2:-}"

MOUNT_POINT="${MOUNT_POINT/#\~/$HOME}"

echo "Unmounting $MOUNT_POINT..."
sudo umount "$MOUNT_POINT"

if [[ "$DO_RMMOD" == "--rmmod" ]]; then
    echo "Unloading nyfs.ko..."
    sudo rmmod nyfs
    echo "Module unloaded."
fi

echo "Done."
