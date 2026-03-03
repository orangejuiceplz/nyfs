// SPDX-License-Identifier: GPL-2.0
#include "nyfs.h"

#include <linux/fs.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/uio.h>

static int nyfs_generate_status(struct nyfs_sb_info *sbi, char *buf,
size_t buflen)
{
s64 uptime_secs;

uptime_secs = ktime_divns(ktime_sub(ktime_get(), sbi->start_time),
  NSEC_PER_SEC);

return scnprintf(buf, buflen,
"backend: local\n"
"uptime: %llds\n"
"open_handles: %ld\n"
"read_only: %s\n"
"trash: %s\n"
"lower_fs: %s\n"
"lower_path: %s\n"
"version: " NYFS_VERSION "\n",
uptime_secs,
atomic_long_read(&sbi->open_count),
sbi->read_only ? "true" : "false",
sbi->no_trash ? "false" : "true",
sbi->lower_sb->s_type->name,
sbi->lower_path.dentry->d_sb->s_type->name);
}

static int nyfs_status_open(struct inode *inode, struct file *file)
{
return 0;
}

static int nyfs_status_release(struct inode *inode, struct file *file)
{
return 0;
}

static ssize_t nyfs_status_read_iter(struct kiocb *iocb,
     struct iov_iter *iter)
{
struct inode *inode = file_inode(iocb->ki_filp);
struct nyfs_sb_info *sbi = NYFS_SB(inode->i_sb);
char buf[512];
int len;
size_t to_copy;
loff_t pos = iocb->ki_pos;

len = nyfs_generate_status(sbi, buf, sizeof(buf));
if (pos >= len)
return 0;

to_copy = min_t(size_t, iov_iter_count(iter), len - pos);
if (copy_to_iter(buf + pos, to_copy, iter) != to_copy)
return -EFAULT;

iocb->ki_pos = pos + to_copy;
return to_copy;
}

static ssize_t nyfs_status_write_iter(struct kiocb *iocb,
      struct iov_iter *iter)
{
return -EACCES;
}

const struct file_operations nyfs_status_fops = {
.owner= THIS_MODULE,
.open= nyfs_status_open,
.release= nyfs_status_release,
.read_iter= nyfs_status_read_iter,
.write_iter= nyfs_status_write_iter,
.llseek= default_llseek,
};

const struct inode_operations nyfs_status_iops = {
};

int nyfs_status_create_inode(struct super_block *sb)
{
struct nyfs_sb_info *sbi = NYFS_SB(sb);
struct inode *inode;

inode = new_inode(sb);
if (!inode)
return -ENOMEM;

inode->i_ino = get_next_ino();
inode->i_mode = S_IFREG | 0444;
inode->i_uid = GLOBAL_ROOT_UID;
inode->i_gid = GLOBAL_ROOT_GID;
inode->i_size = 0;/* dynamic -- generated on read */
inode->i_nlink = 1;
inode->i_op = &nyfs_status_iops;
inode->i_fop = &nyfs_status_fops;
inode->i_atime = inode->i_mtime = inode->i_ctime = current_time(inode);

sbi->status_inode = inode;
return 0;
}

static int nyfs_proc_status_show(struct seq_file *m, void *v)
{
struct nyfs_sb_info *sbi = m->private;
char buf[512];
int len;

len = nyfs_generate_status(sbi, buf, sizeof(buf));
seq_write(m, buf, len);
return 0;
}

static int nyfs_proc_status_open(struct inode *inode, struct file *file)
{
return single_open(file, nyfs_proc_status_show,
   pde_data(inode));
}

static const struct proc_ops nyfs_proc_status_ops = {
.proc_open= nyfs_proc_status_open,
.proc_read= seq_read,
.proc_lseek= seq_lseek,
.proc_release= single_release,
};

static atomic_t nyfs_mount_id = ATOMIC_INIT(0);

int nyfs_proc_register(struct nyfs_sb_info *sbi)
{
char name[32];
struct proc_dir_entry *dir;

snprintf(name, sizeof(name), "%d", atomic_inc_return(&nyfs_mount_id));

dir = proc_mkdir(name, proc_mkdir("fs/nyfs", NULL));
if (!dir)
return -ENOMEM;

proc_create_data("status", 0444, dir, &nyfs_proc_status_ops, sbi);

sbi->proc_dir = dir;
return 0;
}

void nyfs_proc_unregister(struct nyfs_sb_info *sbi)
{
if (sbi->proc_dir) {
proc_remove(sbi->proc_dir);
sbi->proc_dir = NULL;
}
}
