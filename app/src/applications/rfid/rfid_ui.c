/*
 * This file is part of ZSWatch project <https://github.com/zswatch/>.
 * Copyright (c) 2025 ZSWatch Project.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, version 3.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <http://www.gnu.org/licenses/>.
 */

/*
 * ┌─────────────────────────────────────────────────────────────────────┐
 * │  240 × 240 CIRCULAR DISPLAY  –  three swipeable KPI tabs           │
 * │                                                                     │
 * │  ◄ swipe ► between:                                                 │
 * │                                                                     │
 * │  TAB 0 – ATTENDANCE                                                 │
 * │  ┌───────────────────────────────┐  h = 208 (screen − 32 tab bar)  │
 * │  │  [id-badge icon]  y=20        │                                  │
 * │  │  ALI HASSAN       y=52        │  montserrat_20, white            │
 * │  │  Stitching        y=78        │  montserrat_10, dim              │
 * │  │  W-0042           y=94        │  montserrat_12, white            │
 * │  │  ─────────────────  y=116     │                                  │
 * │  │  STATION  LOGGED  y=124       │  montserrat_10, dim              │
 * │  │  M-07     08:30   y=139       │  montserrat_16, white            │
 * │  │  ─────────────────  y=163     │                                  │
 * │  │  STAY DURATION    y=172       │  montserrat_10, dim              │
 * │  │  142 MIN          y=185       │  montserrat_20, white            │
 * │  └───────────────────────────────┘                                  │
 * │                                                                     │
 * │  TAB 1 – PRODUCTION  (default view)                                 │
 * │  ┌───────────────────────────────┐                                  │
 * │  │  FACTORY_OS (wifi)  y=10      │  inside arc ring top             │
 * │  │  ╭──── arc 186 ────╮          │  white on dark-grey ring         │
 * │  │  │  STITCHES       │  -28     │  montserrat_10, dim              │
 * │  │  │     1,450       │   -2     │  montserrat_28, white            │
 * │  │  │  TARGET: 1,600  │  +34     │  montserrat_12, dim              │
 * │  │  ╰─────────────────╯          │                                  │
 * │  │  ● QUALITY  98.2%   bottom    │  montserrat_10, dim              │
 * │  └───────────────────────────────┘                                  │
 * │                                                                     │
 * │  TAB 2 – QUALITY                                                    │
 * │  ┌───────────────────────────────┐                                  │
 * │  │  FACTORY_OS (wifi)  y=10      │                                  │
 * │  │  ╭──── arc 150 ────╮          │                                  │
 * │  │  │    QUALITY      │  -18     │  montserrat_10, dim              │
 * │  │  │     98.2%       │   +6     │  montserrat_28, white            │
 * │  │  ╰─────────────────╯          │                                  │
 * │  │  ─────────────────  y=162     │                                  │
 * │  │  DEFECTS    EFF.   y=170      │  montserrat_10, dim              │
 * │  │  3          91%    y=186      │  montserrat_18, white            │
 * │  └───────────────────────────────┘                                  │
 * │                                                                     │
 * │  ● ○ ○  ← dot indicator (y=228)                                      │
 * └─────────────────────────────────────────────────────────────────────┘
 *
 *  Arc geometry: rotation=135°, bg_angles=0..270° (270° span, gap at
 *  bottom), white indicator on dark-grey background ring, rounded caps,
 *  no knob.  Start from 7-o'clock, clockwise to 5-o'clock.
 *
 *  Navigation: lv_tileview (CONFIG_LV_USE_TILEVIEW=y), 3 horizontal tiles.
 *  Dot indicator updated on LV_EVENT_VALUE_CHANGED.
 */

#include <stdio.h>
#include <stdlib.h>
#include <lvgl.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include "managers/zsw_app_manager.h"
#include "ui/utils/zsw_ui_utils.h"
#include "images/icons/fa_symbols.h"

LOG_MODULE_REGISTER(rfid_ui, LOG_LEVEL_DBG);
ZSW_LV_IMG_DECLARE(close_icon);
LV_FONT_DECLARE(fa_icons_24);

/* ── Layout ───────────────────────────────────────────────────────────── */
#define SCR_W           240
#define SCR_H           240
#define DOT_AREA_H      20          /* dot indicator strip at bottom      */

/* Production arc: 186 × 186, centred horizontally, top at y = 4        */
#define PROD_ARC_SIZE   160
#define PROD_ARC_Y      50
#define PROD_ARC_STROKE 14

/* Quality arc: 150 × 150, centred horizontally, top at y = 6           */
#define QUAL_ARC_SIZE   150
#define QUAL_ARC_Y      40
#define QUAL_ARC_STROKE 12

/* Quality bottom cards                                                   */
#define QUAL_CARD_Y     (QUAL_ARC_Y + QUAL_ARC_SIZE + 14)  /* = 170      */

/* Number of tiles */
#define NUM_TILES       3

/* ── Colour palette (white-on-black, factory aesthetic) ──────────────── */
#define CLR_BG          0x000000
#define CLR_ARC_BG      0x1E1E1E
#define CLR_BORDER      0x2A2A2A
#define CLR_WHITE       0xFFFFFF
#define CLR_DIM         0x888888
#define CLR_DIMMER      0x444444
#define CLR_YELLOW      0xFFC107
#define CLR_GREEN       0x81C784

/* ── State ────────────────────────────────────────────────────────────── */
static lv_obj_t *rfid_root          = NULL;
static lv_obj_t *dot_ind[NUM_TILES] = {NULL, NULL, NULL};

/* Tile 0 – Attendance */
static lv_obj_t *lbl_att_name      = NULL;
static lv_obj_t *lbl_att_role      = NULL;
static lv_obj_t *lbl_att_id        = NULL;
static lv_obj_t *lbl_att_station   = NULL;
static lv_obj_t *lbl_att_login     = NULL;
static lv_obj_t *lbl_att_stay      = NULL;

/* Tab 1 – Production */
static lv_obj_t *arc_prod          = NULL;
static lv_obj_t *lbl_prod_count    = NULL;
static lv_obj_t *lbl_prod_target   = NULL;
static lv_obj_t *lbl_prod_quality  = NULL;
static int       prod_target_val   = 1600;

/* Tab 2 – Quality */
static lv_obj_t *arc_qual          = NULL;
static lv_obj_t *lbl_qual_pct      = NULL;
static lv_obj_t *lbl_qual_defects  = NULL;
static lv_obj_t *lbl_qual_eff      = NULL;

static void (*rfid_close_cb)(void) = NULL;

/* ── Private helpers ──────────────────────────────────────────────────── */

/*
 * make_arc – create a non-interactive progress arc.
 *
 * Places a 270° arc (gap at bottom, clockwise from 7-o'clock) inside
 * @parent.  Returns the arc object; caller attaches labels via
 * lv_obj_align_to(label, arc, LV_ALIGN_CENTER, 0, offset).
 */
static lv_obj_t *make_arc(lv_obj_t *parent, int size, int y_top,
                           int stroke, int range_max)
{
    lv_obj_t *arc = lv_arc_create(parent);
    lv_obj_set_size(arc, size, size);
    lv_obj_align(arc, LV_ALIGN_TOP_MID, 0, y_top);

    lv_arc_set_rotation(arc, 135);
    lv_arc_set_bg_angles(arc, 0, 270);
    lv_arc_set_range(arc, 0, range_max);
    lv_arc_set_value(arc, 0);

    /* Background ring */
    lv_obj_set_style_arc_color(arc, lv_color_hex(CLR_ARC_BG), LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, stroke, LV_PART_MAIN);
    lv_obj_set_style_arc_rounded(arc, true, LV_PART_MAIN);

    /* Filled indicator */
    lv_obj_set_style_arc_color(arc, lv_color_hex(CLR_WHITE), LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(arc, stroke, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(arc, true, LV_PART_INDICATOR);

    /* Hide the knob entirely */
    lv_obj_set_style_bg_opa(arc, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_set_style_border_opa(arc, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_set_style_outline_opa(arc, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_set_style_pad_all(arc, 0, LV_PART_KNOB);

    lv_obj_clear_flag(arc, LV_OBJ_FLAG_CLICKABLE);
    return arc;
}

/*
 * make_sep – 1-px horizontal rule.
 */
static void make_sep(lv_obj_t *parent, int y)
{
    lv_obj_t *s = lv_obj_create(parent);
    lv_obj_set_size(s, 180, 1);
    lv_obj_align(s, LV_ALIGN_TOP_MID, 0, y);
    lv_obj_set_style_bg_color(s, lv_color_hex(CLR_BORDER), 0);
    lv_obj_set_style_border_width(s, 0, 0);
    lv_obj_set_style_pad_all(s, 0, 0);
    lv_obj_set_style_radius(s, 0, 0);
}

/*
 * tab_base_style – apply uniform dark background to a tab content object.
 */
static void tab_base_style(lv_obj_t *tab)
{
    lv_obj_set_style_bg_color(tab, lv_color_hex(CLR_BG), 0);
    lv_obj_set_style_bg_opa(tab, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(tab, 0, 0);
    lv_obj_set_style_border_width(tab, 0, 0);
    lv_obj_set_scrollbar_mode(tab, LV_SCROLLBAR_MODE_OFF);
}

/* ── Tab builders ─────────────────────────────────────────────────────── */

static void build_tab_attendance(lv_obj_t *tab)
{
    /* ID-badge icon */
    lv_obj_t *icon = lv_label_create(tab);
    lv_label_set_text(icon, FA_SYMBOL_ID_BADGE);
    lv_obj_set_style_text_font(icon, &fa_icons_24, 0);
    lv_obj_set_style_text_color(icon, lv_color_hex(CLR_WHITE), 0);
    lv_obj_align(icon, LV_ALIGN_TOP_MID, 0, 20);

    /* Operator name */
    lbl_att_name = lv_label_create(tab);
    lv_label_set_text(lbl_att_name, "--");
    lv_obj_set_style_text_font(lbl_att_name, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(lbl_att_name, lv_color_hex(CLR_WHITE), 0);
    lv_obj_set_width(lbl_att_name, 200);
    lv_label_set_long_mode(lbl_att_name, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_align(lbl_att_name, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(lbl_att_name, LV_ALIGN_TOP_MID, 0, 52);

    /* Operation / role */
    lbl_att_role = lv_label_create(tab);
    lv_label_set_text(lbl_att_role, "--");
    lv_obj_set_style_text_font(lbl_att_role, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(lbl_att_role, lv_color_hex(CLR_DIM), 0);
    lv_obj_align(lbl_att_role, LV_ALIGN_TOP_MID, 0, 78);

    /* Watch / badge ID */
    lbl_att_id = lv_label_create(tab);
    lv_label_set_text(lbl_att_id, "--");
    lv_obj_set_style_text_font(lbl_att_id, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_att_id, lv_color_hex(CLR_WHITE), 0);
    lv_obj_align(lbl_att_id, LV_ALIGN_TOP_MID, 0, 94);

    make_sep(tab, 116);

    /* Station column */
    lv_obj_t *cap_stn = lv_label_create(tab);
    lv_label_set_text(cap_stn, "STATION");
    lv_obj_set_style_text_font(cap_stn, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(cap_stn, lv_color_hex(CLR_DIM), 0);
    lv_obj_set_pos(cap_stn, 40, 124);

    lbl_att_station = lv_label_create(tab);
    lv_label_set_text(lbl_att_station, "--");
    lv_obj_set_style_text_font(lbl_att_station, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(lbl_att_station, lv_color_hex(CLR_WHITE), 0);
    lv_obj_set_pos(lbl_att_station, 40, 139);

    /* Login time column */
    lv_obj_t *cap_log = lv_label_create(tab);
    lv_label_set_text(cap_log, "LOGGED IN");
    lv_obj_set_style_text_font(cap_log, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(cap_log, lv_color_hex(CLR_DIM), 0);
    lv_obj_set_pos(cap_log, 138, 124);

    lbl_att_login = lv_label_create(tab);
    lv_label_set_text(lbl_att_login, "--");
    lv_obj_set_style_text_font(lbl_att_login, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(lbl_att_login, lv_color_hex(CLR_WHITE), 0);
    lv_obj_set_pos(lbl_att_login, 138, 139);

    make_sep(tab, 163);

    /* Stay duration */
    lv_obj_t *cap_stay = lv_label_create(tab);
    lv_label_set_text(cap_stay, "STAY DURATION");
    lv_obj_set_style_text_font(cap_stay, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(cap_stay, lv_color_hex(CLR_DIM), 0);
    lv_obj_align(cap_stay, LV_ALIGN_TOP_MID, 0, 172);

    lbl_att_stay = lv_label_create(tab);
    lv_label_set_text(lbl_att_stay, "-- MIN");
    lv_obj_set_style_text_font(lbl_att_stay, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(lbl_att_stay, lv_color_hex(CLR_WHITE), 0);
    lv_obj_align(lbl_att_stay, LV_ALIGN_TOP_MID, 0, 185);
}

static void build_tab_production(lv_obj_t *tab)
{
    /* Arrow-Trend-Up icon */
    lv_obj_t *icon = lv_label_create(tab);
    lv_label_set_text(icon, FA_SYMBOL_PROGRESS);
    lv_obj_set_style_text_font(icon, &fa_icons_24, 0);
    lv_obj_set_style_text_color(icon, lv_color_hex(CLR_GREEN), 0);
    lv_obj_align(icon, LV_ALIGN_TOP_MID, 0, 20);

    /* Arc (full-screen ring) */
    arc_prod = make_arc(tab, PROD_ARC_SIZE, PROD_ARC_Y,
                        PROD_ARC_STROKE, prod_target_val);

    /* "FACTORY_OS" header – sits inside the arc ring near the top */
    // lv_obj_t *hdr = lv_label_create(tab);
    // lv_label_set_text(hdr, LV_SYMBOL_WIFI "  FACTORY_OS");
    // lv_obj_set_style_text_font(hdr, &lv_font_montserrat_10, 0);
    // lv_obj_set_style_text_color(hdr, lv_color_hex(CLR_DIM), 0);
    // lv_obj_align(hdr, LV_ALIGN_TOP_MID, 0, 10);

    /* "STITCHES" caption, aligned to arc centre */
    lv_obj_t *cap = lv_label_create(tab);
    lv_label_set_text(cap, "S T I T C H E S");
    lv_obj_set_style_text_font(cap, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(cap, lv_color_hex(CLR_DIM), 0);
    lv_obj_align_to(cap, arc_prod, LV_ALIGN_CENTER, 0, -32);

    /* Main metric – large stitch count */
    lbl_prod_count = lv_label_create(tab);
    lv_label_set_text(lbl_prod_count, "--");
    lv_obj_set_style_text_font(lbl_prod_count, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(lbl_prod_count, lv_color_hex(CLR_WHITE), 0);
    lv_obj_align_to(lbl_prod_count, arc_prod, LV_ALIGN_CENTER, 0, -2);

    /* Target */
    lbl_prod_target = lv_label_create(tab);
    lv_label_set_text(lbl_prod_target, "TARGET: --");
    lv_obj_set_style_text_font(lbl_prod_target, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_prod_target, lv_color_hex(CLR_DIM), 0);
    lv_obj_align_to(lbl_prod_target, arc_prod, LV_ALIGN_CENTER, 0, 34);

    /* Quality mini-pill at very bottom of content area */
    // lbl_prod_quality = lv_label_create(tab);
    // lv_label_set_text(lbl_prod_quality, LV_SYMBOL_OK "  QUALITY  --");
    // lv_obj_set_style_text_font(lbl_prod_quality, &lv_font_montserrat_10, 0);
    // lv_obj_set_style_text_color(lbl_prod_quality, lv_color_hex(CLR_DIM), 0);
    // lv_obj_align(lbl_prod_quality, LV_ALIGN_BOTTOM_MID, 0, -4);
}

static void build_tab_quality(lv_obj_t *tab)
{
    /* Traffic-Light icon */
    lv_obj_t *icon = lv_label_create(tab);
    lv_label_set_text(icon, FA_SYMBOL_TRAFFIC_LIGHT);
    lv_obj_set_style_text_font(icon, &fa_icons_24, 0);
    lv_obj_set_style_text_color(icon, lv_color_hex(CLR_YELLOW), 0);
    lv_obj_align(icon, LV_ALIGN_TOP_MID, 0, 20);

    /* Arc */
    arc_qual = make_arc(tab, QUAL_ARC_SIZE, QUAL_ARC_Y,
                        QUAL_ARC_STROKE, 100);

    /* "FACTORY_OS" header */
    // lv_obj_t *hdr = lv_label_create(tab);
    // lv_label_set_text(hdr, LV_SYMBOL_WIFI "  FACTORY_OS");
    // lv_obj_set_style_text_font(hdr, &lv_font_montserrat_10, 0);
    // lv_obj_set_style_text_color(hdr, lv_color_hex(CLR_DIM), 0);
    // lv_obj_align(hdr, LV_ALIGN_TOP_MID, 0, 10);

    /* "QUALITY" caption */
    lv_obj_t *cap = lv_label_create(tab);
    lv_label_set_text(cap, "EFFICIENCY");
    lv_obj_set_style_text_font(cap, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(cap, lv_color_hex(CLR_DIM), 0);
    lv_obj_align_to(cap, arc_qual, LV_ALIGN_CENTER, 0, -20);

    /* Quality percentage – large */
    lbl_qual_pct = lv_label_create(tab);
    lv_label_set_text(lbl_qual_pct, "--%");
    lv_obj_set_style_text_font(lbl_qual_pct, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(lbl_qual_pct, lv_color_hex(CLR_WHITE), 0);
    lv_obj_align_to(lbl_qual_pct, arc_qual, LV_ALIGN_CENTER, 0, 6);

    make_sep(tab, QUAL_CARD_Y - 8);   /* separator just above cards */

    /* DEFECTS column (left) */
    lv_obj_t *cap_def = lv_label_create(tab);
    lv_label_set_text(cap_def, "DEFECTS");
    lv_obj_set_style_text_font(cap_def, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(cap_def, lv_color_hex(CLR_DIM), 0);
    lv_obj_set_pos(cap_def, 42, QUAL_CARD_Y);

    lbl_qual_defects = lv_label_create(tab);
    lv_label_set_text(lbl_qual_defects, "--");
    lv_obj_set_style_text_font(lbl_qual_defects, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(lbl_qual_defects, lv_color_hex(CLR_WHITE), 0);
    lv_obj_set_pos(lbl_qual_defects, 42, QUAL_CARD_Y + 16);

    /* EFFICIENCY column (right) */
    lv_obj_t *cap_eff = lv_label_create(tab);
    lv_label_set_text(cap_eff, "ROUNDS");
    lv_obj_set_style_text_font(cap_eff, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(cap_eff, lv_color_hex(CLR_DIM), 0);
    lv_obj_set_pos(cap_eff, 142, QUAL_CARD_Y);

    lbl_qual_eff = lv_label_create(tab);
    lv_label_set_text(lbl_qual_eff, "--%");
    lv_obj_set_style_text_font(lbl_qual_eff, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(lbl_qual_eff, lv_color_hex(CLR_WHITE), 0);
    lv_obj_set_pos(lbl_qual_eff, 142, QUAL_CARD_Y + 16);
}

/* ── Dot-indicator callback ───────────────────────────────────────────── */

static void on_tile_changed(lv_event_t *e)
{
    lv_obj_t *tv  = lv_event_get_target(e);
    lv_obj_t *act = lv_tileview_get_tile_act(tv);

    /* Find which column is active */
    int active_col = 0;
    for (int i = 0; i < lv_obj_get_child_count(tv); i++) {
        if (lv_obj_get_child(tv, i) == act) {
            active_col = i;
            break;
        }
    }

    for (int i = 0; i < NUM_TILES; i++) {
        if (!dot_ind[i]) {
            continue;
        }
        lv_obj_set_style_bg_color(dot_ind[i],
            lv_color_hex(i == active_col ? CLR_WHITE : CLR_DIMMER), 0);
    }
}

/* ── Public API ───────────────────────────────────────────────────────── */

void rfid_ui_show(lv_obj_t *root, void (*close_cb)(void))
{
    rfid_root     = root;
    rfid_close_cb = close_cb;

    /* Full-screen dark base */
    lv_obj_t *base = lv_obj_create(root);
    lv_obj_set_pos(base, 0, 0);
    lv_obj_set_size(base, SCR_W, SCR_H);
    lv_obj_set_style_bg_color(base, lv_color_hex(CLR_BG), 0);
    lv_obj_set_style_bg_opa(base, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(base, 0, 0);
    lv_obj_set_style_pad_all(base, 0, 0);
    lv_obj_set_scrollbar_mode(base, LV_SCROLLBAR_MODE_OFF);

    /* Tileview – fills the full 240×240; each tile is one screen wide   */
    lv_obj_t *tv = lv_tileview_create(base);
    lv_obj_set_size(tv, SCR_W, SCR_H);
    lv_obj_set_pos(tv, 0, 0);
    lv_obj_set_style_bg_color(tv, lv_color_hex(CLR_BG), 0);
    lv_obj_set_style_bg_opa(tv, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(tv, 0, 0);
    lv_obj_set_style_pad_all(tv, 0, 0);
    lv_obj_set_scrollbar_mode(tv, LV_SCROLLBAR_MODE_OFF);

    /* Three horizontal tiles: col 0 = Attendance, 1 = Production, 2 = Quality */
    lv_obj_t *tile0 = lv_tileview_add_tile(tv, 0, 0, LV_DIR_RIGHT);
    lv_obj_t *tile1 = lv_tileview_add_tile(tv, 1, 0, LV_DIR_HOR);
    lv_obj_t *tile2 = lv_tileview_add_tile(tv, 2, 0, LV_DIR_LEFT);

    tab_base_style(tile0);
    tab_base_style(tile1);
    tab_base_style(tile2);

    build_tab_attendance(tile0);
    build_tab_production(tile1);
    build_tab_quality(tile2);

    /* Dot indicator row – 3 small circles near the bottom of the screen */
    int dot_r    = 4;
    int dot_gap  = 10;
    int total_w  = NUM_TILES * (dot_r * 2) + (NUM_TILES - 1) * dot_gap;
    int dot_x0   = (SCR_W - total_w) / 2;
    int dot_y    = SCR_H - DOT_AREA_H / 2 - dot_r;

    for (int i = 0; i < NUM_TILES; i++) {
        lv_obj_t *d = lv_obj_create(base);
        lv_obj_set_size(d, dot_r * 2, dot_r * 2);
        lv_obj_set_pos(d, dot_x0 + i * (dot_r * 2 + dot_gap), dot_y);
        lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_border_width(d, 0, 0);
        lv_obj_set_style_bg_color(d,
            lv_color_hex(i == 1 ? CLR_WHITE : CLR_DIMMER), 0);
        lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
        lv_obj_clear_flag(d, LV_OBJ_FLAG_CLICKABLE);
        dot_ind[i] = d;
    }

    /* Update dots when the user swipes to a new tile */
    lv_obj_add_event_cb(tv, on_tile_changed, LV_EVENT_VALUE_CHANGED, NULL);

    /* Start on the Production tile (col 1) */
    lv_obj_set_tile_id(tv, 1, 0, LV_ANIM_OFF);
}

void rfid_ui_hide(void)
{
    if (!rfid_root) {
        return;
    }
    lv_obj_clean(rfid_root);
    rfid_root         = NULL;

    /* Attendance */
    lbl_att_name      = NULL;
    lbl_att_role      = NULL;
    lbl_att_id        = NULL;
    lbl_att_station   = NULL;
    lbl_att_login     = NULL;
    lbl_att_stay      = NULL;

    /* Production */
    arc_prod          = NULL;
    lbl_prod_count    = NULL;
    lbl_prod_target   = NULL;
    lbl_prod_quality  = NULL;

    /* Quality */
    arc_qual          = NULL;
    lbl_qual_pct      = NULL;
    lbl_qual_defects  = NULL;
    lbl_qual_eff      = NULL;

    /* Dots */
    for (int i = 0; i < NUM_TILES; i++) {
        dot_ind[i] = NULL;
    }
}

/* ── Typed update helpers ─────────────────────────────────────────────── */

void rfid_ui_update_attendance(const char *name,
                               const char *watch_id,
                               const char *operation,
                               const char *station,
                               const char *login_time,
                               int         stay_mins)
{
    if (name       && lbl_att_name)    lv_label_set_text(lbl_att_name,    name);
    if (operation  && lbl_att_role)    lv_label_set_text(lbl_att_role,    operation);
    if (watch_id   && lbl_att_id)      lv_label_set_text(lbl_att_id,      watch_id);
    if (station    && lbl_att_station) lv_label_set_text(lbl_att_station, station);
    if (login_time && lbl_att_login)   lv_label_set_text(lbl_att_login,   login_time);

    if (lbl_att_stay) {
        char buf[24];
        snprintf(buf, sizeof(buf), "%d MIN", stay_mins);
        lv_label_set_text(lbl_att_stay, buf);
    }
}

void rfid_ui_update_production(int stitches, int target, const char *operation)
{
    if (target > 0) {
        prod_target_val = target;
        if (arc_prod) {
            lv_arc_set_range(arc_prod, 0, target);
        }
    }

    if (arc_prod) {
        lv_arc_set_value(arc_prod, stitches);
    }

    if (lbl_prod_count) {
        char buf[16];
        /* Format with thousands separator */
        if (stitches >= 1000) {
            snprintf(buf, sizeof(buf), "%d,%03d",
                     stitches / 1000, stitches % 1000);
        } else {
            snprintf(buf, sizeof(buf), "%d", stitches);
        }
        lv_label_set_text(lbl_prod_count, buf);
    }

    if (lbl_prod_target) {
        char buf[24];
        if (target >= 1000) {
            snprintf(buf, sizeof(buf), "TARGET: %d,%03d",
                     target / 1000, target % 1000);
        } else {
            snprintf(buf, sizeof(buf), "TARGET: %d", target);
        }
        lv_label_set_text(lbl_prod_target, buf);
    }

    if (operation && lbl_att_role) {
        lv_label_set_text(lbl_att_role, operation);
    }
}

void rfid_ui_update_quality(int quality_x10, int defects, int efficiency_pct)
{
    /* Arc: quality_x10 = 982 → 98.2 %, map to 0-100 range (drop decimal) */
    int quality_int = quality_x10 / 10;
    if (arc_qual) {
        lv_arc_set_value(arc_qual, quality_int);
    }

    if (lbl_qual_pct) {
        char buf[12];
        snprintf(buf, sizeof(buf), "%d.%d%%", quality_x10 / 10,
                 quality_x10 % 10);
        lv_label_set_text(lbl_qual_pct, buf);
    }

    /* Mirror quality to production tab quality pill */
    if (lbl_prod_quality) {
        char buf[28];
        snprintf(buf, sizeof(buf), LV_SYMBOL_OK "  QUALITY  %d.%d%%",
                 quality_x10 / 10, quality_x10 % 10);
        lv_label_set_text(lbl_prod_quality, buf);
    }

    if (lbl_qual_defects) {
        char buf[8];
        snprintf(buf, sizeof(buf), "%d", defects);
        lv_label_set_text(lbl_qual_defects, buf);
    }

    if (lbl_qual_eff) {
        char buf[8];
        snprintf(buf, sizeof(buf), "%d%%", efficiency_pct);
        lv_label_set_text(lbl_qual_eff, buf);
    }
}

/* ── Legacy shims ─────────────────────────────────────────────────────── */

void rfid_ui_update_stats(const char *operator_name,
                          const char *operation_name,
                          const char *prod_qty,
                          const char *target,
                          const char *efficiency,
                          const char *watch_id)
{
    rfid_ui_update_attendance(operator_name, watch_id, operation_name,
                              NULL, NULL, 0);

    int stitches = prod_qty ? atoi(prod_qty) : 0;
    int tgt      = target   ? atoi(target)   : prod_target_val;
    rfid_ui_update_production(stitches, tgt, NULL);

    if (efficiency && lbl_qual_eff) {
        lv_label_set_text(lbl_qual_eff, efficiency);
    }
}

void rfid_ui_update_scan_result(const char *rfid_data)
{
    rfid_ui_update_production(rfid_data ? atoi(rfid_data) : 0,
                              prod_target_val, NULL);
}
