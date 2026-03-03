#include "nyfs/fuse_ops.h"
#include "nyfs/fs_context.h"
#include "nyfs/memory_backend.h"

#include <spdlog/spdlog.h>

#include <cstddef>
#include <memory>
#include <unistd.h>

struct NyfsConfig {
    int read_only;
    int no_trash;
};

#define NYFS_OPT(t, p) { t, offsetof(NyfsConfig, p), 1 }

static const fuse_opt nyfs_opts[] = {
    NYFS_OPT("--read-only", read_only),
    NYFS_OPT("--no-trash", no_trash),
    FUSE_OPT_END
};

int main(int argc, char* argv[]) {
    fuse_args args = FUSE_ARGS_INIT(argc, argv);
    NyfsConfig conf{};

    fuse_opt_parse(&args, &conf, nyfs_opts, nullptr);

    spdlog::info("NyFS v0.3.0");
    if (conf.read_only)
        spdlog::info("read-only mode");
    if (conf.no_trash)
        spdlog::info("trash disabled");

    auto backend = std::make_unique<nyfs::MemoryBackend>(getuid(), getgid());
    auto ctx = std::make_unique<nyfs::FsContext>(std::move(backend), conf.read_only, conf.no_trash);

    int ret = fuse_main(args.argc, args.argv, &nyfs_oper, ctx.get());
    fuse_opt_free_args(&args);
    return ret;
}
