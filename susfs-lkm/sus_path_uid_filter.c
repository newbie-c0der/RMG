// SPDX-License-Identifier: GPL-2.0
/*
 * SUSFS path UID filter overlay for the LKM merge.
 *
 * The userspace ABI matches upstream SUSFS 2.4.0. Package names are resolved
 * against packages.list and the resulting app-id bitmap is published with RCU.
 */
#include <linux/bitops.h>
#include <linux/cred.h>
#include <linux/fs.h>
#include <linux/kernel.h>
#include <linux/limits.h>
#include <linux/mutex.h>
#include <linux/rcupdate.h>
#include <linux/slab.h>
#include <linux/string.h>
#include <linux/uaccess.h>
#include <linux/uidgid.h>
#include <linux/vmalloc.h>

#include "susfs_abi.h"
#include "sus_path_uid_filter.h"
#include "symbol_resolver.h"

#define SUS_PATH_UID_MIN 10000
#define SUS_PATH_UID_MAX 19999
#define SUS_PATH_UID_COUNT (SUS_PATH_UID_MAX - SUS_PATH_UID_MIN + 1)

struct susfs_path_uid_bitmap {
	struct rcu_head rcu;
	unsigned long bits[BITS_TO_LONGS(SUS_PATH_UID_COUNT)];
};

static struct susfs_path_uid_bitmap __rcu *path_uid_bitmap;
static DEFINE_MUTEX(path_uid_lock);

/* packages.list lines begin: package uid ... */
static int susfs_path_uid_mark_package(unsigned long *bits, const char *db,
				       const char *package, size_t package_len)
{
	const char *line = db;

	while (*line) {
		const char *end = strchr(line, '\n');
		const char *space;
		const char *uid_start;
		unsigned long uid = 0;

		if (!end)
			end = line + strlen(line);
		space = line;
		while (space < end && *space != ' ' && *space != '\t')
			space++;
		if (space < end && (size_t)(space - line) == package_len &&
		    !memcmp(line, package, package_len)) {
			uid_start = space + 1;
			while (uid_start < end && (*uid_start == ' ' || *uid_start == '\t'))
				uid_start++;
			if (uid_start == end)
				return -EINVAL;
			while (uid_start < end && *uid_start >= '0' &&
				   *uid_start <= '9') {
				unsigned int digit = *uid_start++ - '0';

				if (uid > (ULONG_MAX - digit) / 10)
					return -ERANGE;
				uid = uid * 10 + digit;
			}
			uid %= 100000;
			if (uid < SUS_PATH_UID_MIN || uid > SUS_PATH_UID_MAX)
				return -ERANGE;
			set_bit(uid - SUS_PATH_UID_MIN, bits);
			return 1;
		}
		line = *end ? end + 1 : end;
	}
	return 0;
}

static int susfs_path_uid_build(const char *apps,
			       struct susfs_path_uid_bitmap *bitmap)
{
	void *ksu_cred_addr;
	struct cred *ksu_cred;
	const struct cred *saved;
	struct file *file;
	loff_t pos = 0;
	char *db, *token, *cursor;
	ssize_t n;
	int ret = 0;

	if (!apps || !*apps)
		return -EINVAL;

	/* Resolve the credential held by BakaSU; packages.list is SELinux-protected. */
	ksu_cred_addr = (void *)find_kernel_symbol_exact_any("ksu_cred");
	if (!ksu_cred_addr)
		return -EACCES;
	ksu_cred = READ_ONCE(*(struct cred **)ksu_cred_addr);
	if (!ksu_cred)
		return -EACCES;
	saved = override_creds(ksu_cred);
	file = filp_open("/data/system/packages.list", O_RDONLY, 0);
	if (IS_ERR(file)) {
		ret = PTR_ERR(file);
		revert_creds(saved);
		return ret;
	}
	db = kvmalloc(1024 * 1024, GFP_KERNEL);
	if (!db) {
		filp_close(file, NULL);
		revert_creds(saved);
		return -ENOMEM;
	}
	n = kernel_read(file, db, 1024 * 1024 - 1, &pos);
	filp_close(file, NULL);
	revert_creds(saved);
	if (n <= 0) {
		kvfree(db);
		return n < 0 ? n : -ENOENT;
	}
	db[n] = '\0';

	cursor = (char *)apps;
	while ((token = strsep(&cursor, ", \t")) != NULL) {
		size_t len = strlen(token);
		const char *p;

		if (!len)
			continue;
		if (len > 255 || !strcmp(token, ".") || !strcmp(token, "..")) {
			ret = -EINVAL;
			break;
		}
		for (p = token; *p; p++) {
			if (!((*p >= 'a' && *p <= 'z') ||
			      (*p >= 'A' && *p <= 'Z') ||
			      (*p >= '0' && *p <= '9') ||
			      *p == '.' || *p == '_')) {
				ret = -EINVAL;
				break;
			}
		}
		if (ret)
			break;
		ret = susfs_path_uid_mark_package(bitmap->bits, db, token, len);
		if (ret < 0)
			break;
		ret = 0; /* Uninstalled package names are ignored, as upstream does. */
	}
	kvfree(db);
	return ret;
}

bool susfs_is_uid_allowed_for_sus_path(uid_t uid)
{
	struct susfs_path_uid_bitmap *bitmap;
	unsigned int app_id = uid % 100000;
	bool allowed = false;

	if (app_id < SUS_PATH_UID_MIN || app_id > SUS_PATH_UID_MAX)
		return false;
	rcu_read_lock();
	bitmap = rcu_dereference(path_uid_bitmap);
	if (bitmap)
		allowed = test_bit(app_id - SUS_PATH_UID_MIN, bitmap->bits);
	rcu_read_unlock();
	return allowed;
}

void susfs_set_sus_path_uid_filter(void __user **arg)
{
	struct st_susfs_sus_path_uid_filter *info;
	struct susfs_path_uid_bitmap *next, *old;
	int err = 0;

	info = kvmalloc(sizeof(*info), GFP_KERNEL | __GFP_ZERO);
	if (!info) {
		int err = -ENOMEM;

		if (copy_to_user(&((struct st_susfs_sus_path_uid_filter __user *)*arg)->err,
				 &err, sizeof(err)))
			pr_warn("sus_path_uid_filter: could not report allocation failure\n");
		return;
	}
	if (copy_from_user(info, (void __user *)*arg, sizeof(*info))) {
		err = -EFAULT;
		goto out;
	}
	if (!memchr(info->app_strings, '\0', sizeof(info->app_strings)) ||
	    !info->app_strings[0]) {
		err = -EINVAL;
		goto out;
	}
	next = kzalloc(sizeof(*next), GFP_KERNEL);
	if (!next) {
		err = -ENOMEM;
		goto out;
	}
	err = susfs_path_uid_build(info->app_strings, next);
	if (err) {
		kfree(next);
		goto out;
	}
	mutex_lock(&path_uid_lock);
	old = rcu_dereference_protected(path_uid_bitmap,
					lockdep_is_held(&path_uid_lock));
	rcu_assign_pointer(path_uid_bitmap, next);
	mutex_unlock(&path_uid_lock);
	synchronize_rcu();
	kfree(old);
out:
	if (copy_to_user(&((struct st_susfs_sus_path_uid_filter __user *)*arg)->err,
			 &err, sizeof(err)))
		err = -EFAULT;
	kvfree(info);
}

void susfs_path_uid_filter_exit(void)
{
	struct susfs_path_uid_bitmap *old;

	mutex_lock(&path_uid_lock);
	old = rcu_dereference_protected(path_uid_bitmap,
					lockdep_is_held(&path_uid_lock));
	RCU_INIT_POINTER(path_uid_bitmap, NULL);
	mutex_unlock(&path_uid_lock);
	synchronize_rcu();
	kfree(old);
}
