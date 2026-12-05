# munch 内核自动构建（SukiSU-Nova + SUSFS 2.4.0）

给 Xiaomi **munch**（POCO F4 / Redmi K40S，SM8250）用的内核构建流水线。
一次运行直接产出**可刷入的 AnyKernel3 zip**，并发布到 Releases。

## 产出内容

- 内核源码：`Morenil/APTKernel_android_xiaomi_sm8250@android17-aptusitu-new`
  （AOSP/LineageOS 风格 4.19.325 + munch 设备配置，**不是 MIUI 源码**）
- KSU 驱动：**SukiSU-Nova `builtin` 分支**（非 GKI）
- 钩子：**SUSFS Inline Hook**（`CONFIG_KSU_SUSFS=y` 时 Nova 唯一后端）
- SUSFS：**v2.4.0**（4.19 非 GKI 移植补丁，见 `susfs/`）
- KPM：**关闭**
- 版本串：`4.19.157-perf-ge7d64d2c1baa` 或 `4.19.325-perf-ge7d64d2c1baa`
- 打包：`ak3/` 目录里的 AnyKernel3 骨架 + 新编 `Image` → 一个 zip

## 怎么用

1. 打开仓库 **Actions** → 左侧 `Build munch kernel (SukiSU-Nova + SUSFS 2.4.0)` → **Run workflow**
2. 两个参数：
   - `version_policy`：`4.19.157`（默认，把 Makefile 的 SUBLEVEL 改成 157）或 `keep`（保持源码真实版本 4.19.325）
   - `localversion`：默认 `-perf-ge7d64d2c1baa`
3. 等约 45–60 分钟，产物有两处：
   - **Releases**：`munch-<版本串>-<run号>`，带 `.zip` 和 `.sha256`，永久保存
   - **Artifacts**：`AK3-<版本串>`，保留 90 天

推送 `ak3/**` 或 `susfs/**` 的改动也会自动触发一次构建（同一分支只保留最新一次）。

## 关于 4.19.157

源码树本体是 **4.19.325**。选 `4.19.157` 只是把 `Makefile` 的 `SUBLEVEL` 改成 157，
让内核报 `4.19.157-perf-...`（`LINUX_VERSION_CODE` 也会跟着变小）。
如果目标 ROM 的厂商 `.ko` 是按 4.19.325 编的，请选 `keep`，否则可能出现模块 vermagic 不匹配。

## 想改东西改哪里

| 想改什么 | 改哪里 |
|---|---|
| 内核源码仓库/分支 | `.github/workflows/build.yml` 的 `BASE_REPO` / `BASE_REF` |
| defconfig 片段 | workflow 里 `Configure` 步骤的 `merge_config.sh` 那几行 |
| 开/关 SUSFS 子功能 | `Configure` 步骤里的 `scripts/config -e KSU_SUSFS_*` |
| SUSFS 版本 | 替换 `susfs/susfs_patch_to_4.19.patch`，并同步 `susfs/apply.sh` |
| SukiSU 版本 | `Install SukiSU-Nova` 步骤里的 `-b builtin`（或改成某个 tag） |
| AK3 行为（设备校验、是否刷 dtb 等） | `ak3/anykernel.sh` |
| 版本号后缀 | `version_policy` / `localversion` 输入 |

## 刷入

用支持 AnyKernel3 的 recovery（TWRP / OrangeFox）或内核刷写 App 刷入 zip。
**刷之前先备份 boot 分区**，AK3 只改 boot。

## 已知说明

- 该源码树不含 MIUI 私有内核特性（`millet`、`mi_reclaim`、`micd` 等），
  目标 ROM 是 AOSP/类原生时最匹配；MIUI 上可刷但可能缺功能、且厂商模块可能加载失败。
- `anykernel.sh` 已按 munch 做设备校验（`device.name1=munch`、`device.name2=munchin`），
  如果你的 ROM 上报的设备名不同，改成对应值或把 `do.devicecheck=0`。
