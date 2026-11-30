# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Thalles Campagnani
#
# Build the firmware for one GPU core: microMIPS32r2, o32, soft-float.
# GNU toolchain: GCC and binutils for mipsel-elf.
#   make            -> ../build/free_rogue_36.29.52.182_v1.1.fw (BXE-2-32, FWIF 1.1, the defaults)
#                      install it as powervr/rogue_<bvnc>_v<FWIF major>.fw, the name the driver loads
#   make BVNC=<b.v.n.c>               (another GPU: needs bvnc/<b.v.n.c>/ with bvnc.h, boot.S, vectors.S)
#   make EXP="-DNAME=value"           (extra defines for experiments; rebuild with -B)
#   make SFH=<path to pvr_rogue_fwif_sf.h> sfid   (regenerate include/sfid.h)
#   make CROSS=<prefix> GCC=<gcc>     (another toolchain; C23 needs GCC 14 or later)

BUILD   ?= ../build
TOOLS   ?= ../tools
CROSS   ?= /opt/rgxcross/bin/mipsel-elf-
GCC     ?= $(CROSS)gcc-16.2.0
STD     ?= gnu23
BVNC    ?= 36.29.52.182
# FWIF ABI version (major.minor) the firmware implements; written in the .fw header
FWIF    ?= 1.1
BVNC_DIR := bvnc/$(BVNC)
BVNC_H  := $(BVNC_DIR)/bvnc.h
CC      := $(GCC)
LD      := $(CROSS)ld
OBJDUMP := $(CROSS)objdump

TARGET  := -EL -march=mips32r2 -mmicromips -mabi=32 -msoft-float
CFLAGS  := $(TARGET) -std=$(STD) -O2 -g -ffreestanding -fno-builtin -fno-pic -mno-abicalls \
           -G0 -mlong-calls -fno-common -fno-stack-protector -fno-jump-tables -Wall -Wextra -Werror \
           -fno-delete-null-pointer-checks -mno-check-zero-division \
           -Wno-unused-parameter -I. -Iinclude -DBVNC_HEADER='"$(BVNC_H)"' $(EXP)
ASFLAGS := $(TARGET) -fno-pic -mno-abicalls -G0 -I. -Iinclude -DBVNC_HEADER='"$(BVNC_H)"'

SRCS_C  := main.c util.c kccb.c power.c mmu.c sched.c kick.c gpu_init.c hwr.c stats.c geom.c frag.c pm.c
# per-GPU C: bvnc/<bvnc>/seq.c (the sequences that differ between GPUs, bvnc_seq.h)
SRCS_BVNC := seq.c
SRCS_S  := boot.S vectors.S
OBJS    := $(addprefix $(BUILD)/obj/,$(SRCS_S:.S=.o) $(SRCS_C:.c=.o) $(SRCS_BVNC:.c=.o))

ELF     := $(BUILD)/fw.elf
FW      := $(BUILD)/free_rogue_$(BVNC)_v$(FWIF).fw

all: $(FW)

$(BUILD)/obj/%.o: %.c include/*.h $(BVNC_H) Makefile | $(BUILD)/obj
	$(CC) $(CFLAGS) -c $< -o $@

# per-GPU C: bvnc/<bvnc>/seq.c
$(BUILD)/obj/%.o: $(BVNC_DIR)/%.c include/*.h $(BVNC_H) Makefile | $(BUILD)/obj
	$(CC) $(CFLAGS) -c $< -o $@

# per-GPU assembly: bvnc/<bvnc>/boot.S and vectors.S (same object names for every GPU)
$(BUILD)/obj/%.o: $(BVNC_DIR)/%.S include/*.h $(BVNC_H) Makefile | $(BUILD)/obj
	$(CC) $(ASFLAGS) -c $< -o $@

$(ELF): $(OBJS) fw.ld
	python3 $(TOOLS)/check-trace-args.py include/sfid.h $(SRCS_C) $(addprefix $(BVNC_DIR)/,$(SRCS_BVNC))
	$(LD) -T fw.ld -o $@ $(OBJS)
	$(OBJDUMP) -d $@ > $(BUILD)/fw.dis

$(FW): $(ELF) $(TOOLS)/mkfw.py include/layout.h $(BVNC_H)
	python3 $(TOOLS)/mkfw.py --layout include/layout.h --bvnc $(BVNC_H) --fwif $(FWIF) $(ELF) $@

$(BUILD)/obj:
	mkdir -p $@

sfid:
	python3 $(TOOLS)/gen_sfids.py $(SFH) include/sfid.h

clean:
	rm -rf $(BUILD)/obj $(ELF) $(FW) $(BUILD)/fw.dis

.PHONY: all clean sfid
