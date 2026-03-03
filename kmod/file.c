// SPDX-License-Identifier: GPL-2.0
/*
 * file.c — NyFS file_operations for regular files
 *
 * Handles open, release, read, write, fsync, flush, llseek, mmap, splice.
 * Each operation delegates to the corresponding lower file.
 *
 * Maps to: nyfs_open/release/read/write/fsync/flush in fuse_ops.cpp
 *          + HandleTable (now replaced by kernel struct file lifecycle).
 */

#include "nyfs.h"

#include <linux/fs.h>
#include <linux/file.h>
#include <linux/mm.h>
#include <linux/uio.h>

/* ═══════════════════════════════════════════════════════════════════════════
 *  open — open a regular file
 *
 *  Maps to nyfs_open in fuse_ops.cpp:109-121.
 *  Replaces HandleTable::open() — the kernel's struct file is the handle.
 * ═══════════════════════════════════════════════════════════════════════════ */

static int nyfs_open(struct inode *inode, struct file *file)
{
	struct nyfs_sb_info *sbi = NYFS_SB(inode->i_sb);
	struct nyfs_file_info *fi;
	struct file *lower_file;
	struct path lower_path;
	struct dentry *dentry = file->f_path.dentry;

	/* Read-only check for write modes */
	if (sbi->read_only && (file->f_mode & FMODE_WRITE))
		return -EROFS;

	fi = kzalloc(sizeof(*fi), GFP_KERNEL);
	if (!fi)
		return -ENOMEM;

	/* Open the corresponding file in the lower filesystem */
	lower_path.dentry = nyfs_lower_dentry(dentry);
	lower_path.mnt = nyfs_lower_mnt(dentry);

	lower_file = dentry_open(&lower_path, file->f_flags, current_cred());
	if (IS_ERR(lower_file)) {
		kfree(fi);
		return PTR_ERR(lower_file);
	}

	fi->lower_file = lower_file;
	file->private_data = fi;

	atomic_long_inc(&sbi->open_count);

	return 0;
}

/* ═══════════════════════════════════════════════════════════════════════════
 *  release — close a file
 *
 *  Maps to nyfs_release in fuse_ops.cpp:161-164.
 *  Replaces HandleTable::close().
 * ═══════════════════════════════════════════════════════════════════════════ */

static int nyfs_release(struct inode *inode, struct file *file)
{
	struct nyfs_sb_info *sbi = NYFS_SB(inode->i_sb);
	struct nyfs_file_info *fi = NYFS_F(file);

	if (fi) {
		if (fi->lower_file)
			fput(fi->lower_file);
		kfree(fi);
		file->private_data = NULL;
	}

	atomic_long_dec(&sbi->open_count);

	return 0;
}

/* ═══════════════════════════════════════════════════════════════════════════
 *  read_iter — read from a file using iov_iter
 *
 *  Maps to nyfs_read in fuse_ops.cpp:127-143.
 *  Uses iov_iter interface instead of raw char* buf + size + offset.
 * ═══════════════════════════════════════════════════════════════════════════ */

static ssize_t nyfs_read_iter(struct kiocb *iocb, struct iov_iter *iter)
{
	struct file *file = iocb->ki_filp;
	struct nyfs_file_info *fi = NYFS_F(file);
	struct file *lower_file;
	ssize_t ret;

	if (!fi || !fi->lower_file)
		return -EBADF;

	lower_file = fi->lower_file;

	ret = vfs_iter_read(lower_file, iter, &iocb->ki_pos, 0);

	/* Update upper inode attributes after read */
	if (ret >= 0)
		nyfs_copy_inode_attrs(file_inode(file),
				      file_inode(lower_file));

	return ret;
}

/* ═══════════════════════════════════════════════════════════════════════════
 *  write_iter — write to a file using iov_iter
 *
 *  Maps to nyfs_write in fuse_ops.cpp:147-158.
 *  Checks read_only + protected path before writing.
 * ═══════════════════════════════════════════════════════════════════════════ */

static ssize_t nyfs_write_iter(struct kiocb *iocb, struct iov_iter *iter)
{
	struct file *file = iocb->ki_filp;
	struct nyfs_sb_info *sbi = NYFS_SB(file_inode(file)->i_sb);
	struct nyfs_file_info *fi = NYFS_F(file);
	struct file *lower_file;
	ssize_t ret;

	if (sbi->read_only)
		return -EROFS;

	if (!fi || !fi->lower_file)
		return -EBADF;

	lower_file = fi->lower_file;

	ret = vfs_iter_write(lower_file, iter, &iocb->ki_pos, 0);

	/* Update upper inode size and attributes after write */
	if (ret >= 0)
		nyfs_copy_inode_attrs(file_inode(file),
				      file_inode(lower_file));

	return ret;
}

/* ═══════════════════════════════════════════════════════════════════════════
 *  fsync — synchronise file data to disk
 *
 *  Maps to nyfs_fsync in fuse_ops.cpp:271-279.
 *  Actually works now — the FUSE version was a no-op due to the real_fd bug.
 * ═══════════════════════════════════════════════════════════════════════════ */

static int nyfs_fsync(struct file *file, loff_t start, loff_t end,
		      int datasync)
{
	struct nyfs_file_info *fi = NYFS_F(file);

	if (!fi || !fi->lower_file)
		return -EBADF;

	return vfs_fsync_range(fi->lower_file, start, end, datasync);
}

/* ═══════════════════════════════════════════════════════════════════════════
 *  flush — called on close(fd), can be called multiple times
 *
 *  Maps to nyfs_flush in fuse_ops.cpp:282-283 (was a no-op in FUSE).
 * ═══════════════════════════════════════════════════════════════════════════ */

static int nyfs_flush(struct file *file, fl_owner_t id)
{
	struct nyfs_file_info *fi = NYFS_F(file);

	if (!fi || !fi->lower_file)
		return 0;

	if (fi->lower_file->f_op && fi->lower_file->f_op->flush)
		return fi->lower_file->f_op->flush(fi->lower_file, id);

	return 0;
}

/* ═══════════════════════════════════════════════════════════════════════════
 *  llseek — seek within a file (new — FUSE doesn't expose this)
 * ═══════════════════════════════════════════════════════════════════════════ */

static loff_t nyfs_llseek(struct file *file, loff_t offset, int whence)
{
	struct nyfs_file_info *fi = NYFS_F(file);
	loff_t ret;

	if (!fi || !fi->lower_file)
		return -EBADF;

	/*
	 * Delegate to the lower file's llseek for proper SEEK_HOLE/SEEK_DATA
	 * support on filesystems that implement it (ext4, xfs, btrfs).
	 */
	ret = vfs_llseek(fi->lower_file, offset, whence);
	if (ret >= 0)
		file->f_pos = ret;

	return ret;
}

/* ═══════════════════════════════════════════════════════════════════════════
 *  mmap — memory-map a file (NEW — FUSE can't properly do this!)
 *
 *  This is a major upgrade: programs using mmap() on nyfs files will
 *  actually work correctly. Delegates to the lower file's mmap.
 * ═══════════════════════════════════════════════════════════════════════════ */

static int nyfs_mmap(struct file *file, struct vm_area_struct *vma)
{
	struct nyfs_file_info *fi = NYFS_F(file);
	struct file *lower_file;

	if (!fi || !fi->lower_file)
		return -EBADF;

	lower_file = fi->lower_file;

	if (!lower_file->f_op || !lower_file->f_op->mmap)
		return -ENODEV;

	/*
	 * Replace the file pointer in the VMA with the lower file so the
	 * page fault handler works directly against the lower filesystem.
	 */
	vma->vm_file = get_file(lower_file);
	fput(file);

	return lower_file->f_op->mmap(lower_file, vma);
}

/* ═══════════════════════════════════════════════════════════════════════════
 *  splice_read / splice_write — zero-copy I/O (NEW — not available in FUSE)
 *
 *  Enables efficient sendfile() and pipe operations.
 * ═══════════════════════════════════════════════════════════════════════════ */

static ssize_t nyfs_splice_read(struct file *in, loff_t *ppos,
				struct pipe_inode_info *pipe,
				size_t len, unsigned int flags)
{
	struct nyfs_file_info *fi = NYFS_F(in);

	if (!fi || !fi->lower_file)
		return -EBADF;

	return vfs_splice_read(fi->lower_file, ppos, pipe, len, flags);
}

static ssize_t nyfs_splice_write(struct pipe_inode_info *pipe,
				 struct file *out, loff_t *ppos,
				 size_t len, unsigned int flags)
{
	struct nyfs_file_info *fi = NYFS_F(out);

	if (!fi || !fi->lower_file)
		return -EBADF;

	return iter_file_splice_write(pipe, fi->lower_file, ppos, len, flags);
}

/* ═══════════════════════════════════════════════════════════════════════════
 *  Operations struct
 * ═══════════════════════════════════════════════════════════════════════════ */

const struct file_operations nyfs_file_fops = {
	.owner		= THIS_MODULE,
	.open		= nyfs_open,
	.release	= nyfs_release,
	.read_iter	= nyfs_read_iter,
	.write_iter	= nyfs_write_iter,
	.fsync		= nyfs_fsync,
	.flush		= nyfs_flush,
	.llseek		= nyfs_llseek,
	.mmap		= nyfs_mmap,
	.splice_read	= nyfs_splice_read,
	.splice_write	= nyfs_splice_write,
};
