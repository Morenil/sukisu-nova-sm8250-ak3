# AnyKernel3 Ramdisk Mod Script
# osm0sis @ xda-developers
# tuned for Xiaomi munch (POCO F4 / Redmi K40S)

## AnyKernel setup
# begin properties
properties() { '
kernel.string=SukiSU-Nova + SUSFS 2.4.0 (munch)
do.devicecheck=1
do.modules=0
do.systemless=1
do.cleanup=1
do.cleanuponabort=0
device.name1=munch
device.name2=munchin
supported.versions=
supported.patchlevels=
'; } # end properties

# shell variables
block=boot;
is_slot_device=auto;
ramdisk_compression=auto;
patch_vbmeta_flag=auto;
no_block_display=1

## AnyKernel methods (DO NOT CHANGE)
# import patching functions/variables - see for reference
. tools/ak3-core.sh;

## Detect target ROM (only used for the info message / ramdisk decisions)
userflavor="$(file_getprop /system/build.prop "ro.build.flavor")";
case "$userflavor" in
    missi-user) os="miui"; os_string="MIUI ROM";;
    missi_phoneext4_cn-user) os="miui"; os_string="MIUI ROM";;
    missi_phone_cn-user) os="miui"; os_string="MIUI ROM";;
    qssi-user) os="miui"; os_string="MIUI ROM";;
    *) os="aosp"; os_string="AOSP ROM";;
esac;
ui_print "  -> $os_string is detected!";

mv $home/kernels/Image $home/Image;

# If you have some problems with the new kernel, try to uncomment the following line to also flash the [dtb].
# mv $home/kernels/dtb $home/dtb;

## AnyKernel boot install
split_boot;

flash_boot;
# flash_dtbo;
## end boot install
