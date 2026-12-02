# MiniCraft 3D GBA - Stage 3
# Build target: devkitPro devkitARM + libgba

DEVKITPRO ?= /opt/devkitpro
DEVKITARM ?= $(DEVKITPRO)/devkitARM

TARGET  := minicraft3d_stage3
SOURCES := source

# Use absolute tool paths: this avoids PATH-related failures in CI containers.
CC      := $(DEVKITARM)/bin/arm-none-eabi-gcc
OBJCOPY := $(DEVKITARM)/bin/arm-none-eabi-objcopy
GBAFIX  := $(DEVKITPRO)/tools/bin/gbafix

CFLAGS  := -O2 -Wall -Wextra -std=gnu11
CFLAGS  += -mcpu=arm7tdmi -mtune=arm7tdmi -mthumb-interwork
CFLAGS  += -ffast-math -fno-strict-aliasing
CFLAGS  += -I$(DEVKITPRO)/libgba/include

LDFLAGS := -specs=$(DEVKITARM)/arm-none-eabi/lib/gba.specs
LDFLAGS += -L$(DEVKITPRO)/libgba/lib
LIBS    := -lgba -lm

.PHONY: all clean check-tools
all: check-tools $(TARGET).gba

check-tools:
	@test -x "$(CC)" || { echo "ERROR: devkitARM compiler tidak ditemukan: $(CC)"; exit 1; }
	@test -x "$(OBJCOPY)" || { echo "ERROR: objcopy tidak ditemukan: $(OBJCOPY)"; exit 1; }
	@test -x "$(GBAFIX)" || { echo "ERROR: gbafix tidak ditemukan: $(GBAFIX)"; exit 1; }
	@test -f "$(DEVKITARM)/arm-none-eabi/lib/gba.specs" || { echo "ERROR: gba.specs tidak ditemukan di $(DEVKITARM)"; exit 1; }
	@test -f "$(DEVKITPRO)/libgba/include/gba.h" || { echo "ERROR: libgba/gba.h tidak ditemukan di $(DEVKITPRO)"; exit 1; }

$(TARGET).elf: $(SOURCES)/main.c
	$(CC) $(CFLAGS) $< $(LDFLAGS) $(LIBS) -o $@

$(TARGET).gba: $(TARGET).elf
	$(OBJCOPY) -O binary $< $@
	$(GBAFIX) $@ -tMINICRAFT3D -cMC33 -m01

clean:
	rm -f $(TARGET).elf $(TARGET).gba
