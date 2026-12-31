# SPDX-License-Identifier: MIT
# Copyright (C) 2026 Thalles Campagnani
# make [CC=riscv64-linux-gnu-gcc]: needs glslangValidator, and ../../mesa for the Vulkan headers
SH := $(sort $(filter-out link.%,$(wildcard *.comp *.vert *.frag)))
# the variants of the shaders of the link test
SH += $(foreach v,0 1 2 3 4 5,link$v.vert) $(foreach v,0 1 2 3 4 5 6 7 8 9 10 11 12 13 14,link$v.frag)
CPPFLAGS += -I../../mesa/include

perf-test: perf-test.c sh.h
	$(CC) -O1 -Wall -Wno-missing-braces -o $@ $< $(CPPFLAGS) $(LDFLAGS) -ldl -lm

# OpenGL with Zink. Not built by default: it needs libEGL and libGL.
gl-test: gl-test.c
	$(CC) -O1 -Wall -o $@ $< $(CPPFLAGS) $(LDFLAGS) -lEGL -lGL

sh.h: $(SH:%=%.h)
	cat $^ > $@

link%.vert.h: link.vert
	glslangValidator -V --target-env vulkan1.3 -DV=$* --vn link$*_vert -o $@ $<

link%.frag.h: link.frag
	glslangValidator -V --target-env vulkan1.3 -DV=$* --vn link$*_frag -o $@ $<

%.h: %
	glslangValidator -V --target-env vulkan1.3 --vn $(subst .,_,$<) -o $@ $<

clean:
	rm -f perf-test gl-test *.h

.PHONY: clean
