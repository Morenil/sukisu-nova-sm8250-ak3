#!/bin/bash
# Apply SUSFS v2.4.0 (NON-GKI) kernel-side patch onto a Linux 4.19 tree.
# Source: JackA1ltman/NonGKI_Kernel_Build_2nd -> Patches/Patch/susfs_patch_to_4.19.patch
set -euo pipefail

K="${1:?usage: apply.sh <kernel-tree>}"
PATCH_FILE="$GITHUB_WORKSPACE/susfs/susfs_patch_to_4.19.patch"

cd "$K"
if [ ! -f "$PATCH_FILE" ]; then
  echo "missing patch: $PATCH_FILE" >&2
  exit 1
fi

echo "applying $(basename "$PATCH_FILE") to $K"
patch -p1 --forward --no-backup-if-mismatch --fuzz=2 < "$PATCH_FILE"

echo "--- sanity ---"
grep -m1 'SUSFS_VERSION' include/linux/susfs.h
grep -m1 'SUSFS_VARIANT' include/linux/susfs.h
grep -n 'susfs.o' fs/Makefile
test -f fs/susfs.c
test -f include/linux/susfs_def.h
echo "SUSFS 2.4.0 applied OK"
