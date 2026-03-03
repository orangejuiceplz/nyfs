#include "nyfs/util/status_socket.h"
#include "nyfs/backend/cache.h"
#include "nyfs/core/fs_context.h"
#include "nyfs/backend/memory_backend.h"

#include <spdlog/spdlog.h>

#include <chrono>
#include <cstring>
#include <format>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

namespace nyfs {

StatusSocket::StatusSocket(const std::filesystem::path& sock_path, FsContext* ctx)
    : sock_path_(sock_path), ctx_(ctx) {}

StatusSocket::~StatusSocket() {
    stop();
}

void StatusSocket::start() {
    listen_fd_ = ::socket(AF_UNIX, SOCK_STREAM, 0);
    if (listen_fd_ < 0) {
        spdlog::error("status socket: socket() failed: {}", strerror(errno));
        return;
    }

    ::unlink(sock_path_.c_str());

    struct sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, sock_path_.c_str(), sizeof(addr.sun_path) - 1);

    if (::bind(listen_fd_, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) < 0) {
        spdlog::error("status socket: bind() failed: {}", strerror(errno));
        ::close(listen_fd_);
        listen_fd_ = -1;
        return;
    }

    if (::listen(listen_fd_, 4) < 0) {
        spdlog::error("status socket: listen() failed: {}", strerror(errno));
        ::close(listen_fd_);
        listen_fd_ = -1;
        return;
    }

    spdlog::info("status socket: {}", sock_path_.string());
    thread_ = std::jthread([this](std::stop_token token) { run(token); });
}

void StatusSocket::stop() {
    if (thread_.joinable())
        thread_.request_stop();
    if (listen_fd_ >= 0) {
        ::shutdown(listen_fd_, SHUT_RDWR);
        ::close(listen_fd_);
        listen_fd_ = -1;
    }
    if (thread_.joinable())
        thread_.join();
    ::unlink(sock_path_.c_str());
}

void StatusSocket::run(std::stop_token token) {
    while (!token.stop_requested()) {
        pollfd pfd{listen_fd_, POLLIN, 0};
        int rc = ::poll(&pfd, 1, 500); // 500ms poll timeout
        if (rc <= 0 || !(pfd.revents & POLLIN))
            continue;

        int client = ::accept(listen_fd_, nullptr, nullptr);
        if (client < 0) continue;

        char buf[256]{};
        ssize_t n = ::recv(client, buf, sizeof(buf) - 1, 0);
        if (n > 0) {
            while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r')) --n;
            buf[n] = '\0';
            auto response = handle_command(buf);
            ::send(client, response.data(), response.size(), MSG_NOSIGNAL);
        }

        ::close(client);
    }
}

std::string StatusSocket::handle_command(const std::string& cmd) {
    if (cmd == "STATUS") {
        auto uptime = std::chrono::steady_clock::now() - ctx_->start_time();
        auto secs = std::chrono::duration_cast<std::chrono::seconds>(uptime).count();

        size_t inode_count = 0;
        auto* raw = ctx_->raw_backend();
        if (auto* mem = dynamic_cast<MemoryBackend*>(raw))
            inode_count = mem->inode_count();

        return std::format(
            "backend: {}\n"
            "uptime: {}s\n"
            "open_handles: {}\n"
            "inodes: {}\n"
            "read_only: {}\n"
            "trash: {}\n",
            ctx_->backend_name(), secs, ctx_->handles().count(),
            inode_count, ctx_->read_only(), !ctx_->no_trash());
    }

    if (cmd == "HANDLES") {
        return std::format("open_handles: {}\n", ctx_->handles().count());
    }

    if (cmd == "CACHE") {
        if (auto* cache = dynamic_cast<CachingBackend*>(ctx_->backend())) {
            auto s = cache->stats();
            uint64_t total = s.hits + s.misses;
            double ratio = total > 0 ? static_cast<double>(s.hits) / total * 100.0 : 0.0;
            return std::format(
                "entries: {}\n"
                "capacity: {}\n"
                "hits: {}\n"
                "misses: {}\n"
                "hit_ratio: {:.1f}%\n",
                s.entries, s.capacity, s.hits, s.misses, ratio);
        }
        return "cache: disabled\n";
    }

    if (cmd == "RELOAD") {
        return "ok\n";
    }

    return "unknown command\ncommands: STATUS HANDLES CACHE RELOAD\n";
}

} // namespace nyfs
