/* SPDX-License-Identifier: GPL-2.0 OR MIT */
/*
 * nyfs_trash.h — shared trash path detection logic
 *
 * Compiles as both C (kernel) and C++ (userspace).
 */
#ifndef NYFS_TRASH_H
#define NYFS_TRASH_H

#include "nyfs_constants.h"

#ifdef __cplusplus
#include <cstring>
#include <string>
#else
#include <string.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Check whether a path is the trash directory itself or under it.
 * path must be an absolute VFS path (starting with /).
 */
static inline int nyfs_is_trash_path(const char *path)
{
	if (!path)
		return 0;

	/* exact match: "/.Trash" */
	if (strcmp(path, "/" NYFS_TRASH_DIR) == 0)
		return 1;

	/* prefix match: "/.Trash/" */
	if (strncmp(path, "/" NYFS_TRASH_DIR "/",
		    1 + NYFS_TRASH_DIR_LEN + 1) == 0)
		return 1;

	return 0;
}

/*
 * Check whether a dentry name (not full path) matches the status file.
 */
static inline int nyfs_is_status_name(const char *name)
{
	return name && strcmp(name, NYFS_STATUS_FILE) == 0;
}

#ifdef __cplusplus
} /* extern "C" */

/*
 * C++ overload accepting std::string — for FUSE userspace code.
 */
static inline bool nyfs_is_trash_path(const std::string &path)
{
	return nyfs_is_trash_path(path.c_str());
}
#endif

#endif /* NYFS_TRASH_H */
