# LiberNTOFW - Open Firmware ARC boot program for LiberNT PowerPC
# Build with a powerpc-eabi cross toolchain (devkitPPC recommended).

CROSS ?= powerpc-eabi-
CC := $(CROSS)gcc
AS := $(CROSS)gcc
LD := $(CROSS)gcc
OBJCOPY := $(CROSS)objcopy

CFLAGS := -Os -ffreestanding -fno-builtin -fno-stack-protector \
          -fno-pic -msoft-float -mcpu=powerpc -m32 \
          -Wall -Wextra -Wno-unused-parameter -Wno-pointer-sign \
          -Iinclude -MMD -MP
ASFLAGS := -x assembler-with-cpp -Iinclude -m32 -mcpu=powerpc
LDFLAGS := -nostdlib -static -Wl,-T,linker.ld -Wl,--gc-sections \
           -Wl,-z,max-page-size=0x1000 -Wl,-z,common-page-size=0x1000 \
           -Wl,-Map,build/libernt-ofw.map

SRC_C := $(wildcard source/*.c)
SRC_S := $(wildcard source/*.S)
OBJ := $(patsubst source/%.c,build/%.o,$(SRC_C)) \
       $(patsubst source/%.S,build/%.o,$(SRC_S))
DEP := $(OBJ:.o=.d)

TARGET := libernt-ofw.elf

all: $(TARGET)

$(TARGET): $(OBJ) linker.ld
	$(LD) $(LDFLAGS) -o $@ $(OBJ) -lgcc

build/%.o: source/%.c | build
	$(CC) $(CFLAGS) -c -o $@ $<

build/%.o: source/%.S | build
	$(AS) $(ASFLAGS) -c -o $@ $<

build:
	mkdir -p build

clean:
	rm -rf build $(TARGET)

.PHONY: all clean

-include $(DEP)
