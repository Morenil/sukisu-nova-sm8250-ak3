# munch MIUI 内核自动构建（SukiSU-Nova + SUSFS 2.4.0 / Inline Hook）

Xiaomi **munch**（POCO F4 / Redmi K40S，SM8250）MIUI / HyperOS 底包用的内核构建流水线。
一次运行直接产出**可刷入的 AnyKernel3 zip**，并发布到 Releases。

## 产出

| 变体 | 内容 | 用途 |
|---|---|---|
| `nova240` | SukiSU-Nova `builtin` + **SUSFS v2.4.0**（SUSFS Inline Hook）+ KPM 关闭 | 日常使用 |
| `vanilla` | 同源码同配置，但**无 KSU、无 SUSFS** | 对照排查「卡一屏」 |

- 源码：`liyafe1997/kernel_xiaomi_sm8250_mod@android15-lineage22-mod`
  （用户原内核就是这个仓库编的，版本串 `4.19.325-20260714-f99dda94-perf+`）
- MIUI 配方：`munch_defconfig` + `build.sh` 里的 MIUI 配置块 + `miui/patch-dts.sh` 的 DTS 面板补丁
- 工具链：LineageOS `clang-r416183b`（clang 12）+ GNU binutils（与原构建机同代；之前的 Ubuntu clang 21 构建会卡一屏，已换掉）
- 版本串固定为 `4.19.325-20260714-f99dda94-perf+`，与 ROM 里厂商 `.ko` 的 vermagic 一致
- SUSFS：v2.4.0，通过 `susfs/susfs-2.4.0-liyafe.patch` **整段剥离** 仓库自带的 v1.5.7 集成后再安装
  （`CONFIG_KSU_SUSFS=y` 时 Nova 唯一后端就是 `SUSFS_INLINE_HOOK`，构建日志会打印）
- 打包：`ak3/` 里的 AnyKernel3 骨架 + 新编 `Image`

## 怎么用

1. 打开仓库 **Actions** → 左侧 `Build munch MIUI kernel` → **Run workflow**
2. 等约 45–60 分钟，产物：
   - **Releases**：`munch-miui-<variant>-<版本串>-<run号>`，带 `.zip` 和 `.sha256`
   - **Artifacts**：`AK3-<variant>-<版本串>`、`buildlog-<variant>-<run号>`（含 `build.log` 与 `out/.config`）
3. 用支持 AnyKernel3 的 recovery / 内核刷写 App 刷入。**刷前备份 boot**，AK3 只改 boot。

推送 `ak3/**`、`miui/**`、`susfs/**` 的改动会自动触发构建。

## 验证点（CI 里自动断言）

`nova240` 构建日志必须出现：

```
-- KERNEL_TYPE: Non-GKI
-- KPM is disabled
-- SUSFS_VERSION: v2.4.0
-- using SUSFS_INLINE_HOOK
```

且 `strings Image` 里的版本串必须等于 `4.19.325-20260714-f99dda94-perf+`。

## 卡一屏排查

如果刷完仍停在第一屏：

1. 先刷 `vanilla`。它能进系统 → 问题出在 KSU/SUSFS；它也卡 → 问题在基础构建/打包。
2. 取内核日志（pstore 掉电保留，重启后还在）：
   - 进 TWRP/OrangeFox，或刷回原内核后开机：
   - `adb shell su -c 'cat /sys/fs/pstore/console-ramoops-0'`（或 recovery 里 `adb pull /sys/fs/pstore`）
3. 把日志里最后 100 行贴回来，能直接定位 panic 点。

## 想改东西改哪里

| 想改什么 | 改哪里 |
|---|---|
| 源码仓库/分支 | `.github/workflows/build.yml` 的 `BASE_REPO` / `BASE_REF` |
| MIUI 配置块 | workflow `Configure` 步骤里的 `scripts/config` 那一段（顺序与 liyafe `build.sh` 保持一致） |
| 开/关 SUSFS 子功能 | `Configure` 步骤里的 `-e KSU_SUSFS_*` |
| SUSFS 版本 | 替换 `susfs/susfs-2.4.0-liyafe.patch` |
| SukiSU 版本 | `Install SukiSU-Nova` 步骤里的 `-b builtin`（或改成某个 tag） |
| AK3 行为（设备校验等） | `ak3/anykernel.sh` |
| 版本号后缀 | workflow 里的 `LOCALVERSION_SUFFIX` |

## 已知说明

- 该源码树就是 MIUI 底包内核的来源，但**不含** `CONFIG_MODULE_SIG` 的签名密钥；
  `MODULE_SIG` 保持默认（非 FORCE），厂商 `.ko` 可正常加载。
- `anykernel.sh` 已按 munch 做设备校验（`device.name1=munch`、`device.name2=munchin`）。
