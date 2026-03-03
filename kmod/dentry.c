// SPDX-License-Identifier: GPL-2.0
/*
 * dentry.c — NyFS dentry operations
 *
 * Manages the mapping between nyfs dentries and their corresponding
 * dentries in the lower filesystem.  d_revalidate ensures cache coherence;
 * d_release frees the per-dentry tracking info.
 *
 * Replaces: CachingBackend TTL checks (cache.cpp) — the kernel dcache
 * performs LRU eviction and revalidation natively.
 */

#include "nyfs.h"

/*
 * d_revalidate — check if the nyfs dentry is still valid by asking the
 * lower filesystem.  If the lower dentry has been invalidated (e.g. by
 * another process modifying files directly on the lower mount), we return
 * 0 to force a fresh lookup.
 *
 * This is the kernel's built-in answer to the FUSE CachingBackend TTL.
 */
static int nyfs_d_revalidate(struct dentry *dentry, unsigned int flags)
{
	struct nyfs_dentry_info *info = NYFS_D(dentry);
	struct dentry *lower_dentry;

	if (!info)
		return 0;  /* no lower info → force re-lookup */

	lower_dentry = info->lower_path.dentry;
	if (!lower_dentry)
		return 0;

	/* If the lower dentry was unhashed, ours is stale too */
	if (d_unhashed(lower_dentry))
		return 0;

	/*
	 * If the lower dentry has its own d_revalidate (e.g. NFS),
	 * delegate to it so network filesystems work as a lower layer.
	 */
	if (lower_dentry->d_op && lower_dentry->d_op->d_revalidate)
		return lower_dentry->d_op->d_revalidate(lower_dentry, flags);

	return 1;  /* valid */
}

/*
 * d_release — free per-dentry private data when the dentry is finally
 * destroyed.
 */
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
	.d_revalidate	= nyfs_d_revalidate,
	.d_release	= nyfs_d_release,
};
