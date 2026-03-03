#pragma once

#include <fuse3/fuse.h>

extern "C" {

int nyfs_getattr(const char* path, struct stat* stbuf, struct fuse_file_info* fi);
int nyfs_readdir(const char* path, void* buf, fuse_fill_dir_t filler,
                 off_t offset, struct fuse_file_info* fi,
                 enum fuse_readdir_flags flags);
int nyfs_open(const char* path, struct fuse_file_info* fi);
int nyfs_read(const char* path, char* buf, size_t size, off_t offset,
              struct fuse_file_info* fi);
int nyfs_release(const char* path, struct fuse_file_info* fi);
int nyfs_statfs(const char* path, struct statvfs* stbuf);
int nyfs_readlink(const char* path, char* buf, size_t size);

}

extern const fuse_operations nyfs_oper;
