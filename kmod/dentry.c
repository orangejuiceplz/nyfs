// SPDX-License-Identifier: GPL-2.0
#include "nyfs.h"

static int nyfs_d_revalidate(struct dentry *dentry, unsigned int flags)
{
struct nyfs_dentry_info *info = NYFS_D(dentry);
struct dentry *lower_dentry;

if (!info)
return 0;

lower_dentry = info->lower_path.dentry;
if (!lower_dentry)
return 0;

if (d_unhashed(lower_dentry))
return 0;

/* delegate to lower d_revalidate (e.g. NFS) */
if (lower_dentry->d_op && lower_dentry->d_op->d_revalidate)
return lower_dentry->d_op->d_revalidate(lower_dentry, flags);

return 1;
}

static void nyfs_d_release(struct dentry *dentry)
{
struct nyfs_dentry_info *info = NYFS_D(dentry);

if (info) {
path_put(&info->lower_path);
kfree(info);
dentry->d_fsdata = NULL;
}
}

const struct dentry_operations nyfs_dops = {
.d_revalidate= nyfs_d_revalidate,
.d_release= nyfs_d_release,
};
