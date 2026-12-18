/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once

typedef enum {
    TMNX_INSTALL_OK,
    TMNX_INSTALL_UNREADABLE,
    TMNX_INSTALL_INVALID
} TmnxInstallResult;

/* root includes the trailing separator. file points to a static relative name
 * on failure. Checks essential menu/Story metadata, not every content file. */
TmnxInstallResult tmnxCheckInstall(const char *root, const char **file);
