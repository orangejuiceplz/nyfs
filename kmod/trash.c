// SPDX-License-Identifier: GPL-2.0
#include "nyfs.h"

#include <linux/fs.h>
#include <linux/namei.h>
#include <linux/time64.h>

bool nyfs_is_trash_dentry(struct dentry *dentry)
{
struct dentry *d;

for (d = dentry; d && !IS_ROOT(d); d = d->d_parent) {
if (d->d_name.len == NYFS_TRASH_DIR_LEN &&
    !strncmp(d->d_name.name, NYFS_TRASH_DIR,
     NYFS_TRASH_DIR_LEN))
return true;
}

return false;
}

static int nyfs_trash_gen_name(const char *basename, int baselen,
       char *out, size_t outlen)
{
struct timespec64 ts;
s64 epoch_ms;

ktime_get_real_ts64(&ts);
epoch_ms = (s64)ts.tv_sec * 1000 + ts.tv_nsec / NSEC_PER_MSEC;

return snprintf(out, outlen, "%.*s.%lld", baselen, basename, epoch_ms);
}

int nyfs_trash_move(struct inode *dir, struct dentry *dentry)
{
struct nyfs_sb_info *sbi = NYFS_SB(dir->i_sb);
struct dentry *lower_root;
struct dentry *lower_trash;
struct dentry *lower_new;
struct dentry *lower_dentry = nyfs_lower_dentry(dentry);
struct inode *lower_root_inode;
struct renamedata rd;
char trash_name[NAME_MAX + 1];
int err;

lower_root = sbi->lower_path.dentry;
lower_root_inode = d_inode(lower_root);

inode_lock(lower_root_inode);
lower_trash = lookup_one_len(NYFS_TRASH_DIR, lower_root,
     NYFS_TRASH_DIR_LEN);
if (IS_ERR(lower_trash)) {
inode_unlock(lower_root_inode);
return PTR_ERR(lower_trash);
}

if (!d_inode(lower_trash)) {
err = vfs_mkdir(NULL, lower_root_inode, lower_trash, 0755);
if (err) {
dput(lower_trash);
inode_unlock(lower_root_inode);
return err;
}
}
inode_unlock(lower_root_inode);

nyfs_trash_gen_name(dentry->d_name.name, dentry->d_name.len,
    trash_name, sizeof(trash_name));

inode_lock(d_inode(lower_trash));
lower_new = lookup_one_len(trash_name, lower_trash, strlen(trash_name));
if (IS_ERR(lower_new)) {
inode_unlock(d_inode(lower_trash));
dput(lower_trash);
return PTR_ERR(lower_new);
}
inode_unlock(d_inode(lower_trash));

memset(&rd, 0, sizeof(rd));
rd.old_dir= d_inode(lower_dentry->d_parent);
rd.old_dentry= lower_dentry;
rd.new_dir= d_inode(lower_trash);
rd.new_dentry= lower_new;
rd.flags= 0;

lock_rename(lower_dentry->d_parent, lower_trash);
err = vfs_rename(&rd);
unlock_rename(lower_dentry->d_parent, lower_trash);

if (!err) {
d_drop(dentry);
nyfs_copy_inode_attrs(dir, d_inode(lower_dentry->d_parent));
}

dput(lower_new);
dput(lower_trash);
return err;
}

int nyfs_trash_permanent_delete(struct inode *dir, struct dentry *dentry)
{
struct dentry *lower_dentry = nyfs_lower_dentry(dentry);
struct inode *lower_dir = d_inode(nyfs_lower_dentry(dentry->d_parent));
int err;

inode_lock(lower_dir);

if (d_is_dir(lower_dentry))
err = vfs_rmdir(NULL, lower_dir, lower_dentry);
else
err = vfs_unlink(NULL, lower_dir, lower_dentry, NULL);

inode_unlock(lower_dir);

if (!err) {
d_drop(dentry);
nyfs_copy_inode_attrs(dir, lower_dir);
}

return err;
}
