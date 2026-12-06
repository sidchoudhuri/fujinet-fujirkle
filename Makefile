PRODUCT = fujirkle
PRODUCT_UPPER = FUJIRKLE
PLATFORMS += adam
PLATFORMS += apple2
PLATFORMS += atari
PLATFORMS += coco
PLATFORMS += model2
PLATFORMS += msdos

# CoCo targets:
#   make coco        → CoCo 1/2 build
#   make coco3       → CoCo 3 build (320x200x16, MSDOS-style layout)
#   make coco-dist   → combined disk with loader + both CoCo binaries

# SRC_DIRS may use the literal %PLATFORM% token.
# It expands to the chosen PLATFORM plus any of its combos.
SRC_DIRS = src src/%PLATFORM%

# src/platform-specific is needed by everyone (#include "platform-specific/foo.h")
INCLUDE_DIRS = src/platform-specific

# src/include holds wrappers (stdint.h, conio.h ...) for non-cc65 toolchains.
# cc65 ships its own real versions, so adding it globally would shadow them.
EXTRA_INCLUDE_COCO = src/include

FUJINET_LIB = https://github.com/FujiNetWIFI/fujinet-lib.git

# Adam (z88dk): -m keeps the map file, for finding what filled RAM on an overflow
LDFLAGS_EXTRA_ADAM = -m

# TRS-80 Model II (z88dk +cpm, Pickles & Trout CP/M). No stdio: the game
# drives the console itself (src/model2/console.c). CRT_TRIM_BSS keeps BSS out
# of the .com, so less loads over the bus.
CFLAGS_EXTRA_MODEL2 = -O3 -DCUSTOM_FUJINET_CALLS
LDFLAGS_EXTRA_MODEL2 = -m \
  -pragma-define:CRT_ENABLE_STDIO=0 \
  -pragma-define:CLIB_FOPEN_MAX=0 \
  -pragma-define:CLIB_OPEN_MAX=0 \
  -pragma-define:CLIB_EXIT_STACK_SIZE=0 \
  -pragma-define:CRT_ENABLE_COMMANDLINE=0 \
  -pragma-define:CRT_TRIM_BSS=1

# Apple II: custom HGR-aware linker config
LDFLAGS_EXTRA_APPLE2 += -C src/apple2/apple2-hgr.cfg

# CoCo: optimization + memory layout
CFLAGS_EXTRA_COCO  += -fomit-frame-pointer -O2 -Wno-const

ifeq ($(MAKE_COCO3),COCO3)
  # CoCo 3: the 32K screen lives in MMU blocks 52-55, so the program can
  # start lower and keep clear of the $8000 graphics window.
  COCO_ORG = 1000
  CFLAGS_EXTRA_COCO  += -DCOCO3
  # --initial-s puts the stack at the top of RAM below the $8000 screen window.
  LDFLAGS_EXTRA_COCO += --org=$(COCO_ORG) --limit=7E00 --initial-s=8000
else
  COCO_ORG = 1A00
  LDFLAGS_EXTRA_COCO += --org=$(COCO_ORG) --limit=7B00
endif

# Support 'make coco3'
coco3:
	$(MAKE) coco MAKE_COCO3=COCO3

# Commodore 64 (cc65). Not in PLATFORMS yet: only the C64 Ultimate build has
# been tried, on an Ultimate's own network with no FujiNet:
#   make c64 C64U=1    r2r/c64/fujirkle.prg
# It reaches the server through the Ultimate Command Interface, directly or
# through a relay (src/c64/c64u.c), and keeps app keys on the drive it was
# loaded from (src/c64/fujinet.c). C64U_DEBUG=1 shows each request's result.
# The game ends below $C000, where the screen and character set go.
ifdef C64U
  CFLAGS_EXTRA_C64 += -DC64U -DCUSTOM_FUJINET_CALLS
  ifdef C64U_DEBUG
    CFLAGS_EXTRA_C64 += -DC64U_DEBUG
  endif
endif
LDFLAGS_EXTRA_C64 += -Wl -D,__HIMEM__=0xC000

# MS-DOS (Watcom): bundle AUTOEXEC.BAT into the disk image
msdos/disk-post::
	mcopy -t -i $(DISK) src/msdos/AUTOEXEC.BAT "::AUTOEXEC.BAT"

include mekkogx/toplevel-rules.mk

# C64 is not in PLATFORMS (see above), so `make c64` needs spelling out
.PHONY: c64
c64: $(R2R_DIR)/c64/$(PRODUCT)

#################################################################
## CUSTOM DISTRIBUTION RECIPES                                 ##
#################################################################

# "FUJIRKLE" is already 8 characters, so the per-model binaries use the
# shortened FUJIRKL1 / FUJIRKL3 names that support/coco/loader.c expects.
R2R_PRODUCT = r2r/coco/$(PRODUCT)
COCO_DISK   = $(R2R_PRODUCT).dsk

# Combined CoCo 1/2 + CoCo 3 disk, with a loader that auto-detects the model.
coco-dist:
	$(MAKE) clean
	rm -rf build
	$(MAKE) coco
	mv $(R2R_PRODUCT).bin $(R2R_PRODUCT)1.bin

	rm -rf build
	$(MAKE) coco3
	mv $(R2R_PRODUCT).bin $(R2R_PRODUCT)3.bin

	cmoc -o $(R2R_PRODUCT).bin support/coco/loader.c

	$(RM) $(COCO_DISK)
	decb dskini $(COCO_DISK)
	mkdir -p build/coco
	echo RUNM\"$(PRODUCT_UPPER)\" > build/coco/autoexec.bas
	decb copy -t -0 build/coco/autoexec.bas $(COCO_DISK),AUTOEXEC.BAS
	decb copy -b -2 $(R2R_PRODUCT).bin  $(COCO_DISK),$(PRODUCT_UPPER).BIN
	decb copy -b -2 $(R2R_PRODUCT)1.bin $(COCO_DISK),FUJIRKL1.BIN
	decb copy -b -2 $(R2R_PRODUCT)3.bin $(COCO_DISK),FUJIRKL3.BIN

