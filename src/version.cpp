/* The version line of the System pages: the 1.11 this extension stands on, its own version and the serial number.
   WM_VERSION comes from the VERSION file of the public repository. */
#include "panel_settings.h"

const char fmt_firmware_version[] = "%i.%i%i-Depattern-" WM_VERSION " SN:%i%i%i%i%i%i%i%i%i%i%i";
/* The line of the start screen that had the 1.11. It has room for 19 characters. */
extern const char str_start_version[];
const char str_start_version[] = "Depattern " WM_VERSION;
static_assert(sizeof str_start_version <= 20, "the version is too long");
