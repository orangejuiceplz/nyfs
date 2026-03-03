// SPDX-License-Identifier: GPL-2.0
#include "nyfs.h"

#include <linux/xattr.h>

static int nyfs_xattr_get(const struct xattr_handler *handler,
  struct dentry *dentry, struct inode *inode,
  const char *name, void *buffer, size_t size)
{
struct dentry *lower_dentry = nyfs_lower_dentry(dentry);

if (!d_inode(lower_dentry))
return -ENODATA;

return vfs_getxattr(NULL, lower_dentry, name, buffer, size);
}

static int nyfs_xattr_set(const struct xattr_handler *handler,
  struct mnt_idmap *idmap,
  struct dentry *dentry, struct inode *inode,
  const char *name, const void *value,
  size_t size, int flags)
{
struct nyfs_sb_info *sbi = NYFS_SB(dentry->d_sb);
struct dentry *lower_dentry = nyfs_lower_dentry(dentry);

if (sbi->read_only)
return -EROFS;

if (dentry->d_name.len == NYFS_STATUS_FILE_LEN &&
    !strncmp(dentry->d_name.name, NYFS_STATUS_FILE,
     NYFS_STATUS_FILE_LEN))
return -EACCES;

if (!d_inode(lower_dentry))
return -ENODATA;

/* value == NULL means remove */
if (!value)
return vfs_removexattr(NULL, lower_dentry, name);

return vfs_setxattr(NULL, lower_dentry, name, value, size, flags);
}

/* prefix="" catches all xattr namespaces */
static const struct xattr_handler nyfs_xattr_handler = {
.prefix= "",
.get= nyfs_xattr_get,
.set= nyfs_xattr_set,
};

const struct xattr_handler * const nyfs_xattr_handlers[] = {
&nyfs_xattr_handler,
NULL,
};
