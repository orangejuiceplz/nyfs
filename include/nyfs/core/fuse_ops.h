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
int nyfs_write(const char* path, const char* buf, size_t size, off_t offset,
               struct fuse_file_info* fi);
int nyfs_release(const char* path, struct fuse_file_info* fi);
int nyfs_create(const char* path, mode_t mode, struct fuse_file_info* fi);
int nyfs_truncate(const char* path, off_t size, struct fuse_file_info* fi);
int nyfs_mkdir(const char* path, mode_t mode);
int nyfs_unlink(const char* path);
int nyfs_rmdir(const char* path);
int nyfs_rename(const char* from, const char* to, unsigned int flags);
int nyfs_chmod(const char* path, mode_t mode, struct fuse_file_info* fi);
int nyfs_utimens(const char* path, const struct timespec tv[2], struct fuse_file_info* fi);
int nyfs_symlink(const char* target, const char* linkpath);
int nyfs_readlink(const char* path, char* buf, size_t size);
int nyfs_link(const char* oldpath, const char* newpath);
int nyfs_fsync(const char* path, int datasync, struct fuse_file_info* fi);
int nyfs_flush(const char* path, struct fuse_file_info* fi);
int nyfs_statfs(const char* path, struct statvfs* stbuf);
int nyfs_setxattr(const char* path, const char* name, const char* value,
                  size_t size, int flags);
int nyfs_getxattr(const char* path, const char* name, char* value, size_t size);
int nyfs_listxattr(const char* path, char* list, size_t size);
int nyfs_removexattr(const char* path, const char* name);
int nyfs_access(const char* path, int mask);

}

extern const fuse_operations nyfs_oper;
