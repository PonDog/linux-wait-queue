# Build the ARM64 kernel

[Overview](../README.md) · [Tests](testing.md)

Use an isolated Ubuntu 22.04 ARM64 VM that can boot an unsigned kernel. Take a snapshot and keep the stock kernel available in GRUB. The [patch](../patches/linux-5.15.135-arm64.patch) targets Linux 5.15.135 only. Syscall 453 exposes kernel addresses.

Already running `5.15.135-pondog`? Skip to [Verify the boot](#verify-the-boot).

## Prepare the source

Start in the repository root inside the VM. Use the same Bash session until reboot. A fresh directory keeps the build separate from any existing kernel tree.

```bash
repo="$PWD"
sudo apt update
sudo apt install build-essential git curl xz-utils bc flex bison libssl-dev \
    libelf-dev libncurses-dev dwarves cpio kmod zstd rsync
work=$(mktemp -d "$HOME/wq-build.XXXXXXXX")
cd "$work"
curl -fLO https://cdn.kernel.org/pub/linux/kernel/v5.x/linux-5.15.135.tar.xz
echo '14835e629e237f136cfed484fdb533c95242429809bdcdb2a2d66dfcb7447170  linux-5.15.135.tar.xz' | sha256sum -c -
```

Proceed only if the [kernel.org checksum](https://cdn.kernel.org/pub/linux/kernel/v5.x/sha256sums.asc) matches.

## Register the system calls

```bash
tar -xf linux-5.15.135.tar.xz
cd linux-5.15.135
patchfile="$repo/patches/linux-5.15.135-arm64.patch"
git apply --check "$patchfile" && git apply "$patchfile"
mkdir kernel/mycall
cp "$repo"/kernel/{Makefile,wait_queue.c,my_queue_stats.h} kernel/mycall/
```

The patch registers calls 450–453, leaves 449 unused and sets the table size to 454. Kbuild includes the new directory through `obj-y`. The three files copied above contain the implementation.

## Build the image and modules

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

Before installing, check that the build succeeded, the release is `5.15.135-pondog` and `nm` lists all four symbols. The two empty key settings remove Ubuntu packaging paths that the upstream tree lacks.

## Install and reboot

Keep the working Ubuntu entry available in GRUB. Installing again under the same release name replaces that release's modules. Skip this section if you already booted the patched kernel.

```bash
sudo make modules_install && sudo make install && sudo update-grub
ls -lh /boot/{vmlinuz,initrd.img}-5.15.135-pondog
```

Confirm that both the kernel image and initramfs are present and GRUB lists the stock and patched kernels before rebooting. Reboot the VM and select the patched entry from the VM console. If needed, select the previous Ubuntu kernel under Advanced options.

## Verify the boot

After reboot, return to the repository root and check the running kernel.

```console
$ uname -rm
5.15.135-pondog aarch64
```

If the output matches and you booted the kernel built above, [run the tests](testing.md). Each queue test checks the release and architecture, but those strings alone cannot verify the syscall table.
