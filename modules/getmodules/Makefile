# Makefile for prog.bin (the flat binary that the kernel loads)
CXX     := g++
LD      := ld
OBJCOPY := objcopy

INC     := -I ../../src   # folder containing kapi.h, adjust as needed

CXXFLAGS := -std=c++20 -O2 -ffreestanding -fno-exceptions -fno-rtti \
            -fno-stack-protector -fno-asynchronous-unwind-tables \
            -fPIE -fno-plt -mno-red-zone -mno-sse -mno-mmx -mno-80387 \
            -Wall $(INC)

all: prog.bin

prog.o: prog.cpp ../../src/module_api_internal.h
	$(CXX) $(CXXFLAGS) -c $< -o $@
prog.elf: prog.o link.ld
	$(LD) -T link.ld -nostdlib -o $@ prog.o

prog.bin: prog.elf
	$(OBJCOPY) -O binary $< $@

dump: prog.bin
	objdump -d -b binary -m i386:x86-64 prog.bin

clean:
	rm -f prog.o prog.elf prog.bin

.PHONY: all dump clean