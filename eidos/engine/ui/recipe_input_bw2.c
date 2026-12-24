/*
 * engine/ui/recipe_input_bw2.c -- Black 2's name entry (overlay 280) on the
 * one screen, in the keyboard look of the eidos interface (recipe_input.c).
 *
 * Black 2's screen is not Black's grid: four keyboards (upper, lower,
 * symbols, QWERTY with two pages), each a layout whose positions are
 * characters or the screen's own keys (the keyboard types, DELETE, OK,
 * SPACE, the page switch).  The game's own layout functions give each
 * position's kind, character and rectangle on the lower screen
 * (engine/boot_bw2/unit_exports/src_app_name_input_name_input.inc): a key
 * of the interface taps the middle of its rectangle, so the game types.
 */

#ifdef EIDOS_FAMILY_BW2

#include "game_mem.h"
#include "game_text.h"
#include "game_state.h"
#include "ui.h"
#include "kit.h"
#include "textbox.h"
#include "theme.h"
#include "ui_lang.h"
#include "input.h"

#include <stdio.h>
#include <string.h>

#define NB_WEAK __attribute__((weak))

extern void *bw2_namein_work(void) NB_WEAK;
extern const u16 *bw2_namein_info(const void *work, int *out) NB_WEAK;
extern int bw2_namein_key(const void *work, int x, int y, int *rect, u16 *ch) NB_WEAK;
extern void *bw2_namein_message_window(const void *work) NB_WEAK;
extern int bw_overlay_is_loaded(u32 id) NB_WEAK;
extern int ui_species_name(int species, char *out, int cap) NB_WEAK;
void ui_kb_key(EidosUiCtx *c, int x, int y, int w, int h, const char *label, int cursor, int hover, int down,
               u32 accent);
int ui_kb_cols(int n, int aw, int ah, int gap);

/* the game's kinds of position (name_input.c KEY_KIND_*) */
enum {
    K_NONE, K_CHAR, K_UPPER, K_LOWER, K_SYMBOLS, K_QWERTY, K_BACK, K_OK, K_PAGE, K_SPACE, K_DAKUTEN, K_HANDAKUTEN
};

#define HEAD_IN (ui_theme_active_has_frame() ? 3 : 1)
#define MAXKEYS 96

typedef struct NbKey {
    int kind, x, y;         /* the layout's position */
    int r[4];               /* its rectangle on the lower screen */
    u16 ch;
} NbKey;

typedef struct NbState {
    void *w;
    const u16 *text;
    int type, lw, lh, busy, len, maxlen, mode, species, sexform, phase, cx, cy, page, pending, notice;
    NbKey keys[MAXKEYS];
    int n;
} NbState;

static int nb_read(NbState *s)
{
    int info[16], x, y;

    if (bw2_namein_work == NULL || bw2_namein_info == NULL || bw2_namein_key == NULL
        || bw_overlay_is_loaded == NULL || !bw_overlay_is_loaded(280)) {
        return 0;
    }
    memset(s, 0, sizeof(*s));
    s->w = bw2_namein_work();
    if (s->w == NULL || !ui_mem_ok(s->w)) {
        return 0;
    }
    memset(info, 0, sizeof(info));
    s->text = bw2_namein_info(s->w, info);
    if (s->text == NULL) {
        return 0;
    }
    s->type = info[0];
    s->lw = info[1];
    s->lh = info[2];
    s->busy = info[3];
    s->len = info[4];
    s->maxlen = info[5];
    s->mode = info[6];
    s->species = info[7];
    s->sexform = info[8];
    s->phase = info[9];
    s->cx = info[10];
    s->cy = info[11];
    s->page = info[12];
    s->pending = info[13];
    s->notice = info[14];
    if (s->lw <= 0 || s->lh <= 0 || s->lw > 16 || s->lh > 8 || s->len < 0 || s->len > 11) {
        return 0;
    }
    for (y = 0; y < s->lh; y++) {
        for (x = 0; x < s->lw && s->n < MAXKEYS; x++) {
            NbKey *k = &s->keys[s->n];
            int i, dup = 0;

            k->kind = bw2_namein_key(s->w, x, y, k->r, &k->ch);
            if (k->kind <= K_NONE) {
                continue;
            }
            if ((k->kind == K_CHAR || k->kind == K_DAKUTEN || k->kind == K_HANDAKUTEN)
                && (k->ch == 0 || k->ch == 0x3000 || k->ch == 0xFFFF)) {
                continue;
            }
            /* one key over several positions (a wide key) counts once */
            for (i = 0; i < s->n; i++) {
                if (s->keys[i].kind == k->kind && memcmp(s->keys[i].r, k->r, sizeof(k->r)) == 0) {
                    dup = 1;
                }
            }
            if (dup) {
                continue;
            }
            k->x = x;
            k->y = y;
            s->n++;
        }
    }
    return 1;
}

static int nb_match(void)
{
    NbState s;

    return nb_read(&s);
}

static int hit(int x, int y, int w, int h, int *hover)
{
    EidosUiRect r;
    int st;

    r.x = x;
    r.y = y;
    r.w = w;
    r.h = h;
    st = eidos_ui_hit(r);
    *hover = (st & EIDOS_UI_HOVER) != 0;
    return (st & EIDOS_UI_CLICK) != 0;
}

static void tap_key(const NbKey *k)
{
    eidos_ui_tap((k->r[0] + k->r[2]) / 2, (k->r[1] + k->r[3]) / 2, 3);
}

static const char *mode_sub(int mode)
{
    switch (mode) {
    case 0: return "PLAYER";
    case 1: case 16: return "POKEMON";
    case 2: return "BOX";
    case 3: return "RIVAL";
    case 4: return "FRIEND";
    case 5: return "GREETING";
    case 6: return "THANKS";
    default: return "MESSAGE";
    }
}

static const char *mode_prompt(int mode)
{
    switch (mode) {
    case 0: return "Your name?";
    case 1: case 16: return "Give it a nickname?";
    case 2: return "Box name?";
    case 3: return "Your rival's name?";
    default: return "Enter the text.";
    }
}

/* The game's own words from its message window ("Your name?", the
 * notices), as the Black recipe shows them. */
static int nb_prompt(EidosUiCtx *c, const NbState *s, int x, int y, int maxw)
{
    const void *win = bw2_namein_message_window != NULL ? bw2_namein_message_window(s->w) : NULL;
    const void *bmp = win != NULL && ui_mem_ok(win) ? ui_bmpwin_bmp(win) : NULL;
    int w1 = 0, w2 = 0, one, two;

    if (bmp == NULL) {
        return 0;
    }
    one = ui_letters_line(NULL, bmp, 0, 0, 0, 0, 0, &w1);
    two = ui_letters_line(NULL, bmp, 1, 0, 0, 0, 0, &w2);
    if ((!one && !two) || w1 > maxw + 40 || w2 > maxw + 40) {
        return 0;
    }
    if (one) {
        (void)ui_letters_line(c, bmp, 0, x, y, UI_RAW(UI_LIGHT), UI_RAW(UI_EDGE), NULL);
    }
    if (two) {
        int joined = one && w1 + 7 + w2 <= maxw;

        (void)ui_letters_line(c, bmp, 1, joined ? x + w1 + 7 : x, joined ? y : y + (one ? 16 : 0),
                              UI_RAW(UI_LIGHT), UI_RAW(UI_EDGE), NULL);
    }
    return 1;
}

static void label_of(const NbKey *k, char *out, int cap)
{
    switch (k->kind) {
    case K_BACK: snprintf(out, (size_t)cap, "%s", ui_tr("DELETE")); return;
    case K_OK: snprintf(out, (size_t)cap, "%s", ui_tr("OK")); return;
    case K_SPACE: snprintf(out, (size_t)cap, "%s", ui_tr("SPACE")); return;
    case K_PAGE: snprintf(out, (size_t)cap, "%s", ui_tr("Shift")); return;
    default: break;
    }
    out[ui_utf8_put(out, 0, cap, k->ch)] = '\0';
}

static void nb_run(EidosUiCtx *c, EidosUiView *view, const EidosUiFrame *in)
{
    static const char *const tabs[4] = { "UPPER", "lower", "Others", "qwerty" };
    static const char *const hint_pairs[] = { "A", "Type", "B", "Delete", "START", "OK", "SELECT", "Page" };
    static const u32 hint_keys[] = { 0x1, 0x2, 0x8, 0x4 };
    NbState s;
    int cw = c->canvas->w, ch = c->canvas->h, bar = ui_bar_h(c);
    u32 acc = UI_CYAN;
    int pw, ph, px, py, pad = 8, x0, x1, y, i, gap = 3, allow;
    int icon = 40, field_x, field_w, row_h = 40, tabw, tabs_x;
    int chars[MAXKEYS], nc = 0, bar_keys[8], nb = 0;
    char buf[64], cnt[16], mon[32];

    if (!nb_read(&s)) {
        return;
    }
    view->mode = EIDOS_VIEW_WORLD;
    view->world_screen = 0;
    view->zoom = 1.0f;
    view->blur = 1;
    view->hold_world = 1;
    view->hide_2d = 1;

    if (s.phase != 0) {
        /* the name is in: the game's message ("... was sent to the PC")
         * alone, then the fade */
        static const char *const next_pairs[] = { "A", "Next" };
        static const u32 next_keys[] = { 0x1 };
        int bw = cw - 32 < 320 ? cw - 32 : 320, bx = (cw - bw) / 2, by = ch - bar - 6 - 42;

        if (s.phase == 1) {
            ui_panel(c, bx, by, bw, 42, UI_CUT_TL | UI_CUT_BR, 7, UI_BODY, UI_EDGE, 240);
            (void)nb_prompt(c, &s, bx + 12, by + 5, bw - 24);
            ui_hints(c, ch - bar, cw, next_pairs, 1, next_keys);
        }
        return;
    }
    allow = !s.busy;

    pw = ui_min(cw - 12, 540);
    ph = ui_min(ch - bar - 10, 268);
    px = (cw - pw) / 2;
    py = (ch - bar - ph) / 2;
    if (!ui_app_window(c, "namein", &px, &py, &pw, &ph)) {
        ui_panel(c, px, py, pw, ph, UI_CUT_TL | UI_CUT_BR, 6, UI_BODY, UI_EDGE2, 244);
    }
    snprintf(cnt, sizeof(cnt), "%d / %d", s.len, s.maxlen);
    if ((s.mode == 1 || s.mode == 16) && ui_species_name != NULL
        && ui_species_name(s.species, mon, (int)sizeof mon) > 0 && mon[0] != '\0') {
        ui_header(c, px + HEAD_IN, py + HEAD_IN, pw - 2 * HEAD_IN, ui_tr("NICKNAME"), mon, cnt, acc);
    } else {
        ui_header(c, px + HEAD_IN, py + HEAD_IN, pw - 2 * HEAD_IN, ui_tr("NAME"), ui_tr(mode_sub(s.mode)), cnt, acc);
    }
    x0 = px + pad;
    x1 = px + pw - pad;
    y = py + HEAD_IN + 22 + 6;

    /* the subject (the Pokemon being named), the prompt, the field */
    field_x = x0;
    if ((s.mode == 1 || s.mode == 16)
        && ui_mon_front_form_anim((u16)s.species, (u8)(s.sexform & 0xFF), 0, 0, NULL, NULL) != NULL) {
        ui_panel(c, x0, y, icon, icon, UI_CUT_TL | UI_CUT_BR, 4, UI_BODY2, UI_EDGE, 255);
        ui_mon_front_form_draw(c, (u16)s.species, (u8)(s.sexform & 0xFF), 0, in->frame, x0, y, icon, icon);
        field_x = x0 + icon + 8;
    }
    /* the keyboard types, top right: each the game's own key */
    tabw = 0;
    for (i = 0; i < 4; i++) {
        tabw = ui_max(tabw, ui_text_w(ui_tr(tabs[i]), UI_FONT_SMALL) + 16);
    }
    tabs_x = x1 - (tabw * 4 + gap * 3);
    for (i = 0; i < 4; i++) {
        int k, h, sel = s.type == i, tx = tabs_x + i * (tabw + gap);
        int clicked = hit(tx, y, tabw, 15, &h);

        ui_panel(c, tx, y, tabw, 15, UI_CUT_TL | UI_CUT_BR, 4, sel ? UI_CYAN2 : (h ? 0x242424u : UI_BODY2),
                 sel ? acc : (h ? UI_EDGE2 : UI_EDGE), 255);
        ui_text(c, tx + (tabw - ui_text_w(ui_tr(tabs[i]), UI_FONT_SMALL)) / 2, y + ui_text_y(15, UI_FONT_SMALL),
                ui_tr(tabs[i]), sel ? UI_WHITE : UI_LIGHT, sel ? 0x003C50 : (s32)UI_EDGE, UI_FONT_SMALL, 1);
        if (clicked && allow && !sel) {
            for (k = 0; k < s.n; k++) {
                if (s.keys[k].kind == K_UPPER + i) {
                    tap_key(&s.keys[k]);
                    break;
                }
            }
        }
    }
    if (!nb_prompt(c, &s, field_x, y, tabs_x - 6 - field_x)) {
        ui_text(c, field_x, y + ui_text_y(15, UI_FONT_LARGE), ui_tr(mode_prompt(s.mode)), UI_LIGHT, UI_EDGE,
                UI_FONT_LARGE, 1);
    }
    {
        int o = 0;

        for (i = 0; i < s.len + s.pending && i < 15 && s.text[i] != 0xFFFF; i++) {
            o = ui_utf8_put(buf, o, (int)sizeof buf, s.text[i] == 0x3000 ? ' ' : s.text[i]);
        }
        buf[o] = '\0';
    }
    field_w = x1 - field_x;
    ui_field(c, field_x, y + row_h - 18, field_w, buf, ui_max(0, s.maxlen - s.len), acc);
    y += row_h + 6;

    /* the characters, and the bar of the screen's own keys */
    for (i = 0; i < s.n; i++) {
        int k = s.keys[i].kind;

        if ((k == K_CHAR || k == K_DAKUTEN || k == K_HANDAKUTEN) && s.keys[i].ch != ' ') {
            chars[nc++] = i;
        } else if (k == K_BACK || k == K_OK || k == K_SPACE || k == K_PAGE || (k == K_CHAR && s.keys[i].ch == ' ')) {
            /* the grid's row of blank cells types a space: one SPACE */
            int j, again = 0;

            for (j = 0; j < nb; j++) {
                int kj = s.keys[bar_keys[j]].kind;

                if ((kj == K_SPACE || (kj == K_CHAR && s.keys[bar_keys[j]].ch == ' '))
                    && (k == K_SPACE || k == K_CHAR)) {
                    again = 1;
                }
                if (kj == K_PAGE && k == K_PAGE) {
                    again = 1;          /* both of the game's Shift keys do the same */
                }
            }
            if (!again && nb < 8) {
                bar_keys[nb++] = i;
            }
        }
    }
    {
        /* the bar in the Black keyboard's order: DELETE, Shift, SPACE, OK */
        int j, t;

        for (i = 0; i < nb; i++) {
            for (j = i + 1; j < nb; j++) {
                static const int rank[12] = { 9, 2, 9, 9, 9, 9, 0, 3, 1, 2, 9, 9 };
                int ki = s.keys[bar_keys[i]].kind, kj = s.keys[bar_keys[j]].kind;

                if (rank[kj] < rank[ki]) {
                    t = bar_keys[i];
                    bar_keys[i] = bar_keys[j];
                    bar_keys[j] = t;
                }
            }
        }
    }
    {
        int bar_h = 24, keys_y = y, keys_h = py + ph - pad - bar_h - 6 - keys_y, aw = x1 - x0;

        if (s.type == 3) {
            /* QWERTY: the game's own rows, staggered as its keys are
             * (their rectangles, scaled to the panel) */
            int gx0 = 1000, gx1 = 0, gy0 = 1000, gy1 = 0;

            for (i = 0; i < nc; i++) {
                const NbKey *k = &s.keys[chars[i]];

                gx0 = ui_min(gx0, k->r[0]);
                gx1 = ui_max(gx1, k->r[2]);
                gy0 = ui_min(gy0, k->r[1]);
                gy1 = ui_max(gy1, k->r[3]);
            }
            for (i = 0; i < nc && gx1 > gx0 && gy1 > gy0; i++) {
                const NbKey *k = &s.keys[chars[i]];
                int x = x0 + (k->r[0] - gx0) * aw / (gx1 - gx0);
                int x2 = x0 + (k->r[2] - gx0) * aw / (gx1 - gx0);
                int yy = keys_y + (k->r[1] - gy0) * keys_h / (gy1 - gy0);
                int y2 = keys_y + (k->r[3] - gy0) * keys_h / (gy1 - gy0);
                int h;
                char lab[8];

                label_of(k, lab, (int)sizeof lab);
                if (hit(x + 1, yy + 1, x2 - x - 2, y2 - yy - 2, &h) && allow) {
                    tap_key(k);
                }
                ui_kb_key(c, x + 1, yy + 1, x2 - x - 2, y2 - yy - 2, lab, k->x == s.cx && k->y == s.cy, h, 0, acc);
            }
        } else if (nc > 0) {
            int cols = ui_kb_cols(nc, aw, keys_h, gap), rows = (nc + cols - 1) / cols;
            int kw = (aw - (cols - 1) * gap) / cols, kh = (keys_h - (rows - 1) * gap) / rows;
            int kx = x0 + (aw - (kw * cols + gap * (cols - 1))) / 2;

            for (i = 0; i < nc; i++) {
                const NbKey *k = &s.keys[chars[i]];
                int x = kx + (i % cols) * (kw + gap), yy = keys_y + (i / cols) * (kh + gap), h;
                char lab[8];

                label_of(k, lab, (int)sizeof lab);
                if (hit(x, yy, kw, kh, &h) && allow) {
                    tap_key(k);
                }
                ui_kb_key(c, x, yy, kw, kh, lab, k->x == s.cx && k->y == s.cy, h, 0, acc);
            }
        }
        /* DELETE, SPACE, the pages, OK: their widths by the game's */
        if (nb > 0) {
            int by = py + ph - pad - bar_h, wsum = 0, bx = x0;

            for (i = 0; i < nb; i++) {
                const NbKey *k = &s.keys[bar_keys[i]];

                wsum += k->kind == K_CHAR ? 56 : ui_max(16, k->r[2] - k->r[0]);
            }
            for (i = 0; i < nb; i++) {
                const NbKey *k = &s.keys[bar_keys[i]];
                int bw = i == nb - 1 ? x1 - bx : (aw - (nb - 1) * gap) * (k->kind == K_CHAR ? 56 : ui_max(16, k->r[2] - k->r[0])) / wsum, h;
                char lab[16];

                label_of(k, lab, (int)sizeof lab);
                if (k->kind == K_CHAR) {
                    snprintf(lab, sizeof lab, "%s", ui_tr("SPACE"));
                }
                if (hit(bx, by, bw, bar_h, &h) && allow) {
                    tap_key(k);
                }
                ui_kb_key(c, bx, by, bw, bar_h, lab, k->x == s.cx && k->y == s.cy, h, 0,
                          k->kind == K_OK ? UI_CYAN : acc);
                bx += bw + gap;
            }
        }
    }
    ui_hints(c, ch - bar, cw, hint_pairs, 4, hint_keys);
}

static const EidosUiRecipe recipe_name_bw2 = { "name entry (Black 2)", nb_match, nb_run, NULL, 0 };

const EidosUiRecipe *const ui_recipes_input_bw2[] = { &recipe_name_bw2 };
const u32 ui_recipes_input_bw2_count = 1;

#else
typedef int eidos_recipe_input_bw2_unused;
#endif
