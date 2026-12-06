/* 4.19 compatibility objects for SukiSU-Nova v3.0.0 */
#include <linux/version.h>
#include <linux/kernel.h>
#include <linux/fs.h>
#include <linux/file.h>
#include <linux/fdtable.h>
#include <linux/mount.h>
#include <linux/namei.h>
#include <linux/path.h>
#include <linux/dcache.h>
#include <linux/sched.h>
#include <linux/uaccess.h>
#include <linux/cred.h>

#if LINUX_VERSION_CODE < KERNEL_VERSION(5, 11, 0)
__weak int close_fd(unsigned fd)
{
	return __close_fd(current->files, fd);
}
#endif

#if LINUX_VERSION_CODE < KERNEL_VERSION(5, 9, 0)
__weak int path_mount(const char *dev_name, struct path *path, const char *type_page,
		      unsigned long flags, void *data_page)
{
	char buf[384] = { 0 };
	char *realpath = d_path(path, buf, sizeof(buf) - 1);
	mm_segment_t old_fs;
	long ret;

	if (!(realpath && realpath != buf))
		return -ENOENT;

	old_fs = get_fs();
	set_fs(KERNEL_DS);
	ret = do_mount(dev_name, (const char __user *)realpath, type_page, flags, data_page);
	set_fs(old_fs);

	return ret;
}

__weak int path_umount(struct path *path, int flags)
{
	char buf[256] = { 0 };
	char *usermnt = d_path(path, buf, sizeof(buf) - 1);
	mm_segment_t old_fs;
	int ret;

	if (!(usermnt && usermnt != buf)) {
		ret = -ENOENT;
		goto out;
	}

	old_fs = get_fs();
	set_fs(KERNEL_DS);
#if LINUX_VERSION_CODE >= KERNEL_VERSION(4, 17, 0)
	ret = ksys_umount((char __user *)usermnt, flags);
#else
	ret = (int)sys_umount((char __user *)usermnt, flags);
#endif
	set_fs(old_fs);

out:
	path_put(path);
	return ret;
}
#endif
