/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TMNX_XID_ROOT_H
#define TMNX_XID_ROOT_H

#include <stdbool.h>
#include <stdint.h>

/* The caller supplies the pinned nxdk xid_dev_t / UDEV_T / HUB_DEV_T
 * declarations (or equivalent test records). The XID list and its parent
 * links are borrowed only inside the caller's serialized SDL poll/lock.
 * Return a verified scalar Xbox root port, or 0; never an SDL index. */
static inline unsigned tmnxXidDirectPort(const xid_dev_t* x, bool internalHub)
{
    if (x->xid_desc.bType != XID_TYPE_GAMECONTROLLER || !x->iface || !x->iface->udev)
        return 0;
    const UDEV_T* const pad = x->iface->udev;
    const HUB_DEV_T* const hub = pad->parent;
    if (!internalHub) {
        if (hub) return 0;
    } else {
        /* The stock internal-hub flag means one four-port hub directly on
         * OHCI root. A further hop means an external hub, not a pad port. */
        if (!hub || hub->bNbrPorts != 4 || !hub->iface || !hub->iface->udev)
            return 0;
        const UDEV_T* const upstream = hub->iface->udev;
        if (upstream == pad || upstream->parent || !upstream->port_num || upstream->port_num > 4)
            return 0;
    }
    /* The pinned Xbox SDL driver maps OHCI leaf ports 3,4,1,2 to labels 1..4. */
    static const unsigned labels[] = {0, 3, 4, 1, 2};
    return pad->port_num < sizeof labels / sizeof labels[0] ? labels[pad->port_num] : 0;
}

static inline unsigned tmnxXidVerifiedRoot(const xid_dev_t* devices, uint32_t uid, bool internalHub)
{
    unsigned wanted = 0, seen = 0, ambiguous = 0, matches = 0, entries = 0;
    for (const xid_dev_t* x = devices; x; x = x->next) {
        if (++entries > 4) return 0; /* the pinned XID list has at most four entries */
        const unsigned port = tmnxXidDirectPort(x, internalHub);
        if (port) {
            const unsigned bit = 1u << port;
            ambiguous |= seen & bit;
            seen |= bit;
        }
        if (x->uid == uid) {
            if (++matches != 1) return 0;
            wanted = port;
        }
    }
    return wanted && !(ambiguous & (1u << wanted)) ? wanted : 0;
}

#endif
