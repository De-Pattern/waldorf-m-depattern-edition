/* What src/ uses of firmware 1.11. otherN: what src/ leaves alone, from byte N on. */
#pragma once
#include <stdint.h>
#include "ui.h"

enum NameEditorLimits {
	NE_NAME_COPY_LEN = 31,
};

class NameEditor : public Page {
	public:
	void handle_event(int code, int value, int type) override LABEL(name_editor_event);
	char undo[NE_NAME_COPY_LEN];	/* scratch copy of the name; the character setters edit it */
	uint8_t other35[177];
	uint16_t cursor;
	uint16_t other214;
	uint32_t other216[3];
};

static_assert(sizeof(NameEditor) == 228, "NameEditor");
static_assert(__builtin_offsetof(NameEditor, cursor) == 212, "NameEditor");
