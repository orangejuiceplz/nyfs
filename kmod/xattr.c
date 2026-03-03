// SPDX-License-Identifier: GPL-2.0
/*
 * xattr.c — NyFS extended attribute handlers
 *
 * A single catch-all xattr handler that passes through all xattr
 * namespaces (user.*, security.*, trusted.*, system.*) to the lower
 * filesystem.
 *
 * Maps to: nyfs_setxattr, nyfs_getxattr, nyfs_removexattr in
 *          fuse_ops.cpp:309-334, which delegated to LocalBackend's
 *          lsetxattr / lgetxattr / lremovexattr wrappers.
 */

#include "nyfs.h"

#include <linux/xattr.h>

/* ═══════════════════════════════════════════════════════════════════════════
 *  get — retrieve an extended attribute
 *
 *  Maps to nyfs_getxattr in fuse_ops.cpp:319-320.
 * ═══════════════════════════════════════════════════════════════════════════ */

static int nyfs_xattr_get(const struct xattr_handler *handler,
			  struct dentry *dentry, struct inode *inode,
			  const char *name, void *buffer, size_t size)
{
	struct dentry *lower_dentry = nyfs_lower_dentry(dentry);

	if (!d_inode(lower_dentry))
		return -ENODATA;

	return vfs_getxattr(NULL, lower_dentry, name, buffer, size);
}

/* ═══════════════════════════════════════════════════════════════════════════
 *  set — set or remove an extended attribute
 *
 *  Maps to nyfs_setxattr (fuse_ops.cpp:309-316) and
 *         nyfs_removexattr (fuse_ops.cpp:326-332).
 *
 *  When value == NULL, this is a remove operation.
 *  Checks read_only and protected path before modifying.
 * ═══════════════════════════════════════════════════════════════════════════ */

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

	/* Block xattr modification on protected files */
	if (dentry->d_name.len == NYFS_STATUS_FILE_LEN &&
	    !strncmp(dentry->d_name.name, NYFS_STATUS_FILE,
		     NYFS_STATUS_FILE_LEN))
		return -EACCES;

	if (!d_inode(lower_dentry))
		return -ENODATA;

	if (!value)
		return vfs_removexattr(NULL, lower_dentry, name);

	return vfs_setxattr(NULL, lower_dentry, name, value, size, flags);
}

/* ═══════════════════════════════════════════════════════════════════════════
 *  Handler registration
 *
 *  A catch-all handler with prefix "" matches all xattr namespaces.
 *  Registered on the superblock in nyfs_fill_super() via sb->s_xattr.
 * ═══════════════════════════════════════════════════════════════════════════ */

static const struct xattr_handler nyfs_xattr_handler = {
	.prefix	= "",
	.get	= nyfs_xattr_get,
	.set	= nyfs_xattr_set,
};

const struct xattr_handler * const nyfs_xattr_handlers[] = {
	&nyfs_xattr_handler,
	NULL,
};
