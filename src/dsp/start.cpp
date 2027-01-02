/* Start-up of the feature RAM and the code in the ITCM RAM. */
#include <string.h>
#include "dsp_feature.h"
#include "effects.h"
#include "host_link.h"
#include "load_meter.h"
#include "mod_sources.h"
#include "moved_code.h"
#include "warp_osc.h"

void app_main() LABEL(app_main);

/* Bounds of FEATURE_RAM and the code of itcm.txt, and where the image holds the code (linker script). */
extern "C" char feature_ram_start[], feature_ram_end[], itcm_start[], itcm_end[], itcm_load[];

void features_run()
{
	/* First of all: the rest, and memset too, may run there. */
	memcpy(itcm_start, itcm_load, itcm_end - itcm_start);
	moved_code_init();
	__asm__ volatile("dsb\n\tisb");
	memset(feature_ram_start, 0, feature_ram_end - feature_ram_start);
	load_meter_on();
	warp_init();
	mod_sources_init();
	effects_init();
	host_link_init();
	/* A tail call: the stack of app_main starts where it does in 1.11. */
	app_main();
}
