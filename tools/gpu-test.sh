#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Thalles Campagnani
# Run ON THE BOARD: load powervr by hand (it is blacklisted at boot) and show
# what happened (kernel log, firmware trace).
set -u
sudo dmesg -C
sudo timeout 60 modprobe powervr exp_hw_support=1 ${PVR_ARGS:-}
echo "modprobe exit: $?"
sleep 1
sudo dmesg | grep -v "^$" | tail -60
# debugfs is only for root, so the search needs sudo too
D=$(sudo sh -c 'ls -d /sys/kernel/debug/dri/*/pvr_fw' 2>/dev/null | head -1)
if [ -n "$D" ]; then
	echo "--- debugfs: $D"
	sudo cat "$D/trace_mask" 2>/dev/null
	sudo cat "$D/trace_0" 2>/dev/null | tail -60
fi
