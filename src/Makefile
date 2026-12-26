# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Thalles Campagnani
#
# Build the firmware for one GPU core: microMIPS32r2, o32, soft-float.
# GNU toolchain: GCC and binutils for mipsel-elf.
#   make            -> ../build/free_rogue_36.29.52.182_v1.2.fw (BXE-2-32, FWIF 1.2, the defaults)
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
FWIF    ?= 1.2
BVNC_DIR := bvnc/$(BVNC)
# objects and ELF of one GPU: a shared directory would link objects built for another GPU
OUT     := $(BUILD)/$(BVNC)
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

SRCS_C  := main.c util.c kccb.c power.c mmu.c sched.c kick.c gpu_init.c hwr.c stats.c geom.c frag.c pm.c clock.c perf.c
# per-GPU C: bvnc/<bvnc>/seq.c (the sequences that differ between GPUs, bvnc_seq.h)
SRCS_BVNC := seq.c
SRCS_S  := boot.S vectors.S
OBJS    := $(addprefix $(OUT)/obj/,$(SRCS_S:.S=.o) $(SRCS_C:.c=.o) $(SRCS_BVNC:.c=.o))

ELF     := $(OUT)/fw.elf
FW      := $(BUILD)/free_rogue_$(BVNC)_v$(FWIF).fw

all: $(FW)

$(OUT)/obj/%.o: %.c include/*.h $(BVNC_H) Makefile | $(OUT)/obj
	$(CC) $(CFLAGS) -c $< -o $@

# per-GPU C: bvnc/<bvnc>/seq.c
$(OUT)/obj/%.o: $(BVNC_DIR)/%.c include/*.h $(BVNC_H) Makefile | $(OUT)/obj
	$(CC) $(CFLAGS) -c $< -o $@

# per-GPU assembly: bvnc/<bvnc>/boot.S and vectors.S (same object names for every GPU)
$(OUT)/obj/%.o: $(BVNC_DIR)/%.S include/*.h $(BVNC_H) Makefile | $(OUT)/obj
	$(CC) $(ASFLAGS) -c $< -o $@

$(ELF): $(OBJS) fw.ld
	python3 $(TOOLS)/check-trace-args.py include/sfid.h $(SRCS_C) $(addprefix $(BVNC_DIR)/,$(SRCS_BVNC))
	$(LD) -T fw.ld -o $@ $(OBJS)
	$(OBJDUMP) -d $@ > $(OUT)/fw.dis

$(FW): $(ELF) $(TOOLS)/mkfw.py include/layout.h $(BVNC_H)
	python3 $(TOOLS)/mkfw.py --layout include/layout.h --bvnc $(BVNC_H) --fwif $(FWIF) $(ELF) $@

$(OUT)/obj:
	mkdir -p $@

sfid:
	python3 $(TOOLS)/gen_sfids.py $(SFH) include/sfid.h

clean:
	rm -rf $(OUT) $(FW)

.PHONY: all clean sfid
