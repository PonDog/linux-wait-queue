# Reproduce the ARM64 build

[Project overview](../README.md) · [繁體中文](zh-TW.md)

Use a disposable ARM64 Ubuntu 22.04 VM with a working stock kernel and an available rollback snapshot. This recipe targets Linux **5.15.135** and the local release **5.15.135-pondog**. It changes the generic syscall table used by ARM64. Never apply these numbers to a newer tree without checking its ABI.

## 1. Prepare an unmodified tree

Run from the repository root **inside the VM**, in one Bash session. The source tree lives outside the repository. Start from a fresh directory to keep existing work intact.

```bash
repo="$PWD"
sudo apt update
sudo apt install build-essential git curl xz-utils bc flex bison libssl-dev \
    libelf-dev libncurses-dev dwarves cpio kmod zstd rsync
mkdir -p "$HOME/kernel-src"
cd "$HOME/kernel-src"
curl -fLO https://cdn.kernel.org/pub/linux/kernel/v5.x/linux-5.15.135.tar.xz
echo '14835e629e237f136cfed484fdb533c95242429809bdcdb2a2d66dfcb7447170  linux-5.15.135.tar.xz' | sha256sum -c -
```

Proceed only if the [kernel.org checksum](https://cdn.kernel.org/pub/linux/kernel/v5.x/sha256sums.asc) matches. If `linux-5.15.135/` already contains changes, use a separate build directory.

## 2. Integrate the four calls

```bash
tar -xf linux-5.15.135.tar.xz
cd linux-5.15.135
patchfile="$repo/patches/linux-5.15.135-arm64.patch"
git apply --check "$patchfile" && git apply "$patchfile"
mkdir kernel/mycall
cp "$repo"/kernel/{Makefile,wait_queue.c,my_queue_stats.h} kernel/mycall/
```

The patch registers calls 450–453, leaves 449 unused and sets the table size to 454. Kbuild includes the new directory through `obj-y`. The three files copied above contain the implementation.

## 3. Build before installing

```bash
cp "/boot/config-$(uname -r)" .config
make olddefconfig
./scripts/config --set-str LOCALVERSION "-pondog" --disable LOCALVERSION_AUTO
./scripts/config --set-str SYSTEM_TRUSTED_KEYS "" --set-str SYSTEM_REVOCATION_KEYS ""
./scripts/config --disable DEBUG_INFO --disable DEBUG_INFO_BTF --disable DEBUG_INFO_BTF_MODULES
make olddefconfig
make -j4 Image modules
make -s kernelrelease
nm vmlinux | grep -E '__arm64_sys_(enter_wait_queue|clean_wait_queue|get_wait_queue_stats|my_get_thread_kernel_info)$'
```

Check for a successful build, the expected release string and all four symbols. The key settings clear Ubuntu packaging paths absent from upstream sources. This lab assumes the VM can boot its own unsigned kernel.

## 4. Install in the lab VM

Keep the working Ubuntu entry available in GRUB. Installing again under the same release name replaces that release's modules. Skip this section if you already booted the lab kernel.

```bash
sudo make modules_install && sudo make install && sudo update-grub
ls -lh /boot/{vmlinuz,initrd.img}-5.15.135-pondog
```

Confirm that both the kernel image and initramfs are present and GRUB lists the stock and lab kernels before rebooting. Boot the lab entry from the VM console. If needed, select the previous Ubuntu kernel under Advanced options.

## 5. Check the running VM

After reconnecting, return to the repository root. Confirm the release and architecture, then run the demos with no other queue users.

```sh
uname -rm
make ids
make demo
```

Expected release and architecture: `5.15.135-pondog aarch64`. The demo refuses other releases. It uses a 15-second timeout and expects four returns and three broadcasts.

## Optional course checks

If you have the [course verifier](https://hackmd.io/@AvrilChen/rJ7ev36Rzl), put it in the ignored `course/` directory. Run these commands only on this lab ABI. Keep the verifier output private because it contains kernel addresses.

```sh
gcc -std=gnu11 -Wall -Wextra -O2 -Ikernel course/wq_verify_student.c -o course/verify -pthread
./course/verify 10
WQ_CPU_APPENDIX=1 ./course/verify
```
