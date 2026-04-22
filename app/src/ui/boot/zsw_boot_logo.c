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

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <lvgl.h>

#include "zsw_boot_logo.h"
#include "ui/utils/zsw_ui_utils.h"

LOG_MODULE_REGISTER(zsw_boot_logo, LOG_LEVEL_WRN);

/* Image declarations */
ZSW_LV_IMG_DECLARE(zsw_wimetrix_logo0);
ZSW_LV_IMG_DECLARE(zsw_wimetrix_logo1);
ZSW_LV_IMG_DECLARE(zsw_wimetrix_logo2);
ZSW_LV_IMG_DECLARE(zsw_wimetrix_logo3);

/* Frame array */
static const void *logo_frames[4] = {
    ZSW_LV_IMG_USE(zsw_wimetrix_logo0),
    ZSW_LV_IMG_USE(zsw_wimetrix_logo1),
    ZSW_LV_IMG_USE(zsw_wimetrix_logo2),
    ZSW_LV_IMG_USE(zsw_wimetrix_logo3),
};

/* State management */
struct boot_logo_state {
    lv_obj_t *parent_screen;
    lv_obj_t *logo_img;
    zsw_boot_logo_cb_t on_done_cb;
    lv_timer_t *frame_timer;
    lv_anim_t fade_in_anim;
    lv_anim_t fade_out_anim;
    uint32_t start_time_ms;
    uint32_t current_frame;
    bool animation_running;
    bool early_dismissal;
    bool fade_out_started;
} boot_logo_state;

static void on_fade_out_complete(lv_anim_t *anim);
static void complete_animation(void);
static void opacity_anim_cb(void *var, int32_t v);

static void opacity_anim_cb(void *var, int32_t v)
{
    lv_obj_t *obj = (lv_obj_t *)var;
    lv_obj_set_style_opa(obj, v, LV_PART_MAIN);
}

static void on_frame_timer(lv_timer_t *timer)
{
    struct boot_logo_state *state = (struct boot_logo_state *)lv_timer_get_user_data(timer);
    uint32_t elapsed_ms = k_uptime_get_32() - state->start_time_ms;
    uint32_t fade_duration = 300;

    /* If fade-out already started, don't process further */
    if (state->fade_out_started) {
        return;
    }

    if (state->early_dismissal) {
        /* Fast fade out on early dismissal */
        state->fade_out_started = true;
        lv_anim_init(&state->fade_out_anim);
        lv_anim_set_var(&state->fade_out_anim, state->logo_img);
        lv_anim_set_values(&state->fade_out_anim, LV_OPA_COVER, LV_OPA_0);
        lv_anim_set_duration(&state->fade_out_anim, 300);
        lv_anim_set_exec_cb(&state->fade_out_anim, opacity_anim_cb);
        lv_anim_set_ready_cb(&state->fade_out_anim, on_fade_out_complete);
        lv_anim_start(&state->fade_out_anim);
        return;
    }

    if (elapsed_ms < fade_duration) {
        /* Still in fade-in phase */
        return;
    } else if (elapsed_ms >= (CONFIG_ZSW_BOOT_LOGO_DURATION_MS + fade_duration)) {
        /* Time for fade-out */
        state->fade_out_started = true;

        lv_anim_init(&state->fade_out_anim);
        lv_anim_set_var(&state->fade_out_anim, state->logo_img);
        lv_anim_set_values(&state->fade_out_anim, LV_OPA_COVER, LV_OPA_0);
        lv_anim_set_duration(&state->fade_out_anim, 300);
        lv_anim_set_exec_cb(&state->fade_out_anim, opacity_anim_cb);
        lv_anim_set_ready_cb(&state->fade_out_anim, on_fade_out_complete);
        lv_anim_start(&state->fade_out_anim);
        return;
    }

    /* Cycle through frames */
    uint32_t frame_cycle_ms = elapsed_ms - fade_duration;
    uint32_t frame_idx = (frame_cycle_ms / CONFIG_ZSW_BOOT_LOGO_FRAME_MS) % 4;

    if (frame_idx != state->current_frame) {
        state->current_frame = frame_idx;
        lv_img_set_src(state->logo_img, logo_frames[frame_idx]);
        LOG_DBG("Boot logo frame: %u", frame_idx);
    }
}

static void on_fade_out_complete(lv_anim_t *anim)
{
    complete_animation();
}

static void async_complete_logo_animation(void *arg)
{
    struct boot_logo_state *state = (struct boot_logo_state *)arg;

    if (state->on_done_cb) {
        state->on_done_cb();
    }
}

static void complete_animation(void)
{
    struct boot_logo_state *state = &boot_logo_state;

    LOG_INF("Boot logo animation completed");

    /* Clean up timers */
    if (state->frame_timer) {
        lv_timer_delete(state->frame_timer);
        state->frame_timer = NULL;
    }

    /* Clean up image object */
    if (state->logo_img) {
        lv_obj_delete(state->logo_img);
        state->logo_img = NULL;
    }

    state->animation_running = false;

    /* Defer the completion callback to a safe context */
    if (state->on_done_cb) {
        lv_async_call(async_complete_logo_animation, state);
    }
}

int zsw_boot_logo_show(lv_obj_t *root_screen, zsw_boot_logo_cb_t on_done)
{
    if (!root_screen) {
        LOG_ERR("Root screen is NULL");
        return -EINVAL;
    }

    memset(&boot_logo_state, 0, sizeof(boot_logo_state));

    boot_logo_state.parent_screen = root_screen;
    boot_logo_state.on_done_cb = on_done;
    boot_logo_state.animation_running = true;
    boot_logo_state.current_frame = 0;
    boot_logo_state.early_dismissal = false;

    /* Create image object */
    boot_logo_state.logo_img = lv_img_create(root_screen);
    if (!boot_logo_state.logo_img) {
        LOG_ERR("Failed to create logo image object");
        return -ENOMEM;
    }

    /* Set initial image and center it */
    lv_img_set_src(boot_logo_state.logo_img, logo_frames[0]);
    lv_obj_center(boot_logo_state.logo_img);
    lv_obj_set_style_opa(boot_logo_state.logo_img, LV_OPA_0, LV_PART_MAIN);

    /* Record start time */
    boot_logo_state.start_time_ms = k_uptime_get_32();

    /* Create fade-in animation */
    lv_anim_init(&boot_logo_state.fade_in_anim);
    lv_anim_set_var(&boot_logo_state.fade_in_anim, boot_logo_state.logo_img);
    lv_anim_set_values(&boot_logo_state.fade_in_anim, LV_OPA_0, LV_OPA_COVER);
    lv_anim_set_duration(&boot_logo_state.fade_in_anim, 300);
    lv_anim_set_exec_cb(&boot_logo_state.fade_in_anim, opacity_anim_cb);
    lv_anim_start(&boot_logo_state.fade_in_anim);

    /* Create frame cycling timer */
    boot_logo_state.frame_timer = lv_timer_create(on_frame_timer, CONFIG_ZSW_BOOT_LOGO_FRAME_MS,
                                                  &boot_logo_state);
    if (!boot_logo_state.frame_timer) {
        LOG_ERR("Failed to create frame timer");
        lv_obj_delete(boot_logo_state.logo_img);
        return -ENOMEM;
    }

    LOG_INF("Boot logo animation started (duration: %u ms, frame: %u ms)", CONFIG_ZSW_BOOT_LOGO_DURATION_MS,
            CONFIG_ZSW_BOOT_LOGO_FRAME_MS);

    return 0;
}

bool zsw_boot_logo_is_active(void)
{
    return boot_logo_state.animation_running;
}

void zsw_boot_logo_trigger_dismissal(void)
{
    if (boot_logo_state.animation_running) {
        boot_logo_state.early_dismissal = true;
        LOG_DBG("Boot logo early dismissal triggered");
    }
}

void zsw_boot_logo_cleanup(void)
{
    struct boot_logo_state *state = &boot_logo_state;

    if (state->frame_timer) {
        lv_timer_delete(state->frame_timer);
        state->frame_timer = NULL;
    }

    if (state->logo_img) {
        lv_obj_delete(state->logo_img);
        state->logo_img = NULL;
    }

    state->animation_running = false;
}
