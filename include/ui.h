/* What src/ uses of firmware 1.11. otherN: what src/ leaves alone, from byte N on. */
#pragma once
#include <stdint.h>
#include "label.h"
#include "ram.h"
#include "display.h"
#include "event_ring.h"
#include "panel.h"
#include "host_data.h"
#include "part_record.h"
#include <stddef.h>

#pragma GCC diagnostic ignored "-Winvalid-offsetof"

/* Strings of the data tables arrive as bytes or words; text APIs take char. */
#define S(table) reinterpret_cast<const char *>(table)

template <typename T>
static inline T &at(void *base, unsigned offset)
{
	return *reinterpret_cast<T *>(static_cast<uint8_t *>(base) + offset);
}

class WidgetBase {
	public:
	virtual void draw() = 0;
	virtual void update() = 0;	/* slot 1: update or redraw; the screens and panels hide */
	uint16_t x;
	uint16_t y;
	uint16_t width;
	uint16_t height;
	LcdBus *display;
};

/* Bar widget. A 130 x 13 pixel bar drawn from `value`. */
class BarWidget : public WidgetBase {
	public:
	void draw() override LABEL(widget_update_redraw);
	void update() override LABEL(widget_redraw);
	virtual void slot2();
	uint8_t other16[4];
	int32_t param;			/* sound parameter number, -1 none */
	int32_t value;			/* parameter value, then bar pixels 0..127 */
};

static_assert(sizeof(BarWidget) == 28, "BarWidget");
extern BarWidget value_bar;

enum WidgetAlign {
	WIDGET_ALIGN_LEFT = 0,
	WIDGET_ALIGN_RIGHT = 2,
};

class LabelWidget : public WidgetBase {
	public:
	__attribute__((always_inline)) LabelWidget(const LabelWidget &) = default;
	__attribute__((always_inline)) LabelWidget &operator=(const LabelWidget &) = default;
	static constexpr unsigned STYLE_SIZE = 20;	/* foreground to type, with the padding after it */
	void draw() override LABEL(popup_show);
	void update() override LABEL(widget_draw_if_dirty);
	uint16_t foreground;
	uint16_t other18;
	uint32_t other20[7];
	uint16_t other48;
	uint8_t dirty;
};

static_assert(sizeof(LabelWidget) == 52, "LabelWidget");

/* The popup window: a frame with a title and two text lines. */
class StatusPanel : public WidgetBase {
	public:
	void draw() override LABEL(panel_draw_frame);
	void update() override LABEL(status_panel_hide);
	LabelWidget title;
	LabelWidget line1;
	LabelWidget line2;
};

static_assert(sizeof(StatusPanel) == 172, "StatusPanel");
void widget_draw(LabelWidget *w) LABEL(widget_draw);
void widget_redraw_and_clear(LabelWidget *w) LABEL(widget_redraw_and_clear);
void widget_scale_value(BarWidget *w) LABEL(widget_scale_value);

enum UiLayout {
	LCD_WIDTH = 320,
};

enum PanelControl {
	BTN_RECALL = 11,
	ENC_VALUE0 = 12,	/* value encoders 0..3 = 12..15 */
};

extern StatusPanel popup_window;

/* ui_task_ctx: root view and Screen Task handle. */
struct UiTaskCtx {
	void *root;
	uint32_t other4;
	void *task;
};

extern UiTaskCtx ui_task_ctx;

/* Screen Task queue. */
void screen_queue_post_update() LABEL(screen_queue_post_update);

void screen_queue_post_redraw() LABEL(screen_queue_post_redraw);

/* ui_set_text: points a text widget at a string (kept by pointer) and marks it for redraw unless the
   string equals the current text. */
void ui_set_text(LabelWidget *w, const char *text) LABEL(ui_set_text);

/* A page or view of the UI: the base of every page class. The slots it does not override do nothing. */
class Page {
	public:
	virtual void slot0();
	virtual void slot1();
	virtual void slot2();
	virtual void slot3();
	virtual void slot4();
	virtual void handle_event(int code, int value, int type);
};

/* The views of the sound and Multi pages: a parameter change, the graph and a page refresh. */
class View : public Page {
	public:
	virtual void param_changed(int param);
	virtual void slot7();
	virtual void slot8();
};

/* A section page of the sound edit view (ARP, ENV, LFO, MIX, OSC, VCA, VCF, WAV, voice allocation). */
class SectionPage : public View {
	public:
	void handle_event(int code, int value, int type) override LABEL(page_handle_event);
	virtual void set_subpage(unsigned subpage) = 0;
};

/* The sound edit view: the container of the section pages. */
class SoundView : public Page {
	public:
	virtual void slot6();
	void handle_event(int code, int value, int type) override LABEL(sound_view_handle_event);
};

class MainView;

/* Eight-row list page (system menu and settings pages): slot 6 builds the rows of a menu. */
class ListPage : public Page {
	public:
	void slot3() override;
	virtual void slot6() = 0;
	uint32_t number;		/* the menu or settings page shown */
	uint8_t other8[6];
	int16_t selected_row;		/* negative = none */
	uint8_t other16[104];
};

void list_page_mark_row(ListPage *page) LABEL(list_page_mark_row);
void progress_bar_draw(int percent) LABEL(progress_bar_draw);
void progress_dialog_open() LABEL(progress_dialog_open);

class ParamCell : public WidgetBase {
	public:
	void update() override LABEL(param_widget_refresh);
	void draw() override LABEL(widget_pair_draw);
	int kind;			/* 0 sound parameter, 1 Multi parameter, 2 from the constructor */
	PartRecord *record;		/* part record holding the value */
	int param;
	uint8_t name_done;		/* nonzero skips the name pass */
	uint8_t other29;
	uint8_t dimmed;			/* drawn in COLOR_INACTIVE (param_inactive.cpp); 1.11 leaves it 0 */
	LabelWidget name_label;
	LabelWidget value_label;
};

static_assert(sizeof(ParamCell) == 136, "ParamCell");
static_assert(offsetof(ParamCell, value_label) == 84, "ParamCell");

/* The two-line readout of the last edited parameter. */
class ParamReadout : public WidgetBase {
	public:
	void update() override LABEL(param_readout_update);
	void draw() override LABEL(readout_draw_if_enabled);
	uint32_t other16[2];
	uint8_t pending;
	uint8_t other25[3];
	LabelWidget title;
	LabelWidget value;
	uint8_t other132[68];
};

static_assert(sizeof(ParamReadout) == 200, "ParamReadout");

/* Head of the root screens: four text lines at the top. The derived screens give their colours. */
class RootScreen : public WidgetBase {
	public:
	LabelWidget title;
	LabelWidget page_title;
	uint32_t other120[13];
	LabelWidget arrangement;
};

static_assert(sizeof(RootScreen) == 224, "RootScreen");

/* sound_edit_page: the root screen of the sound edit pages. */
class SoundViewRoot : public RootScreen {
	public:
	void update() override LABEL(sound_view_update);
	void draw() override LABEL(sound_view_redraw);
	uint32_t other224[140];
	ParamReadout readout;
	LabelWidget sound_name;
	uint8_t other1036[8];
};

static_assert(__builtin_offsetof(SoundViewRoot, sound_name) == 984, "SoundViewRoot");
static_assert(sizeof(SoundViewRoot) == 1044, "SoundViewRoot");
extern SoundViewRoot sound_edit_page;

/* A zeroed byte array that is cleared by its own constructor. */
template <int N>
struct ClearedBytes {
	char bytes[N];
};

class MainView : public WidgetBase {
	public:
	void draw() override LABEL(main_view_invalidate_entry);
	void update() override LABEL(main_view_update_entry);
	static constexpr float MIX_BAR_SCALE = 0.5625f;
	uint8_t other16[1002];
	ClearedBytes<5> clock_source;
	uint8_t other1023;
	uint32_t other1024;
	uint16_t other1028;
	uint8_t other1030;
	ClearedBytes<7> transport_text;
	uint16_t other1038;
	uint32_t other1040[3];
	uint16_t other1052;
	uint8_t transport_running;
	uint8_t other1055;
	uint32_t other1056[45];
	uint16_t other1236;
	ClearedBytes<4> part_off_drawn;
	uint8_t other1242[2];
	int32_t kind;
	volatile uint8_t drawn;
	volatile uint8_t full_redraw;
	volatile uint8_t redraw;
	volatile uint8_t data_changed;
	uint8_t other1252[8];
};

static_assert(__builtin_offsetof(MainView, kind) == 1244, "MainView");
static_assert(sizeof(MainView) == 1260, "MainView");
extern MainView stat_flags;

/* knob_pickup.cpp. */
void pot_param_set(int param, int position) LABEL(pot_param_set);

void ui_dispatch_event(void *ctx, int code, int value, int type) LABEL(ui_dispatch_event);
