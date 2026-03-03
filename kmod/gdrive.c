// SPDX-License-Identifier: GPL-2.0
#include "nyfs.h"

#include <linux/fs.h>
#include <linux/miscdevice.h>

#include "../shared/nyfs_ioctl.h"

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
pr_info("nyfs: gdrive request ioctl -- not implemented\n");
return -ENOSYS;

case NYFS_IOC_GDRIVE_RESPONSE:
pr_info("nyfs: gdrive response ioctl -- not implemented\n");
return -ENOSYS;

default:
return -ENOTTY;
}
}

static const struct file_operations nyfs_gdrive_fops = {
.owner= THIS_MODULE,
.open= nyfs_gdrive_open,
.release= nyfs_gdrive_release,
.unlocked_ioctl= nyfs_gdrive_ioctl,
.compat_ioctl= compat_ptr_ioctl,
};

static struct miscdevice nyfs_gdrive_misc = {
.minor= MISC_DYNAMIC_MINOR,
.name= "nyfs_gdrive",
.fops= &nyfs_gdrive_fops,
};

int nyfs_gdrive_init(void)
{
int err;

err = misc_register(&nyfs_gdrive_misc);
if (err) {
pr_warn("nyfs: failed to register gdrive misc device (%d)\n",
err);
/* non-fatal: module still works for local passthrough */
return 0;
}

pr_info("nyfs: gdrive char device registered at /dev/nyfs_gdrive\n");
return 0;
}

void nyfs_gdrive_exit(void)
{
misc_deregister(&nyfs_gdrive_misc);
}
