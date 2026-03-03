#!/bin/bash
# test_status.sh — .nyfs_status + /proc/fs/nyfs/ tests
#
# Usage: sudo ./tests/kmod/test_status.sh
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

echo "=== NyFS Status File & Proc Tests ==="

lsmod | grep -q "^nyfs " || insmod "$KMOD_DIR/nyfs.ko"
mount -t nyfs "$LOWER_DIR" "$MOUNT_POINT"

# ── .nyfs_status file ───────────────────────────────────────────────
echo "[.nyfs_status]"
STATUS=$(cat "$MOUNT_POINT/.nyfs_status")

check_field() {
    if echo "$STATUS" | grep -q "$1"; then
        pass "contains '$1'"
    else
        fail "missing '$1'"
    fi
}

check_field "backend: local"
check_field "uptime:"
check_field "open_handles:"
check_field "read_only:"
check_field "trash:"
check_field "lower_fs:"
check_field "version:"

# .nyfs_status should be read-only
echo "[.nyfs_status protection]"
if echo "hack" > "$MOUNT_POINT/.nyfs_status" 2>/dev/null; then
    fail "write to .nyfs_status succeeded"
else
    pass "write to .nyfs_status blocked"
fi

if rm "$MOUNT_POINT/.nyfs_status" 2>/dev/null; then
    fail "delete .nyfs_status succeeded"
else
    pass "delete .nyfs_status blocked"
fi

# .nyfs_status should appear in ls
LS_OUT=$(ls -a "$MOUNT_POINT")
if echo "$LS_OUT" | grep -q ".nyfs_status"; then
    pass ".nyfs_status in directory listing"
else
    fail ".nyfs_status not in directory listing"
fi

# ── /proc/fs/nyfs/ ─────────────────────────────────────────────────
echo "[/proc/fs/nyfs/]"
if [[ -d /proc/fs/nyfs ]]; then
    pass "/proc/fs/nyfs exists"
else
    fail "/proc/fs/nyfs missing"
fi

# Find the mount's proc entry
PROC_DIRS=$(ls /proc/fs/nyfs/ 2>/dev/null || true)
if [[ -n "$PROC_DIRS" ]]; then
    PROC_DIR=$(echo "$PROC_DIRS" | head -1)
    if [[ -f "/proc/fs/nyfs/$PROC_DIR/status" ]]; then
        PROC_STATUS=$(cat "/proc/fs/nyfs/$PROC_DIR/status")
        if echo "$PROC_STATUS" | grep -q "backend: local"; then
            pass "/proc status matches"
        else
            fail "/proc status content wrong"
        fi
    else
        fail "/proc/fs/nyfs/$PROC_DIR/status missing"
    fi
else
    fail "no mount entries in /proc/fs/nyfs/"
fi

# ── Summary ─────────────────────────────────────────────────────────
echo ""
echo "=== Results: $PASS/$TOTAL passed, $FAIL failed ==="
[[ $FAIL -eq 0 ]]
