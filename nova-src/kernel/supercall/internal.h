#ifndef __KSU_H_SUPERCALL_INTERNAL
#define __KSU_H_SUPERCALL_INTERNAL

#define KSU_DIAG_MAGIC 0x4455534b /* 'KSUD' */
#define KSU_DIAG_VERSION 1
/* _IOWR('K', 60, 64) — struct ksu_diag_state is 64 bytes (BUILD_BUG_ON'd) */
#define KSU_IOCTL_DIAG 0xC0404B3CUL

struct ksu_diag_state {
	__u32 magic;
	__u32 version;
	__s32 sepolicy_ret;
	__u32 sepolicy_stage;
	__u32 api_flags;
	__u32 rc_hooked;
	__s32 manager_appid;
	__u32 sid_ksu;
	__u32 sid_zygote;
	__u32 sid_init;
	__s32 domain_err;
	__u32 domain_sid;
	__u32 crown_attempts;
	__u32 crown_stage;
	__s32 crown_err;
	__u32 crown_uid;
};

extern struct ksu_diag_state ksu_diag;

bool only_manager(void);
bool only_root(void);
bool require_load_policy_perm(void);
bool manager_or_root(void);
bool always_allow(void);
bool allowed_for_su(void);

long ksu_supercall_handle_ioctl(const struct file *filp, unsigned int cmd, void __user *argp);
void ksu_supercall_dump_commands(void);
void ksu_supercall_cleanup_state(void);

#endif // __KSU_H_SUPERCALL_INTERNAL
