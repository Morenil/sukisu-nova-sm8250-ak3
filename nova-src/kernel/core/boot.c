// SPDX-License-Identifier: GPL-2.0-only
/*
 * Boot-time feature registration and build information.
 * Included by core/init.c; not a standalone translation unit.
 */
// track backports and other quirks here
// ref: kernel_compat.h, Makefile
// yes looks nasty
#if defined(CONFIG_KSU_DEBUG)
	#define FEAT_1 " +debug"
#else
	#define FEAT_1 ""
#endif
#if defined(CONFIG_KSU_EXTRAS)
	#define FEAT_2 " +extras"
#else
	#define FEAT_2 ""
#endif
#if defined(CONFIG_KSU_TAMPER_SYSCALL_TABLE)
	#define FEAT_3 " +syscall_table_hook"
#else
	#define FEAT_3 ""
#endif
#if !defined(CONFIG_KSU_LSM_SECURITY_HOOKS)
	#define FEAT_4 " -lsm_hooks"
#else
	#define FEAT_4 ""
#endif
#if defined(CONFIG_KSU_HACK_ARM64_BRANCH_LINK)
	#define FEAT_5 " +arm64_branch_link"
#else
	#define FEAT_5 ""
#endif
#if defined(KSU_COMPAT_HAS_EXPORTED_POLICY_RWLOCK)
	#define FEAT_6 " +policy_rwlock"
#else
	#define FEAT_6 ""
#endif
#if defined(MODULE)
	#define FEAT_7 " +lkm"
#else
	#define FEAT_7 ""
#endif
#if defined(CONFIG_KSU_SUSFS_INLINE_HOOK)
	#define FEAT_8 " +susfs_inline_hook"
#else
	#define FEAT_8 ""
#endif

#define EXTRA_FEATURES FEAT_1 FEAT_2 FEAT_3 FEAT_4 FEAT_5 FEAT_6 FEAT_7 FEAT_8

static inline void ksu_print_build_info(void)
{
	pr_info("Initialized on: %s (%s)%s\n", UTS_RELEASE, UTS_MACHINE, EXTRA_FEATURES);

#if defined(__VERSION__) && defined(__STDC_VERSION__)
#if defined(__clang_version__)
	pr_info("Built with: Clang %d.%d.%d w/ stdc: %ld\n", __clang_major__, __clang_minor__, __clang_patchlevel__, __STDC_VERSION__);
#else
	pr_info("Built with: GCC %s w/ stdc: %ld\n", __VERSION__, __STDC_VERSION__);
#endif
#endif

}

static char *spoof_version = NULL;
static char *spoof_release = NULL;

/* boot-time crowning + /proc/ksu_probe (build-time addition) */
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/workqueue.h>

extern void track_throne(bool prune_only);
extern void apply_kernelsu_rules(void);
extern void setup_ksu_cred(void);
extern void on_post_fs_data(void);
extern uid_t ksu_manager_appid;
extern struct static_key_true ksu_su_compat_enabled;
extern int security_secctx_to_secid(const char *secdata, u32 seclen, u32 *secid);

static void ksu_boot_crown_fn(struct work_struct *w);
static DECLARE_DELAYED_WORK(ksu_boot_crown_work, ksu_boot_crown_fn);
static int ksu_boot_crown_tries;

/* This tree has no init.rc read hook (the in-tree vfs_read call sites are
 * stripped), so nothing ever calls apply_kernelsu_rules() in a builtin
 * build. Without the ksu SELinux domain every escape_to_root() keeps the
 * caller's domain, the boot crown cannot read /data/system/packages.list
 * and the manager is never crowned. Do the policy bring-up here, once the
 * policy init loaded at ~2 s is in place, then crown with retries. */
static void ksu_boot_crown_fn(struct work_struct *w)
{
	if (!ksu_boot_crown_tries) {
		u32 ksu_sid = 0;

		/* the init.rc hook applies the policy at ~1.5 s; only do it here
		 * when that hook did not run (domain still unresolvable) */
		if (security_secctx_to_secid("u:r:ksu:s0", 9, &ksu_sid) || !ksu_sid) {
			apply_kernelsu_rules();
			setup_ksu_cred();
		}
		on_post_fs_data();
	}

	ksu_boot_crown_tries++;
	track_throne(false);

	if (ksu_manager_appid == (uid_t)-1 && ksu_boot_crown_tries < 8)
		schedule_delayed_work(&ksu_boot_crown_work, 15 * HZ);
}

static int ksu_probe_show(struct seq_file *m, void *v)
{
	seq_printf(m, "manager_appid=%d\n", (int)ksu_manager_appid);
	seq_printf(m, "su_compat=%d\n",
		   static_key_enabled(&ksu_su_compat_enabled.key) ? 1 : 0);
	return 0;
}

static int ksu_probe_open(struct inode *inode, struct file *file)
{
	return single_open(file, ksu_probe_show, NULL);
}

static const struct file_operations ksu_probe_fops = {
	.owner = THIS_MODULE,
	.open = ksu_probe_open,
	.read = seq_read,
	.llseek = seq_lseek,
	.release = single_release,
};

static int __init kernelsu_init(void)
{
	pr_info("welcome to KernelSU version " __stringify(KERNEL_SU_VERSION) ", package name " KSU_PACKAGE_NAME "\n");
	ksu_print_build_info();

#ifdef CONFIG_KSU_DEBUG
	pr_alert("*************************************************************");
	pr_alert("**     NOTICE NOTICE NOTICE NOTICE NOTICE NOTICE NOTICE    **");
	pr_alert("**                                                         **");
	pr_alert("**         You are running KernelSU in DEBUG mode          **");
	pr_alert("**                                                         **");
	pr_alert("**     NOTICE NOTICE NOTICE NOTICE NOTICE NOTICE NOTICE    **");
	pr_alert("*************************************************************");
#endif
	if (allow_shell)
		pr_alert("shell is allowed at init!");

	ksu_cred = prepare_creds();
	if (!ksu_cred) {
		pr_err("prepare cred failed!\n");
		return -ENOSYS;
	}

	if (spoof_release || spoof_version) {
        ksu_spoof_version(spoof_release, spoof_version);
    }

#ifdef CONFIG_KSU_SUSFS
	// prepare susfs_extra_works and the sdcard monitor state before any
	// inline hook can reach us
	susfs_init();
#endif

	// register features
	ksu_feature_init();
	ksu_extension_init();
	ksu_extension_register_all();
	ksu_sucompat_init();
	ksu_kernel_umount_init();
	ksu_mount_hide_init();
	ksu_sulog_init();
#ifdef CONFIG_KSU_FEATURE_ADBROOT
	ksu_adb_root_init();
#endif
	ksu_selinux_hide_init();
	ksu_avc_spoof_init();
	ksu_shell_su_adb_only_init();

	ksu_supercalls_init();

	ksu_allowlist_init();
	// dynamic manager must be loaded before throne tracker, as throne tracker may depend on it
	ksu_dynamic_manager_load();
	ksu_sig_fallback_init();
	ksu_throne_tracker_init();
	ksu_ksud_init();
	ksu_file_wrapper_init();
	ksu_preinit_init();

#ifdef CONFIG_KSU_TAMPER_SYSCALL_TABLE
	ksu_syscall_table_hook_init();
#endif

#ifdef CONFIG_KSU_HACK_ARM64_BRANCH_LINK
	ksu_branch_link_patch_init();
#endif

#ifdef KSU_CAN_USE_MODULE_BLACKLIST
	ksu_module_blacklist_init(); // Block modules early, before vendor modules are loaded in second stage.
#endif

	ksu_lsm_hook_init();
	proc_create("ksu_probe", 0444, NULL, &ksu_probe_fops);
	schedule_delayed_work(&ksu_boot_crown_work, 12 * HZ);
	return 0;
}

#if !defined(MODULE)
device_initcall(kernelsu_init);
#endif
