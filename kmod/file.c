// SPDX-License-Identifier: GPL-2.0
#include "nyfs.h"

#include <linux/fs.h>
#include <linux/file.h>
#include <linux/mm.h>
#include <linux/uio.h>

static int nyfs_open(struct inode *inode, struct file *file)
{
struct nyfs_sb_info *sbi = NYFS_SB(inode->i_sb);
struct nyfs_file_info *fi;
struct file *lower_file;
struct path lower_path;
struct dentry *dentry = file->f_path.dentry;

if (sbi->read_only && (file->f_mode & FMODE_WRITE))
return -EROFS;

fi = kzalloc(sizeof(*fi), GFP_KERNEL);
if (!fi)
return -ENOMEM;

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

if (ret >= 0)
nyfs_copy_inode_attrs(file_inode(file),
      file_inode(lower_file));

return ret;
}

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

if (ret >= 0)
nyfs_copy_inode_attrs(file_inode(file),
      file_inode(lower_file));

return ret;
}

static int nyfs_fsync(struct file *file, loff_t start, loff_t end,
      int datasync)
{
struct nyfs_file_info *fi = NYFS_F(file);

if (!fi || !fi->lower_file)
return -EBADF;

return vfs_fsync_range(fi->lower_file, start, end, datasync);
}

static int nyfs_flush(struct file *file, fl_owner_t id)
{
struct nyfs_file_info *fi = NYFS_F(file);

if (!fi || !fi->lower_file)
return 0;

if (fi->lower_file->f_op && fi->lower_file->f_op->flush)
return fi->lower_file->f_op->flush(fi->lower_file, id);

return 0;
}

static loff_t nyfs_llseek(struct file *file, loff_t offset, int whence)
{
struct nyfs_file_info *fi = NYFS_F(file);
loff_t ret;

if (!fi || !fi->lower_file)
return -EBADF;

/* delegates to lower for SEEK_HOLE/SEEK_DATA support */
ret = vfs_llseek(fi->lower_file, offset, whence);
if (ret >= 0)
file->f_pos = ret;

return ret;
}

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
 * Replace VMA file with lower file so page faults go
 * directly to the lower filesystem.
 */
vma->vm_file = get_file(lower_file);
fput(file);

return lower_file->f_op->mmap(lower_file, vma);
}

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

const struct file_operations nyfs_file_fops = {
.owner= THIS_MODULE,
.open= nyfs_open,
.release= nyfs_release,
.read_iter= nyfs_read_iter,
.write_iter= nyfs_write_iter,
.fsync= nyfs_fsync,
.flush= nyfs_flush,
.llseek= nyfs_llseek,
.mmap= nyfs_mmap,
.splice_read= nyfs_splice_read,
.splice_write= nyfs_splice_write,
};
