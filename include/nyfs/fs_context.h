#pragma once

#include "nyfs/backend.h"
#include "nyfs/handle_table.h"

#include <chrono>
#include <memory>

namespace nyfs {

class FsContext {
public:
    FsContext(std::unique_ptr<Backend> backend, bool read_only);

    Backend* backend() { return backend_.get(); }
    HandleTable& handles() { return handles_; }
    bool read_only() const { return read_only_; }

    std::chrono::steady_clock::time_point start_time() const { return start_time_; }

    static FsContext* get();

private:
    std::unique_ptr<Backend> backend_;
    HandleTable handles_;
    bool read_only_;
    std::chrono::steady_clock::time_point start_time_;
};

} // namespace nyfs
