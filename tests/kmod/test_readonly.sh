#!/bin/bash
# test_readonly.sh — read-only mode tests for nyfs kernel module
#
# Usage: sudo ./tests/kmod/test_readonly.sh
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

echo "=== NyFS Kernel Module Read-Only Tests ==="

# Pre-populate lower dir with a test file
echo "existing" > "$LOWER_DIR/existing.txt"
mkdir "$LOWER_DIR/existdir"

# Load and mount read-only
lsmod | grep -q "^nyfs " || insmod "$KMOD_DIR/nyfs.ko"
mount -t nyfs "$LOWER_DIR" "$MOUNT_POINT" -o ro

echo "[Read operations should work]"
if cat "$MOUNT_POINT/existing.txt" >/dev/null 2>&1; then
    pass "read existing file"
else
    fail "cannot read existing file"
fi

if ls "$MOUNT_POINT" >/dev/null 2>&1; then
    pass "list directory"
else
    fail "cannot list directory"
fi

if stat "$MOUNT_POINT/existing.txt" >/dev/null 2>&1; then
    pass "stat existing file"
else
    fail "cannot stat existing file"
fi

echo "[Write operations should fail with EROFS]"
if echo "new" > "$MOUNT_POINT/newfile.txt" 2>/dev/null; then
    fail "create file succeeded (should have failed)"
else
    pass "create file blocked"
fi

if mkdir "$MOUNT_POINT/newdir" 2>/dev/null; then
    fail "mkdir succeeded (should have failed)"
else
    pass "mkdir blocked"
fi

if rm "$MOUNT_POINT/existing.txt" 2>/dev/null; then
    fail "rm succeeded (should have failed)"
else
    pass "rm blocked"
fi

if mv "$MOUNT_POINT/existing.txt" "$MOUNT_POINT/moved.txt" 2>/dev/null; then
    fail "rename succeeded (should have failed)"
else
    pass "rename blocked"
fi

if chmod 777 "$MOUNT_POINT/existing.txt" 2>/dev/null; then
    fail "chmod succeeded (should have failed)"
else
    pass "chmod blocked"
fi

# ── Remount read-write ──────────────────────────────────────────────
echo "[Remount rw]"
mount -o remount,rw "$MOUNT_POINT"

if echo "writable" > "$MOUNT_POINT/newfile.txt" 2>/dev/null; then
    pass "write after remount rw"
else
    fail "write blocked after remount rw"
fi

# ── Summary ─────────────────────────────────────────────────────────
echo ""
echo "=== Results: $PASS/$TOTAL passed, $FAIL failed ==="
[[ $FAIL -eq 0 ]]
