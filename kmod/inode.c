// SPDX-License-Identifier: GPL-2.0
#include "nyfs.h"

#include <linux/fs.h>
#include <linux/namei.h>
#include <linux/security.h>
#include <linux/xattr.h>

static int nyfs_init_dentry(struct dentry *dentry, struct dentry *lower_dentry,
    struct vfsmount *lower_mnt)
{
struct nyfs_dentry_info *info;

info = kzalloc(sizeof(*info), GFP_KERNEL);
if (!info)
return -ENOMEM;

info->lower_path.dentry = lower_dentry;
info->lower_path.mnt = lower_mnt;
path_get(&info->lower_path);

dentry->d_fsdata = info;
d_set_d_op(dentry, &nyfs_dops);
return 0;
}

static struct dentry *nyfs_lookup(struct inode *dir, struct dentry *dentry,
  unsigned int flags)
{
struct dentry *lower_dir_dentry;
struct dentry *lower_dentry;
struct vfsmount *lower_mnt;
struct inode *lower_inode;
struct inode *inode = NULL;
struct nyfs_sb_info *sbi = NYFS_SB(dir->i_sb);
int err;

/* intercept .nyfs_status in root */
if (dir == d_inode(dentry->d_parent->d_sb->s_root) &&
    dentry->d_name.len == NYFS_STATUS_FILE_LEN &&
    !strncmp(dentry->d_name.name, NYFS_STATUS_FILE,
     NYFS_STATUS_FILE_LEN)) {
if (sbi->status_inode) {
inode = sbi->status_inode;
ihold(inode);
return d_splice_alias(inode, dentry);
}
}

lower_dir_dentry = nyfs_lower_dentry(dentry->d_parent);
lower_mnt = nyfs_lower_mnt(dentry->d_parent);

inode_lock(d_inode(lower_dir_dentry));
lower_dentry = lookup_one_len(dentry->d_name.name, lower_dir_dentry,
      dentry->d_name.len);
inode_unlock(d_inode(lower_dir_dentry));

if (IS_ERR(lower_dentry))
return ERR_CAST(lower_dentry);

err = nyfs_init_dentry(dentry, lower_dentry, lower_mnt);
if (err) {
dput(lower_dentry);
return ERR_PTR(err);
}

lower_inode = d_inode(lower_dentry);
if (!lower_inode) {
/* negative dentry */
d_add(dentry, NULL);
dput(lower_dentry);
return NULL;
}

inode = nyfs_iget(dir->i_sb, lower_inode);
dput(lower_dentry);

if (IS_ERR(inode))
return ERR_CAST(inode);

return d_splice_alias(inode, dentry);
}

static int nyfs_create(struct mnt_idmap *idmap, struct inode *dir,
       struct dentry *dentry, umode_t mode, bool excl)
{
struct nyfs_sb_info *sbi = NYFS_SB(dir->i_sb);
struct dentry *lower_dir_dentry = nyfs_lower_dentry(dentry->d_parent);
struct dentry *lower_dentry;
struct inode *inode;
int err;

if (sbi->read_only)
return -EROFS;

inode_lock(d_inode(lower_dir_dentry));
lower_dentry = lookup_one_len(dentry->d_name.name, lower_dir_dentry,
      dentry->d_name.len);
if (IS_ERR(lower_dentry)) {
inode_unlock(d_inode(lower_dir_dentry));
return PTR_ERR(lower_dentry);
}

err = vfs_create(idmap, d_inode(lower_dir_dentry), lower_dentry,
 mode, excl);
inode_unlock(d_inode(lower_dir_dentry));

if (err) {
dput(lower_dentry);
return err;
}

inode = nyfs_iget(dir->i_sb, d_inode(lower_dentry));
if (IS_ERR(inode)) {
dput(lower_dentry);
return PTR_ERR(inode);
}

err = nyfs_init_dentry(dentry, lower_dentry, nyfs_lower_mnt(dentry->d_parent));
dput(lower_dentry);
if (err) {
iput(inode);
return err;
}

d_instantiate(dentry, inode);
nyfs_copy_inode_attrs(dir, d_inode(lower_dir_dentry));

return 0;
}

static int nyfs_mkdir(struct mnt_idmap *idmap, struct inode *dir,
      struct dentry *dentry, umode_t mode)
{
struct nyfs_sb_info *sbi = NYFS_SB(dir->i_sb);
struct dentry *lower_dir_dentry = nyfs_lower_dentry(dentry->d_parent);
struct dentry *lower_dentry;
struct inode *inode;
int err;

if (sbi->read_only)
return -EROFS;

inode_lock(d_inode(lower_dir_dentry));
lower_dentry = lookup_one_len(dentry->d_name.name, lower_dir_dentry,
      dentry->d_name.len);
if (IS_ERR(lower_dentry)) {
inode_unlock(d_inode(lower_dir_dentry));
return PTR_ERR(lower_dentry);
}

err = vfs_mkdir(idmap, d_inode(lower_dir_dentry), lower_dentry, mode);
inode_unlock(d_inode(lower_dir_dentry));

if (err) {
dput(lower_dentry);
return err;
}

inode = nyfs_iget(dir->i_sb, d_inode(lower_dentry));
if (IS_ERR(inode)) {
dput(lower_dentry);
return PTR_ERR(inode);
}

err = nyfs_init_dentry(dentry, lower_dentry, nyfs_lower_mnt(dentry->d_parent));
dput(lower_dentry);
if (err) {
iput(inode);
return err;
}

d_instantiate(dentry, inode);
nyfs_copy_inode_attrs(dir, d_inode(lower_dir_dentry));

return 0;
}

static int nyfs_unlink(struct inode *dir, struct dentry *dentry)
{
struct nyfs_sb_info *sbi = NYFS_SB(dir->i_sb);
struct dentry *lower_dentry = nyfs_lower_dentry(dentry);
struct inode *lower_dir = d_inode(nyfs_lower_dentry(dentry->d_parent));
int err;

if (sbi->read_only)
return -EROFS;

if (dentry->d_name.len == NYFS_STATUS_FILE_LEN &&
    !strncmp(dentry->d_name.name, NYFS_STATUS_FILE,
     NYFS_STATUS_FILE_LEN))
return -EACCES;

if (!sbi->no_trash && !nyfs_is_trash_dentry(dentry))
return nyfs_trash_move(dir, dentry);

if (nyfs_is_trash_dentry(dentry))
return nyfs_trash_permanent_delete(dir, dentry);

inode_lock(lower_dir);
err = vfs_unlink(NULL, lower_dir, lower_dentry, NULL);
inode_unlock(lower_dir);

if (!err) {
d_drop(dentry);
nyfs_copy_inode_attrs(dir, lower_dir);
}

return err;
}

static int nyfs_rmdir(struct inode *dir, struct dentry *dentry)
{
struct nyfs_sb_info *sbi = NYFS_SB(dir->i_sb);
struct dentry *lower_dentry = nyfs_lower_dentry(dentry);
struct inode *lower_dir = d_inode(nyfs_lower_dentry(dentry->d_parent));
int err;

if (sbi->read_only)
return -EROFS;

inode_lock(lower_dir);
err = vfs_rmdir(NULL, lower_dir, lower_dentry);
inode_unlock(lower_dir);

if (!err) {
d_drop(dentry);
nyfs_copy_inode_attrs(dir, lower_dir);
}

return err;
}

static int nyfs_rename(struct mnt_idmap *idmap,
       struct inode *old_dir, struct dentry *old_dentry,
       struct inode *new_dir, struct dentry *new_dentry,
       unsigned int flags)
{
struct nyfs_sb_info *sbi = NYFS_SB(old_dir->i_sb);
struct renamedata rd;
int err;

if (sbi->read_only)
return -EROFS;

if (old_dentry->d_name.len == NYFS_STATUS_FILE_LEN &&
    !strncmp(old_dentry->d_name.name, NYFS_STATUS_FILE,
     NYFS_STATUS_FILE_LEN))
return -EACCES;

memset(&rd, 0, sizeof(rd));
rd.old_mnt_idmap = idmap;
rd.old_dir= d_inode(nyfs_lower_dentry(old_dentry->d_parent));
rd.old_dentry= nyfs_lower_dentry(old_dentry);
rd.new_mnt_idmap = idmap;
rd.new_dir= d_inode(nyfs_lower_dentry(new_dentry->d_parent));
rd.new_dentry= nyfs_lower_dentry(new_dentry);
rd.flags= flags;

lock_rename(rd.old_dentry->d_parent, rd.new_dentry->d_parent);
err = vfs_rename(&rd);
unlock_rename(rd.old_dentry->d_parent, rd.new_dentry->d_parent);

if (!err) {
nyfs_copy_inode_attrs(old_dir, rd.old_dir);
if (new_dir != old_dir)
nyfs_copy_inode_attrs(new_dir, rd.new_dir);
}

return err;
}

static int nyfs_symlink(struct mnt_idmap *idmap, struct inode *dir,
struct dentry *dentry, const char *target)
{
struct nyfs_sb_info *sbi = NYFS_SB(dir->i_sb);
struct dentry *lower_dir_dentry = nyfs_lower_dentry(dentry->d_parent);
struct dentry *lower_dentry;
struct inode *inode;
int err;

if (sbi->read_only)
return -EROFS;

inode_lock(d_inode(lower_dir_dentry));
lower_dentry = lookup_one_len(dentry->d_name.name, lower_dir_dentry,
      dentry->d_name.len);
if (IS_ERR(lower_dentry)) {
inode_unlock(d_inode(lower_dir_dentry));
return PTR_ERR(lower_dentry);
}

err = vfs_symlink(idmap, d_inode(lower_dir_dentry), lower_dentry,
  target);
inode_unlock(d_inode(lower_dir_dentry));

if (err) {
dput(lower_dentry);
return err;
}

inode = nyfs_iget(dir->i_sb, d_inode(lower_dentry));
if (IS_ERR(inode)) {
dput(lower_dentry);
return PTR_ERR(inode);
}

err = nyfs_init_dentry(dentry, lower_dentry, nyfs_lower_mnt(dentry->d_parent));
dput(lower_dentry);
if (err) {
iput(inode);
return err;
}

d_instantiate(dentry, inode);
nyfs_copy_inode_attrs(dir, d_inode(lower_dir_dentry));

return 0;
}

static int nyfs_link(struct dentry *old_dentry, struct inode *dir,
     struct dentry *new_dentry)
{
struct nyfs_sb_info *sbi = NYFS_SB(dir->i_sb);
struct dentry *lower_old_dentry = nyfs_lower_dentry(old_dentry);
struct dentry *lower_dir_dentry = nyfs_lower_dentry(new_dentry->d_parent);
struct dentry *lower_new_dentry;
struct inode *inode;
int err;

if (sbi->read_only)
return -EROFS;

if (new_dentry->d_name.len == NYFS_STATUS_FILE_LEN &&
    !strncmp(new_dentry->d_name.name, NYFS_STATUS_FILE,
     NYFS_STATUS_FILE_LEN))
return -EACCES;

inode_lock(d_inode(lower_dir_dentry));
lower_new_dentry = lookup_one_len(new_dentry->d_name.name,
  lower_dir_dentry,
  new_dentry->d_name.len);
if (IS_ERR(lower_new_dentry)) {
inode_unlock(d_inode(lower_dir_dentry));
return PTR_ERR(lower_new_dentry);
}

err = vfs_link(lower_old_dentry, NULL, d_inode(lower_dir_dentry),
       lower_new_dentry, NULL);
inode_unlock(d_inode(lower_dir_dentry));

if (err) {
dput(lower_new_dentry);
return err;
}

inode = nyfs_iget(dir->i_sb, d_inode(lower_new_dentry));
dput(lower_new_dentry);

if (IS_ERR(inode))
return PTR_ERR(inode);

err = nyfs_init_dentry(new_dentry, lower_new_dentry,
       nyfs_lower_mnt(new_dentry->d_parent));
if (err) {
iput(inode);
return err;
}

d_instantiate(new_dentry, inode);
nyfs_copy_inode_attrs(dir, d_inode(lower_dir_dentry));
nyfs_copy_inode_attrs(d_inode(old_dentry), d_inode(lower_old_dentry));

return 0;
}

static int nyfs_setattr(struct mnt_idmap *idmap, struct dentry *dentry,
struct iattr *ia)
{
struct nyfs_sb_info *sbi = NYFS_SB(dentry->d_sb);
struct dentry *lower_dentry = nyfs_lower_dentry(dentry);
struct inode *lower_inode = d_inode(lower_dentry);
struct iattr lower_ia;
int err;

if (sbi->read_only)
return -EROFS;

if (dentry->d_name.len == NYFS_STATUS_FILE_LEN &&
    !strncmp(dentry->d_name.name, NYFS_STATUS_FILE,
     NYFS_STATUS_FILE_LEN))
return -EACCES;

err = setattr_prepare(idmap, dentry, ia);
if (err)
return err;

lower_ia = *ia;
lower_ia.ia_file = NULL;

if (ia->ia_valid & ATTR_FILE) {
struct nyfs_file_info *fi = NYFS_F(ia->ia_file);
if (fi)
lower_ia.ia_file = fi->lower_file;
}

inode_lock(lower_inode);
err = notify_change(idmap, lower_dentry, &lower_ia, NULL);
inode_unlock(lower_inode);

if (!err)
nyfs_copy_inode_attrs(d_inode(dentry), lower_inode);

return err;
}

static int nyfs_getattr(struct mnt_idmap *idmap, const struct path *path,
struct kstat *stat, u32 request_mask,
unsigned int query_flags)
{
struct dentry *dentry = path->dentry;
struct inode *inode = d_inode(dentry);
struct nyfs_sb_info *sbi = NYFS_SB(dentry->d_sb);

if (sbi->status_inode && inode == sbi->status_inode) {
generic_fillattr(idmap, request_mask, inode, stat);
return 0;
}

if (NYFS_D(dentry) && nyfs_lower_dentry(dentry)) {
struct path lower_path;
int err;

lower_path.dentry = nyfs_lower_dentry(dentry);
lower_path.mnt = nyfs_lower_mnt(dentry);

err = vfs_getattr(&lower_path, stat, request_mask,
  query_flags);
if (err)
return err;

nyfs_copy_inode_attrs(inode, d_inode(lower_path.dentry));

/* override dev/ino so stat shows our device */
stat->dev = dentry->d_sb->s_dev;
stat->ino = inode->i_ino;
return 0;
}

generic_fillattr(idmap, request_mask, inode, stat);
return 0;
}

static int nyfs_permission(struct mnt_idmap *idmap, struct inode *inode,
   int mask)
{
struct nyfs_sb_info *sbi = NYFS_SB(inode->i_sb);

if (sbi->no_access_check)
return 0;

return generic_permission(idmap, inode, mask);
}

static const char *nyfs_get_link(struct dentry *dentry, struct inode *inode,
 struct delayed_call *done)
{
struct dentry *lower_dentry;
struct inode *lower_inode;

if (!dentry)
return ERR_PTR(-ECHILD);

lower_dentry = nyfs_lower_dentry(dentry);
lower_inode = d_inode(lower_dentry);

if (!lower_inode || !lower_inode->i_op || !lower_inode->i_op->get_link)
return ERR_PTR(-EINVAL);

return lower_inode->i_op->get_link(lower_dentry, lower_inode, done);
}

static ssize_t nyfs_listxattr(struct dentry *dentry, char *list, size_t size)
{
struct dentry *lower_dentry = nyfs_lower_dentry(dentry);

if (!d_inode(lower_dentry))
return -ENODATA;

return vfs_listxattr(lower_dentry, list, size);
}

const struct inode_operations nyfs_dir_iops = {
.lookup= nyfs_lookup,
.create= nyfs_create,
.mkdir= nyfs_mkdir,
.rmdir= nyfs_rmdir,
.unlink= nyfs_unlink,
.rename= nyfs_rename,
.symlink= nyfs_symlink,
.link= nyfs_link,
.setattr= nyfs_setattr,
.getattr= nyfs_getattr,
.permission= nyfs_permission,
.get_link= nyfs_get_link,
.listxattr= nyfs_listxattr,
};

const struct inode_operations nyfs_file_iops = {
.setattr= nyfs_setattr,
.getattr= nyfs_getattr,
.permission= nyfs_permission,
.listxattr= nyfs_listxattr,
};

const struct inode_operations nyfs_symlink_iops = {
.get_link= nyfs_get_link,
.getattr= nyfs_getattr,
.permission= nyfs_permission,
.listxattr= nyfs_listxattr,
};
