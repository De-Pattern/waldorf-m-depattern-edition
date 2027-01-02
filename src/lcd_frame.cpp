/* The shadow frame: one palette index per pixel, 16 x 16 pixel tiles marked when drawn, and the flush
   that sends a marked tile only when its pixels differ from what it last sent. A widget that clears its
   rectangle and draws the same text again sends nothing; one that changes sends its final pixels once. */
#include <stdlib.h>
#include <string.h>
#include "feature.h"
#include "hash_word.h"
#include "lcd_frame.h"
#include "micros.h"
#include "moving.h"
#include "notice.h"
#include "panel_settings.h"
#include "screens.h"
#include "ui.h"

/* What runs for each pixel is made for speed, the rest for size. */
#define FOR_SPEED __attribute__((optimize("O2")))

enum {
	TILE = 16,
	TILES_X = FRAME_WIDTH / TILE,
	TILES_Y = FRAME_HEIGHT / TILE,
	WORD_PIXELS = 4,		/* in a word of the frame */
	PALETTE_SIZE = 156,
	/* The last ones are for what the displays with grain add as they send: the shadow, and the grain of the background, areas and cells. */
	COLORS_MAX = PALETTE_SIZE - 4,
	STYLE_SHADOW = COLORS_MAX, STYLE_GROUND, STYLE_AREA, STYLE_CELL,
	SHADOW_NEAR = 2, SHADOW_FAR = 4,	/* pixels to the right and down */
	KEPT_ROWS = 8,
	GLOW = 2,			/* pixels to all sides */
	RECENT_COLORS = 32,		/* a power of 2 */
	/* Rows above .bss (the linker script checks the room); the rest come from the FreeRTOS heap. No tile lies in both. */
	TOP_ROWS = 12 * TILE,
	BOTTOM_ROWS = FRAME_HEIGHT - TOP_ROWS,
	LINE_START_X = 240,
	LINE_DOT = 2,
	RULE_TITLE_Y = 22,
	RULE_LIST_Y = 59,
	FRAME_MS = 10,			/* from the start of a drawing to that of the next */
	US_PER_MS = 1000,
	/* Port E carries the LCD bus: the data byte on pins 0 to 7, the write strobe on pin 10. */
	LCD_DATA_MASK = 0xff,
	LCD_WR = 1 << 10,
	RESET_SHIFT = 16,		/* the upper half of BSRR clears pins */
};

alignas(WORD_PIXELS) FEATURE_RAM static uint8_t frame_top[TOP_ROWS * FRAME_WIDTH];
FEATURE_RAM static struct {
	uint8_t *bottom;
	unsigned palette_count;		/* colours after the first, which is black */
	uint8_t recent[RECENT_COLORS];	/* the index of a colour, by a few of its bits */
	unsigned hold;			/* lcd_hold nesting */
	uint8_t held_color[3];		/* the text colour of the Screen Task meanwhile */
	bool ready;
	volatile bool sending;		/* the Screen Task has a window open */
	volatile bool bus_wanted;	/* the App task waits for it */
	volatile bool redraw_wanted, update_wanted;	/* for the Screen Task */
	volatile uint8_t blank_y, blank_height;		/* rows of the value bar; height 0: none */
	uint16_t palette[PALETTE_SIZE];
	uint16_t shown[PALETTE_SIZE];	/* in the colour of the display */
	uint8_t grained[PALETTE_SIZE];	/* with grain the index of the grain on this colour, for an area or a cell: these cast shadows */
	volatile bool recolor_wanted;	/* for the Screen Task */
	/* Tiles drawn by the Screen Task and by other tasks: a word for a row of tiles, bit n is tile n. */
	uint32_t dirty_screen[TILES_Y];
	uint32_t dirty_other[TILES_Y];
	uint32_t sent[TILES_Y];		/* hash holds what the LCD shows */
	uint32_t hash[TILES_Y][TILES_X];
} frame;

BaseType_t screen_task_create(TaskFunction_t entry, const char *name, uint16_t stack_words, UBaseType_t priority,
			      TaskHandle_t *handle)
{
	frame.bottom = static_cast<uint8_t *>(pvPortMalloc(BOTTOM_ROWS * FRAME_WIDTH));
	memset(frame.bottom, 0, BOTTOM_ROWS * FRAME_WIDTH);
	sound_edit_layout();
	return task_create(entry, name, stack_words, priority, handle);
}

static bool in_screen_task()
{
	return pxCurrentTCB == ui_task_ctx.task;
}

static uint8_t *frame_row(int y)
{
	return y < TOP_ROWS ? frame_top + y * FRAME_WIDTH : frame.bottom + (y - TOP_ROWS) * FRAME_WIDTH;
}

FEATURE_RAM uint8_t display_color;

/* Red, green and blue of 8 bits as the LCD takes them. */
static constexpr uint16_t lcd_rgb(unsigned red, unsigned green, unsigned blue)
{
	return blue >> 3 << 11 | green >> 2 << 5 | red >> 3;
}

/* The displays with grain: Red, where lines and text glow on the black around them like the trace of an oscilloscope and areas are only
   outlines, and Maroon and Teal with a shadow of pixels behind boxes. */
struct GrainColors {
	uint16_t area, cell, text, bright, dark, inactive, rule;
	uint16_t shadow, ground_grain, area_grain, cell_grain;	/* in the order of the STYLE_ numbers */
};
static constexpr uint16_t GRAIN_GROUND = lcd_rgb(8, 8, 8);
static constexpr GrainColors grain_colors[] = {
	/* Red; the area is the outline of one */ {lcd_rgb(176, 28, 24), lcd_rgb(16, 8, 8), lcd_rgb(248, 52, 40), lcd_rgb(248, 120, 96), lcd_rgb(64, 4, 8), lcd_rgb(136, 68, 64),
		lcd_rgb(112, 28, 24), lcd_rgb(72, 4, 8), lcd_rgb(16, 16, 16), lcd_rgb(176, 28, 24), lcd_rgb(24, 12, 16)},
	/* Maroon */ {lcd_rgb(128, 44, 60), lcd_rgb(32, 28, 32), lcd_rgb(224, 184, 188), lcd_rgb(232, 88, 104), lcd_rgb(72, 24, 32), lcd_rgb(128, 116, 120),
		COLOR_RULE, lcd_rgb(112, 40, 52), lcd_rgb(24, 20, 24), lcd_rgb(144, 60, 76), lcd_rgb(48, 40, 48)},
	/* Teal */ {lcd_rgb(40, 92, 96), lcd_rgb(24, 32, 32), lcd_rgb(184, 220, 216), lcd_rgb(96, 208, 200), lcd_rgb(16, 48, 48), lcd_rgb(112, 124, 124),
		COLOR_RULE, lcd_rgb(32, 80, 80), lcd_rgb(16, 24, 24), lcd_rgb(56, 108, 112), lcd_rgb(40, 48, 48)},
};

static bool grained_display()
{
	return display_color >= DISPLAY_MAROON || display_color == DISPLAY_RED;
}

static bool glowing_display()
{
	return display_color == DISPLAY_RED;
}

static const GrainColors &grain_set()
{
	return grain_colors[glowing_display() ? 0 : display_color - DISPLAY_AMBER];
}

/* A colour of 1.11 as the LCD gets it. Grey, white and red stay, white not in Red, and what is more blue than red turns into the colour of
   the display: Amber keeps the shades. Those with
   grain have their own ground and cells, too. i: its index, which gets its kind of grain; what only glows has none, its own index. */
static uint16_t in_display_color(uint32_t c, unsigned i)
{
	enum { BLUE_SHIFT = 11, GREEN_SHIFT = 5, FIVE_BITS = 31, SIX_BITS = 63, GREY = 2, LIGHT = 40, AREA = 18 };
	const uint32_t blue = c >> BLUE_SHIFT, green = c >> GREEN_SHIFT & SIX_BITS, red = c & FIVE_BITS;

	if (grained_display()) {
		const GrainColors &set = grain_set();
		uint8_t &grain = frame.grained[i];
		enum { DARK_RED = 9, RED_AREA = 14, BRIGHT_RED = 28 };

		if (c == COLOR_BLACK)
			return GRAIN_GROUND;
		if (c == COLOR_INACTIVE)
			return set.inactive;
		if (c == COLOR_WHITE && glowing_display())
			grain = i;
		if (c == COLOR_RULE)
			return set.rule;
		const bool accent = blue > red + GREY, alarm = red > blue + DARK_RED && green < DARK_RED;

		if (accent ? green >= LIGHT : alarm && red >= BRIGHT_RED) {
			grain = glowing_display() ? i : 0;
			return accent ? set.text : set.bright;
		}
		if (accent ? blue >= AREA : alarm && red >= RED_AREA) {
			grain = STYLE_AREA;
			return set.area;
		}
		if (accent) {
			grain = STYLE_CELL;
			return set.cell;
		}
		if (alarm)
			return set.dark;
		return !glowing_display() ? c : green >= LIGHT ? set.text : set.cell;	/* in Red white text is red and grey boxes are dark */
	}
	if (display_color == DISPLAY_BLUE || blue <= red + GREY)
		return c;
	return red << BLUE_SHIFT | green << GREEN_SHIFT | blue;
}

void lcd_recolor()
{
	frame.recolor_wanted = true;
	frame.redraw_wanted = true;
}

__attribute__((noinline)) static void color_show(unsigned i)
{
	frame.grained[i] = 0;
	frame.shown[i] = in_display_color(frame.palette[i], i);
}

/* The palette index of an RGB565 colour, added on first use. The UI uses a few dozen colours; past 152
   a new colour draws as black. */
static uint8_t frame_index(uint32_t color)
{
	uint16_t c = static_cast<uint16_t>(color);
	uint8_t &recent = frame.recent[(c ^ c >> 6) % RECENT_COLORS];
	unsigned i = recent;

	if (frame.palette[i] == c)
		return static_cast<uint8_t>(i);
	/* The App task can draw while the Screen Task searches. */
	__asm__ volatile("cpsid i" ::: "memory");
	for (i = 0; i <= frame.palette_count && frame.palette[i] != c; i++)
		;
	if (i > frame.palette_count) {
		if (i < COLORS_MAX) {
			frame.palette[i] = c;
			color_show(i);
			frame.palette_count = i;
		} else {
			i = 0;
		}
	}
	__asm__ volatile("cpsie i" ::: "memory");
	recent = i;
	return static_cast<uint8_t>(i);
}

/* The part of a rectangle that is on the screen: x0 <= x < x1, y0 <= y < y1. */
struct Clip {
	int x0, y0, x1, y1;

	Clip(int x, int y, int width, int height)
		: x0(x > 0 ? x : 0), y0(y > 0 ? y : 0), x1(x + width < FRAME_WIDTH ? x + width : FRAME_WIDTH),
		  y1(y + height < FRAME_HEIGHT ? y + height : FRAME_HEIGHT)
	{
	}
	bool empty() const
	{
		return x0 >= x1 || y0 >= y1;
	}
};

/* Marks the tiles of a rectangle. */
static void mark(const Clip &r)
{
	if (r.empty())
		return;
	/* A shadow can lie in the next tile. */
	const int more = grained_display() ? SHADOW_FAR : 0, before = glowing_display() ? GLOW : 0;
	const int left = r.x0 > before ? r.x0 - before : 0, above = r.y0 > before ? r.y0 - before : 0;
	const int right = r.x1 + more < FRAME_WIDTH ? r.x1 + more : FRAME_WIDTH;
	const int below = r.y1 + more < FRAME_HEIGHT ? r.y1 + more : FRAME_HEIGHT;
	uint32_t tiles = (2u << (right - 1) / TILE) - (1u << left / TILE);
	bool screen = in_screen_task();

	for (int ty = above / TILE; ty <= (below - 1) / TILE; ty++) {
		if (screen)
			frame.dirty_screen[ty] |= tiles;
		else
			__atomic_fetch_or(&frame.dirty_other[ty], tiles, __ATOMIC_RELAXED);
	}
}

/* COUNT pixels of one colour, a word at a time: four_pixels is the index in each of its bytes. */
static inline void run_fill(uint8_t *p, int count, uint32_t four_pixels)
{
	uint8_t *end = p + count;

	while (p < end && reinterpret_cast<uintptr_t>(p) % WORD_PIXELS != 0)
		*p++ = static_cast<uint8_t>(four_pixels);
	uint32_t *w = reinterpret_cast<uint32_t *>(p);

	for (; end - reinterpret_cast<uint8_t *>(w) >= 4 * WORD_PIXELS; w += 4)
		w[0] = w[1] = w[2] = w[3] = four_pixels;
	for (; end - reinterpret_cast<uint8_t *>(w) >= WORD_PIXELS; w++)
		*w = four_pixels;
	for (p = reinterpret_cast<uint8_t *>(w); p < end; p++)
		*p = static_cast<uint8_t>(four_pixels);
}

/* COUNT rows of one pixel. */
static inline void column_fill(uint8_t *p, int count, uint8_t index)
{
	for (; count >= 4; count -= 4, p += 4 * FRAME_WIDTH)
		p[0] = p[FRAME_WIDTH] = p[2 * FRAME_WIDTH] = p[3 * FRAME_WIDTH] = index;
	for (; count > 0; count--, p += FRAME_WIDTH)
		*p = index;
}

/* Fills the on-screen part of a rectangle and marks its tiles. */
FOR_SPEED static void frame_fill(int x, int y, int width, int height, uint32_t color)
{
	Clip r(x, y, width, height);

	if (r.empty())
		return;
	uint8_t index = frame_index(color);
	int split = r.y0 < TOP_ROWS && r.y1 > TOP_ROWS ? TOP_ROWS : r.y1;

	if (r.x1 - r.x0 == 1) {
		column_fill(frame_row(r.y0) + r.x0, split - r.y0, index);
		column_fill(frame_row(split) + r.x0, r.y1 - split, index);
	} else {
		for (int row = r.y0; row < r.y1; row++)
			run_fill(frame_row(row) + r.x0, r.x1 - r.x0, index * 0x01010101u);
	}
	mark(r);
}

/* A primitive has drawn. The Screen Task sends after each message, another task now. */
static void drawn()
{
	if (frame.hold == 0 && !in_screen_task())
		lcd_flush();
}

void lcd_hold()
{
	if (in_screen_task() || frame.hold++ != 0)
		return;
	frame.held_color[0] = lcd_color_r;
	frame.held_color[1] = lcd_color_g;
	frame.held_color[2] = lcd_color_b;
}

void lcd_release()
{
	if (in_screen_task() || --frame.hold != 0)
		return;
	lcd_flush();
	lcd_color_r = frame.held_color[0];
	lcd_color_g = frame.held_color[1];
	lcd_color_b = frame.held_color[2];
}

/* ---- the primitives ---- */

void lcd_fill_rect(LcdBus *, int x, int y, int width, int height, uint32_t color)
{
	frame_fill(x, y, width, height, color);
	drawn();
}

void lcd_draw_vline(LcdBus *d, int x, int y, int length, uint32_t color)
{
	lcd_fill_rect(d, x, y, 1, length, color);
}

void lcd_draw_hline(LcdBus *d, int x, int y, int length, uint32_t color)
{
	lcd_fill_rect(d, x, y, length, 1, color);
}

static inline void pixel(int x, int y, uint8_t index)
{
	if (static_cast<unsigned>(x) < FRAME_WIDTH && static_cast<unsigned>(y) < FRAME_HEIGHT)
		frame_row(y)[x] = index;
}

void lcd_draw_pixel(LcdBus *, int x, int y, uint32_t color)
{
	pixel(x, y, frame_index(color));
	mark(Clip(x, y, 1, 1));
	drawn();
}

/* The same pixels as in 1.11, which called lcd_draw_pixel for each. */
void lcd_draw_line(LcdBus *, int x, int y, int x1, int y1, uint32_t color)
{
	int step_x = x1 > x ? 1 : -1, step_y = y1 > y ? 1 : -1;
	int width = (x1 - x) * step_x, height = (y1 - y) * step_y;
	int error = width - height;
	uint8_t index = frame_index(color);
	const Clip box(x < x1 ? x : x1, y < y1 ? y : y1, width + 1, height + 1);

	for (;;) {
		int doubled = 2 * error;

		pixel(x, y, index);
		if (x == x1 && y == y1)
			break;
		if (doubled > -height) {
			error -= height;
			x += step_x;
		}
		if (doubled < width) {
			error += width;
			y += step_y;
		}
	}
	mark(box);
	drawn();
}

void lcd_repeat_row(int x, int y, int width, int height)
{
	Clip r(x, y, width, height);

	for (int row = r.y0 + 1; row < r.y1; row++)
		memcpy(frame_row(row) + r.x0, frame_row(r.y0) + r.x0, r.x1 - r.x0);
	mark(r);
	drawn();
}

/* A zero-terminated string in a bitmap font, one cell after another to the right: the background, then
   the set bits of each row. */
void lcd_draw_glyph_string(LcdBus *, int x, int y, const char *text, BitmapFont *font, uint32_t foreground,
			   uint32_t background)
{
	int width = font->cell_width(), height = font->cell_height();
	int cells = static_cast<int>(strlen(text));

	frame_fill(x, y, cells * width, height, background);
	uint8_t index = frame_index(foreground);

	for (int i = 0; i < cells * width; i += width, text++) {
		for (int row = 0; row < height; row++) {
			unsigned bits = font->glyph_row(static_cast<uint8_t>(*text), row);

			if (static_cast<unsigned>(y + row) >= FRAME_HEIGHT)
				continue;
			for (int px = x + i; bits != 0 && px < x + i + width; px++, bits >>= 1)
				if ((bits & 1) && static_cast<unsigned>(px) < FRAME_WIDTH)
					frame_row(y + row)[px] = index;
		}
	}
	drawn();
}

/* A character of one of the four large fonts, or the one the font has for a character it lacks. Each of these fonts has
   one range. A glyph is stored in columns, the top pixel in the lowest bit. */
int font_render_string(const Font *font, int x, int y, int code)
{
	const FontRange &range = *font->ranges;
	unsigned glyph = code - range.first_code;

	if (glyph >= range.count)
		glyph = font->fallback_code - range.first_code;
	unsigned stride = range.bytes_per_column;
	int first = range.columns[glyph], columns = range.columns[glyph + 1] - first;
	const uint8_t *data = range.bitmap + stride * first;
	uint8_t index = frame_index((lcd_color_r & 0xf8) << 8 | (lcd_color_g & 0xfc) << 3 | lcd_color_b >> 3);

	for (int px = x; px < x + columns; px++, data += stride) {
		uint32_t bits = 0;

		if (static_cast<unsigned>(px) >= FRAME_WIDTH)
			continue;
		for (unsigned i = stride; i-- != 0;)
			bits = bits << 8 | data[i];
		for (; bits != 0; bits &= bits - 1) {
			int row = y + __builtin_ctz(bits);

			if (static_cast<unsigned>(row) < FRAME_HEIGHT)
				frame_row(row)[px] = index;
		}
	}
	mark(Clip(x, y, columns, range.height));
	drawn();
	return range.widths[glyph];
}

/* The golden lines of the VCA page, from (240, y0) to (x1, y1), drawn with a dot two pixels square. */
void lcd_draw_line_from_x240(LcdBus *d, int y0, int x1, int y1)
{
	for (int dot = 0; dot < LINE_DOT * LINE_DOT; dot++) {
		int dx = dot % LINE_DOT, dy = dot / LINE_DOT;

		lcd_draw_line(d, LINE_START_X + dx, y0 + dy, x1 + dx, y1 + dy, COLOR_GOLD);
	}
}

/* ---- the LCD ---- */

void lcd_frame_start(LcdBus *d, int x, int y, int width, int height, uint32_t color)
{
	lcd_fill_rect(d, x, y, width, height, color);
	frame.ready = true;
	lcd_flush();
}

void screen_queue_post_redraw()
{
	frame.redraw_wanted = true;
}

void screen_queue_post_update()
{
	frame.update_wanted = true;
}

void value_bar_blank(LcdBus *, int, int y, int, int height, uint32_t)
{
	frame.blank_y = y;
	frame.blank_height = height;
}

void screen_task_run()
{
	const void *shown = nullptr;

	frame.redraw_wanted = true;
	for (;;) {
		bool redraw = frame.redraw_wanted;
		const bool moved = picture_moved();

		if (moved)
			frame.update_wanted = true;

		if (notice_over()) {
			shown = nullptr;
			redraw = true;
		}
		if (!redraw && !frame.update_wanted) {
			vTaskDelay(1);
			continue;
		}
		uint64_t start = micros_since_boot();

		/* Only what was seen: the App task can ask between the two lines. */
		if (redraw)
			frame.redraw_wanted = false;
		frame.update_wanted = false;
		if (frame.recolor_wanted) {
			frame.recolor_wanted = false;
			for (unsigned i = 0; i <= frame.palette_count; i++)
				color_show(i);
			if (grained_display())
				memcpy(&frame.shown[STYLE_SHADOW], &grain_set().shadow, (PALETTE_SIZE - STYLE_SHADOW) * sizeof(uint16_t));
			memset(frame.sent, 0, sizeof frame.sent);
			mark(Clip(0, 0, FRAME_WIDTH, FRAME_HEIGHT));
		}
		int blank = frame.blank_height;

		frame.blank_height = 0;
		WidgetBase *root = static_cast<WidgetBase *>(ui_task_ctx.root);

		if (!root)
			continue;
		/* Another screen: from black, whatever the last one left, with the two rules the lists of 1.11 only
		   show because the sound page drew them. A popup lies on the screen before it. */
		if (root != shown && root != &popup_window) {
			frame_fill(0, 0, FRAME_WIDTH, FRAME_HEIGHT, COLOR_BLACK);
			frame_fill(0, RULE_TITLE_Y, FRAME_WIDTH, 1, COLOR_RULE);
			frame_fill(0, RULE_LIST_Y, FRAME_WIDTH, 1, COLOR_RULE);
			redraw = true;
		} else if (blank && root == &sound_edit_page) {
			frame_fill(0, frame.blank_y, FRAME_WIDTH, blank, COLOR_BLACK);
		}
		shown = root;
		/* draw() makes the next update() do nothing: 1.11 always had one queued behind it. Here that one is
		   part of the redraw, so the update after a redraw always runs, and the next change shows. */
		bool name_drawn = root == &sound_edit_page && (redraw || sound_edit_page.sound_name.dirty);

		if (redraw)
			root->draw();
		root->update();
		if (name_drawn)
			sound_edit_readout_on_top();
		notice_draw();
		lcd_flush();
		int took = static_cast<int>(micros_since_boot() - start) / US_PER_MS;

		if (moved)
			picture_rest(took);
		vTaskDelay(took < FRAME_MS ? FRAME_MS - took : 1);
	}
}

/* Whether the pixels of a tile differ from what was last sent. */
FOR_SPEED static bool tile_changed(int ty, int tx)
{
	uint32_t hash = HASH_START;
	/* With grain a tile also shows the shadow of what lies above and to the left of it, or the glow of all around it. */
	const bool glows = glowing_display();
	const int margin = grained_display() ? SHADOW_FAR : 0, y = ty * TILE;
	const int x = tx != 0 ? tx * TILE - margin : 0, end = (tx + 1) * TILE + (glows && tx != TILES_X - 1 ? WORD_PIXELS : 0);
	const int last = y + TILE + (glows && ty != TILES_Y - 1 ? GLOW : 0);

	for (int row = ty != 0 ? y - margin : 0; row < last; row++) {
		const uint32_t *w = reinterpret_cast<const uint32_t *>(frame_row(row) + x);

		for (int at = x; at < end; at += WORD_PIXELS)
			hash = hash_word(hash, *w++);
	}
	if ((frame.sent[ty] & 1u << tx) && frame.hash[ty][tx] == hash)
		return false;
	frame.hash[ty][tx] = hash;
	frame.sent[ty] |= 1u << tx;
	return true;
}

static void send_command(uint8_t command)
{
	lcd.rs.low();
	lcd_write_bytes(&lcd, &command, 1);
	lcd.rs.high();
}

/* The pixels p to end, a multiple of 4: 12 cycles of 12.5 ns each, and 3 more for every fourth. Each byte goes out with
   WR low, and the LCD takes it as WR rises three cycles later. The next byte follows three cycles after that. The data
   sheet of the ILI9341 asks for 66 ns a byte, with WR low and high for 15 ns each: here it is 75, 37 and 37. */
static void pixels_send(const uint8_t *p, const uint8_t *end)
{
	uint32_t color, out;

	__asm__ volatile(
		"	ldrb	%[out], [%[p]], #1\n"
		"	ldrh	%[color], [%[palette], %[out], lsl #1]\n"
		"1:\n"
		"	.rept	4\n"
		"	orr	%[out], %[clear], %[color], lsr #8\n"
		"	uxtb	%[color], %[color]\n"
		"	str	%[out], [%[bsrr]]\n"
		"	orr	%[color], %[color], %[clear]\n"
		"	nop\n"
		"	str	%[wr], [%[bsrr]]\n"
		"	ldrb	%[out], [%[p]], #1\n"
		"	str	%[color], [%[bsrr]]\n"
		"	ldrh	%[color], [%[palette], %[out], lsl #1]\n"
		"	str	%[wr], [%[bsrr]]\n"
		"	.endr\n"
		"	cmp	%[p], %[end]\n"
		"	bls	1b\n"
		: [p] "+r"(p), [color] "=&r"(color), [out] "=&r"(out)
		: [end] "r"(end), [palette] "r"(frame.shown), [bsrr] "r"(&lcd.bus_port->BSRR),
		  [clear] "r"((LCD_DATA_MASK | LCD_WR) << RESET_SHIFT), [wr] "r"(LCD_WR)
		: "cc", "memory");
}

/* The App task runs over the Screen Task and waits until the window that this one has open is done. Then the Screen Task
   lets it go first. */
static void take_bus(bool screen)
{
	if (screen) {
		while (frame.bus_wanted)
			vTaskDelay(1);
		frame.sending = true;
		return;
	}
	frame.bus_wanted = true;
	while (frame.sending)
		vTaskDelay(1);
	frame.bus_wanted = false;
}

/* What is lit in Red, as bits: bit 0 is four pixels left of the tile at x, the last one four right of it. */
FOR_SPEED __attribute__((noinline)) static uint32_t lit_bits(int x, int y)
{
	if (static_cast<unsigned>(y) >= FRAME_HEIGHT)
		return 0;
	const int from = x != 0 ? 0 : WORD_PIXELS, to = x != FRAME_WIDTH - TILE ? TILE + 2 * WORD_PIXELS : TILE + WORD_PIXELS;
	const uint8_t *p = frame_row(y) + x - WORD_PIXELS;
	uint32_t bits = 0;

	for (int at = from; at < to; at += WORD_PIXELS) {
		uint32_t pixels;

		memcpy(&pixels, p + at, sizeof pixels);
		if (pixels == (pixels & 0xff) * 0x01010101) {
			if (frame.grained[pixels & 0xff] - 1u < STYLE_AREA)
				bits |= 15u << at;
			continue;
		}
		for (int k = at; pixels != 0; pixels >>= 8, k++)
			if (frame.grained[pixels & 0xff] - 1u < STYLE_AREA)	/* not the cells */
				bits |= 1u << k;
	}
	return bits;
}

/* The lower half: the black pixels of a tile that light falls on, all beside what is lit and every second one a pixel further. The upper
   half: what has something lit on all four sides, which is the inside of an area. */
static inline uint32_t light(const uint32_t (*bits)[TILES_X], unsigned y)
{
	const uint32_t odd = 0xaaaaaaaa, second = y % 2 != 0 ? odd : odd >> 1, here = *bits[y % KEPT_ROWS];
	const uint32_t above = *bits[(y - 1) % KEPT_ROWS], below = *bits[(y + 1) % KEPT_ROWS], beside = above | below;
	const uint32_t far = here << 2 | here >> 2 | beside << 1 | beside >> 1 | *bits[(y - 2) % KEPT_ROWS] | *bits[(y + 2) % KEPT_ROWS];

	return ((here << 1 | here >> 1 | beside | far & second) >> WORD_PIXELS & 0xffff) | (here << 1 & here >> 1 & above & below) >> WORD_PIXELS << TILE;
}

/* 16 pixels of Red: grain on the ground and the cells, the glow on black, and of an area only its edge. Four pixels at a time where they
   are alike. lit: see light(). */
FOR_SPEED static void glow_row(int x, int y, uint32_t lit, uint8_t *out)
{
	const uint8_t *p = frame_row(y) + x;
	const uint32_t noise = hash_word(hash_word(HASH_START, y), x), ones = 0x01010101;

	for (int i = 0; i < TILE; i += WORD_PIXELS, lit >>= WORD_PIXELS) {
		uint32_t pixels, word;
		const uint32_t grain = noise >> i / 2 & (noise >> i / 2 << 7 | noise >> 25) & ones;	/* in a quarter of the bytes a 1 */

		memcpy(&pixels, p + i, sizeof pixels);
		const uint32_t first = pixels & 0xff, over = frame.grained[first];
		const bool alike = pixels == first * ones;

		if (alike && (first == 0 ? (lit & 15) == 0 : over == STYLE_AREA && (~lit >> TILE & 15) == 0)) {
			word = grain * STYLE_GROUND;
		} else if (alike && first != 0 && over != STYLE_AREA) {
			word = over != 0 ? pixels ^ grain * (first ^ over) : pixels;
		} else {
			word = 0;
			for (int k = 0; k < WORD_PIXELS; k++) {
				const int shift = 8 * k;
				uint32_t index = pixels >> shift & 0xff;
				const uint32_t style = frame.grained[index], ground = (grain >> shift & 1) * STYLE_GROUND;

				if (index == 0)
					index = lit >> k & 1 ? STYLE_SHADOW : ground;
				else if (style == STYLE_AREA)
					index = lit >> (TILE + k) & 1 ? ground : index;
				else if (ground != 0 && style != 0)
					index = style;
				word |= index << shift;
			}
		}
		memcpy(out + i, &word, sizeof word);
	}
}

/* 16 pixels as the displays with grain show them: grain on the ground, the areas and the cells, and a shadow of pixels behind areas and cells:
   every second pixel close by, every fourth further out. The grain hangs on the place, so it stays still. Four pixels at a
   time where they are alike, which most are. */
FOR_SPEED static void style_row(int x, int y, uint8_t *out)
{
	const uint8_t *p = frame_row(y) + x;
	const uint8_t *near_row = frame_row(y < SHADOW_NEAR ? 0 : y - SHADOW_NEAR) + x - SHADOW_NEAR;
	const uint8_t *far_row = frame_row(y < SHADOW_FAR ? 0 : y - SHADOW_FAR) + x - SHADOW_FAR;
	const uint32_t noise = hash_word(hash_word(HASH_START, y), x), ones = 0x01010101;

	for (int i = 0; i < TILE; i += WORD_PIXELS) {
		uint32_t pixels, near, far, word;
		/* In a quarter of the bytes a 1. */
		const uint32_t grain = noise >> i / 2 & (noise >> i / 2 << 7 | noise >> 25) & ones;

		memcpy(&pixels, p + i, sizeof pixels);
		memcpy(&near, near_row + i, sizeof near);
		memcpy(&far, far_row + i, sizeof far);
		if (y < SHADOW_NEAR || x + i == 0)
			near = y < SHADOW_NEAR ? 0 : near >> 16 << 16;
		if (y < SHADOW_FAR || x + i == 0)
			far = 0;
		const uint32_t first = pixels & 0xff, over = frame.grained[first];

		if (pixels == first * ones && (first != 0 ? true : (near | far) == 0)) {
			word = first == 0 ? grain * STYLE_GROUND : over != 0 ? pixels ^ grain * (first ^ over) : pixels;
		} else {
			word = 0;
			for (int k = 0; k < WORD_PIXELS; k++) {
				const int shift = 8 * k;
				uint32_t index = pixels >> shift & 0xff;
				const bool grainy = grain >> shift & 1;

				if (index == 0) {
					if ((k + y) % 2 == 0 && frame.grained[near >> shift & 0xff])
						index = STYLE_SHADOW;
					else if (k % 2 != 0 && y % 2 != 0 && frame.grained[far >> shift & 0xff])
						index = STYLE_SHADOW;
					else if (grainy)
						index = STYLE_GROUND;
				} else if (grainy && frame.grained[index]) {
					index = frame.grained[index];
				}
				word |= index << shift;
			}
		}
		memcpy(out + i, &word, sizeof word);
	}
}

/* Sends COUNT tiles of the tile row ty as one window. */
FOR_SPEED static void send_tiles(int ty, int first, int count, bool screen)
{
	int x = first * TILE, y = ty * TILE, width = count * TILE;

	take_bus(screen);
	lcd_set_window(&lcd, x, y, x + width - 1, y + TILE - 1);
	send_command(LCD_CMD_RAMWR);
	const uint8_t *p = frame_row(y) + x;
	uint32_t bits[KEPT_ROWS][TILES_X];

	const bool glows = glowing_display();

	for (int row = glows ? -2 * GLOW : 0; row < TILE; row++) {
		if (!grained_display()) {
			pixels_send(p, p + width);
			p += FRAME_WIDTH;
			continue;
		}
		for (int at = 0; at < width; at += TILE) {
			uint8_t styled[TILE + 1];	/* pixels_send reads one more */
			const unsigned tile = at / TILE, ahead = y + row + GLOW;

			if (glows)
				bits[ahead % KEPT_ROWS][tile] = lit_bits(x + at, ahead);
			if (row < 0)
				continue;
			if (glows)
				glow_row(x + at, y + row, light(reinterpret_cast<const uint32_t (*)[TILES_X]>(&bits[0][tile]), y + row), styled);
			else
				style_row(x + at, y + row, styled);
			pixels_send(styled, styled + TILE);
		}
	}
	if (screen)
		frame.sending = false;
}

/* The marks are cleared before the pixels are read, so a task drawing meanwhile marks its tiles again. The flush of
   another task takes only the tiles that task drew: what the Screen Task has half drawn stays off the LCD unless it
   shares a tile with them. */
void lcd_flush()
{
	if (!frame.ready)
		return;
	bool screen = in_screen_task();

	for (int ty = 0; ty < TILES_Y; ty++) {
		uint32_t marked = __atomic_exchange_n(&frame.dirty_other[ty], 0, __ATOMIC_RELAXED), changed = 0;

		if (screen) {
			marked |= frame.dirty_screen[ty];
			frame.dirty_screen[ty] = 0;
		}
		for (; marked != 0; marked &= marked - 1)
			if (tile_changed(ty, __builtin_ctz(marked)))
				changed |= marked & -marked;
		while (changed != 0) {
			int first = __builtin_ctz(changed), count = __builtin_ctz(~(changed >> first));

			send_tiles(ty, first, count, screen);
			changed &= changed + (1u << first);
		}
	}
}

void lcd_frame_command(uint8_t command, const uint8_t *data, unsigned count)
{
	if (!frame.ready)
		return;
	take_bus(false);
	send_command(command);
	lcd_write_bytes(&lcd, data, static_cast<int>(count));
}
