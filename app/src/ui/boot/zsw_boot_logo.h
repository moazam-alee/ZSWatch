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
 * @brief Callback function type for boot logo completion
 *
 * Called when the boot logo animation completes (either by timeout or early dismissal).
 */
typedef void (*zsw_boot_logo_cb_t)(void);

/**
 * @brief Show animated boot logo splash screen
 *
 * Displays a 4-frame animated logo splash screen with the following behavior:
 * - Fade-in (300 ms)
 * - Cycle frames 0→1→2→3 at CONFIG_ZSW_BOOT_LOGO_FRAME_MS per frame
 * - Loop frames for a total duration of CONFIG_ZSW_BOOT_LOGO_DURATION_MS
 * - Fade-out (300 ms)
 * - Call completion callback when done
 *
 * Early dismissal is triggered by any user input (button press or touch).
 *
 * @param root_screen LVGL root screen object
 * @param on_done Callback function called when logo animation completes
 *
 * @return 0 on success, negative error code on failure
 */
int zsw_boot_logo_show(lv_obj_t *root_screen, zsw_boot_logo_cb_t on_done);

/**
 * @brief Check if boot logo animation is currently active
 *
 * @return true if boot logo is active, false otherwise
 */
bool zsw_boot_logo_is_active(void);

/**
 * @brief Trigger early dismissal of the boot logo
 *
 * Causes the logo to fade out and complete immediately.
 */
void zsw_boot_logo_trigger_dismissal(void);

/**
 * @brief Cleanup boot logo resources
 *
 * Should be called to free resources allocated by the boot logo module.
 */
void zsw_boot_logo_cleanup(void);
