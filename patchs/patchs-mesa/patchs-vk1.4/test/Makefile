# SPDX-License-Identifier: MIT
# Copyright (C) 2026 Thalles Campagnani
# make [CC=riscv64-linux-gnu-gcc]: needs glslangValidator and spirv-as, and ../../mesa for the
# Vulkan 1.4 headers
SH := $(sort $(wildcard *.comp *.vert *.frag))
OPT := $(sort $(wildcard opt/*.comp opt/*.vert opt/*.frag))
CPPFLAGS += -I../../mesa/include

all: vk1.4-test vk1.4-options

vk1.4-test: vk1.4-test.c sh.h
	$(CC) -O1 -Wall -Wno-missing-braces -o $@ $< $(CPPFLAGS) $(LDFLAGS) -ldl -lm

vk1.4-options: vk1.4-options.c opt/sh.h
	$(CC) -O1 -Wall -Wno-missing-braces -Wno-unused -Wno-parentheses -Wno-format-overflow -o $@ $< \
	  $(CPPFLAGS) $(LDFLAGS) -ldl -lm

opt/sh.h: $(OPT:%=%.h)
	cat $^ > $@

opt/sg.comp.h opt/sg.frag.h opt/sgs.frag.h opt/sgt.comp.h opt/sgt.frag.h: opt/sg.glsl

opt/%.h: opt/%
	glslangValidator -V --target-env vulkan1.3 --vn $(subst .,_,$(notdir $<)) -o $@ $<

sh.h: $(SH:%=%.h) varptr_spv.h
	cat $^ > $@

varptr_spv.h: varptr.spvasm
	spirv-as --target-env vulkan1.2 -o varptr.spv $<
	(echo "const uint32_t varptr_spv[] = {"; od -An -v -tx4 varptr.spv | sed 's/[0-9a-f]\{8\}/0x&,/g'; \
	 echo "};") > $@

%.h: %
	glslangValidator -V --target-env vulkan1.2 --vn $(subst .,_,$<) -o $@ $<
