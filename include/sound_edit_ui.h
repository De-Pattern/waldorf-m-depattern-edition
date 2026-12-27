/* What src/ uses of firmware 1.11. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "label.h"
#include "host_constants.h"
#include "ui.h"
#include "sound.h"
#include "part_record.h"
#include "dsp_link.h"
#include "micros.h"
#include "storage_api.h"
#include "sound_titles.h"

/* Value text. sound_param_format_value writes at most 9 characters and a NUL. */
void sound_param_format_value(const int *param, int value, char *out) LABEL(sound_param_format_value);

/* Parameter names. */
const char *sound_param_section_label(const int *param) LABEL(sound_param_section_label);

/* View events: virtual method 5 of the wrapper view and the Store view's enter and leave. */
void part_title_set(void *view) LABEL(part_title_set);

/* Section pages and views. */
void page_bind_slot(void *page, int slot, int param) LABEL(page_bind_slot);

void page_set_title(void *page, const char *text) LABEL(page_set_title);

/* Functions of other subsystems the page events call. */
void clock_header_text_build(void *main_view) LABEL(clock_header_text_build);

void main_view_header_draw(void *main_view) LABEL(main_view_header_draw);
