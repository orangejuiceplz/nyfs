/* SPDX-License-Identifier: GPL-2.0 */
/*
 * nyfs.h — NyFS stackable passthrough filesystem kernel module
 *
 * Core data structure definitions and inline helpers.
 * Every kernel source file in kmod/ includes this header.
 */
#ifndef NYFS_H
#define NYFS_H

#include <linux/dcache.h>
#include <linux/fs.h>
#include <linux/mount.h>
#include <linux/namei.h>
#include <linux/path.h>
#include <linux/slab.h>
#include <linux/types.h>

#include "../shared/nyfs_constants.h"

/* ─── Per-superblock info (one per mount) ───────────────────────────────── */
/*
 * Maps to FsContext in the FUSE codebase (include/nyfs/core/fs_context.h).
 * Holds mount-wide configuration and a reference to the lower filesystem.
 */
struct nyfs_sb_info {
	struct super_block	*lower_sb;
	struct path		lower_path;	/* mount point of lower fs */

	/* Mount options — mirror the FUSE --read-only / --no-trash / etc. */
	unsigned int		read_only:1;
	unsigned int		no_trash:1;
	unsigned int		no_access_check:1;

	/* Runtime state */
	ktime_t			start_time;
	atomic_long_t		open_count;	/* open file handles */

	/* Virtual .nyfs_status inode (created at mount time) */
	struct inode		*status_inode;

	/* procfs entries */
	struct proc_dir_entry	*proc_dir;
};

/* ─── Per-inode info ────────────────────────────────────────────────────── */
/*
 * Maps to Inode in the FUSE codebase (include/nyfs/core/inode.h).
 * In the kernel version this is just a shim — the lower filesystem owns
 * the actual data, timestamps, xattrs, etc.
 *
 * vfs_inode MUST be last — we use container_of() to go from the embedded
 * VFS inode back to this wrapper struct.
 */
struct nyfs_inode_info {
	struct inode		*lower_inode;
	struct inode		vfs_inode;	/* must be last */
};

/* ─── Per-open-file info ────────────────────────────────────────────────── */
/*
 * Maps to HandleTable::HandleInfo in the FUSE codebase.
 * The kernel's struct file lifecycle replaces the HandleTable entirely.
 */
struct nyfs_file_info {
	struct file		*lower_file;
};

/* ─── Per-dentry info ───────────────────────────────────────────────────── */
/*
 * No FUSE equivalent — FUSE doesn't expose dentries.
 * Links each nyfs dentry to its corresponding dentry in the lower fs.
 */
struct nyfs_dentry_info {
	struct path		lower_path;
};

/* ─── Accessor macros ───────────────────────────────────────────────────── */

static inline struct nyfs_sb_info *NYFS_SB(struct super_block *sb)
{
	return (struct nyfs_sb_info *)sb->s_fs_info;
}

static inline struct nyfs_inode_info *NYFS_I(struct inode *inode)
{
	return container_of(inode, struct nyfs_inode_info, vfs_inode);
}

static inline struct nyfs_file_info *NYFS_F(struct file *file)
{
	return (struct nyfs_file_info *)file->private_data;
}

static inline struct nyfs_dentry_info *NYFS_D(struct dentry *dentry)
{
	return (struct nyfs_dentry_info *)dentry->d_fsdata;
}

/* ─── Lower object accessors ───────────────────────────────────────────── */

static inline struct inode *nyfs_lower_inode(struct inode *inode)
{
	return NYFS_I(inode)->lower_inode;
}

static inline struct file *nyfs_lower_file(struct file *file)
{
	return NYFS_F(file)->lower_file;
}

static inline struct dentry *nyfs_lower_dentry(struct dentry *dentry)
{
	return NYFS_D(dentry)->lower_path.dentry;
}

static inline struct vfsmount *nyfs_lower_mnt(struct dentry *dentry)
{
	return NYFS_D(dentry)->lower_path.mnt;
}

static inline struct path *nyfs_lower_path_ptr(struct dentry *dentry)
{
	return &NYFS_D(dentry)->lower_path;
}

/* ─── Inode helpers ─────────────────────────────────────────────────────── */

/*
 * Copy attributes from the lower inode into this inode.
 * Called after any operation that may have changed lower inode metadata.
 */
static inline void nyfs_copy_inode_attrs(struct inode *dest,
					 struct inode *src)
{
	dest->i_mode	= src->i_mode;
	dest->i_uid	= src->i_uid;
	dest->i_gid	= src->i_gid;
	dest->i_size	= i_size_read(src);
	dest->i_atime	= src->i_atime;
	dest->i_mtime	= src->i_mtime;
	dest->i_ctime	= src->i_ctime;
	dest->i_blocks	= src->i_blocks;
	dest->i_nlink	= src->i_nlink;
}

/*
 * Determine which inode/file ops to assign based on inode mode.
 */
void nyfs_set_inode_ops(struct inode *inode);

/* ─── Inode allocation (slab) ───────────────────────────────────────────── */

extern struct kmem_cache *nyfs_inode_cache;

struct inode *nyfs_iget(struct super_block *sb, struct inode *lower_inode);

/* ─── Operations struct declarations ────────────────────────────────────── */

/* inode_operations */
extern const struct inode_operations nyfs_dir_iops;
extern const struct inode_operations nyfs_file_iops;
extern const struct inode_operations nyfs_symlink_iops;

/* file_operations */
extern const struct file_operations nyfs_dir_fops;
extern const struct file_operations nyfs_file_fops;

/* super_operations */
extern const struct super_operations nyfs_sops;

/* dentry_operations */
extern const struct dentry_operations nyfs_dops;

/* xattr handlers */
extern const struct xattr_handler * const nyfs_xattr_handlers[];

/* ─── Status file ───────────────────────────────────────────────────────── */

extern const struct file_operations nyfs_status_fops;
extern const struct inode_operations nyfs_status_iops;

int nyfs_status_create_inode(struct super_block *sb);
int nyfs_proc_register(struct nyfs_sb_info *sbi);
void nyfs_proc_unregister(struct nyfs_sb_info *sbi);

/* ─── Trash ─────────────────────────────────────────────────────────────── */

int nyfs_trash_move(struct inode *dir, struct dentry *dentry);
int nyfs_trash_permanent_delete(struct inode *dir, struct dentry *dentry);
bool nyfs_is_trash_dentry(struct dentry *dentry);

/* ─── GDrive stub ───────────────────────────────────────────────────────── */

int nyfs_gdrive_init(void);
void nyfs_gdrive_exit(void);

/* ─── Filesystem type ───────────────────────────────────────────────────── */

extern struct file_system_type nyfs_fs_type;

/* ─── Module info ───────────────────────────────────────────────────────── */

#define NYFS_MODULE_NAME  "nyfs"
#define NYFS_MODULE_DESC  "NyFS stackable passthrough filesystem"

#endif /* NYFS_H */
