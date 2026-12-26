
CXX = g++

CXXFLAGS = -std=c++20 -O2 -ffreestanding -fno-exceptions -fno-rtti \
           -fno-stack-protector -fno-pic -mno-red-zone -mcmodel=kernel \
           -mno-sse -mno-mmx -mno-80387 -m64 -Wall -I src

LDFLAGS = -nostdlib -static -T linker.ld -z max-page-size=0x1000

BUILD = build

# Recursively discover all C++ source files.
SRCS = $(shell find src -type f -name '*.cpp')

# Preserve source directory structure in build/.
OBJS = $(patsubst src/%.cpp,$(BUILD)/%.o,$(SRCS))

CC = gcc
CFLAGS = -std=gnu11 -O2 -ffreestanding -fno-stack-protector -fno-pic -mno-red-zone \
         -mcmodel=kernel -mno-sse -mno-mmx -mno-80387 -m64 -U_FORTIFY_SOURCE \
         -Ibearssl/inc -Ibearssl/src \
         -DBR_USE_URANDOM=0 -DBR_USE_WIN32_RAND=0 -DBR_USE_UNIX_TIME=0 \
         -DBR_USE_WIN32_TIME=0 -DBR_RDRAND=0 -DBR_SSE2=0 -DBR_AES_X86NI=0 \
         -DBR_USE_WIN32_TIME=0 -DBR_RDRAND=0 -DBR_SSE2=0 -DBR_AES_X86NI=0 \
         -DBR_USE_GETENTROPY=0

CXXFLAGS += -Ibearssl/inc

BSSL_SRCS = $(shell find bearssl/src -name '*.c')
OBJS += $(patsubst bearssl/%.c,$(BUILD)/bearssl/%.o,$(BSSL_SRCS))

$(BUILD)/bearssl/%.o: bearssl/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@
all: $(BUILD)/os.iso

# Compile source files into object files.
$(BUILD)/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Link all object files into the kernel.
$(BUILD)/kernel.elf: $(OBJS)
	$(CXX) $(LDFLAGS) $(OBJS) -o $@

# Build bootable ISO.
$(BUILD)/os.iso: $(BUILD)/kernel.elf limine.conf
	rm -rf $(BUILD)/iso
	mkdir -p $(BUILD)/iso/boot/limine $(BUILD)/iso/EFI/BOOT
	cp $(BUILD)/kernel.elf $(BUILD)/iso/boot/
	cp limine.conf $(BUILD)/iso/boot/limine/
	cp limine/limine-bios.sys limine/limine-bios-cd.bin limine/limine-uefi-cd.bin $(BUILD)/iso/boot/limine/
	cp limine/BOOTX64.EFI $(BUILD)/iso/EFI/BOOT/
	xorriso -as mkisofs -R -r -J -b boot/limine/limine-bios-cd.bin \
	  -no-emul-boot -boot-load-size 4 -boot-info-table -hfsplus \
	  -apm-block-size 2048 --efi-boot boot/limine/limine-uefi-cd.bin \
	  -efi-boot-part --efi-boot-image --protective-msdos-label $(BUILD)/iso -o $@
	./limine/limine bios-install $@

run: $(BUILD)/os.iso
	qemu-system-x86_64 -cdrom $(BUILD)/os.iso -m 256M -drive file=disk.img,format=raw -boot order=d -M q35 -audiodev pa,id=snd0 -machine pcspk-audiodev=snd0 -accel kvm -nic user,model=e1000 -cpu host

run-debug: $(BUILD)/os.iso
	qemu-system-x86_64 -cdrom $(BUILD)/os.iso -m 256M -drive file=disk.img,format=raw \
	  -boot order=d -debugcon stdio -M q35 \
	  -audiodev pa,id=snd0 -machine pcspk-audiodev=snd0 \
	  -d int,cpu_reset -D qemu.log -no-reboot -accel tcg -netdev user,id=n0 -device e1000,netdev=n0 -object filter-dump,id=f0,netdev=n0,file=net.pcap -cpu max
run-uefi: $(BUILD)/os.iso
	qemu-system-x86_64 -cdrom $(BUILD)/os.iso -m 256M -bios /usr/share/edk2/x64/OVMF_CODE.4m.fd -drive file=disk.img,format=raw -audiodev pa,id=snd0 -machine pcspk-audiodev=snd0 -accel kvm -nic user,model=e1000 -cpu host

clean:
	rm -rf $(BUILD)
	qemu-img create -f raw disk.img 64M

clean-temp:
	rm -rf $(BUILD)
	qemu-img create -f raw disk.img 64M
	cp ./disktemplate.img ./disk.img


.PHONY: all run run-uefi clean
