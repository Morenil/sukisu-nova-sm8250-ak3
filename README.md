# munch MIUI 内核自动构建（SukiSU-Nova + SUSFS 2.4.0 / Inline Hook）

Xiaomi **munch**（POCO F4 / Redmi K40S，SM8250）MIUI / HyperOS 底包用的内核构建流水线。
一次运行直接产出**可刷入的 AnyKernel3 zip**，并发布到 Actions Artifacts。

## 产出

| 变体 | 内容 | 用途 |
|---|---|---|
| `SukiSU` | SukiSU-Nova `builtin`（zako 源）+ **SUSFS v2.4.0**（inline hook）+ KPM 关闭 | 日常使用 |
| `vanilla` | 同源码同配置，但**无 KSU、无 SUSFS** | 对照排查「卡一屏」 |

- 源码：`liyafe1997/kernel_xiaomi_sm8250_mod@android15-lineage22-mod`
- 工具链：LineageOS `clang-r416183b`（clang 12）+ GNU binutils
- 版本串固定为 `4.19.157-Ikun-KirinNova`（由 workflow 的 `LOCALVERSION_SUFFIX` 决定）。
  注意：它和 ROM 里厂商 `.ko` 的 vermagic 不再一致，厂商模块可能因此加载失败。
- 内核里编进去的 `KSU_VERSION`：由 `env.KSU_VER` 统一决定（当前 `35138`）。
  管理器有最低版本要求，低于它的内核会被当成“版本过低 / 不可用”。

## 刷完没 root 的三个原因（已修）

### 1. Nova 的 execve 回调被 strip 掉了，没人补回来

`CONFIG_KSU_SUSFS=y` 时，Nova 会把自己的 hook 后端（`sys_call_table` /
`arm64 branch-link` / kprobe）**全部编掉**，只依赖内核源码里的内联回调
（Nova Kconfig 原文：*the three KSU hook backends stay available for builds
without SUSFS*）。`susfs/strip-1.5.7.js` 会把整棵树里所有 `#ifdef CONFIG_KSU*`
块删掉，而 `susfs-2.4.0-liyafe-additions.patch` 只补回 `susfs_*` 调用，
`fs/exec.c` 的 execve 回调从缺。

现在补上了 `susfs/ksu-execve-hook.patch`（`do_execve` / `compat_do_execve`，
用 Nova 的 `ksu_su_compat_enabled` + `ksu_handle_execveat(_sucompat)`），
与已有的 `ksu-reboot-hook.patch`、`ksu-setresuid-hook.patch` 配套。

**SUSFS 模式下内核只需要这三类回调**（对着 `shirkneko/SukiSU@builtin` 的源码核过）：

| 回调 | 位置 | 作用 |
|---|---|---|
| `ksu_handle_execveat(_sucompat)` | `fs/exec.c` | 接管 `su` / `ksud` 的 exec，拿到 root |
| `ksu_handle_setresuid` | `kernel/sys.c` | 给管理器进程装 `[ksu_driver]` fd，管理器才“看见”内核 |
| `ksu_handle_sys_reboot` | `kernel/reboot.c` | 老流程通过 reboot magic 装 fd |

`ksu_handle_stat` / `ksu_handle_faccessat` 在 SUSFS 分支里的签名是
`struct filename **`，必须在 `getname` 之后调用、并且被改写的名字要参与后续查找；
4.19 的 syscall 包装层只有用户态指针，硬接过去既编不过也不会生效。
它们只影响“把 su 伪装成 sh”的检测对抗，不影响 root 本身。

CI 里加了 ABI 断言：上面几个符号的签名一旦上游改动，构建立刻失败。

### 2. 版本号改在了不生效的文件上

builtin 的 in-tree 构建走 `kernel/Kbuild` + `kernel/kbuild-config/version.mk`
（kbuild 优先用 `Kbuild`，`Makefile` 被忽略），原来的
`sed ... KernelSU/kernel/Makefile` 其实什么都没改：
构建日志里仍是 `-- SukiSU-Nova version: 30007`。现在在
`version.mk` 的 `KSU_VERSION :=` 和 `-DKSU_VERSION=` 两处同时改，
并且 `grep` 断言改成功，否则构建直接失败。

### 3. AK3 可能“刷了个寂寞”

`ak3/anykernel.sh` 原来用 `/system/build.prop` 的 `ro.build.flavor` 判断 ROM：
从内核刷写 App / recovery 刷入时 `/system` 通常没挂载，取不到值 → 走 `aosp`
分支 → `There is no kernel files for AOSP ROM in this zip!` 退出，boot 一个字节
都没写，开机还是旧内核（自然没有 root）。另外 `ak3-core.sh` 在
`/postinstall/tmp` 存在时会把 `SLOT` 翻到 **inactive**（那是 OTA 用的逻辑），
从系统里刷 boot 会写到另一个槽。

现在：

- ROM 判定取 `ro.build.flavor` 的多来源（`/system`、`/system_root/system`、`/vendor`、`getprop`），
  取不到就按 `miui`，并且按 zip 里实际存在的 `kernels/*/Image` 兜底；
- `SLOT_SELECT=active`，永远写当前活动槽；
- **只刷 `Image`**：不再把 `dtb`、`dtbo.img` 打进包
  （那两份是 AstideLabs 那套留下的静态文件，不是本流水线编出来的，
  会覆盖 ROM 自己的 dtb、并往 dtbo 分区写一个陌生镜像），
  boot.img 原有的 dtb 由 `magiskboot` 原样保留。

### 4. 管理器“加冕”是事件驱动的，可能永远不触发

源码里 `ksu_throne_tracker_init()` 是空函数，给管理器设置 `ksu_manager_appid`
只有两个触发点：

- `on_boot_completed()`：要 `/data/adb/ksud` 正常跑完 boot-completed；
- `pkg_observer`：`/data/system/packages.list` 被重写（LSM `inode_rename` 钩子）。

两者都没发生时，内核永远不认管理器 → 管理器拿不到 `[ksu_driver]` fd →
一直显示“未安装”。

现在加了 `susfs/ksu-boot-crown.patch`：开机 45 秒后主动调一次
`track_throne(false)`，不依赖 ksud 和 rename 事件，自己扫 `/data/app` 并加冕。
同时注册 `/proc/ksu_probe`（0444）：

```
manager_appid=<uid 或 -1>
su_compat=1
```

`manager_appid=-1` 表示还没加冕；等于管理器 uid 就是认到了。
注意加冕之后要**重新打开一次管理器**，fd 是在进程启动时装的。

## 怎么用

1. Actions → `Build munch MIUI kernel` → **Run workflow**
2. 约 45–60 分钟，产物在 **Artifacts**：
   - 下载的附件（GitHub 打的包，名字里不带 CRC32）：
     `Kernel_MIUI_munch_<Suffix>_<date>_anykernel3.zip`
   - 里面真正刷的 AK3（名字末尾是它自己的 CRC32）：
     `Kernel_MIUI_munch_<Suffix>_<date>_anykernel3_<CRC32>.zip`
     （`Suffix` = `SukiSU-Nova-SUSFS` / `Vanilla`，`date` = 构建当天日期，`CRC32` = 整包标准 CRC-32 的大写 8 位十六进制）
   - `buildlog-<variant>-<run号>`（含 `build.log` 和 `out/.config`）
3. 用支持 AnyKernel3 的 recovery / 内核刷写 App 刷入。**刷前备份 boot**。

## 刷完怎么确认到底有没有生效

1. 设置 → 关于手机 → 内核版本，应含 `4.19.157-Ikun-KirinNova`；
2. 刷写时看日志里有没有 `-> Kernel: .../kernels/miui/Image` 和 `Flashing image`；
   出现 `Aborting` 就说明没写进去；
3. 管理器里“内核”一栏的版本号应等于 `KSU_VER`（35138）；显示“未安装”说明
   内核没被替换或 KSU 没起来；
4. 有 root 后 `dmesg | grep -i ksu` 能看到
   `welcome to KernelSU version 35138` / `install fd for manager`。

## 卡一屏排查

1. 先刷 `vanilla`。它能进系统 → 问题出在 KSU/SUSFS；它也卡 → 问题在基础构建/打包。
2. 取内核日志（pstore 掉电保留）：
   - `adb shell su -c 'cat /sys/fs/pstore/console-ramoops-0'`（或 recovery 里 `adb pull /sys/fs/pstore`）

## 想改东西改哪里

| 想改什么 | 改哪里 |
|---|---|
| 源码仓库/分支 | workflow 的 `BASE_REPO` / `BASE_REF` |
| MIUI 配置块 | workflow `Configure` 里的 `scripts/config` 段 |
| 开/关 SUSFS 子功能 | `Configure` 里的 `SUSFS_FEATURES` |
| SUSFS 版本 | 替换 `susfs/susfs-2.4.0-liyafe-additions.patch` |
| SukiSU 版本 | `Resolve variant` 里的 `url` / `ref` |
| 内核自报的 KSU 版本 | workflow `env.KSU_VER` |
| AK3 行为 | `ak3/anykernel.sh` |

## 已知说明

- 该源码树不含 `CONFIG_MODULE_SIG` 的签名密钥；`MODULE_SIG` 保持默认（非 FORCE）。
- `anykernel.sh` 已按 munch 做设备校验（`device.name1=munch`、`device.name2=munchin`）。
