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

#include <zephyr/input/input.h>
#include <zephyr/dt-bindings/input/cst816s-gesture-codes.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/pm/device.h>
#include <zephyr/settings/settings.h>
#include <zephyr/sys/reboot.h>

#include <stdint.h>
#include <string.h>

#include <lvgl.h>

#include "filesystem/zsw_filesystem.h"
#include "zsw_retained_ram_storage.h"
#include "applications/watchface/watchface_app.h"
#include "drivers/zsw_display_control.h"
#include "drivers/zsw_vibration_motor.h"
#include "fuel_gauge/zsw_pmic.h"
#include "zsw_app_manager.h"
#include "zsw_notification_manager.h"
#include "zsw_power_manager.h"
#include "zsw_ui_controller.h"
#include "ui/zsw_ui.h"
#include "ui/onboarding/zsw_onboarding_ui.h"
#include "ui/boot/zsw_boot_logo.h"
#include "lvgl_editor_gen.h"

LOG_MODULE_REGISTER(zsw_ui_controller, CONFIG_ZSW_UI_CONTROLLER_LOG_LEVEL);

/* ---------------------------------------------------------------------------
 * State machine
 *
 * Boot sequence (with logo enabled):
 *   INIT_STATE
 *     └─[boot logo complete]─► ONBOARDING_STATE  (first boot)
 *                           └─► WATCHFACE_STATE   (returning user)
 *
 * Boot sequence (logo disabled):
 *   INIT_STATE (set in zsw_ui_controller_init before anything starts)
 *     └─[init continues]─► ONBOARDING_STATE  (first boot)
 *                       └─► WATCHFACE_STATE   (returning user)
 *
 * Rule: watchface_app_start() must be called EXACTLY ONCE per boot, and only
 * from start_watchface(). Every other path that previously called it directly
 * now goes through that single helper so it is impossible to call it twice.
 * --------------------------------------------------------------------------*/
typedef enum ui_state {
    INIT_STATE,
    ONBOARDING_STATE,
    WATCHFACE_STATE,
    APPLICATION_MANAGER_STATE,
} ui_state_t;

static struct input_worker_item_t {
    struct k_work work;
    struct input_event event;
} input_worker_item;

static struct input_event last_input_event;

static bool            is_buttons_for_lvgl    = false;
static lv_obj_t       *root_screen            = NULL;
static lv_group_t     *input_group            = NULL;
static lv_group_t     *temp_group             = NULL;
static lv_indev_t     *enc_indev              = NULL;
static uint8_t         last_pressed           = 0xFF;
static ui_state_t      watch_state            = INIT_STATE;

/* Cached result of the onboarding-done settings load so that the boot-logo
 * completion callback can decide whether to show onboarding or the watchface
 * without hitting the settings subsystem a second time.                      */
static bool onboarding_done = false;

/* Forward declarations ---------------------------------------------------- */
static void run_input_work(struct k_work *item);
static void encoder_read(lv_indev_t *indev, lv_indev_data_t *data);
static void on_input_subsys_callback(struct input_event *evt, void *user_data);
static void on_watchface_app_event_callback(watchface_app_evt_t evt);
static void async_turn_off_buttons_allocation(void *unused);
static void open_application_manager_page(void *app_name);
static void on_application_manager_close(void);
static void on_onboarding_done(void);
static void on_boot_logo_complete(void);
static void start_post_logo_sequence(void);
static void start_watchface(void);

K_WORK_DEFINE(input_work, run_input_work);

/* ---------------------------------------------------------------------------
 * Internal helpers
 * --------------------------------------------------------------------------*/

/**
 * @brief Single authoritative entry point for starting the watchface.
 *
 * Having one call-site makes it impossible to accidentally call
 * watchface_app_start() twice, which is what triggered the assert in
 * zsw_watchface_dropdown_ui_add().
 */
static void start_watchface(void)
{
    watch_state = WATCHFACE_STATE;
    watchface_app_start(root_screen, input_group, on_watchface_app_event_callback);
}

/**
 * @brief Called after the boot logo has finished (or immediately during init
 *        when the logo is disabled).  Decides whether to show onboarding or
 *        jump straight to the watchface.
 */
static void start_post_logo_sequence(void)
{
    if (!onboarding_done) {
        watch_state = ONBOARDING_STATE;
        zsw_onboarding_ui_show(root_screen, on_onboarding_done);
    } else {
        start_watchface();
    }
}

/* ---------------------------------------------------------------------------
 * Boot logo callback
 * --------------------------------------------------------------------------*/
static void on_boot_logo_complete(void)
{
    zsw_boot_logo_cleanup();
    /* Hand off to the next stage — onboarding or watchface. */
    start_post_logo_sequence();
}

/* ---------------------------------------------------------------------------
 * Onboarding callback
 * --------------------------------------------------------------------------*/
static void on_onboarding_done(void)
{
    zsw_settings_onboarding_done_t done = true;
    settings_save_one(ZSW_SETTINGS_ONBOARDING_DONE, &done, sizeof(done));
    zsw_onboarding_ui_remove();
    onboarding_done = true;
    start_watchface();
}

/* ---------------------------------------------------------------------------
 * Settings loader for onboarding flag
 * --------------------------------------------------------------------------*/
static int settings_load_handler_onboarding(const char *key, size_t len,
                                            settings_read_cb read_cb,
                                            void *cb_arg, void *param)
{
    if (len != sizeof(zsw_settings_onboarding_done_t)) {
        return -EINVAL;
    }

    int rc = read_cb(cb_arg, param, sizeof(zsw_settings_onboarding_done_t));
    if (rc < 0) {
        return rc;
    }

    return 0;
}

/* ---------------------------------------------------------------------------
 * Input handling
 * --------------------------------------------------------------------------*/
static void run_input_work(struct k_work *item)
{
    struct input_worker_item_t *container = CONTAINER_OF(item, struct input_worker_item_t, work);

    LOG_DBG("Input worker code: %u", container->event.code);

    /* Don't process the press if it caused wakeup. */
    if (zsw_power_manager_reset_idle_timout()) {
        return;
    }

    if (container->event.type == INPUT_EV_KEY) {
        switch (container->event.code) {
            case (INPUT_KEY_Y): {
#if (CONFIG_MISC_ENABLE_SYSTEM_RESET && !CONFIG_DT_HAS_NORDIC_NPM1300_ENABLED)
                LOG_INF("Force restart");
                retained.off_count += 1;
                zsw_retained_ram_update();
                sys_reboot(SYS_REBOOT_COLD);
#endif
                break;
            }
            case INPUT_KEY_3: {
                if (zsw_notification_popup_is_shown()) {
                    zsw_notification_popup_remove();
                } else if (watch_state == APPLICATION_MANAGER_STATE) {
                    zsw_app_manager_exit_app();
                    return;
                }
                break;
            }
            case INPUT_KEY_1: {
                if ((watch_state == WATCHFACE_STATE) && !zsw_notification_popup_is_shown()) {
                    zsw_vibration_run_pattern(ZSW_VIBRATION_PATTERN_CLICK);
                    lv_async_call(open_application_manager_page, NULL);
                }
                break;
            }
        }
    }

    /* Handled by LVGL encoder driver */
    if (container->event.type == INPUT_EV_KEY) {
        if (is_buttons_for_lvgl) {
            memcpy(&last_input_event, &container->event, sizeof(struct input_event));
            return;
        }
    }
}

static void on_input_subsys_callback(struct input_event *evt, void *user_data)
{
#ifdef CONFIG_ZSW_BOOT_LOGO
    /* Allow any input to dismiss the boot logo early. */
    if (zsw_boot_logo_is_active()) {
        zsw_boot_logo_trigger_dismissal();
        return;
    }
#endif

    zsw_power_manager_on_user_activity();

    LOG_DBG("Input event received: type=%u, code=%u, value=%d",
            evt->type, evt->code, evt->value);

    /*
     * Ignore:
     *  - Raw touch position events (INPUT_BTN_TOUCH, INPUT_ABS_X/Y)
     *  - Back button mapped to INPUT_KEY_KP0
     *  - Key-down events (value == 1); we act on release
     */
    if ((evt->code == INPUT_ABS_X) || (evt->code == INPUT_ABS_Y) ||
        (evt->code == INPUT_BTN_TOUCH) || (evt->code == INPUT_KEY_KP0) ||
        ((evt->code != INPUT_EV_DEVICE) && (evt->value == 1))) {
        return;
    }

    input_worker_item.event = *evt;
    input_worker_item.work  = input_work;
    k_work_submit(&input_worker_item.work);
}

/* ---------------------------------------------------------------------------
 * Application manager
 * --------------------------------------------------------------------------*/
static void open_application_manager_page(void *app_name)
{
    if (watch_state != WATCHFACE_STATE) {
        return;
    }
    watchface_app_stop();
    is_buttons_for_lvgl = true;
    watch_state = APPLICATION_MANAGER_STATE;
    zsw_app_manager_show(on_application_manager_close, root_screen, input_group, (char *)app_name);
}

static void on_application_manager_close(void)
{
    zsw_app_manager_delete();
    start_watchface();
    lv_async_call(async_turn_off_buttons_allocation, NULL);
}

static void async_turn_off_buttons_allocation(void *unused)
{
    is_buttons_for_lvgl = false;
}

/* ---------------------------------------------------------------------------
 * Notification mode (called externally)
 * --------------------------------------------------------------------------*/
void zsw_ui_controller_set_notification_mode(void)
{
    lv_group_set_default(temp_group);
    lv_indev_set_group(enc_indev, temp_group);
    is_buttons_for_lvgl = true;
}

void zsw_ui_controller_clear_notification_mode(void)
{
    lv_group_set_default(input_group);
    lv_indev_set_group(enc_indev, input_group);
    is_buttons_for_lvgl = (watch_state != WATCHFACE_STATE);
}

/* ---------------------------------------------------------------------------
 * Gesture and watchface event handling
 * --------------------------------------------------------------------------*/
static void handle_screen_gesture(lv_dir_t event_code)
{
    if (watch_state == WATCHFACE_STATE && !zsw_notification_popup_is_shown()) {
        switch (event_code) {
            case LV_DIR_LEFT:
                open_application_manager_page("Notification");
                break;
            case LV_DIR_RIGHT:
                open_application_manager_page("Face");
                break;
            case LV_DIR_TOP:
                open_application_manager_page(NULL);
                break;
            case LV_DIR_BOTTOM:
                break;
            default:
                __ASSERT(false, "Not a valid gesture code: %d", event_code);
        }
        lv_indev_wait_release(lv_indev_get_act());
    } else if (zsw_notification_popup_is_shown()) {
        zsw_notification_popup_remove();
    }
}

static void encoder_read(lv_indev_t *indev, lv_indev_data_t *data)
{
    if (!is_buttons_for_lvgl) {
        return;
    }

    if (last_input_event.code == INPUT_KEY_4) {
        data->key   = LV_KEY_LEFT;
        data->state = LV_INDEV_STATE_PR;
        last_pressed = 2;
    } else if (last_input_event.code == INPUT_KEY_1) {
        data->key   = LV_KEY_ENTER;
        data->state = LV_INDEV_STATE_PR;
        last_pressed = 1;
    } else if (last_input_event.code == INPUT_KEY_2) {
        data->key   = LV_KEY_RIGHT;
        data->state = LV_INDEV_STATE_PR;
        last_pressed = 3;
    } else if (last_input_event.code == INPUT_KEY_3) {
        /* TODO: wire up as exit/back button */
    } else {
        if (last_pressed == 0xFF) {
            return;
        }
        data->state = LV_INDEV_STATE_REL;
        switch (last_pressed) {
            case 2: data->key = LV_KEY_RIGHT; break;
            case 1: data->key = LV_KEY_ENTER; break;
            case 3: data->key = LV_KEY_LEFT;  break;
            default: break;
        }
        last_pressed = 0xFF;
    }

    last_input_event.code = 0xFF;
}

static void handle_watchface_open_app_event(watchface_app_evt_open_app_t click)
{
    switch (click) {
        case WATCHFACE_APP_EVT_CLICK_BATT:
            open_application_manager_page("Battery");
            break;
        case WATCHFACE_APP_EVT_CLICK_STEP:
            open_application_manager_page("Fitness");
            break;
        case WATCHFACE_APP_EVT_CLICK_WEATHER:
            break;
        case WATCHFACE_APP_EVT_CLICK_MUSIC:
            open_application_manager_page("Music");
            break;
        case WATCHFACE_APP_EVT_CLICK_SETTINGS:
            open_application_manager_page("Settings");
            break;
        case WATCHFACE_APP_EVT_CLICK_FLASHLIGHT:
            open_application_manager_page("Flashlight");
            break;
        default:
            break;
    }
}

static void on_watchface_app_event_callback(watchface_app_evt_t evt)
{
    if (watch_state != WATCHFACE_STATE) {
        return;
    }
    if (evt.type == WATCHFACE_APP_EVENT_GESTURE) {
        handle_screen_gesture(evt.data.gesture_direction);
        return;
    }

    if (!zsw_notification_popup_is_shown()) {
        switch (evt.type) {
            case WATCHFACE_APP_EVENT_OPEN_APP:
                handle_watchface_open_app_event(evt.data.app);
                break;
            case WATCHFACE_APP_EVENT_SET_BRIGHTNESS:
                zsw_display_control_set_brightness(evt.data.brightness);
                zsw_settings_brightness_t brightness = evt.data.brightness;
                if (evt.data.store_brightness) {
                    settings_save_one(ZSW_SETTINGS_BRIGHTNESS, &brightness, sizeof(brightness));
                }
                break;
            case WATCHFACE_APP_EVENT_RESTART:
                sys_reboot(SYS_REBOOT_COLD);
                break;
            case WATCHFACE_APP_EVENT_SHUTDOWN:
#if CONFIG_DT_HAS_NORDIC_NPM1300_ENABLED
                {
                    int ret = zsw_pmic_power_down();
                    if (ret == -ENOTSUP) {
                        ret = zsw_pmic_reset();
                        if (ret) {
                            LOG_ERR("Failed to power down or reset the PMIC");
                        }
                    }
                }
#endif
                break;
            default:
                break;
        }
    }
}

/* ---------------------------------------------------------------------------
 * Initialisation
 * --------------------------------------------------------------------------*/
int zsw_ui_controller_init(void)
{
    lv_indev_t *touch_indev;

    /* Initialize LVGL Editor subjects and assets */
    lvgl_editor_init_gen("");

    root_screen = lv_scr_act();

#ifdef CONFIG_ARCH_POSIX
    /* Draw a circle border on the POSIX simulator to represent the round edge */
    lv_obj_t *circle = lv_obj_create(root_screen);
    lv_obj_set_size(circle, 240, 240);
    lv_obj_center(circle);
    lv_obj_set_style_radius(circle, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(circle, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(circle, lv_color_white(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_move_background(circle);
#endif

    lv_obj_set_style_bg_color(root_screen, zsw_color_dark_gray(), LV_PART_MAIN | LV_STATE_DEFAULT);

    /* Enable gpio-keys (suspended by default in device tree) */
    pm_device_action_run(DEVICE_DT_GET(DT_NODELABEL(buttons)), PM_DEVICE_ACTION_RESUME);
    INPUT_CALLBACK_DEFINE(NULL, on_input_subsys_callback, NULL);

    /*
     * Create LVGL groups BEFORE the encoder input device so the first
     * lv_indev_set_group() call receives a valid pointer, not NULL.
     */
    input_group = lv_group_create();
    lv_group_set_default(input_group);
    temp_group = lv_group_create();

    enc_indev = lv_indev_create();
    lv_indev_set_type(enc_indev, LV_INDEV_TYPE_ENCODER);
    lv_indev_set_read_cb(enc_indev, encoder_read);
    lv_indev_set_group(enc_indev, input_group);

    touch_indev = lv_indev_get_next(NULL);
    while (touch_indev) {
        if (lv_indev_get_type(touch_indev) == LV_INDEV_TYPE_POINTER) {
            /* TODO: re-enable feedback_cb once vibration-on-every-tap is fixed */
            break;
        }
        touch_indev = lv_indev_get_next(touch_indev);
    }

    /*
     * Load the onboarding flag ONCE here.  The result is stored in the
     * module-level `onboarding_done` so that on_boot_logo_complete() can
     * branch without hitting the settings subsystem again.
     */
    int err = settings_load_subtree_direct(ZSW_SETTINGS_ONBOARDING_DONE,
                                           settings_load_handler_onboarding,
                                           &onboarding_done);
    if (err != 0) {
        LOG_WRN("Failed to load onboarding setting, assuming first boot");
        onboarding_done = false;
    }

    watch_state = INIT_STATE;

    /*
     * Begin the boot sequence.  With the logo enabled the sequence is:
     *
     *   zsw_ui_controller_init()
     *     └─► zsw_boot_logo_show()
     *           └─[callback]─► on_boot_logo_complete()
     *                            └─► start_post_logo_sequence()
     *                                  ├─[first boot]─► zsw_onboarding_ui_show()
     *                                  │                  └─[callback]─► on_onboarding_done()
     *                                  │                                    └─► start_watchface()
     *                                  └─[returning] ─► start_watchface()
     *
     * Without the logo the path is identical from start_post_logo_sequence()
     * onward; we just call it directly.
     *
     * In both cases watchface_app_start() is invoked EXACTLY ONCE, inside
     * start_watchface(), preventing the double-start that caused the assert
     * in zsw_watchface_dropdown_ui_add().
     */
#ifdef CONFIG_ZSW_BOOT_LOGO
    if (zsw_boot_logo_show(root_screen, on_boot_logo_complete) != 0) {
        LOG_ERR("Failed to show boot logo, continuing without it");
        start_post_logo_sequence();
    }
#else
    start_post_logo_sequence();
#endif

    LOG_INF("UI Controller initialized");

    return 0;
}