#!/bin/bash
# test_basic.sh — smoke tests for the nyfs kernel module
#
# Run in a VM! A kernel bug will panic your machine.
#
# Usage: sudo ./tests/kmod/test_basic.sh
#
set -euo pipefail

LOWER_DIR=$(mktemp -d /tmp/nyfs_lower.XXXXXX)
MOUNT_POINT=$(mktemp -d /tmp/nyfs_mount.XXXXXX)
KMOD_DIR="$(cd "$(dirname "$0")/../../kmod" && pwd)"
PASS=0
FAIL=0
TOTAL=0

pass() {
    PASS=$((PASS + 1))
    TOTAL=$((TOTAL + 1))
    echo "  ✓ $1"
}

fail() {
    FAIL=$((FAIL + 1))
    TOTAL=$((TOTAL + 1))
    echo "  ✗ $1"
}

cleanup() {
    echo "Cleaning up..."
    umount "$MOUNT_POINT" 2>/dev/null || true
    rmmod nyfs 2>/dev/null || true
    rm -rf "$LOWER_DIR" "$MOUNT_POINT"
}
trap cleanup EXIT

echo "=== NyFS Kernel Module Basic Tests ==="
echo "Lower dir: $LOWER_DIR"
echo "Mount point: $MOUNT_POINT"
echo ""

# ── Module load ──────────────────────────────────────────────────────
echo "[Module]"
insmod "$KMOD_DIR/nyfs.ko"
if grep -q "nyfs" /proc/filesystems; then
    pass "module loaded, nyfs in /proc/filesystems"
else
    fail "nyfs not in /proc/filesystems"
    exit 1
fi

# ── Mount ────────────────────────────────────────────────────────────
echo "[Mount]"
mount -t nyfs "$LOWER_DIR" "$MOUNT_POINT"
if mountpoint -q "$MOUNT_POINT"; then
    pass "mount succeeded"
else
    fail "mount failed"
    exit 1
fi

FS_TYPE=$(df -T "$MOUNT_POINT" | tail -1 | awk '{print $2}')
if [[ "$FS_TYPE" == "nyfs" ]]; then
    pass "df -T shows nyfs"
else
    fail "df -T shows '$FS_TYPE' instead of 'nyfs'"
fi

# ── Basic file I/O ──────────────────────────────────────────────────
echo "[File I/O]"
echo "hello world" > "$MOUNT_POINT/test.txt"
if [[ -f "$MOUNT_POINT/test.txt" ]]; then
    pass "create file"
else
    fail "create file"
fi

CONTENT=$(cat "$MOUNT_POINT/test.txt")
if [[ "$CONTENT" == "hello world" ]]; then
    pass "read file"
else
    fail "read file (got: '$CONTENT')"
fi

# Verify passthrough: file should also exist in lower dir
if [[ -f "$LOWER_DIR/test.txt" ]]; then
    pass "file visible in lower dir"
else
    fail "file not visible in lower dir"
fi

# ── Directory operations ────────────────────────────────────────────
echo "[Directories]"
mkdir "$MOUNT_POINT/subdir"
if [[ -d "$MOUNT_POINT/subdir" ]]; then
    pass "mkdir"
else
    fail "mkdir"
fi

echo "nested" > "$MOUNT_POINT/subdir/nested.txt"
NESTED=$(cat "$MOUNT_POINT/subdir/nested.txt")
if [[ "$NESTED" == "nested" ]]; then
    pass "file in subdirectory"
else
    fail "file in subdirectory"
fi

# ── stat / ls ───────────────────────────────────────────────────────
echo "[Stat]"
if stat "$MOUNT_POINT/test.txt" >/dev/null 2>&1; then
    pass "stat file"
else
    fail "stat file"
fi

LS_OUT=$(ls "$MOUNT_POINT")
if echo "$LS_OUT" | grep -q "test.txt"; then
    pass "ls shows test.txt"
else
    fail "ls doesn't show test.txt"
fi

# ── Copy ────────────────────────────────────────────────────────────
echo "[Copy]"
cp "$MOUNT_POINT/test.txt" "$MOUNT_POINT/test_copy.txt"
if [[ "$(cat "$MOUNT_POINT/test_copy.txt")" == "hello world" ]]; then
    pass "cp"
else
    fail "cp"
fi

# ── Rename ──────────────────────────────────────────────────────────
echo "[Rename]"
mv "$MOUNT_POINT/test_copy.txt" "$MOUNT_POINT/renamed.txt"
if [[ -f "$MOUNT_POINT/renamed.txt" ]] && [[ ! -f "$MOUNT_POINT/test_copy.txt" ]]; then
    pass "rename"
else
    fail "rename"
fi

# ── Symlink ─────────────────────────────────────────────────────────
echo "[Symlink]"
ln -s test.txt "$MOUNT_POINT/link.txt"
if [[ -L "$MOUNT_POINT/link.txt" ]]; then
    pass "create symlink"
else
    fail "create symlink"
fi

LINK_TARGET=$(readlink "$MOUNT_POINT/link.txt")
if [[ "$LINK_TARGET" == "test.txt" ]]; then
    pass "readlink"
else
    fail "readlink (got: '$LINK_TARGET')"
fi

# ── Hard link ───────────────────────────────────────────────────────
echo "[Hard link]"
ln "$MOUNT_POINT/test.txt" "$MOUNT_POINT/hardlink.txt"
NLINK=$(stat -c %h "$MOUNT_POINT/test.txt")
if [[ "$NLINK" -ge 2 ]]; then
    pass "hard link (nlink=$NLINK)"
else
    fail "hard link (nlink=$NLINK)"
fi

# ── Truncate ────────────────────────────────────────────────────────
echo "[Truncate]"
truncate -s 5 "$MOUNT_POINT/test.txt"
SIZE=$(stat -c %s "$MOUNT_POINT/test.txt")
if [[ "$SIZE" -eq 5 ]]; then
    pass "truncate"
else
    fail "truncate (size=$SIZE)"
fi

# ── .nyfs_status ────────────────────────────────────────────────────
echo "[Status file]"
if [[ -f "$MOUNT_POINT/.nyfs_status" ]]; then
    pass ".nyfs_status exists"
else
    fail ".nyfs_status missing"
fi

STATUS=$(cat "$MOUNT_POINT/.nyfs_status")
if echo "$STATUS" | grep -q "backend: local"; then
    pass "status shows backend"
else
    fail "status missing backend"
fi

if echo "$STATUS" | grep -q "uptime:"; then
    pass "status shows uptime"
else
    fail "status missing uptime"
fi

if echo "$STATUS" | grep -q "lower_fs:"; then
    pass "status shows lower_fs"
else
    fail "status missing lower_fs"
fi

# ── Remove ──────────────────────────────────────────────────────────
echo "[Remove]"
rm "$MOUNT_POINT/renamed.txt"
if [[ ! -f "$MOUNT_POINT/renamed.txt" ]]; then
    pass "rm file"
else
    fail "rm file"
fi

rm -r "$MOUNT_POINT/subdir"
if [[ ! -d "$MOUNT_POINT/subdir" ]]; then
    pass "rm -r directory"
else
    fail "rm -r directory"
fi

# ── Summary ─────────────────────────────────────────────────────────
echo ""
echo "=== Results: $PASS/$TOTAL passed, $FAIL failed ==="
if [[ $FAIL -gt 0 ]]; then
    exit 1
fi
