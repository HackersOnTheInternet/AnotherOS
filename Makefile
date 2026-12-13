CXXFLAGS = -std=c++20 -O2 -ffreestanding -fno-exceptions -fno-rtti \
           -fno-stack-protector -fno-pic -mno-red-zone -mcmodel=kernel \
           -mno-sse -mno-mmx -mno-80387 -m64 -Wall -I src
LDFLAGS  = -nostdlib -static -T linker.ld -z max-page-size=0x1000

BUILD = build
SRCS  = $(wildcard src/*.cpp)
OBJS  = $(patsubst src/%.cpp,$(BUILD)/%.o,$(SRCS))

all: $(BUILD)/os.iso

$(BUILD)/%.o: src/%.cpp
	@mkdir -p $(BUILD)
	g++ $(CXXFLAGS) -c $< -o $@

$(BUILD)/kernel.elf: $(OBJS)
	g++ $(LDFLAGS) $(OBJS) -o $@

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
	qemu-system-x86_64 -cdrom $(BUILD)/os.iso -m 256M

run-uefi: $(BUILD)/os.iso
	qemu-system-x86_64 -cdrom $(BUILD)/os.iso -m 256M -bios /usr/share/edk2/x64/OVMF_CODE.4m.fd

clean:
	rm -rf $(BUILD)

.PHONY: all run run-uefi clean