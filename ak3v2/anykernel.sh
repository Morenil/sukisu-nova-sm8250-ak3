### AnyKernel3 Ramdisk Mod Script
## osm0sis @ xda-developers

### AnyKernel setup
# global properties
properties() { '
kernel.string=APTKernel by ApartTUSITU @ AstideLabs
do.devicecheck=1
do.modules=0
do.systemless=1
do.cleanup=1
do.cleanuponabort=0
device.name1=munch
device.name2=munchin
supported.versions=
supported.patchlevels=
supported.vendorpatchlevels=
'; } # end properties


### AnyKernel install
# boot shell variables
BLOCK=boot;
IS_SLOT_DEVICE=auto;
# 永远写当前活动槽：ak3-core 在 /postinstall/tmp 存在时会把 SLOT 翻到 inactive
# （那是给 OTA 用的），从系统里的刷写 App 刷 boot 时会导致“刷了但开机还是旧内核”。
SLOT_SELECT=active;
RAMDISK_COMPRESSION=auto;
PATCH_VBMETA_FLAG=auto;
NO_BLOCK_DISPLAY=1;

# import functions/variables and setup patching - see for reference (DO NOT REMOVE)
. tools/ak3-core.sh;

# 选内核：本 zip 只带 kernels/miui/Image。
# 旧版这里读 /system/build.prop 的 ro.build.flavor，但从内核刷写 App / recovery
# 刷入时 /system 往往没挂载，取不到值就会掉进 aosp 分支然后 abort，
# 结果是“提示刷完、其实 boot 一个字节都没写”。改成取不到就按 miui 走。
userflavor="";
for prop in /system/build.prop /system_root/system/build.prop /vendor/build.prop; do
    [ "$userflavor" ] && break;
    [ -f "$prop" ] && userflavor="$(file_getprop "$prop" "ro.build.flavor" 2>/dev/null)";
done;
[ "$userflavor" ] || userflavor="$(getprop ro.build.flavor 2>/dev/null)";

case "$userflavor" in
    missi*|qssi*|*munch*) os="miui";;
    "") os="miui";;
    *) os="aosp";;
esac;

if [ ! -f "$AKHOME/kernels/$os/Image" ]; then
    # 只带了一份 payload 时，按实际存在的目录走，不要因为 ROM 判定 abort
    for cand in miui aosp; do
        if [ -f "$AKHOME/kernels/$cand/Image" ]; then
            os="$cand";
            break;
        fi;
    done;
fi;

if [ ! -f "$AKHOME/kernels/$os/Image" ]; then
    ui_print "  -> No kernel Image in this zip ($os)! Aborting...";
    exit 1;
fi;

ui_print "  -> ROM flavor: ${userflavor:-unknown} (payload: $os)";
ui_print "  -> Kernel: $AKHOME/kernels/$os/Image";

mv -f "$AKHOME/kernels/$os/Image" "$AKHOME/Image";

# dtb / dtbo 只有在 zip 里带了才用；没有就保留 boot.img 原有的（kernel-only 刷写）
for f in dtb dtbo.img; do
    if [ -f "$AKHOME/kernels/$os/$f" ]; then
        mv -f "$AKHOME/kernels/$os/$f" "$AKHOME/$f";
    fi;
done;

# boot install
split_boot;

flash_boot;
if [ -f "$AKHOME/dtbo.img" ]; then
    flash_generic dtbo;
fi;
## end boot install
