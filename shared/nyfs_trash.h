/* SPDX-License-Identifier: GPL-2.0 OR MIT */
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

static inline int nyfs_is_trash_path(const char *path)
{
if (!path)
return 0;

if (strcmp(path, "/" NYFS_TRASH_DIR) == 0)
return 1;

/* "/.Trash/" prefix -- 1 + NYFS_TRASH_DIR_LEN + 1 = 8 chars */
if (strncmp(path, "/" NYFS_TRASH_DIR "/",
    1 + NYFS_TRASH_DIR_LEN + 1) == 0)
return 1;

return 0;
}

static inline int nyfs_is_status_name(const char *name)
{
return name && strcmp(name, NYFS_STATUS_FILE) == 0;
}

#ifdef __cplusplus
} /* extern "C" */

static inline bool nyfs_is_trash_path(const std::string &path)
{
return nyfs_is_trash_path(path.c_str());
}
#endif

#endif /* NYFS_TRASH_H */
