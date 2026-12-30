/* What a DSP with this code answers when the host asks for its build. WM_VERSION comes from the VERSION file of the
   public repository. The CRC of the code takes the place of the ######## when the image is made
   (public/tools/make_patch.py), so two builds never answer the same.
   -dp tells this firmware from the Tallent Edition. */
#include "host_command.h"

const char build_text[] = WM_VERSION "-dp ########\n";

enum { TEXT_CHARACTERS = 24 };		/* the host takes as many */
static_assert(sizeof build_text <= TEXT_CHARACTERS + sizeof "\n", "the version is too long");
