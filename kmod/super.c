// SPDX-License-Identifier: GPL-2.0
#include "nyfs.h"

#include <linux/fs_context.h>
#include <linux/fs_parser.h>
#include <linux/magic.h>
#include <linux/module.h>
#include <linux/namei.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/statfs.h>

enum nyfs_param {
Opt_source,
Opt_no_trash,
Opt_no_access_check,
};

static const struct fs_parameter_spec nyfs_fs_params[] = {
fsparam_string("source",Opt_source),
fsparam_flag  ("no_trash",Opt_no_trash),
fsparam_flag  ("no_access_check",Opt_no_access_check),
{}
};

struct nyfs_fs_context {
struct pathlower_path;
unsigned intno_trash:1;
unsigned intno_access_check:1;
};

static int nyfs_parse_param(struct fs_context *fc, struct fs_parameter *param)
{
struct nyfs_fs_context *ctx = fc->fs_private;
struct fs_parse_result result;
int opt;

opt = fs_parse(fc, nyfs_fs_params, param, &result);
if (opt < 0)
return opt;

switch (opt) {
case Opt_source:
return fs_lookup_param(fc, param, true, &ctx->lower_path);
case Opt_no_trash:
ctx->no_trash = 1;
break;
case Opt_no_access_check:
ctx->no_access_check = 1;
break;
default:
return -EINVAL;
}

return 0;
}

static struct inode *nyfs_alloc_inode(struct super_block *sb)
{
struct nyfs_inode_info *info;

info = alloc_inode_sb(sb, nyfs_inode_cache, GFP_KERNEL);
if (!info)
return NULL;

info->lower_inode = NULL;
return &info->vfs_inode;
}

static void nyfs_free_inode_rcu(struct rcu_head *head)
{
struct inode *inode = container_of(head, struct inode, i_rcu);
kmem_cache_free(nyfs_inode_cache, NYFS_I(inode));
}

static void nyfs_free_inode(struct inode *inode)
{
call_rcu(&inode->i_rcu, nyfs_free_inode_rcu);
}

static void nyfs_evict_inode(struct inode *inode)
{
struct inode *lower = nyfs_lower_inode(inode);

truncate_inode_pages_final(&inode->i_data);
clear_inode(inode);

if (lower)
iput(lower);
}

static int nyfs_statfs(struct dentry *dentry, struct kstatfs *buf)
{
struct nyfs_sb_info *sbi = NYFS_SB(dentry->d_sb);
int err;

err = vfs_statfs(&sbi->lower_path, buf);
if (err)
return err;

buf->f_type = NYFS_MAGIC;
return 0;
}

static void nyfs_put_super(struct super_block *sb)
{
struct nyfs_sb_info *sbi = NYFS_SB(sb);

if (!sbi)
return;

nyfs_proc_unregister(sbi);

if (sbi->status_inode)
iput(sbi->status_inode);

path_put(&sbi->lower_path);
kfree(sbi);
sb->s_fs_info = NULL;
}

static int nyfs_remount_fs(struct super_block *sb, int *flags, char *data)
{
struct nyfs_sb_info *sbi = NYFS_SB(sb);

sync_filesystem(sb);

if (*flags & SB_RDONLY)
sbi->read_only = 1;
else
sbi->read_only = 0;

return 0;
}

static int nyfs_show_options(struct seq_file *m, struct dentry *root)
{
struct nyfs_sb_info *sbi = NYFS_SB(root->d_sb);

if (sbi->no_trash)
seq_puts(m, ",no_trash");
if (sbi->no_access_check)
seq_puts(m, ",no_access_check");

return 0;
}

static int nyfs_drop_inode(struct inode *inode)
{
return generic_delete_inode(inode);
}

const struct super_operations nyfs_sops = {
.alloc_inode= nyfs_alloc_inode,
.free_inode= nyfs_free_inode,
.evict_inode= nyfs_evict_inode,
.put_super= nyfs_put_super,
.statfs= nyfs_statfs,
.remount_fs= nyfs_remount_fs,
.show_options= nyfs_show_options,
.drop_inode= nyfs_drop_inode,
};

void nyfs_set_inode_ops(struct inode *inode)
{
if (S_ISREG(inode->i_mode)) {
inode->i_op = &nyfs_file_iops;
inode->i_fop = &nyfs_file_fops;
} else if (S_ISDIR(inode->i_mode)) {
inode->i_op = &nyfs_dir_iops;
inode->i_fop = &nyfs_dir_fops;
} else if (S_ISLNK(inode->i_mode)) {
inode->i_op = &nyfs_symlink_iops;
} else {
/* special files: pass through lower ops directly */
struct inode *lower = nyfs_lower_inode(inode);
if (lower) {
inode->i_op = lower->i_op;
inode->i_fop = lower->i_fop;
}
}
}

struct inode *nyfs_iget(struct super_block *sb, struct inode *lower_inode)
{
struct inode *inode;
struct nyfs_inode_info *info;

if (!lower_inode)
return ERR_PTR(-ENOENT);

inode = iget5_locked(sb, lower_inode->i_ino, NULL, NULL, NULL);
if (!inode)
return ERR_PTR(-ENOMEM);

if (!(inode->i_state & I_NEW)) {
info = NYFS_I(inode);
if (info->lower_inode != lower_inode) {
iput(info->lower_inode);
info->lower_inode = lower_inode;
ihold(lower_inode);
}
nyfs_copy_inode_attrs(inode, lower_inode);
return inode;
}

info = NYFS_I(inode);
info->lower_inode = lower_inode;
ihold(lower_inode);

nyfs_copy_inode_attrs(inode, lower_inode);
nyfs_set_inode_ops(inode);

unlock_new_inode(inode);
return inode;
}

static int nyfs_fill_super(struct super_block *sb, struct nyfs_fs_context *ctx)
{
struct nyfs_sb_info *sbi;
struct inode *lower_root_inode;
struct inode *root_inode;
int err;

sbi = kzalloc(sizeof(*sbi), GFP_KERNEL);
if (!sbi)
return -ENOMEM;

sb->s_fs_info = sbi;

sbi->lower_sb = ctx->lower_path.dentry->d_sb;
path_get(&ctx->lower_path);
sbi->lower_path = ctx->lower_path;

sbi->no_trash = ctx->no_trash;
sbi->no_access_check = ctx->no_access_check;
sbi->start_time = ktime_get();
atomic_long_set(&sbi->open_count, 0);

if (sb->s_flags & SB_RDONLY)
sbi->read_only = 1;

/* prevent stacking loops (nyfs on top of nyfs) */
if (sbi->lower_sb->s_magic == NYFS_MAGIC) {
pr_err("nyfs: cannot stack nyfs on top of nyfs\n");
err = -EINVAL;
goto out_free;
}

if (sbi->lower_sb->s_stack_depth >= FILESYSTEM_MAX_STACK_DEPTH) {
pr_err("nyfs: maximum stacking depth exceeded\n");
err = -EINVAL;
goto out_free;
}
sb->s_stack_depth = sbi->lower_sb->s_stack_depth + 1;

sb->s_magic = NYFS_MAGIC;
sb->s_op = &nyfs_sops;
sb->s_xattr = nyfs_xattr_handlers;
sb->s_maxbytes = sbi->lower_sb->s_maxbytes;
sb->s_time_gran = sbi->lower_sb->s_time_gran;
sb->s_flags |= SB_NOSEC;  /* lower fs handles security labels */

lower_root_inode = d_inode(ctx->lower_path.dentry);
root_inode = nyfs_iget(sb, lower_root_inode);
if (IS_ERR(root_inode)) {
err = PTR_ERR(root_inode);
goto out_free;
}

sb->s_root = d_make_root(root_inode);
if (!sb->s_root) {
err = -ENOMEM;
goto out_free;
}

sb->s_root->d_fsdata = kzalloc(sizeof(struct nyfs_dentry_info),
GFP_KERNEL);
if (!sb->s_root->d_fsdata) {
err = -ENOMEM;
goto out_free;
}
NYFS_D(sb->s_root)->lower_path = ctx->lower_path;
path_get(&ctx->lower_path);
d_set_d_op(sb->s_root, &nyfs_dops);

err = nyfs_status_create_inode(sb);
if (err)
pr_warn("nyfs: failed to create .nyfs_status inode (%d)\n", err);

err = nyfs_proc_register(sbi);
if (err)
pr_warn("nyfs: failed to create /proc entries (%d)\n", err);

pr_info("nyfs: mounted on %s (lower_fs=%s, ro=%d, no_trash=%d)\n",
ctx->lower_path.dentry->d_sb->s_type->name,
sbi->lower_sb->s_type->name,
sbi->read_only, sbi->no_trash);

return 0;

out_free:
path_put(&sbi->lower_path);
kfree(sbi);
sb->s_fs_info = NULL;
return err;
}

static int nyfs_get_tree(struct fs_context *fc)
{
struct nyfs_fs_context *ctx = fc->fs_private;
struct super_block *sb;
int err;

if (!ctx->lower_path.dentry) {
pr_err("nyfs: no source path specified\n");
return -EINVAL;
}

if (!d_is_dir(ctx->lower_path.dentry)) {
pr_err("nyfs: source is not a directory\n");
return -ENOTDIR;
}

fc->s_fs_info = ctx;
sb = sget_fc(fc, NULL, set_anon_super_fc);
if (IS_ERR(sb))
return PTR_ERR(sb);

err = nyfs_fill_super(sb, ctx);
if (err) {
deactivate_locked_super(sb);
return err;
}

fc->root = dget(sb->s_root);
return 0;
}

static void nyfs_free_fc(struct fs_context *fc)
{
struct nyfs_fs_context *ctx = fc->fs_private;

if (ctx) {
if (ctx->lower_path.dentry)
path_put(&ctx->lower_path);
kfree(ctx);
}
}

static const struct fs_context_operations nyfs_fc_ops = {
.parse_param= nyfs_parse_param,
.get_tree= nyfs_get_tree,
.free= nyfs_free_fc,
};

static int nyfs_init_fs_context(struct fs_context *fc)
{
struct nyfs_fs_context *ctx;

ctx = kzalloc(sizeof(*ctx), GFP_KERNEL);
if (!ctx)
return -ENOMEM;

fc->fs_private = ctx;
fc->ops = &nyfs_fc_ops;
return 0;
}

struct file_system_type nyfs_fs_type = {
.owner= THIS_MODULE,
.name= NYFS_MODULE_NAME,
.init_fs_context = nyfs_init_fs_context,
.parameters= nyfs_fs_params,
.fs_flags= FS_USERNS_MOUNT | FS_RENAME_DOES_D_MOVE,
.kill_sb= kill_anon_super,
};
