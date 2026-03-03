// SPDX-License-Identifier: GPL-2.0
/*
 * gdrive.c — NyFS Google Drive userspace daemon IPC skeleton
 *
 * This is a STUB — it reserves the interface for future implementation.
 * The plan:
 *   - Register a misc char device /dev/nyfs_gdrive
 *   - A userspace C++ daemon opens it, polls for FS operation requests,
 *     executes them via Google APIs, and writes responses back
 *   - The kernel module queues requests when the GDrive backend is active
 *
 * Currently: all ioctls return -ENOSYS, matching the existing
 * GDriveBackend stub in include/nyfs/backend/gdrive_backend.h.
 *
 * Maps to: gdrive_backend.h (which returns -ENOSYS for everything today).
 */

#include "nyfs.h"

#include <linux/fs.h>
#include <linux/miscdevice.h>

#include "../shared/nyfs_ioctl.h"

/* ═══════════════════════════════════════════════════════════════════════════
 *  Char device operations (all stubs)
 * ═══════════════════════════════════════════════════════════════════════════ */

static int nyfs_gdrive_open(struct inode *inode, struct file *file)
{
	pr_debug("nyfs: gdrive device opened (pid=%d)\n", current->pid);
	return 0;
}

static int nyfs_gdrive_release(struct inode *inode, struct file *file)
{
	pr_debug("nyfs: gdrive device closed (pid=%d)\n", current->pid);
	return 0;
}

static long nyfs_gdrive_ioctl(struct file *file, unsigned int cmd,
			      unsigned long arg)
{
	switch (cmd) {
	case NYFS_IOC_GDRIVE_REQUEST:
		pr_info("nyfs: gdrive request ioctl — not implemented\n");
		return -ENOSYS;

	case NYFS_IOC_GDRIVE_RESPONSE:
		pr_info("nyfs: gdrive response ioctl — not implemented\n");
		return -ENOSYS;

	default:
		return -ENOTTY;
	}
}

static const struct file_operations nyfs_gdrive_fops = {
	.owner		= THIS_MODULE,
	.open		= nyfs_gdrive_open,
	.release	= nyfs_gdrive_release,
	.unlocked_ioctl	= nyfs_gdrive_ioctl,
	.compat_ioctl	= compat_ptr_ioctl,
};

static struct miscdevice nyfs_gdrive_misc = {
	.minor	= MISC_DYNAMIC_MINOR,
	.name	= "nyfs_gdrive",
	.fops	= &nyfs_gdrive_fops,
};

/* ═══════════════════════════════════════════════════════════════════════════
 *  Init / exit — called from main.c module_init / module_exit
 * ═══════════════════════════════════════════════════════════════════════════ */

int nyfs_gdrive_init(void)
{
	int err;

	err = misc_register(&nyfs_gdrive_misc);
	if (err) {
		pr_warn("nyfs: failed to register gdrive misc device (%d)\n",
			err);
		/* Non-fatal — the module still works for local passthrough */
		return 0;
	}

	pr_info("nyfs: gdrive char device registered at /dev/nyfs_gdrive\n");
	return 0;
}

void nyfs_gdrive_exit(void)
{
	misc_deregister(&nyfs_gdrive_misc);
}
