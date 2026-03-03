// SPDX-License-Identifier: GPL-2.0
/*
 * main.c — NyFS kernel module entry/exit
 *
 * Module initialisation: slab cache, filesystem registration, procfs root.
 * Module teardown: reverse of the above.
 */

#include "nyfs.h"

#include <linux/init.h>
#include <linux/module.h>
#include <linux/proc_fs.h>

/* ─── Slab cache for nyfs_inode_info ────────────────────────────────────── */

struct kmem_cache *nyfs_inode_cache;

/*
 * Called once per slab object when the slab is first created.
 * Initialises the embedded VFS inode so iget_locked() doesn't have to.
 */
static void nyfs_inode_init_once(void *obj)
{
	struct nyfs_inode_info *info = obj;
	inode_init_once(&info->vfs_inode);
}

static int __init nyfs_init_inode_cache(void)
{
	nyfs_inode_cache = kmem_cache_create("nyfs_inode_info",
					     sizeof(struct nyfs_inode_info),
					     0,
					     SLAB_RECLAIM_ACCOUNT | SLAB_ACCOUNT,
					     nyfs_inode_init_once);
	if (!nyfs_inode_cache)
		return -ENOMEM;
	return 0;
}

static void nyfs_destroy_inode_cache(void)
{
	/*
	 * Wait for all RCU callbacks to finish before tearing down the
	 * slab — free_inode is called via call_rcu().
	 */
	rcu_barrier();
	kmem_cache_destroy(nyfs_inode_cache);
}

/* ─── Top-level /proc/fs/nyfs/ directory ────────────────────────────────── */

static struct proc_dir_entry *nyfs_proc_root;

static int __init nyfs_init_procfs(void)
{
	nyfs_proc_root = proc_mkdir("fs/nyfs", NULL);
	if (!nyfs_proc_root)
		return -ENOMEM;
	return 0;
}

static void nyfs_exit_procfs(void)
{
	remove_proc_subtree("fs/nyfs", NULL);
}

/* ─── Module init / exit ────────────────────────────────────────────────── */

static int __init nyfs_init(void)
{
	int err;

	pr_info("nyfs: loading NyFS v" NYFS_VERSION "\n");

	err = nyfs_init_inode_cache();
	if (err)
		goto out;

	err = nyfs_init_procfs();
	if (err)
		goto out_cache;

	err = nyfs_gdrive_init();
	if (err)
		goto out_proc;

	err = register_filesystem(&nyfs_fs_type);
	if (err)
		goto out_gdrive;

	pr_info("nyfs: registered filesystem type 'nyfs'\n");
	return 0;

out_gdrive:
	nyfs_gdrive_exit();
out_proc:
	nyfs_exit_procfs();
out_cache:
	nyfs_destroy_inode_cache();
out:
	pr_err("nyfs: init failed with error %d\n", err);
	return err;
}

static void __exit nyfs_exit(void)
{
	unregister_filesystem(&nyfs_fs_type);
	nyfs_gdrive_exit();
	nyfs_exit_procfs();
	nyfs_destroy_inode_cache();
	pr_info("nyfs: unloaded\n");
}

module_init(nyfs_init);
module_exit(nyfs_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("orangejuiceplz");
MODULE_DESCRIPTION(NYFS_MODULE_DESC);
MODULE_VERSION(NYFS_VERSION);
