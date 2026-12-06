/* 4.19 compatibility shims for SukiSU-Nova v3.0.0 (force-included) */
#ifndef __NOVA419_COMPAT_H
#define __NOVA419_COMPAT_H

#include <linux/version.h>
#include <linux/kernel.h>
#include <linux/types.h>
#include <linux/uaccess.h>
#include <linux/sched.h>
#include <linux/cred.h>
#include <linux/fs.h>
#include <linux/mm.h>

#ifndef TWA_RESUME
#define TWA_RESUME 1
#endif

#ifndef untagged_addr
#define untagged_addr(addr) (addr)
#endif

#if LINUX_VERSION_CODE < KERNEL_VERSION(5, 8, 0)
static inline long nova419_strncpy_from_user_nofault(char *dst, const void __user *src, long count)
{
	mm_segment_t old_fs;
	long ret;

	if (unlikely(count <= 0))
		return 0;

	old_fs = get_fs();
	set_fs(USER_DS);
	pagefault_disable();
	ret = strncpy_from_user(dst, src, count);
	pagefault_enable();
	set_fs(old_fs);

	if (ret >= count) {
		ret = count;
		dst[ret - 1] = '\0';
	} else if (ret >= 0) {
		ret++;
	}
	return ret;
}
#define strncpy_from_user_nofault nova419_strncpy_from_user_nofault
#endif

#endif /* __NOVA419_COMPAT_H */
