# Waldorf M Tallent Edition: the patch and the installer page (README.md, "Building from source").
#   make            build/waldorf-m.wmpatch
#   make check      M_FIRMWARE=/path/to/M_FW_1_11.zip: apply the patch with both patchers and compare
#   make release    the same, then dist/ and patcher.html
# PREFIX names the compiler for the host, DSP_PREFIX the one for the DSP.
PREFIX ?= arm-none-eabi-
DSP_PREFIX ?= $(PREFIX)
OUT := build
HOST_INCLUDES := -Iinclude -Isrc -Ilib/config -Ilib/mcu_stm32l4xx -Ilib/littlefs-2.1.0 -Ilib/fatfs-R0.14 \
	-Ilib/freertos-10.1.1/include -Ilib/freertos-10.1.1/portable/GCC/ARM_CM4F

.PHONY: all host dsp check pages release firmware clean

all: host dsp
	python3 tools/make_patch.py join $(OUT)/waldorf-m.wmpatch $(OUT)/host/host.wmpatch $(OUT)/dsp/dsp.wmpatch

host:
	$(MAKE) -f image.mk IMAGE=host PREFIX=$(PREFIX) OUT=$(OUT)/host SRC="$(sort $(wildcard src/*.cpp))" \
		INCLUDES="$(HOST_INCLUDES)" LAYOUT=src/patch_layout.json
dsp:
	$(MAKE) -f image.mk IMAGE=dsp PREFIX=$(DSP_PREFIX) OUT=$(OUT)/dsp SRC="$(sort $(wildcard src/dsp/*.cpp))" \
		INCLUDES="-Iinclude/dsp -Isrc/dsp -Isrc" LAYOUT=src/dsp/patch_layout.json

firmware:
	@test -n "$(M_FIRMWARE)" || { echo "Set M_FIRMWARE to Waldorf's M_FW_1_11.zip" >&2; exit 1; }

check: all firmware
	python3 tools/check_patch.py "$(M_FIRMWARE)"

pages: all
	python3 tools/package_release.py $(if $(M_FIRMWARE),"$(M_FIRMWARE)",--without-results)
	cd librarian && node build.mjs
	cp librarian/dist/m-librarian.html site/index.html
	cp patcher.html site/patcher.html

release: check
	python3 tools/package_release.py "$(M_FIRMWARE)"

clean:
	rm -rf $(OUT) dist
