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

#pragma once

#include <lvgl.h>

/**
 * @brief Show the RFID KPI UI (3 swipeable tabs).
 *
 * @param root     Root LVGL object provided by the app manager.
 * @param close_cb Called when the user closes the app.
 */
void rfid_ui_show(lv_obj_t *root, void (*close_cb)(void));

/**
 * @brief Tear down and clean up the RFID UI.
 */
void rfid_ui_hide(void);

/**
 * @brief Populate the Attendance tab after an RFID scan.
 *
 * @param name       Operator full name,  e.g. "Ali Hassan"
 * @param watch_id   Watch / badge ID,    e.g. "W-0042"
 * @param operation  Job operation name,  e.g. "Stitching"
 * @param station    Machine / station,   e.g. "M-07"
 * @param login_time Login time string,   e.g. "08:30 AM"
 * @param stay_mins  Minutes elapsed since login (integer).
 */
void rfid_ui_update_attendance(const char *name,
                               const char *watch_id,
                               const char *operation,
                               const char *station,
                               const char *login_time,
                               int         stay_mins);

/**
 * @brief Populate the Production tab.
 *
 * Updates the arc progress indicator, stitch count, and target.
 *
 * @param stitches  Actual stitch / piece count produced so far.
 * @param target    Shift target count (sets the arc 100 % mark).
 * @param operation Operation label shown on arc centre (may be NULL).
 */
void rfid_ui_update_production(int         stitches,
                               int         target,
                               const char *operation);

/**
 * @brief Populate the Quality tab.
 *
 * @param quality_x10    Quality percentage × 10, e.g. 982 for 98.2 %.
 * @param defects        Defect count.
 * @param efficiency_pct Efficiency percentage 0-100.
 */
void rfid_ui_update_quality(int quality_x10,
                            int defects,
                            int efficiency_pct);

/**
 * @brief Legacy bulk-update helper (kept for backward compatibility).
 *
 * Drives the Production and Attendance tabs from string values.
 * Use the typed helpers above for new code.
 */
void rfid_ui_update_stats(const char *operator_name,
                          const char *operation_name,
                          const char *prod_qty,
                          const char *target,
                          const char *efficiency,
                          const char *watch_id);

/**
 * @brief Minimal legacy shim: shows raw RFID data in the production tab.
 *
 * @param rfid_data Raw tag string.
 */
void rfid_ui_update_scan_result(const char *rfid_data);
