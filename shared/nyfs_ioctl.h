/* SPDX-License-Identifier: GPL-2.0 OR MIT */
/*
 * nyfs_ioctl.h — ioctl interface for nyfs kernel module
 *
 * Reserved ioctl numbers for future GDrive userspace daemon communication
 * and general module control. Compiles as both C and C++.
 */
#ifndef NYFS_IOCTL_H
#define NYFS_IOCTL_H

#ifdef __KERNEL__
#include <linux/ioctl.h>
#else
#include <sys/ioctl.h>
#endif

#define NYFS_IOC_MAGIC  'N'

/*
 * General module ioctls
 */
#define NYFS_IOC_GET_STATUS     _IOR(NYFS_IOC_MAGIC, 0x01, struct nyfs_ioctl_status)

/*
 * GDrive daemon ioctls (reserved, not yet implemented)
 *
 * The communication model: the kernel module queues filesystem operation
 * requests. The userspace daemon polls /dev/nyfs_gdrive, reads requests,
 * executes them via Google APIs, and writes responses back.
 */
#define NYFS_IOC_GDRIVE_REQUEST   _IOR(NYFS_IOC_MAGIC, 0x10, struct nyfs_gdrive_request)
#define NYFS_IOC_GDRIVE_RESPONSE  _IOW(NYFS_IOC_MAGIC, 0x11, struct nyfs_gdrive_response)

/*
 * Status ioctl payload
 */
struct nyfs_ioctl_status {
	__u32 magic;
	__u32 flags;            /* NYFS_FLAG_* below */
	__u64 uptime_secs;
	__u64 open_files;
	char  lower_fs[32];
	char  lower_path[256];
};

/* Flag bits for nyfs_ioctl_status.flags */
#define NYFS_FLAG_READ_ONLY       (1 << 0)
#define NYFS_FLAG_NO_TRASH        (1 << 1)
#define NYFS_FLAG_NO_ACCESS_CHECK (1 << 2)

/*
 * GDrive request/response opcodes (reserved)
 */
enum nyfs_gdrive_opcode {
	NYFS_GDRIVE_OP_LOOKUP = 1,
	NYFS_GDRIVE_OP_READ,
	NYFS_GDRIVE_OP_WRITE,
	NYFS_GDRIVE_OP_CREATE,
	NYFS_GDRIVE_OP_UNLINK,
	NYFS_GDRIVE_OP_MKDIR,
	NYFS_GDRIVE_OP_RMDIR,
	NYFS_GDRIVE_OP_RENAME,
	NYFS_GDRIVE_OP_LIST,
};

/*
 * GDrive IPC structs (reserved — not yet implemented)
 */
struct nyfs_gdrive_request {
	__u32 id;
	__u32 opcode;           /* enum nyfs_gdrive_opcode */
	__u64 offset;
	__u64 size;
	char  path[256];
	char  path2[256];       /* for rename: destination */
};

struct nyfs_gdrive_response {
	__u32 id;
	__s32 result;           /* 0 on success, -errno on failure */
	__u64 size;
	/* data follows in a separate read() if needed */
};

#endif /* NYFS_IOCTL_H */
