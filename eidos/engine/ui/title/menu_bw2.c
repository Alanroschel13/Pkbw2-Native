/*
 * engine/ui/title/menu_bw2.c -- Black 2's start menu (overlay 162) in the
 * eidos title look: the save's card and the menu's rows, drawn as the Black
 * title menu draws them (backdrop.c), from the game's own StartMenuWork
 * (engine/boot_bw2/unit_exports/src_demo_title_title_start_menu.inc).
 *
 * A row the pointer picks moves the game's cursor there with the arrows,
 * one a frame, then presses A: the game opens what it opens.  The game's
 * notices and questions (the new game's warning, the C-Gear's) are its own
 * screen, which the boot recipe shows.
 */

#ifdef EIDOS_FAMILY_BW2

#include "title.h"

extern void *bw2_startmenu_work(void) TT_WEAK;
extern int bw2_startmenu_info(const void *work, int *out) TT_WEAK;
extern int bw2_startmenu_save(const void *work, u16 *name, int *num, u16 *species, u8 *forms, u8 *eggs) TT_WEAK;
extern int bw_overlay_is_loaded(u32 id) TT_WEAK;

/* the start menu's states (title_start_menu.c) */
#define SM2_WAIT_WIPE 2
#define SM2_BLINK     3
#define SM2_SELECT    5
#define SM2_SCROLL    6

/* Black 2's items (title_start_menu.c ITEM_*) */
static const char *item_label(int item)
{
    switch (item) {
    case 0: return "CONTINUE";
    case 1: return "NEW GAME";
    case 2: return "MYSTERY GIFT";
    case 3: return "BATTLE COMPETITION";
    case 4: return "GAME SYNC SETTINGS";
    case 5: return "NINTENDO WFC SETTINGS";
    case 6: return "MIC TEST";
    case 8: return "UNOVA LINK";
    default: return "";
    }
}

typedef struct Sm2 {
    void *w;
    int state, cursor, n, items[9], dialog;
} Sm2;

static int sm2_read(Sm2 *m)
{
    int info[16];

    if (bw2_startmenu_work == NULL || bw2_startmenu_info == NULL || bw_overlay_is_loaded == NULL
        || !bw_overlay_is_loaded(162)) {
        return 0;
    }
    memset(m, 0, sizeof(*m));
    memset(info, 0, sizeof(info));
    m->w = bw2_startmenu_work();
    if (m->w == NULL || !bw2_startmenu_info(m->w, info)) {
        return 0;
    }
    m->state = info[0];
    m->cursor = info[1];
    m->n = info[2] < 9 ? info[2] : 9;
    memcpy(m->items, info + 3, sizeof(int) * (size_t)m->n);
    m->dialog = info[12];
    if (m->n <= 0 || m->dialog) {
        return 0;
    }
    return m->state == SM2_WAIT_WIPE || m->state == SM2_BLINK || m->state == SM2_SELECT || m->state == SM2_SCROLL;
}

static int sm2_match(void)
{
    Sm2 m;

    return sm2_read(&m);
}

static SaveInfo g_sm2_info;
static int g_sm2_target = -1;
static u32 g_sm2_next;

static void sm2_info(void *w)
{
    u16 name[9], species[6];
    u8 forms[6], eggs[6];
    int num[6], i;
    SaveInfo *s = &g_sm2_info;

    memset(s, 0, sizeof(*s));
    memset(num, 0, sizeof(num));
    if (bw2_startmenu_save == NULL || !bw2_startmenu_save(w, name, num, species, forms, eggs)) {
        return;
    }
    (void)ui_utf8(name, 8, s->name, (int)sizeof s->name, 0);
    s->sex = num[0];
    s->hours = num[1];
    s->minutes = num[2];
    s->badges = num[3];
    s->seen_on = num[4] >= 0;
    s->seen = num[4] >= 0 ? num[4] : 0;
    s->nmon = num[5];
    for (i = 0; i < s->nmon && i < 6; i++) {
        s->mon[i].species = species[i];
        s->mon[i].form = forms[i];
        s->mon[i].egg = eggs[i];
    }
    s->ok = 1;
}

static void sm2_reset(void)
{
    g_sm2_target = -1;
}

static void sm2_run(EidosUiCtx *c, EidosUiView *view, const EidosUiFrame *in)
{
    static const char *const hints[] = { "A", "Choose", "B", "Back" };
    static const u32 keys[] = { BW_KEY_A, BW_KEY_B };
    static void *seen_w;
    Sm2 m;
    int W = c->canvas->w, H = c->canvas->h, avail, card, i, nrows;
    int total_w, left_w, right_w, left_x, right_x, card_h, row_h, rows_y, top, gap = 5;
    u32 now = bw_input_frame_number();

    if (!sm2_read(&m)) {
        return;
    }
    view->mode = EIDOS_VIEW_WORLD;
    view->world_screen = 0;
    view->zoom = 1.0f;
    view->hide_2d = 1;
    view->ds_only = 1;
    if (m.w != seen_w) {
        seen_w = m.w;
        g_sm2_target = -1;
        sm2_info(m.w);
    }
    title_backdrop(c, W, H, (int)in->frame);

    card = m.items[0] == 0 && g_sm2_info.ok ? 0 : -1;
    nrows = m.n - (card >= 0 ? 1 : 0);
    avail = H - ui_bar_h(c) - 12;
    total_w = ui_clamp(W * 84 / 100, 380, 600);
    if (card >= 0) {
        left_w = total_w * 50 / 100;
        right_w = total_w * 46 / 100;
        left_x = (W - total_w) / 2;
        right_x = left_x + total_w - right_w;
        card_h = ui_clamp(avail - 8, 112, 150);
    } else {
        right_w = ui_clamp(W * 42 / 100, 190, 280);
        right_x = (W - right_w) / 2;
        left_x = right_x;
        left_w = right_w;
        card_h = nrows * 30 + (nrows - 1) * gap;
    }
    top = 6 + (avail - card_h) / 2;
    row_h = nrows > 0 ? ui_clamp((card_h - (nrows - 1) * gap) / nrows, 20, 34) : 26;
    rows_y = top + (card_h - (nrows * row_h + (nrows - 1) * gap)) / 2;

    /* the card: CONTINUE */
    if (card >= 0) {
        EidosUiRect r = { left_x, top, left_w, card_h };
        int st = eidos_ui_hit(r);

        g_title_card_lr = 0;
        if (st & EIDOS_UI_CLICK) {
            g_sm2_target = 0;
        }
        (void)title_card_draw(c, left_x, top, left_w, card_h, &g_sm2_info, m.cursor == 0 && eidos_ui_keys_lit(),
                              (st & EIDOS_UI_HOVER) != 0, NULL, 1, in);
    }
    /* the other rows */
    for (i = card >= 0 ? 1 : 0; i < m.n; i++) {
        int j = i - (card >= 0 ? 1 : 0);
        EidosUiRect r = { right_x, rows_y + j * (row_h + gap), right_w, row_h };
        int st = eidos_ui_hit(r);

        if (st & EIDOS_UI_CLICK) {
            g_sm2_target = i;
        }
        title_row_draw(c, r.x, r.y, r.w, r.h, ui_tr(item_label(m.items[i])), i == m.cursor && eidos_ui_keys_lit(),
                       (st & EIDOS_UI_HOVER) != 0);
    }
    /* the pick: the game's cursor to the row, then A */
    if (g_sm2_target >= 0 && m.state == SM2_SELECT && now >= g_sm2_next) {
        if (g_sm2_target == m.cursor) {
            eidos_ui_press(BW_KEY_A, 2);
            g_sm2_target = -1;
        } else {
            eidos_ui_press(g_sm2_target > m.cursor ? BW_KEY_DOWN : BW_KEY_UP, 2);
        }
        g_sm2_next = now + 4;
    } else if (m.state != SM2_SELECT && m.state != SM2_SCROLL) {
        g_sm2_target = -1;
    }
    ui_hints(c, H - ui_bar_h(c), W, hints, 2, keys);
}

static const EidosUiRecipe recipe_menu_bw2 = { "title menu (Black 2)", sm2_match, sm2_run, sm2_reset, 0 };

/*
 * Black 2's title (overlay 162, title.c) in the eidos look: Kyurem's 3D
 * scene fills the window, widened; the game's logo (the same data the title
 * puts on its other screen, a/0/2/6) is drawn at the top left; PRESS START
 * at the foot.  A tap or a click is START.
 */
extern int bw2_title_info(int *out) TT_WEAK;

#define T2_STATE_FADE_IN 2
#define T2_STATE_RUN     3
#define T2_STATE_FREE    7
#define T2_LAYERS_HIDDEN 1

static int g_t2_seen, g_t2_started;

static int t2_read(int *info)
{
    memset(info, 0, sizeof(int) * 4);
    return bw2_title_info != NULL && bw_overlay_is_loaded != NULL && bw_overlay_is_loaded(162)
           && bw2_title_info(info) && info[0] >= T2_STATE_FADE_IN && info[0] < T2_STATE_FREE;
}

int title_bw2_up(void)
{
    int info[4];

    return t2_read(info);
}

static int t2_match(void)
{
    return title_bw2_up();
}

static void t2_reset(void)
{
    g_t2_seen = 0;
    g_t2_started = 0;
}

static void t2_run(EidosUiCtx *c, EidosUiView *view, const EidosUiFrame *in)
{
    int W = c->canvas->w, H = c->canvas->h, m, lw, info[4], on;
    static const char *const hints[] = { "START", "Start" };
    static const u32 keys[] = { BW_KEY_START };
    EidosUiRect all;

    (void)t2_read(info);
    view->mode = EIDOS_VIEW_WORLD;
    view->follow_3d = 1;            /* the title moves its 3D between the screens */
    view->zoom = 1.0f;
    view->hide_2d = 1;
    view->edge_fill = 1;            /* its 3D goes through the display capture */
    view->ds_only = 1;              /* the 3D in the DS's frame, at full size; the sides carried out */
    g_t2_seen++;

    /* the logo, as the game's screen shows it: not while the attract view
     * has hidden it, eased in over the title's fade in */
    title_logo_load();
    if (info[1] != T2_LAYERS_HIDDEN && info[0] <= T2_STATE_RUN + 1) {
        int a = info[0] == T2_STATE_FADE_IN ? ui_clamp(g_t2_seen * 8, 0, 255) : 255;

        m = ui_clamp(W / 28, 6, 22);
        lw = ui_clamp(W * 30 / 100, 100, 200);
        title_logo_draw(c, m, m, lw, a);
    }

    if ((eidos_ui_keys_pressed() & (BW_KEY_START | BW_KEY_A)) != 0u) {
        g_t2_started = 1;
    }
    /* PRESS START: on 64 frames, off 32, steady once pressed */
    on = g_t2_started || info[0] != T2_STATE_RUN || (in->frame % 96u) < 64u;
    if (on && info[0] <= T2_STATE_RUN + 1) {
        const char *s = ui_tr("PRESS START");
        int tw = ui_text_w(s, UI_FONT_LARGE), pw = tw + 36, ph = 26, bx;
        int px = (W - pw) / 2, y = H - 17 - ph - ui_clamp(H / 10, 8, 30);

        ui_panel(c, px, y, pw, ph, CUT_DEF, 5, UI_BODY, UI_EDGE2, 215);
        for (bx = 3; bx < 5; bx++) {
            int top = 9 - bx > 3 ? 9 - bx : 3;

            ui_fill(c, px + bx, y + top, 1, ph - 3 - top, UI_CYAN, 255);
        }
        ui_text(c, px + (pw - tw) / 2, y + ui_text_y(ph, UI_FONT_LARGE), s, UI_WHITE, UI_EDGE, UI_FONT_LARGE, 1);
    }
    ui_text(c, 6, H - ui_bar_h(c) - 11, ui_tr("Developed by GAME FREAK inc."), UI_RAW(0x303038u),
            (s32)UI_RAW(0xF4F4F4u), UI_FONT_SMALL, 1);

    /* a click anywhere is START */
    all.x = 0;
    all.y = 0;
    all.w = W;
    all.h = H - ui_bar_h(c);
    if ((eidos_ui_hit(all) & EIDOS_UI_CLICK) && info[0] == T2_STATE_RUN) {
        eidos_ui_press(BW_KEY_START, 2);
        g_t2_started = 1;
    }
    ui_fill(c, 0, H - ui_bar_h(c), W, ui_bar_h(c), UI_BODY2, 255);
    ui_hints(c, H - ui_bar_h(c), W, hints, 1, keys);
}

static const EidosUiRecipe recipe_title_bw2 = { "title (Black 2)", t2_match, t2_run, t2_reset, 0 };

const EidosUiRecipe *const ui_recipes_title_bw2[] = { &recipe_title_bw2, &recipe_menu_bw2 };
const u32 ui_recipes_title_bw2_count = 2;

#else
typedef int eidos_title_menu_bw2_unused;
#endif
