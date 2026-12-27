/* What src/ uses of firmware 1.11. */
#pragma once
#include <stdarg.h>
#include "label.h"
int debug_printf(const char *format, ...) LABEL(debug_printf);
