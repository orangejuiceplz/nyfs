#pragma once

#include "nyfs/backend.h"
#include "nyfs/handle_table.h"

#include <chrono>
#include <memory>
#include <string>

namespace nyfs {

class FsContext {
public:
    FsContext(std::unique_ptr<Backend> backend, bool read_only, bool no_trash);

    Backend* backend() { return backend_.get(); }
    HandleTable& handles() { return handles_; }
    bool read_only() const { return read_only_; }
    bool no_trash() const { return no_trash_; }

    void set_backend_name(const std::string& name) { backend_name_ = name; }
    const std::string& backend_name() const { return backend_name_; }

    std::chrono::steady_clock::time_point start_time() const { return start_time_; }

    static FsContext* get();

private:
    std::unique_ptr<Backend> backend_;
    HandleTable handles_;
    bool read_only_;
    bool no_trash_;
    std::string backend_name_;
    std::chrono::steady_clock::time_point start_time_;
};

} // namespace nyfs
