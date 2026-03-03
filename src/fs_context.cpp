#include "nyfs/fs_context.h"

#include <fuse3/fuse.h>

namespace nyfs {

FsContext::FsContext(std::unique_ptr<Backend> backend, bool read_only, bool no_trash)
    : backend_(std::move(backend)),
      read_only_(read_only),
      no_trash_(no_trash),
      start_time_(std::chrono::steady_clock::now()) {}

FsContext* FsContext::get() {
    return static_cast<FsContext*>(fuse_get_context()->private_data);
}

} // namespace nyfs
