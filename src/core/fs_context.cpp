#include "nyfs/core/fs_context.h"
#include "nyfs/backend/cache.h"

#include <fuse3/fuse.h>

namespace nyfs {

FsContext::FsContext(std::unique_ptr<Backend> backend, bool read_only, bool no_trash,
                     bool no_access_check)
    : backend_(std::move(backend)),
      read_only_(read_only),
      no_trash_(no_trash),
      no_access_check_(no_access_check),
      start_time_(std::chrono::steady_clock::now()) {}

Backend* FsContext::raw_backend() {
    if (auto* cache = dynamic_cast<CachingBackend*>(backend_.get()))
        return cache->inner();
    return backend_.get();
}

FsContext* FsContext::get() {
    return static_cast<FsContext*>(fuse_get_context()->private_data);
}

} // namespace nyfs
