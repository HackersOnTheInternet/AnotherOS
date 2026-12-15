#!/usr/bin/env fish
rm -rf limine
set BRANCH (git ls-remote --heads https://github.com/limine-bootloader/limine.git "v*.x-binary" | sed "s|.*refs/heads/||" | sort -V | tail -1)
echo "Using $BRANCH"
git clone https://github.com/limine-bootloader/limine.git --branch=$BRANCH --depth=1 limine; or exit 1
make -C limine; or exit 1
ls limine/limine limine/limine-bios.sys limine/limine-bios-cd.bin limine/limine-uefi-cd.bin limine/BOOTX64.EFI
echo "Limine ready."
