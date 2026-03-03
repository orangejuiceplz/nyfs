/* SPDX-License-Identifier: GPL-2.0 OR MIT */
/*
 * nyfs_constants.h — shared constants between FUSE userspace and kernel module
 *
 * This header must compile as both C (kernel) and C++ (userspace).
 */
#ifndef NYFS_CONSTANTS_H
#define NYFS_CONSTANTS_H

#define NYFS_MAGIC          0x4E594653  /* "NYFS" in hex */
#define NYFS_VERSION        "0.5.0"
#define NYFS_MAX_NAME_LEN   255

#define NYFS_TRASH_DIR      ".Trash"
#define NYFS_TRASH_DIR_LEN  6

#define NYFS_STATUS_FILE    ".nyfs_status"
#define NYFS_STATUS_FILE_LEN 12

/* Default mount option values */
#define NYFS_DEFAULT_BLOCK_SIZE 4096

#endif /* NYFS_CONSTANTS_H */
