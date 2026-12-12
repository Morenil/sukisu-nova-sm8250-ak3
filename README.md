# munch 内核构建（SukiSU-Nova + SUSFS 2.4.0）

面向 **Xiaomi munch / Redmi K40S / POCO F4（SM8250）MIUI 14** 的 4.19.157 内核自动构建仓库。
跑一次 Actions，直接产出**可刷入的 AnyKernel3 刷机包**：内核 + SukiSU-Nova（root）+ SUSFS 2.4.0（隐藏）。

> 仅供本机型自用构建，刷机风险自负。

## 这个仓库是干嘛的

一条流水线，从源码到刷机包，全部在 GitHub Actions 上完成：

1. 拉取 `liyafe1997/kernel_xiaomi_sm8250_mod@android15-lineage22-mod`（4.19.157 基线）
2. 打 MIUI 显示相关的 DTS 面板补丁（`miui/patch-dts.sh`）
3. 剥掉内核树里旧的 KSU / SUSFS 集成（`susfs/strip-1.5.7.js`）
4. 装入 **SukiSU-Nova** 的 `builtin` 分支（zako 源）
5. 应用 **SUSFS 2.4.0**（inline hook）和必要的内核侧回调补丁（execve / setresuid / reboot / init.rc）
6. 编译 `Image`，打包成 **AnyKernel3** 刷机包并上传到 Actions Artifacts

## 产物

| 变体 | 内容 | 用途 |
|---|---|---|
| `SukiSU` | SukiSU-Nova `builtin` + SUSFS v2.4.0（inline hook）+ KPM 关闭 | 日常使用（带 root） |
| `vanilla` | 同源码同配置，**无 KSU、无 SUSFS** | 对照组，排查「卡二屏 / 不开机」 |

- 版本串固定 **`4.19.157-Ikun-KirinNova`**（workflow 的 `LOCALVERSION_SUFFIX`）。它和 ROM 里厂商 `.ko` 的 vermagic 不再一致，个别厂商模块可能因此加载失败。
- 内核里的 `KSU_VERSION` 由 `env.KSU_VER` 统一决定（当前 `35138`）。管理器版本必须 ≥ 这个值，否则会显示「版本过低 / 不可用」。
- 刷机包命名：`Kernel_MIUI_munch_<变体>_<构建日期>_anykernel3_<CRC32>.zip`，Actions 附件名与包内文件同名。

## 怎么用

1. Actions → **Build munch MIUI kernel** → *Run workflow*，选 `main` 或 `fix/root-detect`
2. 跑完下载对应变体的 artifact，解压出里面的 `..._<CRC32>.zip`
3. 用系统内跑的内核刷写 App（Kernel Flasher 之类，A/B 机会自动处理槽位），或进 recovery 刷入
4. 重启后打开 **SukiSU Nova** 管理器（包名 `com.sukisu.nova`，版本 ≥ 35138），确认显示「Built-in · 工作中」

**刷之前**：先备份 boot 分区（或留一份能开机的旧包），A/B 机型确认当前槽位。

## 这个分支修了什么（`fix/root-detect`）

之前刷完内核，管理器一直显示「未安装」、模块也不生效。根因是两条内核侧的钩子被剥离后没有补回，已在本分支修复：

| 问题 | 根因 | 修法 |
|---|---|---|
| 管理器识别不到 root | 内联构建里没有任何路径调用 `apply_kernelsu_rules()`，SELinux 策略里没有 `u:r:ksu:s0`，提权只换 uid 不换域，加冕线程读不到 `/data/system/packages.list`（EACCES） | 恢复 init.rc 读取钩子触发策略注入；再加 12 秒兜底注入 + 每 15 秒重试加冕 |
| 重启后模块不生效 | `CONFIG_KSU_SUSFS` 下 `file_permission` 只装了 mount-hide，init.rc 钩子被跳过，`ksud` 从不启动 | 该分支同样安装带 rc 钩子的 `ksu_file_permission`，ksud 开机正常跑 post-fs-data / services |
| 排查困难 | 内核日志读不到 | 新增 `KSU_IOCTL_DIAG`（always_allow）诊断命令，可读策略注入阶段、加冕进度、SELinux SID、各钩子符号解析情况 |

## 目录结构

```
ak3/                  AnyKernel3 打包模板（anykernel.sh、tools、META-INF）
miui/                 MIUI 显示相关 DTS 补丁脚本
susfs/                SUSFS / KSU 内核侧补丁与剥离脚本
  strip-1.5.7.js      删除树内旧 KSU/SUSFS 集成
  susfs-2.4.0-*.patch SUSFS 2.4.0 本体
  ksu-*-hook.patch    execve / setresuid / reboot 内联回调
  ksu-boot-crown.patch 开机策略注入 + 加冕 + init.rc 钩子开关
  ksu-diag.patch      KSU_IOCTL_DIAG 诊断命令
.github/workflows/build.yml  构建流水线
```

## 说明与限制

- 只适用于 **munch / SM8250 / MIUI 14**，其它机型不要刷。
- 版本串与厂商模块 vermagic 不一致，属于已知取舍（换 root 方案必然如此）。
- 本仓库不带发行版附件，产物只在 Actions Artifacts 里，按上面的命名下载即可。
