#include "nyfs/core/fuse_ops.h"
#include "nyfs/backend/cache.h"
#include "nyfs/util/config.h"
#include "nyfs/core/fs_context.h"
#include "nyfs/backend/local_backend.h"
#include "nyfs/backend/memory_backend.h"
#include "nyfs/util/status_socket.h"

#include <spdlog/spdlog.h>

#include <chrono>
#include <csignal>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fuse3/fuse_lowlevel.h>
#include <memory>
#include <string>
#include <unistd.h>

struct NyfsConfig {
    int read_only;
    int no_trash;
    int no_cache;
    int no_access_check;
    int no_socket;
    const char* backend;
    const char* data_dir;
    const char* config_path;
    const char* log_level;
};

#define NYFS_OPT(t, p) { t, offsetof(NyfsConfig, p), 1 }
#define NYFS_OPT_STR(k, p) { k, offsetof(NyfsConfig, p), 0 }

static const fuse_opt nyfs_opts[] = {
    NYFS_OPT("--read-only", read_only),
    NYFS_OPT("--no-trash", no_trash),
    NYFS_OPT("--no-cache", no_cache),
    NYFS_OPT("--no-access-check", no_access_check),
    NYFS_OPT("--no-socket", no_socket),
    NYFS_OPT_STR("--backend=%s", backend),
    NYFS_OPT_STR("--data-dir=%s", data_dir),
    NYFS_OPT_STR("--config=%s", config_path),
    NYFS_OPT_STR("--log-level=%s", log_level),
    FUSE_OPT_END
};

static std::filesystem::path expand_home(const std::string& p) {
    if (p.starts_with("~/")) {
        const char* home = ::getenv("HOME");
        if (home) return std::filesystem::path(home) / p.substr(2);
    }
    return p;
}

static struct fuse_session* g_session = nullptr;

static void signal_handler(int) {
    if (g_session)
        fuse_session_exit(g_session);
}

int main(int argc, char* argv[]) {
    fuse_args args = FUSE_ARGS_INIT(argc, argv);
    NyfsConfig conf{};

    fuse_opt_parse(&args, &conf, nyfs_opts, nullptr);

    auto cfg_path = conf.config_path
        ? std::filesystem::path(conf.config_path)
        : nyfs::Config::default_path();
    auto cfg = nyfs::Config::load(cfg_path);

    std::string backend_name = conf.backend ? conf.backend : cfg.backend;
    bool read_only = conf.read_only || cfg.read_only;
    bool no_trash = conf.no_trash || cfg.no_trash;
    bool no_cache = conf.no_cache || cfg.no_cache;
    bool no_access_check = conf.no_access_check || cfg.no_access_check;
    bool no_socket = conf.no_socket || cfg.no_socket;

    std::string log_level_str = conf.log_level ? conf.log_level : cfg.log_level;
    if (log_level_str == "debug") spdlog::set_level(spdlog::level::debug);
    else if (log_level_str == "warn") spdlog::set_level(spdlog::level::warn);
    else if (log_level_str == "error") spdlog::set_level(spdlog::level::err);
    else spdlog::set_level(spdlog::level::info);

    spdlog::info("NyFS v0.5.0 [backend={}]", backend_name);
    if (read_only) spdlog::info("read-only mode");
    if (no_trash) spdlog::info("trash disabled");
    if (no_cache) spdlog::info("cache disabled");
    if (no_access_check) spdlog::info("access checks disabled");

    std::unique_ptr<nyfs::Backend> backend;
    if (backend_name == "memory") {
        backend = std::make_unique<nyfs::MemoryBackend>(getuid(), getgid());
    } else {
        std::string data_dir_str = conf.data_dir ? conf.data_dir : cfg.data_dir;
        if (data_dir_str.empty()) data_dir_str = "~/.nyfs/data";
        auto data_path = expand_home(data_dir_str);
        spdlog::info("data dir: {}", data_path.string());
        backend = std::make_unique<nyfs::LocalBackend>(data_path);
    }

    if (!no_cache) {
        auto ttl = std::chrono::seconds(cfg.cache_ttl);
        size_t cap = static_cast<size_t>(cfg.cache_max_entries);
        backend = std::make_unique<nyfs::CachingBackend>(
            std::move(backend), cap, ttl);
        spdlog::info("cache enabled (capacity={}, ttl={}s)", cap, cfg.cache_ttl);
    }

    auto ctx = std::make_unique<nyfs::FsContext>(
        std::move(backend), read_only, no_trash, no_access_check);
    ctx->set_backend_name(backend_name);

    if (!no_access_check) {
        fuse_opt_add_arg(&args, "-odefault_permissions");
        spdlog::info("access control enabled (default_permissions)");
    }

    std::unique_ptr<nyfs::StatusSocket> sock;
    if (!no_socket) {
        std::string sock_path_str = cfg.socket_path;
        if (sock_path_str.empty()) sock_path_str = "~/.nyfs/nyfs.sock";
        auto sock_path = expand_home(sock_path_str);
        std::filesystem::create_directories(sock_path.parent_path());
        sock = std::make_unique<nyfs::StatusSocket>(sock_path, ctx.get());
        sock->start();
    }

    struct sigaction sa{};
    sa.sa_handler = signal_handler;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, nullptr);
    sigaction(SIGTERM, &sa, nullptr);

    int ret = fuse_main(args.argc, args.argv, &nyfs_oper, ctx.get());

    if (sock) sock->stop();

    fuse_opt_free_args(&args);
    return ret;
}
