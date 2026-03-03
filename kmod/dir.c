// SPDX-License-Identifier: GPL-2.0
#include "nyfs.h"

#include <linux/fs.h>
#include <linux/file.h>

static int nyfs_dir_open(struct inode *inode, struct file *file)
{
struct nyfs_sb_info *sbi = NYFS_SB(inode->i_sb);
struct nyfs_file_info *fi;
struct file *lower_file;
struct path lower_path;
struct dentry *dentry = file->f_path.dentry;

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

static int nyfs_dir_release(struct inode *inode, struct file *file)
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

struct nyfs_dir_context {
struct dir_contextctx;text2*caller_ctx;
struct super_block*sb;
boolis_root;
boolstatus_emitted;
};

static bool nyfs_filldir(struct dir_context *ctx, const char *name,
 int namlen, loff_t offset, u64 ino,
 unsigned int d_type)
{
struct nyfs_dir_context *nctx =
container_of(ctx, struct nyfs_dir_context, ctx);

if (!dir_emit(nctx->caller_ctx, name, namlen, ino, d_type))
return false;

return true;
}

static int nyfs_iterate_shared(struct file *file, struct dir_context *ctx)
{
struct nyfs_file_info *fi = NYFS_F(file);
struct file *lower_file;
struct nyfs_dir_context nctx;
struct dentry *dentry = file->f_path.dentry;
struct nyfs_sb_info *sbi = NYFS_SB(dentry->d_sb);
bool is_root;
int err;

if (!fi || !fi->lower_file)
return -EBADF;

lower_file = fi->lower_file;
is_root = (dentry == dentry->d_sb->s_root);

/* inject .nyfs_status for root directory listing */
if (is_root && sbi->status_inode && ctx->pos == 0) {
if (!dir_emit(ctx, NYFS_STATUS_FILE, NYFS_STATUS_FILE_LEN,
      sbi->status_inode->i_ino, DT_REG))
return 0;
}

nctx.ctx.actor = nyfs_filldir;
nctx.ctx.pos = lower_file->f_pos;
nctx.caller_ctx = ctx;
nctx.sb = dentry->d_sb;
nctx.is_root = is_root;
nctx.status_emitted = false;

err = iterate_dir(lower_file, &nctx.ctx);

file->f_pos = lower_file->f_pos;
ctx->pos = nctx.ctx.pos;

return err;
}

static int nyfs_dir_fsync(struct file *file, loff_t start, loff_t end,
  int datasync)
{
struct nyfs_file_info *fi = NYFS_F(file);

if (!fi || !fi->lower_file)
return -EBADF;

return vfs_fsync_range(fi->lower_file, start, end, datasync);
}

static loff_t nyfs_dir_llseek(struct file *file, loff_t offset, int whence)
{
return generic_file_llseek(file, offset, whence);
}

const struct file_operations nyfs_dir_fops = {
.owner= THIS_MODULE,
.open= nyfs_dir_open,
.release= nyfs_dir_release,
.iterate_shared= nyfs_iterate_shared,
.fsync= nyfs_dir_fsync,
.llseek= nyfs_dir_llseek,
};
