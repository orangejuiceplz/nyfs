#include "nyfs/fuse_ops.h"
#include "nyfs/fs_context.h"
#include "nyfs/memory_backend.h"

#include <spdlog/spdlog.h>

#include <cstddef>
#include <memory>
#include <unistd.h>

struct NyfsConfig {
    int read_only;
};

#define NYFS_OPT(t, p) { t, offsetof(NyfsConfig, p), 1 }

static const fuse_opt nyfs_opts[] = {
    NYFS_OPT("--read-only", read_only),
    FUSE_OPT_END
};

int main(int argc, char* argv[]) {
    fuse_args args = FUSE_ARGS_INIT(argc, argv);
    NyfsConfig conf{};

    fuse_opt_parse(&args, &conf, nyfs_opts, nullptr);

    spdlog::info("NyFS v0.2.0");
    if (conf.read_only)
        spdlog::info("read-only mode");

    auto backend = std::make_unique<nyfs::MemoryBackend>(getuid(), getgid());
    auto ctx = std::make_unique<nyfs::FsContext>(std::move(backend), conf.read_only);

    int ret = fuse_main(args.argc, args.argv, &nyfs_oper, ctx.get());
    fuse_opt_free_args(&args);
    return ret;
}
