/* SPDX-License-Identifier: GPL-2.0 OR MIT */
#ifndef NYFS_CONSTANTS_H
#define NYFS_CONSTANTS_H

#define NYFS_MAGIC          0x4E594653  /* "NYFS" in hex */
#define NYFS_VERSION        "0.5.0"
#define NYFS_MAX_NAME_LEN   255

#define NYFS_TRASH_DIR      ".Trash"
#define NYFS_TRASH_DIR_LEN  6

#define NYFS_STATUS_FILE    ".nyfs_status"
#define NYFS_STATUS_FILE_LEN 12

#define NYFS_DEFAULT_BLOCK_SIZE 4096

#define NYFS_MODULE_NAME    "nyfs"
#define NYFS_MODULE_DESC    "NyFS stackable passthrough filesystem"

#endif /* NYFS_CONSTANTS_H */
