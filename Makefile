# Klappora fuer SuperCard DSONE(i). Benoetigt BlocksDS (siehe build.sh).
export BLOCKSDS ?= /opt/wonderful/thirdparty/blocksds/core
export WONDERFUL_TOOLCHAIN ?= /opt/wonderful
P := $(WONDERFUL_TOOLCHAIN)/toolchain/gcc-arm-none-eabi/bin/arm-none-eabi-
T := $(BLOCKSDS)/tools
NDSTOOL := $(T)/ndstool/ndstool
DLDIPATCH := $(T)/dldipatch/dldipatch
CRTS := $(BLOCKSDS)/sys/crts
B := build
VERSION := $(shell cat VERSION)

WLAN := $(BLOCKSDS)/libs/dswifi
INC := -I$(BLOCKSDS)/libs/libnds/include -I$(WLAN)/include -Icommon -Isource -I$(B)/gen
ALLG := -O2 -Wall -Wextra -Wno-unused-parameter -ffunction-sections -fdata-sections -MMD -MP -D__NDS__ -D__BLOCKSDS__ -DVERSION='"$(VERSION)"'
A9 := -mthumb -mcpu=arm946e-s+nofp -DARM9 -specs=$(CRTS)/ds_arm9.specs $(ALLG) $(INC)
A7 := -mthumb -mcpu=arm7tdmi -DARM7 -specs=$(CRTS)/ds_arm7_iwram.specs $(ALLG) $(INC)
A7M := $(subst ds_arm7_iwram,ds_arm7,$(A7))
CXX9 := $(A9) -std=gnu++20 -fno-exceptions -fno-rtti
LIB9 := -L$(BLOCKSDS)/libs/libnds/lib -L$(WLAN)/lib -Wl,--start-group -ldswifi9 -lnds9 -lstdc++ -lc -Wl,--end-group
# ds_arm7_iwram.ld kennt den Stapel fuer Interrupt-Funktionen noch nicht: 0x200 Byte
# unterhalb des SVC-Stapels dafuer freihalten.
LIB7 := -Wl,--defsym=__svc_stack_size=0x300,--defsym=__sp_irq_user=0x0380FDC0 -L$(BLOCKSDS)/libs/libnds/lib -Wl,--start-group -lnds7 -lc -Wl,--end-group

GEN := $(B)/gen/load_bin.o $(B)/gen/bootstub_bin.o
OBJ_GEMEINSAM := $(B)/common/programmstart.c.o $(GEN)
DATEN := $(patsubst daten/%.bin,$(B)/gen/%_bin.o,$(wildcard daten/*.bin)) $(B)/gen/web_bin.o
OBJ_MENU := $(DATEN) $(patsubst %,$(B)/%.o,$(wildcard source/*.cpp)) $(OBJ_GEMEINSAM)

.PHONY: all clean lader
all: $(B)/SCFW.SC $(B)/BOOT.NDS

lader:
	@$(MAKE) --no-print-directory -C loader
$(B)/loader/load.bin $(B)/loader/bootstub.bin: lader ;

$(B)/gen/%_bin.o: $(B)/loader/%.bin
	@mkdir -p $(@D)
	@$(T)/bin2c/bin2c $< $(@D)
	@$(P)gcc $(A9) -c -o $@ $(@D)/$*_bin.c

$(B)/gen/%_bin.o: daten/%.bin
	@mkdir -p $(@D)
	@$(T)/bin2c/bin2c $< $(@D)
	@$(P)gcc $(A9) -c -o $@ $(@D)/$*_bin.c

# Die Webseite fuer die WLAN-Uebertragung
$(B)/gen/web_bin.o: web/index.html
	@mkdir -p $(@D); cp $< $(@D)/web.bin
	@$(T)/bin2c/bin2c $(@D)/web.bin $(@D)
	@$(P)gcc $(A9) -c -o $@ $(@D)/web_bin.c

$(B)/common/%.c.o: common/%.c $(GEN)
	@mkdir -p $(@D); echo "  CC      $<"
	@$(P)gcc $(A9) -c -o $@ $<
$(B)/starter/arm9/%.c.o: starter/arm9/%.c
	@mkdir -p $(@D); echo "  CC      $<"
	@$(P)gcc $(A9) -c -o $@ $<
$(B)/starter/arm7/%.c.o: starter/arm7/%.c
	@mkdir -p $(@D); echo "  CC      $<"
	@$(P)gcc $(A7) -c -o $@ $<
$(B)/source/%.arm.cpp.o: source/%.arm.cpp | $(DATEN)
	@mkdir -p $(@D); echo "  CXX     $<"
	@$(P)g++ $(CXX9) -marm -O3 -c -o $@ $<
$(B)/source/%.cpp.o: source/%.cpp | $(DATEN)
	@mkdir -p $(@D); echo "  CXX     $<"
	@$(P)g++ $(CXX9) -c -o $@ $<

$(B)/starter9.elf: $(B)/starter/arm9/main.c.o $(OBJ_GEMEINSAM)
	@$(P)gcc -o $@ $^ $(A9) $(LIB9)
$(B)/starter7.elf: $(B)/starter/arm7/main.c.o
	@$(P)gcc -o $@ $^ $(A7) $(LIB7)
$(B)/klappora.elf: $(OBJ_MENU)
	@echo "  LD      $@"
	@$(P)gcc -o $@ $^ $(A9) $(LIB9) -Wl,-Map,$(B)/klappora.map

$(B)/arm7/main.c.o: arm7/main.c
	@mkdir -p $(@D); echo "  CC      $<"
	@$(P)gcc $(A7M) -c -o $@ $<
$(B)/klappora7.elf: $(B)/arm7/main.c.o
	@$(P)gcc -o $@ $^ $(A7M) -L$(BLOCKSDS)/libs/libnds/lib -L$(WLAN)/lib -Wl,--start-group -ldswifi7 -lnds7 -lc -Wl,--end-group

$(B)/starter.nds: $(B)/starter9.elf $(B)/starter7.elf icon.png tools/packen.py
	@$(NDSTOOL) -c $@ -9 $(B)/starter9.elf -7 $(B)/starter7.elf -h 0x200 -g ENG0 00 DSONE -b icon.png "Klappora;Starter;" >/dev/null
	@python3 tools/packen.py $@
$(B)/klappora.nds: $(B)/klappora.elf $(B)/klappora7.elf icon.png
	@$(NDSTOOL) -c $@ -9 $< -7 $(B)/klappora7.elf -b icon.png "Klappora;Version $(VERSION);" >/dev/null

# Fuer die Karte: Treiber der DSONE SDHC / DSONEi
$(B)/SCFW.SC: $(B)/starter.nds dldi/scdssdhc.dldi
	@cp $< $@ && $(DLDIPATCH) patch dldi/scdssdhc.dldi $@ >/dev/null && echo "  FERTIG  $@"
$(B)/BOOT.NDS: $(B)/klappora.nds dldi/scdssdhc.dldi
	@cp $< $@ && $(DLDIPATCH) patch dldi/scdssdhc.dldi $@ >/dev/null && echo "  FERTIG  $@"
clean:
	rm -rf $(B)
-include $(shell find $(B) -name '*.d' 2>/dev/null)
