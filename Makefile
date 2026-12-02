# MiniCraft 3D GBA - Stage 3
# Build menggunakan devkitPro devkitARM + libgba.
TARGET   := minicraft3d_stage3
SOURCES  := source
CC       := arm-none-eabi-gcc
OBJCOPY  := arm-none-eabi-objcopy
GBAFIX   := gbafix

CFLAGS   := -O2 -Wall -Wextra -std=gnu11
CFLAGS   += -mcpu=arm7tdmi -mtune=arm7tdmi -mthumb-interwork
CFLAGS   += -ffast-math -fno-strict-aliasing
LDFLAGS  := -specs=gba.specs
LIBS     := -lgba -lm

.PHONY: all clean
all: $(TARGET).gba

$(TARGET).elf: $(SOURCES)/main.c
	$(CC) $(CFLAGS) $< $(LDFLAGS) $(LIBS) -o $@

$(TARGET).gba: $(TARGET).elf
	$(OBJCOPY) -O binary $< $@
	$(GBAFIX) $@ -tMINICRAFT3D -cMC33 -m01

clean:
	rm -f $(TARGET).elf $(TARGET).gba
