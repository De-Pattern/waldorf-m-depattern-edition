/* What src/ uses of firmware 1.11. otherN: what src/ leaves alone, from byte N on. */
#pragma once
#include <stdint.h>
#include "label.h"
#include "host_data.h"
#include "pin.h"

/* The main display object (`lcd`, 8-bit parallel bus; widget +12 points at it). */
struct LcdBus {
	uint32_t other0[4];
	Pin rs;
	uint32_t other24[7];
	mcu::GPIO_Registers::Block *bus_port;
	uint32_t other56[3];
	mcu::Timer_Channel *backlight_channel;	/* the backlight PWM, also set by the brightness parameter */
};

static_assert(__builtin_offsetof(LcdBus, bus_port) == 52, "LcdBus");
static_assert(sizeof(LcdBus) == 72, "LcdBus");

enum LcdCommand {
	LCD_CMD_RAMWR = 0x2c,
};

/* Range record of a vector font (24 bytes). */
struct FontRange {
	uint16_t first_code;
	uint16_t count;
	uint16_t other4;
	uint8_t bytes_per_column;
	uint8_t height;
	uint8_t other8[4];
	const uint8_t *widths;
	const uint16_t *columns;	/* first column of each glyph; the next entry ends it */
	const uint8_t *bitmap;
};

struct Font;

/* Font descriptor. */
struct Font {
	uint8_t other0[16];
	uint8_t fallback_code;
	uint8_t other17[15];
	const FontRange *ranges;
};

static_assert(sizeof(FontRange) == 24, "FontRange");
static_assert(sizeof(Font) == 36, "Font");
extern uint8_t lcd_color_r, lcd_color_g, lcd_color_b;
extern LcdBus lcd;

/* RGB565 colours of the UI. */
enum Color : uint16_t {
	COLOR_BLACK = 0x0000,
	COLOR_WHITE = 0xffff,
	COLOR_RULE = 0x8410,	/* grey separator lines */
	COLOR_GOLD = 0xdb20,
	COLOR_YELLOW = 0xff60,
	COLOR_LIGHT_YELLOW = 0xfe65,
	COLOR_ORANGE = 0xfb20,
	COLOR_AMBER = 0xfe60,
	COLOR_LIGHT_GREY = 0xdefb,
	COLOR_INACTIVE = 0x6b4d,	/* encoder cell text of a parameter the oscillator mode does not use */
};

/* A fixed-cell bitmap font: the cell size and the bits of one row of a glyph (set bit = foreground). */
class BitmapFont {
	public:
	virtual int cell_width() = 0;
	virtual int cell_height() = 0;
	virtual int glyph_row(int glyph, int row) = 0;
};

/* The 6x10 font. */
class Font6x10 : public BitmapFont {
	public:
	int cell_width() override LABEL(font6x10_cell_width);
	int cell_height() override LABEL(font6x10_cell_height);
	int glyph_row(int glyph, int row) override LABEL(font6x10_glyph_row);
};

/* The 8x14 font. */
class Font8x14 : public BitmapFont {
	public:
	int cell_width() override LABEL(font8x14_cell_width);
	int cell_height() override LABEL(font8x14_cell_height);
	int glyph_row(int glyph, int row) override LABEL(font8x14_glyph_row);
};

extern Font6x10 font_main;
extern Font8x14 font_default;	/* the font of the widget styles and of most texts */

/* LCD bus and primitives. */
void lcd_write_bytes(LcdBus *d, const uint8_t *bytes, int count) LABEL(lcd_write_bytes);

void lcd_set_window(LcdBus *d, int x0, int y0, int x1, int y1) LABEL(lcd_set_window);

void lcd_draw_glyph_string(LcdBus *d, int x, int y, const char *text, BitmapFont *font,
			   uint32_t foreground, uint32_t background) LABEL(lcd_draw_glyph_string);

void lcd_fill_rect(LcdBus *d, int x, int y, int width, int height, uint32_t color) LABEL(lcd_fill_rect);
void lcd_draw_vline(LcdBus *d, int x, int y, int length, uint32_t color) LABEL(lcd_draw_vline);
void lcd_draw_hline(LcdBus *d, int x, int y, int length, uint32_t color) LABEL(lcd_draw_hline);
void lcd_draw_pixel(LcdBus *d, int x, int y, uint32_t color) LABEL(lcd_draw_pixel);
void lcd_fill_circle(LcdBus *d, int cx, int cy, int radius, uint32_t color) LABEL(lcd_fill_circle);
void lcd_draw_line(LcdBus *d, int x0, int y0, int x1, int y1, uint32_t color) LABEL(lcd_draw_line);
void lcd_draw_line_from_x240(LcdBus *d, int y0, int x1, int y1) LABEL(lcd_draw_line_from_x240);
int font_render_string(const Font *font, int x, int y, int code) LABEL(font_render_string);
void lcd_text_din16(int x, int y, const char *text, int color, int unused, int align) LABEL(lcd_text_din16);
