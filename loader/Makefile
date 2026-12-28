# Baut load.bin (ARM7-Lader im VRAM) und bootstub.bin (Rueckkehr zu /BOOT.NDS)
BLOCKSDS ?= /opt/wonderful/thirdparty/blocksds/core
WONDERFUL_TOOLCHAIN ?= /opt/wonderful
PREFIX := $(WONDERFUL_TOOLCHAIN)/toolchain/gcc-arm-none-eabi/bin/arm-none-eabi-
B := ../build/loader
INC := -I$(BLOCKSDS)/libs/libnds/include -Isource -I$(B)
ARCH := -mcpu=arm7tdmi -mthumb
DEF := -DARM7 -D__NDS__ -D__BLOCKSDS__ -DNO_SDMMC
SPECS := -specs=$(BLOCKSDS)/sys/crts/ds_arm7_vram.specs
CFLAGS := $(ARCH) $(DEF) $(INC) $(SPECS) -Os -Wall -ffreestanding -fno-tree-loop-distribute-patterns -ffunction-sections -fdata-sections -fomit-frame-pointer
OBJS := $(patsubst source/%,$(B)/%.o,$(wildcard source/*.c source/*.s))

all: $(B)/load.bin $(B)/bootstub.bin
$(B):
	@mkdir -p $@
$(B)/mpu_reset.bin: arm9code/mpu_reset.s | $(B)
	@$(PREFIX)gcc -mcpu=arm946e-s -x assembler-with-cpp -nostartfiles -nostdlib -Wl,-Ttext=0,--no-warn-rwx-segments $< -o $(B)/mpu_reset.elf
	@$(PREFIX)objcopy -O binary $(B)/mpu_reset.elf $@
$(B)/%.arm.c.o: source/%.arm.c | $(B)
	@$(PREFIX)gcc $(CFLAGS) -marm -c $< -o $@
$(B)/%.c.o: source/%.c | $(B)
	@$(PREFIX)gcc $(CFLAGS) -c $< -o $@
$(B)/%.s.o: source/%.s $(B)/mpu_reset.bin | $(B)
	@$(PREFIX)gcc $(ARCH) $(DEF) $(INC) -Wa,-I$(B) -x assembler-with-cpp -c $< -o $@
$(B)/load.bin: $(OBJS) load.ld
	@echo "  LADER   $@"
	@$(PREFIX)gcc $(ARCH) -nostartfiles -nostdlib -T load.ld -Wl,--gc-sections,--no-warn-rwx-segments,-Map,$(B)/load.map $(OBJS) -lgcc -o $(B)/load.elf
	@$(PREFIX)objcopy -O binary $(B)/load.elf $@
$(B)/bootstub.bin: bootstub/bootstub.s | $(B)
	@$(PREFIX)gcc -x assembler-with-cpp -nostartfiles -nostdlib -Wl,-Ttext=0,--no-warn-rwx-segments $< -o $(B)/bootstub.elf
	@$(PREFIX)objcopy -O binary $(B)/bootstub.elf $@
