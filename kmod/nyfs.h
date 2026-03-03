/* SPDX-License-Identifier: GPL-2.0 */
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

struct nyfs_sb_info {
struct super_block*lower_sb;
struct pathlower_path;

unsigned intread_only:1;
unsigned intno_trash:1;
unsigned intno_access_check:1;

ktime_tstart_time;
atomic_long_topen_count;

struct inode*status_inode;
struct proc_dir_entry*proc_dir;
};

struct nyfs_inode_info {
struct inode*lower_inode;
struct inodevfs_inode;/* must be last -- container_of() */
};

struct nyfs_file_info {
struct file*lower_file;
};

struct nyfs_dentry_info {
struct pathlower_path;
};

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

static inline void nyfs_copy_inode_attrs(struct inode *dest,
 struct inode *src)
{
dest->i_mode= src->i_mode;
dest->i_uid= src->i_uid;
dest->i_gid= src->i_gid;
dest->i_size= i_size_read(src);
dest->i_atime= src->i_atime;
dest->i_mtime= src->i_mtime;
dest->i_ctime= src->i_ctime;
dest->i_blocks= src->i_blocks;
dest->i_nlink= src->i_nlink;
}

void nyfs_set_inode_ops(struct inode *inode);

extern struct kmem_cache *nyfs_inode_cache;

struct inode *nyfs_iget(struct super_block *sb, struct inode *lower_inode);

extern const struct inode_operations nyfs_dir_iops;
extern const struct inode_operations nyfs_file_iops;
extern const struct inode_operations nyfs_symlink_iops;

extern const struct file_operations nyfs_dir_fops;
extern const struct file_operations nyfs_file_fops;

extern const struct super_operations nyfs_sops;

extern const struct dentry_operations nyfs_dops;

extern const struct xattr_handler * const nyfs_xattr_handlers[];

extern const struct file_operations nyfs_status_fops;
extern const struct inode_operations nyfs_status_iops;

int nyfs_status_create_inode(struct super_block *sb);
int nyfs_proc_register(struct nyfs_sb_info *sbi);
void nyfs_proc_unregister(struct nyfs_sb_info *sbi);

int nyfs_trash_move(struct inode *dir, struct dentry *dentry);
int nyfs_trash_permanent_delete(struct inode *dir, struct dentry *dentry);
bool nyfs_is_trash_dentry(struct dentry *dentry);

int nyfs_gdrive_init(void);
void nyfs_gdrive_exit(void);

extern struct file_system_type nyfs_fs_type;

#endif /* NYFS_H */
