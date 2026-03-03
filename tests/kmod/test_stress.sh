#!/bin/bash
# test_stress.sh — stress / performance tests for nyfs kernel module
#
# Optional deps: fio, fsx (from xfstests-dev)
# Usage: sudo ./tests/kmod/test_stress.sh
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

echo "=== NyFS Kernel Module Stress Tests ==="

lsmod | grep -q "^nyfs " || insmod "$KMOD_DIR/nyfs.ko"
mount -t nyfs "$LOWER_DIR" "$MOUNT_POINT"

# ── dd sequential write/read ────────────────────────────────────────
echo "[dd sequential I/O]"
dd if=/dev/zero of="$MOUNT_POINT/dd_test" bs=1M count=64 conv=fdatasync 2>/dev/null
if [[ -f "$MOUNT_POINT/dd_test" ]]; then
    SIZE=$(stat -c %s "$MOUNT_POINT/dd_test")
    if [[ "$SIZE" -eq $((64 * 1024 * 1024)) ]]; then
        pass "dd write 64MB"
    else
        fail "dd write size mismatch ($SIZE)"
    fi
else
    fail "dd write"
fi

dd if="$MOUNT_POINT/dd_test" of=/dev/null bs=1M 2>/dev/null
pass "dd read 64MB"

rm "$MOUNT_POINT/dd_test" 2>/dev/null || true

# ── Many small files ────────────────────────────────────────────────
echo "[Many small files]"
mkdir -p "$MOUNT_POINT/stress"
for i in $(seq 1 500); do
    echo "file $i" > "$MOUNT_POINT/stress/file_$i.txt"
done

COUNT=$(ls "$MOUNT_POINT/stress/" | wc -l)
if [[ "$COUNT" -eq 500 ]]; then
    pass "create 500 files"
else
    fail "create 500 files (got $COUNT)"
fi

rm -rf "$MOUNT_POINT/stress"
if [[ ! -d "$MOUNT_POINT/stress" ]]; then
    pass "remove 500 files"
else
    fail "remove 500 files"
fi

# ── Concurrent I/O ──────────────────────────────────────────────────
echo "[Concurrent I/O]"
for i in $(seq 1 8); do
    (
        for j in $(seq 1 50); do
            echo "worker $i iteration $j" > "$MOUNT_POINT/concurrent_${i}_${j}.txt"
            cat "$MOUNT_POINT/concurrent_${i}_${j}.txt" >/dev/null
            rm "$MOUNT_POINT/concurrent_${i}_${j}.txt" 2>/dev/null || true
        done
    ) &
done
wait
pass "8 concurrent workers × 50 iterations"

# ── fio (if available) ──────────────────────────────────────────────
if command -v fio &>/dev/null; then
    echo "[fio random I/O]"
    fio --name=nyfs_test \
        --directory="$MOUNT_POINT" \
        --rw=randrw \
        --bs=4k \
        --size=16M \
        --numjobs=4 \
        --runtime=10 \
        --time_based \
        --group_reporting \
        --output=/dev/null \
        2>/dev/null
    if [[ $? -eq 0 ]]; then
        pass "fio random 4K read/write"
    else
        fail "fio random 4K read/write"
    fi
    rm -f "$MOUNT_POINT"/nyfs_test* 2>/dev/null
else
    echo "  SKIP: fio not installed"
fi

# ── Mount/unmount cycles ────────────────────────────────────────────
echo "[Mount/unmount cycles]"
umount "$MOUNT_POINT"
for i in $(seq 1 5); do
    mount -t nyfs "$LOWER_DIR" "$MOUNT_POINT"
    echo "cycle $i" > "$MOUNT_POINT/cycle.txt"
    cat "$MOUNT_POINT/cycle.txt" >/dev/null
    umount "$MOUNT_POINT"
done
mount -t nyfs "$LOWER_DIR" "$MOUNT_POINT"
pass "5 mount/unmount cycles"

# ── Summary ─────────────────────────────────────────────────────────
echo ""
echo "=== Results: $PASS/$TOTAL passed, $FAIL failed ==="
[[ $FAIL -eq 0 ]]
