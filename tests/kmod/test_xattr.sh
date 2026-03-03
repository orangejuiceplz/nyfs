#!/bin/bash
# test_xattr.sh — extended attribute tests for nyfs kernel module
#
# Requires: attr package (setfattr / getfattr)
# Usage: sudo ./tests/kmod/test_xattr.sh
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

# Check for required tools
if ! command -v setfattr &>/dev/null || ! command -v getfattr &>/dev/null; then
    echo "SKIP: setfattr/getfattr not installed (install 'attr' package)"
    exit 0
fi

echo "=== NyFS Kernel Module Xattr Tests ==="

lsmod | grep -q "^nyfs " || insmod "$KMOD_DIR/nyfs.ko"
mount -t nyfs "$LOWER_DIR" "$MOUNT_POINT"

# Create a test file
echo "xattr test" > "$MOUNT_POINT/xtest.txt"

echo "[Set and get xattr]"
setfattr -n user.test -v "hello" "$MOUNT_POINT/xtest.txt"
VAL=$(getfattr -n user.test --only-values "$MOUNT_POINT/xtest.txt" 2>/dev/null)
if [[ "$VAL" == "hello" ]]; then
    pass "set + get xattr"
else
    fail "set + get xattr (got: '$VAL')"
fi

echo "[List xattrs]"
LIST=$(getfattr "$MOUNT_POINT/xtest.txt" 2>/dev/null)
if echo "$LIST" | grep -q "user.test"; then
    pass "list xattrs"
else
    fail "list xattrs"
fi

echo "[Remove xattr]"
setfattr -x user.test "$MOUNT_POINT/xtest.txt"
if getfattr -n user.test "$MOUNT_POINT/xtest.txt" 2>/dev/null; then
    fail "xattr still present after remove"
else
    pass "remove xattr"
fi

echo "[Passthrough to lower]"
setfattr -n user.passthrough -v "lower" "$MOUNT_POINT/xtest.txt"
LOWER_VAL=$(getfattr -n user.passthrough --only-values "$LOWER_DIR/xtest.txt" 2>/dev/null)
if [[ "$LOWER_VAL" == "lower" ]]; then
    pass "xattr visible in lower fs"
else
    fail "xattr not visible in lower fs"
fi

# ── Summary ─────────────────────────────────────────────────────────
echo ""
echo "=== Results: $PASS/$TOTAL passed, $FAIL failed ==="
[[ $FAIL -eq 0 ]]
