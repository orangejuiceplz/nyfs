# nyfs

FUSE3 filesystem with swappable backends, written in C++20.

## Features

- Memory and local disk backends
- Runtime backend selection (`--backend=memory` / `--backend=local`)
- TOML configuration (`~/.nyfs/config.toml`)
- Extended attributes (xattr)
- Symlinks and hard links
- Trash / soft-delete (`.Trash/` virtual directory)
- Read-only mount mode
- Metadata caching (LRU + TTL)
- Status monitoring (virtual `/.nyfs_status` file + Unix socket)
- Access control enforcement (`default_permissions`)
- Signal handling (graceful shutdown on SIGINT/SIGTERM)

## Build

```
cmake -B build -G Ninja
cmake --build build
```

## Usage

```
# Mount with local backend (default)
./build/nyfs ~/nyfs

# Mount with memory backend
./build/nyfs ~/nyfs --backend=memory

# Mount with specific data directory
./build/nyfs ~/nyfs --backend=local --data-dir=~/.nyfs/data

# Unmount
fusermount3 -u ~/nyfs
```

Or use the convenience scripts:

```
bash scripts/mount.sh ~/nyfs --backend=memory
bash scripts/unmount.sh ~/nyfs
```

## Configuration

`~/.nyfs/config.toml`

```toml
[general]
backend = "local"
log_level = "info"
read_only = false
no_trash = false
no_access_check = false

[local]
data_dir = "~/.nyfs/data"

[cache]
enabled = true
max_entries = 10000
ttl = 60

[socket]
enabled = true
path = "~/.nyfs/nyfs.sock"
```

## CLI Flags

| Flag | Description |
|------|-------------|
| `--backend=TYPE` | `memory` or `local` (default: `local`) |
| `--data-dir=PATH` | Local backend data directory |
| `--config=PATH` | Config file path |
| `--log-level=LEVEL` | `debug`, `info`, `warn`, `error` |
| `--read-only` | Mount read-only (all writes return EROFS) |
| `--no-trash` | Disable trash / soft-delete |
| `--no-cache` | Disable metadata cache |
| `--no-access-check` | Disable permission enforcement |
| `--no-socket` | Disable status Unix socket |

## Status Socket

Query the running filesystem via Unix socket:

```
echo STATUS | socat - UNIX-CONNECT:~/.nyfs/nyfs.sock
echo CACHE | socat - UNIX-CONNECT:~/.nyfs/nyfs.sock
echo HANDLES | socat - UNIX-CONNECT:~/.nyfs/nyfs.sock
echo RELOAD | socat - UNIX-CONNECT:~/.nyfs/nyfs.sock
```

## Testing

Unit tests:

```
cmake --build build
cd build && ctest --output-on-failure
```

Integration tests:

```
bash tests/test_mount.sh
```

## Architecture

```
┌────────────┐    ┌──────────────┐    ┌─────────────┐
│   FUSE     │───>│ CachingLayer │───>│   Backend   │
│  Callbacks │    │  (optional)  │    │  (abstract) │
└────────────┘    └──────────────┘    └──────┬──────┘
                                             │
                          ┌──────────────────┼──────────────────┐
                          │                  │                  │
                   ┌──────┴──────┐   ┌──────┴──────┐   ┌──────┴──────┐
                   │MemoryBackend│   │LocalBackend  │   │GDriveBackend│
                   │  (RAM disk) │   │(POSIX calls) │   │   (stub)    │
                   └─────────────┘   └─────────────┘   └─────────────┘
```

- **FsContext**: Owns the backend + handle table, stored in `fuse_context->private_data`
- **HandleTable**: Thread-safe file handle tracking with monotonic IDs
- **Trash**: Soft-delete to `.Trash/` with timestamped entries
- **StatusSocket**: Unix domain socket for runtime monitoring
- **Config**: TOML configuration with CLI override support
