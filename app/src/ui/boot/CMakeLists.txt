# Copyright (c) 2025 ZSWatch Project
# SPDX-License-Identifier: Apache-2.0

FILE(GLOB boot_sources *.c)
target_sources(app PRIVATE ${boot_sources})
