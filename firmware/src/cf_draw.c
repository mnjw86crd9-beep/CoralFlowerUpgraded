/* SPDX-License-Identifier: GPL-3.0-only
 * CoralFlower: drawing the screens into the framebuffer (cf_fb.c). Pure drawing: what to show comes from cf_ui.c
 * through the small structs below. Included after cf_state.h, before cf_ui.c.
 *
 *   y   0..15   the top bar: the sound or the screen's name, the battery
 *   y  16..155  the view: the plant (HOME) or the screen's own picture, popups over it
 *   y 158..197  the keys: the upper row (11 keys, 15 px) over the lower row (16 keys, 24 px: the note over the
 *               scale degree), as on the unit
 *   y 203..239  the four knobs: name, value, a bar (a gap above them and between them)
 */

#define Y_TOP 0
#define Y_VIEW 16
#define H_VIEW 140
#define Y_KEYS 158
#define Y_KNOBS 203

typedef struct { char name[12]; char val[14]; int16_t bar; uint8_t dis, sel; } cf_knob_t;   /* bar 0..255, -1 none */
typedef struct { char top[8]; char bot[8]; uint8_t style, btn, icon; } cf_keycap_t;   /* btn: a chord button's cap;
                                                                                   * icon: a drum's picture (1 + lane) */
enum { KC_ROOT, KC_BTN, KC_ON, KC_DOWN, KC_OFF, KC_SOUNDING, KC_SCALE };

static void ui_knob_info(int k, cf_knob_t *o);           /* cf_ui.c */
static void ui_keycap(int key, cf_keycap_t *o);           /* cf_ui.c */

/* ---------------------------------------------------------------- top bar --- */
static uint32_t cf_batt(void)                    /* 4 charging (USB), else 0..3 (main.c batt_raw) */
{
    if (!song.batt_raw)
        return 4u;
    return song.batt_raw >= 591 ? 3u : song.batt_raw >= 561 ? 2u : song.batt_raw >= 531 ? 1u : 0u;
}

/* 18 x 10 and a 2 x 4 cap: three 4 x 6 cells with a 1 px gap all round (symmetric on both sides) */
static void draw_battery(int x, int y)
{
    uint32_t b = cf_batt(), i, n;
    uint8_t c = b == 0u ? FL_C(FL_R_ROSE, 1) : b == 4u ? FL_C(FL_R_LIME, 1) : FL_INK2;
    fb_rframe(x, y, 18, 10, c);
    fb_rect(x + 18, y + 3, 2, 4, c);
    n = b == 4u ? (cu.now / 450u) % 4u : b;      /* charging: the cells fill one by one */
    if (b == 0u)
        n = (cu.now / 500u) & 1u;                /* empty: one cell blinks */
    for (i = 0; i < n; i++)
        fb_rect(x + 2 + (int)i * 5, y + 2, 4, 6, c);
}

/* a padlock, 8 x 10, as tall as the battery: the Lock algorithms, after the layout's name in the top bar (the owner,
 * 2026-10-15: "Top" and a lock, not "Top Lock") */
static void draw_lock(int x, int y, uint8_t c)
{
    fb_hline(x + 2, y, 4, c);                     /* the shackle */
    fb_rect(x + 1, y + 1, 1, 3, c);
    fb_rect(x + 6, y + 1, 1, 3, c);
    fb_rect(x, y + 4, 8, 6, c);                   /* the body, a keyhole in it */
    fb_rect(x + 3, y + 6, 2, 2, FL_BG);
}

static void draw_topbar(const char *left, const char *mid)
{
    fb_rect(0, Y_TOP, FB_W, 16, FL_BG);
    fb_text(&CF_FONT_UI, 4, Y_TOP + 1, left, FL_INK, 1);
    if (mid)
        fb_text_r(&CF_FONT_UI, 206, Y_TOP + 1, mid, FL_INK3, 1);
    draw_battery(216, Y_TOP + 3);
    fb_hline(0, Y_TOP + 15, FB_W, FL_BG1);
}

/* ---------------------------------------------------------------- panels --- */
/* the lower half takes the scene's tint (dusk violet by the plant, deep water by the coral): what = 0 the floor under
 * the keys and knobs, 1 a keycap or a knob cell, 2 a raised one (a chord button, a knob just turned, the keys of the
 * sounding root) */
static uint8_t cf_panel(int what)
{
    return (uint8_t)((flo.species == FL_SP_CORAL ? FL_S0 : FL_L0) + what);
}

/* ------------------------------------------------------------------ keys --- */
/* where key k's cap sits: lower keys on a 15 px grid, upper keys over the gaps between them */
static void key_box(int key, int *x, int *y, int *w, int *h)
{
    int k, lower = 0;
    for (k = 0; k < key; k++)
        lower += !cf_key_is_upper(k);
    if (cf_key_is_upper(key)) {
        *x = lower * 15 - 7;
        *y = Y_KEYS;
        *w = 14;
        *h = 15;
    } else {
        *x = lower * 15;
        *y = Y_KEYS + 16;
        *w = 14;
        *h = 24;
    }
}

/* a chord button's name: its letters in the UI face, its added degree as a small digit at their top right (M7 as M
 * with a small 7), so a two-part name fits the 14 px cap */
static void draw_button_name(int x, int y, int w, int h, const char *name, uint8_t ink)
{
    char l[8], dg[4], b[8];
    int i, nl = 0, nd = 0, wl, cx;
    for (i = 0; name[i] && nl < 7; i++) {
        uint8_t ch = (uint8_t)name[i];
        if (ch >= 0x10u && ch <= 0x19u)          /* (the micro face's raised digits) */
            ch = (uint8_t)('0' + ch - 0x10u);
        if (ch >= '0' && ch <= '9') {
            if (nd < 3)
                dg[nd++] = (char)ch;
        } else {
            l[nl++] = (char)ch;
        }
    }
    if (!nl) {                                   /* a degree alone ("7", "9": an added tone): big */
        for (i = 0; i < nd; i++)
            l[nl++] = dg[i];
        nd = 0;
    }
    l[nl] = 0;
    dg[nd] = 0;
    fb_signs(l, b, sizeof b);
    wl = fb_text_w(&CF_FONT_UI, b, 1);
    cx = x + (w - wl - (nd ? fb_text_w(&CF_FONT_MICRO, dg, 1) : 0)) / 2;
    fb_text(&CF_FONT_UI, cx, y + (h - 8) / 2 - 3, b, ink, 1);
    if (nd)
        fb_text(&CF_FONT_MICRO, cx + wl, y + (h - 8) / 2, dg, ink, 1);
}

/* a drum's picture on its key (the sequencer's DRUMS) and by its row on the rhythm machine: 7 x 7, centred on cx, cy.
 * pic: the lane, or SQ_PIC_HAND + 0..3 for the hand drums' kit's congas and clave on lanes 5..8 (sq_lane_pic) */
#define SQ_PIC_HAND 11u
static void draw_drum_icon(int cx, int cy, uint32_t pic, uint8_t c)
{
    static const char *const IC[15][7] = {
        {"..###..", ".#...#.", "#..#..#", "#.###.#", "#..#..#", ".#...#.", "..###.."},   /* kick: the skin, the beater */
        {".#####.", "#.....#", "#######", "#.#.#.#", "#.#.#.#", "#######", "......."},   /* snare: the shell, its wires */
        {"#..#..#", ".#.#.#.", "..###..", "###.###", "..###..", ".#.#.#.", "#..#..#"},   /* clap: a burst */
        {".......", "..###..", "#######", "#######", "...#...", "...#...", "..###.."},   /* hat: two cymbals shut */
        {"..###..", "#######", ".......", "#######", "...#...", "...#...", "..###.."},   /* open hat: apart */
        {".......", ".#####.", "#.....#", "#######", "#.....#", "#######", "..#.#.."},   /* low tom: the big one */
        {".......", ".......", ".#####.", ".#...#.", ".#####.", ".#####.", "..#.#.."},   /* mid tom */
        {".......", ".......", ".......", "..###..", "..#.#..", "..###..", "..#.#.."},   /* high tom: the small one */
        {"#......", ".#.....", "..#....", "#######", "#..#..#", "#######", "......."},   /* rim: a stick on the edge */
        {"...#...", "..###..", "..###..", ".#####.", ".#####.", "#######", "...#..."},   /* bell */
        {"##.....", "..###..", ".....##", "...#...", "...#...", "...#...", "..###.."},   /* crash: a tilted cymbal */
        /* (the hand kit, the designer's for rc6: a conga a tall barrel with no legs, bigger as it goes lower, so it
         * can't pass for a tom; the clave two sticks) */
        {".#####.", ".#...#.", "#.....#", "#.....#", ".#...#.", ".#...#.", "..###.."},   /* conga low */
        {".......", "..###..", ".#...#.", ".#...#.", ".#...#.", "..#.#..", "..###.."},   /* conga mid */
        {".......", ".......", "..###..", "..#.#..", "..#.#..", "..#.#..", "..###.."},   /* conga high */
        {".....##", "....##.", "...##..", "..##...", ".......", "#######", "#######"},   /* clave */
    };
    int i, j;
    for (j = 0; j < 7; j++)
        for (i = 0; i < 7; i++)
            if (IC[pic % 15u][j][i] == '#')
                fb_pset(cx - 3 + i, cy - 3 + j, c);
}

/* a keycap: a chord button (upper row) shows its name; a root key (lower row) its note over the scale degree, both
 * in the UI face (the UI face's caps are 8 rows, 3 rows under the top of its cell). A name the UI face cannot fit
 * (OFF) is drawn in the micro face. */
static void draw_keycap(int key)
{
    cf_keycap_t c;
    int x, y, w, h;
    uint8_t fill, ink, ink2;
    char b[8];
    key_box(key, &x, &y, &w, &h);
    c.top[0] = c.bot[0] = 0;
    c.style = KC_ROOT;
    c.btn = 0;
    c.icon = 0;
    ui_keycap(key, &c);
    switch (c.style) {
    case KC_ON: fill = C_ACC(1); ink = FL_BG; ink2 = FL_BG; break;
    case KC_DOWN: fill = FL_INK; ink = FL_BG; ink2 = FL_BG; break;
    case KC_SOUNDING: fill = cf_panel(2); ink = C_ACC(0); ink2 = C_ACC(1); break;
    case KC_BTN: fill = cf_panel(2); ink = FL_INK; ink2 = FL_INK2; break;
    case KC_OFF: fill = cf_panel(1); ink = FL_INK3; ink2 = FL_INK3; break;
    case KC_SCALE: fill = cf_panel(1); ink = C_SEC(1); ink2 = FL_INK; break;   /* the tonic: its letter coloured */
    default: fill = cf_panel(1); ink = FL_INK2; ink2 = FL_INK3; break;
    }
    fb_rbox(x, y, w, h, 1, fill);
    if (c.icon) {
        draw_drum_icon(x + w / 2, y + h / 2, c.icon - 1u, ink);
        return;
    }
    if (!c.top[0])
        return;
    fb_signs(c.top, b, sizeof b);
    if (fb_text_w(&CF_FONT_UI, b, 1) > w && (c.top[1] < 0x10 || c.top[1] > 0x19) && (c.top[1] < '0' || c.top[1] > '9')) {
        fb_text_c(&CF_FONT_MICRO, x + w / 2, y + (h - 5) / 2, c.top, ink, 1);   /* (OFF) */
    } else if (c.btn || cf_key_is_upper(key)) {  /* (the Side algorithms have chord buttons on the lower row too) */
        draw_button_name(x, y, w, h, c.top, ink);
    } else if (c.bot[0]) {
        char d[8];
        fb_signs(c.bot, d, sizeof d);
        fb_text_c(&CF_FONT_UI, x + w / 2, y, b, ink, 1);
        fb_text_c(&CF_FONT_UI, x + w / 2, y + 10, d, ink2, 1);
    } else {
        fb_text_c(&CF_FONT_UI, x + w / 2, y + (h - 8) / 2 - 3, b, ink, 1);
    }
}

static void draw_keys(void)
{
    int k;
    fb_rect(0, Y_KEYS, FB_W, Y_KNOBS - Y_KEYS, cf_panel(0));
    for (k = 0; k < CF_NKEYS; k++)
        draw_keycap(k);
}

/* ----------------------------------------------------------------- knobs --- */
static void draw_knobs(void)
{
    int k;
    fb_rect(0, Y_KNOBS, FB_W, FB_H - Y_KNOBS, cf_panel(0));
    for (k = 0; k < 4; k++) {
        cf_knob_t o;
        int x = k * 60, lit;
        o.name[0] = o.val[0] = 0;
        o.bar = -1;
        o.dis = 0;
        o.sel = 0;
        ui_knob_info(k, &o);
        lit = (int32_t)(cu.now - cu.knob_ms[k]) < 900 && cu.knob_ms[k];
        fb_rbox(x + 2, Y_KNOBS, 56, 37, 2, cf_panel(lit ? 2 : 1));
        if (!o.name[0])
            continue;
        fb_text_c(&CF_FONT_UI, x + 30, Y_KNOBS + 2, o.name, o.dis ? FL_INK3 : (lit ? C_ACC(0) : FL_INK2), 1);
        {
            /* a value of 8 letters or more ("WIDE STRINGS", "DEEP SUB", "16 steps") fills its cell edge to edge or
             * runs into the next one (the owner, 2026-10-19): two lines, broken at a space or after a hyphen (every
             * factory sound is two short words); with no break, or over a bar, its first 8 letters */
            char a[14], c[14];
            int i, cut = 0, w = fb_text_w(&CF_FONT_UI, o.val, 1);
            uint8_t ink = o.dis ? FL_INK3 : FL_INK;
            for (i = 1; i <= 8 && o.val[i]; i++)
                if (o.val[i] == ' ' || o.val[i - 1] == '-')
                    cut = i;
            if (w > 7 * 7 && cut && o.bar < 0) {
                const char *b = o.val + cut;
                str_cpy(a, o.val, (uint32_t)cut + 1u);
                while (*b == ' ')
                    b++;
                str_cpy(c, b, 9);
                fb_text_c(&CF_FONT_UI, x + 30, Y_KNOBS + 12, a, ink, 1);
                fb_text_c(&CF_FONT_UI, x + 30, Y_KNOBS + 22, c, ink, 1);
            } else {
                str_cpy(a, o.val, 9);
                fb_text_c(&CF_FONT_UI, x + 30, Y_KNOBS + 15, a, ink, 1);
            }
        }
        if (o.bar >= 0) {
            int bw = 42 * o.bar / 255;
            fb_rect(x + 9, Y_KNOBS + 31, 42, 2, FL_BG3);
            fb_rect(x + 9, Y_KNOBS + 31, bw, 2, o.dis ? FL_INK3 : C_ACC(1));
        }
    }
}

/* ------------------------------------------------------------------ view --- */
/* The oscilloscope, in place of the flower: the sound's last samples (cf_fxq.c scope_pre: the mix before MASTER, so it
 * shows with the volume at 0; the left channel at half the sample rate, 512 of them, some 23 ms). It shows the lower
 * octaves only, and one cycle of them: the samples go through three one-pole low-pass filters (about 100 Hz), the
 * wave is cut between two rising zero crossings (so it holds still) and spread over SCP_PTS points. A few of the
 * past waves stand behind the live one, each further up, narrower, lower and darker, in perspective, each one hiding
 * what is behind it: a surface of waves going away. In greys, dark on the left and light on the right. */
#define SCP_PTS 64                               /* points in a wave */
#define SCP_ROWS 6                               /* the live wave and the past ones behind it */
#define SCP_PAST (SCP_ROWS - 1)
#define SCP_PUSH_MS 90                           /* a past wave is kept this often */
#define SCP_SHIFT 4                              /* each pole's step: 1/16 (about 220 Hz alone, 100 Hz in three) */
static int8_t scp_past[SCP_PAST][SCP_PTS];       /* the past waves, in a ring */
static uint8_t scp_head;                         /* (the oldest one's place, the next to be written) */
static uint32_t scp_last;                        /* when a wave was last kept */
#define SCP_X(k) ((int32_t)scope_pre[(w + (uint32_t)(k)) & (SCOPE_PRE_N - 1u)] * 256)
#define SCP_LP(x) (s1 += ((x) - s1) >> SCP_SHIFT, s2 += (s1 - s2) >> SCP_SHIFT, s3 += (s2 - s3) >> SCP_SHIFT)
static void scp_wave(int8_t *out)                /* the live wave: one cycle of the low-passed sound, -127..127 */
{
    uint32_t w = scope_pre_w - SCOPE_PRE_N;      /* (the oldest sample) */
    int32_t s1 = 0, s2 = 0, s3 = 0, pk = 0, ref, thr, a;
    int i, j, c1 = -1, c2 = -1, armed = 0, next;
    for (i = 0; i < (int)SCOPE_PRE_N; i++) {     /* the peak (the first 64 samples are the filters settling) */
        int32_t x = SCP_X(i);
        SCP_LP(x);
        a = s3 < 0 ? -s3 : s3;
        if (i >= 64 && a > pk)
            pk = a;
    }
    ref = pk > 16 * 256 ? pk : 16 * 256;         /* (a quiet sound stays small) */
    thr = pk >> 2;
    s1 = s2 = s3 = 0;
    if (pk > 4 * 256)                            /* the first two rising zero crossings, after a dip below -peak/4 */
        for (i = 0; i < (int)SCOPE_PRE_N; i++) {
            int32_t x = SCP_X(i);
            SCP_LP(x);
            if (i < 64)
                continue;
            if (s3 < -thr)
                armed = 1;
            else if (armed && s3 >= 0) {
                if (c1 < 0) {
                    c1 = i;
                    armed = 0;
                } else {
                    c2 = i;
                    break;
                }
            }
        }
    if (c2 < 0) {                                /* (no whole cycle in the window: all of it) */
        c1 = 64;
        c2 = (int)SCOPE_PRE_N - 1;
    }
    for (j = 0; j < SCP_PTS; j++)
        out[j] = 0;
    s1 = s2 = s3 = 0;
    j = 0;
    next = c1;
    for (i = 0; i < (int)SCOPE_PRE_N && j < SCP_PTS; i++) {
        int32_t x = SCP_X(i), v;
        SCP_LP(x);
        while (j < SCP_PTS && i == next) {
            v = s3 * 127 / ref;
            out[j] = (int8_t)(v < -127 ? -127 : v > 127 ? 127 : v);
            j++;
            next = c1 + (j * (c2 - c1)) / SCP_PTS;
        }
    }
}
static void draw_scope(int y0)
{
    static const uint16_t SC[SCP_ROWS] = {256, 197, 160, 135, 116, 102};   /* 1 / (1 + 0.3 k) in 1/256: the depth */
    int8_t live[SCP_PTS];
    const int yh = y0 + 4, yf = y0 + H_VIEW - 32, a0 = 17;   /* the horizon, the front wave's middle, its height */
    int k, x, base[SCP_ROWS], amp[SCP_ROWS];
    for (k = 0; k < SCP_ROWS; k++) {
        base[k] = yh + (yf - yh) * SC[k] / 256;
        amp[k] = a0 * SC[k] / 256;
    }
    scp_wave(live);
    if (cu.now - scp_last >= SCP_PUSH_MS) {      /* keep this wave among the past ones (the oldest goes) */
        for (x = 0; x < SCP_PTS; x++)
            scp_past[scp_head][x] = live[x];
        scp_head = (uint8_t)((scp_head + 1u) % SCP_PAST);
        scp_last = cu.now;
    }
    fb_rect(0, y0, FB_W, H_VIEW, FL_BG);         /* (black) */
    for (k = SCP_ROWS - 1; k >= 0; k--) {        /* the furthest first */
        const int8_t *p = k ? scp_past[(scp_head + SCP_PAST - (unsigned)k) % SCP_PAST] : live;
        int w = 224 * SC[k] / 256, x0 = (FB_W - w) / 2, py = 0;
        int fill_to = k ? base[k - 1] + amp[k - 1] + 1 : y0 + H_VIEW;     /* (a wave hides what is behind it, down to here) */
        int st = k ? 2 : 1;                      /* (the waves behind: every second column, they are smooth) */
        for (x = 0; x < w; x += st) {
            int pos = x * (SCP_PTS - 1) * 256 / (w - 1), i = pos >> 8, f = pos & 255, v, y, lvl;
            v = (p[i] * (256 - f) + p[i + (i < SCP_PTS - 1)] * f) >> 8;
            y = base[k] - ((v * amp[k]) >> 7);
            lvl = 1 + ((x * 6 / (w - 1)) * (8 - k) + 4) / 8;              /* dark to light, darker the further */
            if (y + 1 < fill_to)
                fb_rect(x ? x0 + x - st + 1 : x0, y + 1, x ? st : 1, fill_to - y - 1, FL_BG);
            if (x) {
                fb_line(x0 + x - st, py, x0 + x, y, C_GRAY(lvl));
                if (!k)
                    fb_line(x0 + x - 1, py + 1, x0 + x, y + 1, C_GRAY(lvl));   /* (the live one is two pixels thick) */
            }
            py = y;
        }
    }
}
static void draw_plant(int y0)
{
    draw_scope(y0);
}

/* the chord's name, big, over the plant (sharp and flat as signs) */
/* HOME's chord name, its capitals' tops on the line `cap` (the key's in the corner): the root big, what follows it
 * (quality, extensions, bass) small at the top, as a chord symbol is written, then the scale degree; single notes
 * (Off) all big. (The UI face's capitals begin 3 rows under its cell, 6 at 2x.) */
static void draw_chord_name(int x, int cap, const char *name, const char *small, int single)
{
    char b[20], r[4];
    int n = single ? (int)str_len(name) : 1 + (name[0] && (name[1] == '#' || name[1] == 'b'));
    str_cpy(r, name, (uint32_t)(n < 3 ? n : 3) + 1u);
    fb_signs(single ? name : r, b, sizeof b);
    x += fb_text_halo(&CF_FONT_UI, x, cap - 6, b, FL_INK, FL_BG, 2);
    if (!single && name[n]) {
        fb_signs(name + n, b, sizeof b);
        x += 1 + fb_text_halo(&CF_FONT_UI, x + 1, cap - 3, b, FL_INK, FL_BG, 1);
    }
    if (small && small[0]) {
        fb_signs(small, b, sizeof b);
        fb_text_halo(&CF_FONT_UI, x + 6, cap - 3, b, FL_INK2, FL_BG, 1);
    }
}

/* the hints: the controls a screen gives another role, as JIANT shows them, each control's name on a light chip and
 * what it does after it. One place on every screen: the top bar, right of the screen's name, before the battery (the
 * owner's choice). A screen names them while it draws (draw_hints: h is name, action, name, action, .. n pairs), the
 * frame puts them up after (draw_top_hints); pairs that would not fit are left out from the last. */
static const char *const *cu_hints;
static int cu_nhints;
static void draw_hints(const char *const *h, int n)
{
    cu_hints = h;
    cu_nhints = n;
}
static int hint_w(const char *const *h, int n)
{
    int i, w = 0;
    for (i = 0; i < n; i++)
        w += (i ? 6 : 0) + fb_text_w(&CF_FONT_UI, h[2 * i], 1) + 6 + 3 + fb_text_w(&CF_FONT_UI, h[2 * i + 1], 1);
    return w;
}
/* a control's name as a chip, the one look a button or an encoder has wherever the screen names it (the top bar's
 * hints, the pictures' captions); y: the text's line. Returns its width */
static int draw_chip(int x, int y, const char *name)
{
    int w = fb_text_w(&CF_FONT_UI, name, 1) + 6;
    fb_rbox(x, y + 1, w, 11, 2, FL_INK2);
    fb_text(&CF_FONT_UI, x + 3, y, name, FL_BG, 1);
    return w;
}
/* a caption whose [NAMES] are controls, drawn as chips ("hold [SAVE] to keep it": a space next to a chip becomes a
 * 4-pixel gap); returns the width. draw 0: the width only */
static int chip_text(int x, int y, const char *s, uint8_t c, int draw)
{
    char b[32];
    int x0 = x;
    while (*s) {
        uint32_t n = 0;
        if (*s == '[') {
            for (s++; *s && *s != ']' && n < sizeof b - 1u; s++)
                b[n++] = *s;
            b[n] = 0;
            if (*s == ']')
                s++;
            x += draw ? draw_chip(x, y, b) : fb_text_w(&CF_FONT_UI, b, 1) + 6;
            if (*s == ' ' || *s == ':' || *s == ',')
                x += *s == ' ' ? (s++, 4) : 1;
            continue;
        }
        while (*s && *s != '[' && n < sizeof b - 1u)
            b[n++] = *s++;
        if (*s == '[' && n && b[n - 1u] == ' ')
            n--;                                 /* (the space before a chip: a gap instead) */
        b[n] = 0;
        x += draw ? fb_text_halo(&CF_FONT_UI, x, y, b, c, FL_BG, 1) : fb_text_w(&CF_FONT_UI, b, 1);
        if (*s == '[')
            x += 4;
    }
    return x - x0;
}
static int draw_chip_text(int x, int y, const char *s, uint8_t c) { return chip_text(x, y, s, c, 1); }
/* .. centred on the screen (a caption under a screen's picture: the owner, 2026-10-19, "по центру, не прибивать к
 * краю") */
static void draw_chip_text_c(int y, const char *s, uint8_t c) { chip_text((FB_W - chip_text(0, 0, s, c, 0)) / 2, y, s, c, 1); }
static void draw_top_hints(int left)            /* left: where the screen's name ends */
{
    int n = cu_nhints, x, i;
    if (!cu_hints)
        return;
    while (n > 0 && hint_w(cu_hints, n) > 212 - left - 8)
        n--;
    x = 212 - hint_w(cu_hints, n);
    for (i = 0; i < n; i++) {
        x += draw_chip(x, Y_TOP + 1, cu_hints[2 * i]) + 3;
        x += fb_text(&CF_FONT_UI, x, Y_TOP + 1, cu_hints[2 * i + 1], FL_INK2, 1) + 6;
    }
}

/* a box for popups: a dark panel with an accent edge */
static void draw_panel(int x, int y, int w, int h)
{
    fb_rbox(x, y, w, h, 2, FL_BG1);
    fb_rframe(x, y, w, h, C_ACC(2));
}
