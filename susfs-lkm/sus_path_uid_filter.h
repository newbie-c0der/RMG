/* SPDX-License-Identifier: GPL-2.0 */
#ifndef __SUSFS_PATH_UID_FILTER_H
#define __SUSFS_PATH_UID_FILTER_H

#include <linux/types.h>

struct susfs_path_uid_bitmap;

/* The selected app UIDs are allowed to see SUS_PATH entries. */
bool susfs_is_uid_allowed_for_sus_path(uid_t uid);
void susfs_set_sus_path_uid_filter(void __user **arg);
void susfs_path_uid_filter_exit(void);

#endif
