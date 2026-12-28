# One image of the patch: compiles the code of IMAGE (host or dsp), links it to its places in firmware 1.11 and writes
# $(OUT)/$(IMAGE).wmpatch. The caller sets IMAGE, PREFIX, OUT, SRC, INCLUDES and LAYOUT.
#
# The host code uses integer registers only: the stock callers keep floating-point values across the calls we take over.
# On the DSP the veneers keep those registers.
#
# A warning ends the build: GCC says so when a statement that looks like the read of a register reads nothing.
PUBLIC_DIR := $(dir $(lastword $(MAKEFILE_LIST)))
VERSION := $(shell cat $(PUBLIC_DIR)VERSION)
ARCH_host := -mcpu=cortex-m4 -mthumb -mfloat-abi=soft
ARCH_dsp := -mcpu=cortex-m7 -mthumb -mfloat-abi=hard -mfpu=fpv5-sp-d16
OPT_host := -Os
OPT_dsp := -O2 -ffast-math
CXXFLAGS := $(ARCH_$(IMAGE)) $(OPT_$(IMAGE)) -ffunction-sections -fdata-sections -fno-common -std=gnu++17 -fno-exceptions \
	-fno-rtti -fno-threadsafe-statics -Werror -DWM_PATCH -DWM_VERSION='"$(VERSION)"' $(INCLUDES)
MAKE_PATCH := python3 -I $(PUBLIC_DIR)tools/make_patch.py --prefix $(PREFIX)
OBJ := $(patsubst %.cpp,$(OUT)/%.o,$(notdir $(SRC)))
vpath %.cpp $(sort $(dir $(SRC)))
LIBGCC = $(shell $(PREFIX)g++ $(ARCH_$(IMAGE)) -print-libgcc-file-name)
LINK = $(PREFIX)ld --gc-sections -T $(1) -Map=$(basename $(2)).map -o $(2) $(OBJ) $(OUT)/hooks.o $(LIBGCC)

.DELETE_ON_ERROR:

$(OUT)/$(IMAGE).wmpatch: $(OUT)/patch.elf $(PUBLIC_DIR)VERSION
	$(MAKE_PATCH) patch $(LAYOUT) $< $@ --version $(VERSION)

$(OUT)/patch.elf: $(OUT)/patch.ld
	$(call LINK,$<,$@)

$(OUT)/%.o: %.cpp $(PUBLIC_DIR)image.mk
	@mkdir -p $(OUT)
	@echo $(notdir $<); $(PREFIX)g++ $(CXXFLAGS) -MMD -MP -c -o $@ $<

# These loops are written in the order the processor wants them.
$(addprefix $(OUT)/,spiral.o crystal.o): CXXFLAGS += -fno-schedule-insns

# Each pixel of the display goes through this one.
$(OUT)/lcd_frame.o: CXXFLAGS += -O2

$(OUT)/version.o: $(PUBLIC_DIR)VERSION

$(OUT)/hooks.S: $(LAYOUT) $(PUBLIC_DIR)tools/make_patch.py
	@mkdir -p $(OUT)
	$(MAKE_PATCH) hooks $< $@

$(OUT)/hooks.o: $(OUT)/hooks.S
	$(PREFIX)as -o $@ $<

# A first link finds the sections nothing uses; the second puts the others in their places.
$(OUT)/dropped.txt: $(LAYOUT) $(OBJ) $(OUT)/hooks.o
	$(MAKE_PATCH) script $(LAYOUT) $(OUT)/loose.ld $(OBJ) $(OUT)/hooks.o
	$(call LINK,$(OUT)/loose.ld,$(OUT)/loose.elf) --print-gc-sections 2> $@

$(OUT)/patch.ld: $(OUT)/dropped.txt
	$(MAKE_PATCH) script $(LAYOUT) $@ $(OBJ) $(OUT)/hooks.o --first $(OUT)/loose.map $<

-include $(OBJ:.o=.d)
