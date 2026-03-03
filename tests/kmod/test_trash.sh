#!/bin/bash
# test_trash.sh — trash functionality tests for nyfs kernel module
#
# Usage: sudo ./tests/kmod/test_trash.sh
#
set -euo pipefail

LOWER_DIR=$(mktemp -d /tmp/nyfs_lower.XXXXXX)
MOUNT_POINT=$(mktemp -d /tmp/nyfs_mount.XXXXXX)
KMOD_DIR="$(cd "$(dirname "$0")/../../kmod" && pwd)"
PASS=0
FAIL=0
TOTAL=0

pass() { PASS=$((PASS + 1)); TOTAL=$((TOTAL + 1)); echo "  ✓ $1"; }
fail() { FAIL=$((FAIL + 1)); TOTAL=$((TOTAL + 1)); echo "  ✗ $1"; }

cleanup() {
    umount "$MOUNT_POINT" 2>/dev/null || true
    rmmod nyfs 2>/dev/null || true
    rm -rf "$LOWER_DIR" "$MOUNT_POINT"
}
trap cleanup EXIT

echo "=== NyFS Kernel Module Trash Tests ==="

# Load and mount (trash enabled by default)
lsmod | grep -q "^nyfs " || insmod "$KMOD_DIR/nyfs.ko"
mount -t nyfs "$LOWER_DIR" "$MOUNT_POINT"

# ── Trash on delete ─────────────────────────────────────────────────
echo "[Trash enabled]"
echo "deleteme" > "$MOUNT_POINT/victim.txt"
rm "$MOUNT_POINT/victim.txt"

if [[ -d "$MOUNT_POINT/.Trash" ]]; then
    pass ".Trash directory created"
else
    fail ".Trash directory not created"
fi

TRASH_COUNT=$(ls "$MOUNT_POINT/.Trash/" | grep -c "victim.txt" || true)
if [[ "$TRASH_COUNT" -ge 1 ]]; then
    pass "file moved to .Trash with timestamp"
else
    fail "file not found in .Trash"
fi

# Original should be gone
if [[ ! -f "$MOUNT_POINT/victim.txt" ]]; then
    pass "original file removed"
else
    fail "original file still exists"
fi

# ── Permanent delete from .Trash ────────────────────────────────────
echo "[Permanent delete]"
TRASH_FILE=$(ls "$MOUNT_POINT/.Trash/" | grep "victim.txt" | head -1)
rm "$MOUNT_POINT/.Trash/$TRASH_FILE"

TRASH_COUNT=$(ls "$MOUNT_POINT/.Trash/" | grep -c "victim.txt" || true)
if [[ "$TRASH_COUNT" -eq 0 ]]; then
    pass "permanent delete from .Trash"
else
    fail "file still in .Trash after permanent delete"
fi

# ── Passthrough to lower ────────────────────────────────────────────
echo "[Lower fs verification]"
if [[ -d "$LOWER_DIR/.Trash" ]]; then
    pass ".Trash exists in lower dir"
else
    fail ".Trash missing from lower dir"
fi

# ── Unmount and remount with no_trash ───────────────────────────────
umount "$MOUNT_POINT"
mount -t nyfs "$LOWER_DIR" "$MOUNT_POINT" -o no_trash

echo "[Trash disabled]"
echo "nodelete" > "$MOUNT_POINT/direct.txt"
rm "$MOUNT_POINT/direct.txt"

if [[ ! -f "$MOUNT_POINT/direct.txt" ]] && [[ ! -f "$LOWER_DIR/direct.txt" ]]; then
    pass "file directly deleted (no trash)"
else
    fail "file not properly deleted with no_trash"
fi

# ── Summary ─────────────────────────────────────────────────────────
echo ""
echo "=== Results: $PASS/$TOTAL passed, $FAIL failed ==="
[[ $FAIL -eq 0 ]]
