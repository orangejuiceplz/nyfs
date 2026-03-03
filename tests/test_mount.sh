#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
BINARY="${SCRIPT_DIR}/../build/nyfs"
MOUNT="$(mktemp -d /tmp/nyfs_integration_XXXXXX)"
PASS=0
FAIL=0

cleanup() {
    fusermount3 -u "$MOUNT" 2>/dev/null || true
    rmdir "$MOUNT" 2>/dev/null || true
}
trap cleanup EXIT

ok() { echo "  PASS: $1"; ((PASS++)); }
fail() { echo "  FAIL: $1"; ((FAIL++)); }
check() { if eval "$2"; then ok "$1"; else fail "$1"; fi }

run_tests() {
    local backend="$1"
    echo "=== Testing backend: $backend ==="

    if [[ "$backend" == "memory" ]]; then
        "$BINARY" "$MOUNT" -f --backend=memory --no-access-check &
    else
        local data_dir
        data_dir="$(mktemp -d /tmp/nyfs_data_XXXXXX)"
        "$BINARY" "$MOUNT" -f --backend=local --data-dir="$data_dir" --no-access-check &
    fi
    local pid=$!
    sleep 1

    if ! kill -0 "$pid" 2>/dev/null; then
        fail "mount ($backend)"
        return
    fi
    ok "mount"

    check "create file" "echo 'hello world' > '$MOUNT/test.txt'"
    check "read file" "[[ \$(cat '$MOUNT/test.txt') == 'hello world' ]]"
    check "stat file" "stat '$MOUNT/test.txt' >/dev/null 2>&1"

    check "mkdir" "mkdir -p '$MOUNT/subdir'"
    check "ls dir" "ls '$MOUNT/subdir' >/dev/null 2>&1"

    check "cp file" "cp '$MOUNT/test.txt' '$MOUNT/subdir/copy.txt'"
    check "read copy" "[[ \$(cat '$MOUNT/subdir/copy.txt') == 'hello world' ]]"

    check "rename" "mv '$MOUNT/subdir/copy.txt' '$MOUNT/subdir/moved.txt'"
    check "read renamed" "[[ \$(cat '$MOUNT/subdir/moved.txt') == 'hello world' ]]"

    check "symlink" "ln -s test.txt '$MOUNT/sym.txt'"
    check "readlink" "[[ \$(readlink '$MOUNT/sym.txt') == 'test.txt' ]]"

    check "hardlink" "ln '$MOUNT/test.txt' '$MOUNT/hard.txt'"
    check "read hardlink" "[[ \$(cat '$MOUNT/hard.txt') == 'hello world' ]]"

    check "truncate" "truncate -s 5 '$MOUNT/test.txt'"
    check "truncate size" "[[ \$(stat -c%s '$MOUNT/test.txt') == 5 ]]"

    check "rm file" "rm '$MOUNT/subdir/moved.txt'"
    check "rmdir" "rmdir '$MOUNT/subdir'"

    check "status file" "cat '$MOUNT/.nyfs_status' >/dev/null 2>&1"
    check "status has backend" "grep -q 'backend: $backend' '$MOUNT/.nyfs_status'"

    check "df" "df '$MOUNT' >/dev/null 2>&1"

    fusermount3 -u "$MOUNT"
    wait "$pid" 2>/dev/null || true
    ok "unmount"
    echo
}

if [[ ! -x "$BINARY" ]]; then
    echo "ERROR: binary not found at $BINARY"
    echo "Run: cmake -B build -G Ninja && cmake --build build"
    exit 1
fi

run_tests memory
run_tests local

echo "=== Results ==="
echo "  Passed: $PASS"
echo "  Failed: $FAIL"
[[ $FAIL -eq 0 ]] && echo "  ALL TESTS PASSED" || echo "  SOME TESTS FAILED"
exit $FAIL
