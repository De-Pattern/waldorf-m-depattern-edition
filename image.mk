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
OPT_host := -Os -fno-inline-small-functions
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
	@if [ -f $(OUT)/dsp_loader.o ] && $(PREFIX)objdump -r -j .text.dsp_loader $(OUT)/dsp_loader.o | grep R_ARM; then \
		echo "dsp_loader.cpp refers to something outside of it" >&2; exit 1; fi
	$(call LINK,$<,$@)

$(OUT)/%.o: %.cpp $(PUBLIC_DIR)image.mk
	@mkdir -p $(OUT)
	@echo $(notdir $<); $(PREFIX)g++ $(CXXFLAGS) -MMD -MP -c -o $@ $<

# These loops are written in the order the processor wants them.
$(addprefix $(OUT)/,spiral.o crystal.o): CXXFLAGS += -fno-schedule-insns

# The flash of the host is full. What makes each of these smallest, as tried one by one; it changes no behaviour.
$(OUT)/warp_picture.o: CXXFLAGS += -fno-tree-loop-im -fno-schedule-insns2 -fno-if-conversion -fno-tree-vrp -fno-ssa-phiopt -fira-region=all -fno-tree-forwprop -fno-optimize-sibling-calls
$(OUT)/sysex_in.o: CXXFLAGS += -fno-jump-tables -fno-schedule-insns2 -fno-tree-loop-im -fno-tree-sink -fno-optimize-sibling-calls -fno-if-conversion -fno-tree-fre -fno-tree-dominator-opts -fno-tree-reassoc -fno-move-loop-invariants
$(OUT)/voices.o: CXXFLAGS += -fno-tree-ch -fno-move-loop-invariants -fno-ipa-sra -fno-tree-forwprop -fno-optimize-sibling-calls -fno-guess-branch-probability
$(OUT)/tuning_tables.o: CXXFLAGS += -fno-tree-dominator-opts -fno-move-loop-invariants -fno-tree-sra -fira-algorithm=priority -fno-tree-pre -fno-tree-vrp
$(OUT)/panel_scan.o: CXXFLAGS += -fno-tree-sink -fno-move-loop-invariants -fno-schedule-insns2 -fno-gcse -fno-tree-pta -fno-tree-pre
$(OUT)/envelope_picture.o: CXXFLAGS += -fno-move-loop-invariants -fno-caller-saves -fno-schedule-insns2 -fno-tree-sink -fipa-pta -fno-tree-forwprop -fno-tree-loop-im -fno-gcse
$(OUT)/dsp_files.o: CXXFLAGS += -fno-tree-fre -fno-move-loop-invariants -fno-schedule-insns2 -fno-tree-dse -fno-optimize-sibling-calls -fno-tree-tail-merge -fno-tree-bit-ccp
$(OUT)/arp_midi.o: CXXFLAGS += -fira-algorithm=priority -fno-move-loop-invariants -fno-tree-sra -fno-reorder-blocks
$(OUT)/dsp_card.o: CXXFLAGS += -fira-algorithm=priority -fno-move-loop-invariants -fno-caller-saves -fno-ssa-phiopt
$(OUT)/param_inactive.o: CXXFLAGS += -finline-small-functions -fno-jump-tables -fno-if-conversion -fno-ssa-phiopt -fno-guess-branch-probability -fno-tree-ter
$(OUT)/sound_view.o: CXXFLAGS += -fno-cse-follow-jumps -fno-tree-coalesce-vars -fno-schedule-insns2 -fno-guess-branch-probability -fno-optimize-sibling-calls
$(OUT)/effect_picture.o: CXXFLAGS += -fno-schedule-insns2 -fno-tree-loop-im -fno-ssa-phiopt
$(OUT)/midi_out_panel.o: CXXFLAGS += -fno-ivopts -fno-tree-dse -fno-tree-sra -fno-optimize-sibling-calls -fno-tree-reassoc
$(OUT)/panel_edit.o: CXXFLAGS += -fno-tree-vrp -finline-small-functions -fno-ivopts -fno-tree-ch -fno-optimize-sibling-calls -fno-tree-forwprop -fno-cse-follow-jumps -fno-tree-dominator-opts
$(OUT)/envelope_stages.o: CXXFLAGS += -fno-schedule-insns2 -fno-move-loop-invariants -fno-if-conversion -fno-optimize-sibling-calls -fno-caller-saves -fno-forward-propagate
$(OUT)/flash_chip.o: CXXFLAGS += -fno-tree-vrp -fno-guess-branch-probability
$(OUT)/part_message.o: CXXFLAGS += -fno-tree-dominator-opts -fno-tree-ter -fno-optimize-sibling-calls -fno-gcse -fira-algorithm=priority
$(OUT)/stores.o: CXXFLAGS += -fno-schedule-insns2 -fira-algorithm=priority -fno-ivopts -fno-move-loop-invariants -fno-forward-propagate
$(OUT)/effect_slot.o: CXXFLAGS += -fno-schedule-insns2 -fno-if-conversion -fno-ipa-cp -fno-inline-functions-called-once -fno-optimize-sibling-calls -frename-registers -fno-tree-vrp -fno-auto-inc-dec -fno-peephole2
$(OUT)/curve_picture.o: CXXFLAGS += -fno-tree-ch -fno-caller-saves -fno-code-hoisting -fno-move-loop-invariants -fno-inline -fno-tree-loop-im
$(OUT)/effect_page.o: CXXFLAGS += -fno-schedule-insns2 -fno-tree-dominator-opts -fno-tree-ch -fno-inline-functions-called-once -fno-forward-propagate -fno-optimize-sibling-calls -fno-tree-ter
$(OUT)/file_transfer.o: CXXFLAGS += -fno-move-loop-invariants -fno-gcse -fno-tree-tail-merge -fno-tree-ch -fno-tree-coalesce-vars
$(OUT)/dsp_update.o: CXXFLAGS += -fno-code-hoisting -fno-tree-vrp
$(OUT)/lfo_leds.o: CXXFLAGS += -fira-algorithm=priority -fno-tree-ter -fno-inline-functions-called-once -fno-expensive-optimizations -fno-reorder-blocks
$(OUT)/sound_load.o: CXXFLAGS += -fno-move-loop-invariants -fno-if-conversion -fno-optimize-sibling-calls -fno-tree-forwprop
$(OUT)/sound_send.o: CXXFLAGS += -fno-tree-sink -fno-caller-saves -fno-move-loop-invariants -fno-optimize-sibling-calls -fno-expensive-optimizations -fno-ssa-phiopt
$(OUT)/usb_midi_out.o: CXXFLAGS += -fno-schedule-insns2 -fno-tree-dominator-opts -fno-tree-dse -fno-tree-sink -fno-move-loop-invariants -fno-tree-loop-im
$(OUT)/shape_page.o: CXXFLAGS += -fno-if-conversion -fno-forward-propagate -fira-algorithm=priority
$(OUT)/warp_page.o: CXXFLAGS += -fno-if-conversion -fno-ssa-phiopt
$(OUT)/panel_settings.o: CXXFLAGS += -fno-caller-saves -fno-if-conversion -fno-optimize-sibling-calls
$(OUT)/mode_led.o: CXXFLAGS += -fira-algorithm=priority
$(OUT)/store_page.o: CXXFLAGS += -fno-if-conversion -fno-inline-functions-called-once -fno-optimize-sibling-calls -fno-guess-branch-probability
$(OUT)/arp_page.o: CXXFLAGS += -fno-optimize-sibling-calls -fno-forward-propagate
$(OUT)/bank_files.o: CXXFLAGS += -fno-optimize-sibling-calls -fno-guess-branch-probability -fno-rerun-cse-after-loop -fno-store-merging
$(OUT)/directory.o: CXXFLAGS += -fno-tree-pta -fira-region=all
$(OUT)/dsp_boot.o: CXXFLAGS += -fno-tree-loop-im -fno-schedule-insns2 -fno-tree-tail-merge
$(OUT)/file_change.o: CXXFLAGS += -fno-ipa-cp -fno-move-loop-invariants -fno-optimize-sibling-calls -fno-tree-ter -fno-tree-forwprop -fno-if-conversion
$(OUT)/main_loop.o: CXXFLAGS += -fno-optimize-sibling-calls
$(OUT)/notice.o: CXXFLAGS += -fno-optimize-sibling-calls -fno-if-conversion
$(OUT)/standby.o: CXXFLAGS += -fno-expensive-optimizations
$(OUT)/tune_voice.o: CXXFLAGS += -fno-optimize-sibling-calls -fno-if-conversion
$(OUT)/usb_midi_in.o: CXXFLAGS += -fno-forward-propagate
$(OUT)/moving.o: CXXFLAGS += -fno-gcse -fno-if-conversion -fno-tree-slsr -fno-tree-tail-merge
$(OUT)/panel_test.o: CXXFLAGS += -fno-gcse -fno-schedule-insns2 -fno-optimize-sibling-calls
$(OUT)/value_bar.o: CXXFLAGS += -fno-if-conversion -fno-ssa-phiopt -fira-algorithm=priority -fno-ipa-cp
$(OUT)/dsp_send.o: CXXFLAGS += -fno-tree-dse
$(OUT)/file_place.o: CXXFLAGS += -fno-tree-coalesce-vars
$(OUT)/knob_pickup.o: CXXFLAGS += -fno-tree-coalesce-vars -fno-tree-forwprop -fno-caller-saves
$(OUT)/midi_edit.o: CXXFLAGS += -fira-algorithm=priority -fno-tree-coalesce-vars -fno-tree-forwprop -fno-forward-propagate -fno-guess-branch-probability -fno-optimize-sibling-calls
$(OUT)/small_math.o: CXXFLAGS += -fno-move-loop-invariants

# Each pixel of the display goes through this one.
$(OUT)/lcd_frame.o: CXXFLAGS += -Os
# The memset of 1.11 clears byte by byte: no loop of an effect may become a call of it.
$(OUT)/carter.o $(OUT)/grains.o $(OUT)/vocoder.o $(OUT)/water.o: CXXFLAGS += -fno-tree-loop-distribute-patterns

# This program runs at another address than it is linked to, in the RAM of a DSP. A call of memset, which newer compilers make
# of a loop, would lead nowhere. The build ends when anything in it refers to what lies outside.
$(OUT)/dsp_loader.o: CXXFLAGS += -fno-tree-loop-distribute-patterns -fno-builtin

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

$(OUT)/patch.ld: $(OUT)/dropped.txt $(wildcard $(dir $(LAYOUT))cache_places.txt $(dir $(LAYOUT))itcm.txt)
	$(MAKE_PATCH) script $(LAYOUT) $@ $(OBJ) $(OUT)/hooks.o --first $(OUT)/loose.map $<

-include $(OBJ:.o=.d)
