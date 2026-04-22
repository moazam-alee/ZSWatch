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

#include <rfid/rfid_ui.h>
#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include <zephyr/logging/log.h>

#include "managers/zsw_app_manager.h"
#include "ui/utils/zsw_ui_utils.h"

LOG_MODULE_REGISTER(rfid_app, LOG_LEVEL_DBG);

// Functions needed for all applications
static void rfid_app_start(lv_obj_t *root, lv_group_t *group);
static void rfid_app_stop(void);

ZSW_LV_IMG_DECLARE(rfid_icon);

static application_t app = {
    .name = "RFID",
    .icon = ZSW_LV_IMG_USE(rfid_icon),
    .start_func = rfid_app_start,
    .stop_func = rfid_app_stop,
    .category = ZSW_APP_CATEGORY_ROOT
};

static void on_rfid_close(void)
{
    zsw_app_manager_app_close_request(&app);
}

static void rfid_app_start(lv_obj_t *root, lv_group_t *group)
{
    LOG_INF("RFID app started");
    // LOG_INF("RFID icon data_size: %u", rfid_icon.data_size);
    // LOG_INF("RFID icon format: 0x%x", rfid_icon.header.cf);
    rfid_ui_show(root, on_rfid_close);
    // TODO: Initialize RFID reader hardware here
    // TODO: Start RFID scanning
}

static void rfid_app_stop(void)
{
    LOG_INF("RFID app stopped");
    rfid_ui_hide();
    // TODO: Stop RFID scanning
    // TODO: Clean up RFID resources
}

static int rfid_app_add(void)
{
    zsw_app_manager_add_application(&app);
    return 0;
}

SYS_INIT(rfid_app_add, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
