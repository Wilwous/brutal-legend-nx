# SPDX-License-Identifier: GPL-3.0-only
include $(DEVKITPRO)/libnx/switch_rules
ARCH := -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE
CXXFLAGS := $(ARCH) -std=gnu++23 -O2 -ffunction-sections -fdata-sections -fexceptions -frtti -Wall -Wextra -Werror -D__SWITCH__ -isystem $(DEVKITPRO)/libnx/include -iquote /src -I.
LDFLAGS := $(ARCH) -specs=$(DEVKITPRO)/libnx/switch.specs -L$(DEVKITPRO)/libnx/lib
file-probe.elf: /src/tests/filesystem-probe/main.cpp receipts.h
	$(CXX) $(CXXFLAGS) -DBUILD_REVISION='"$(REVISION)"' $(LDFLAGS) $< -lnx -o $@
file-probe.nacp:
	nacptool --create "Brutal NX T550 File Probe" "Wilwous" "0.3.0-t550" $@
file-probe.nro: file-probe.elf file-probe.nacp
	elf2nro file-probe.elf $@ --nacp=file-probe.nacp --romfsdir=romfs
