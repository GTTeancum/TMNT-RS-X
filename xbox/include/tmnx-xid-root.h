/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TMNX_XID_ROOT_H
#define TMNX_XID_ROOT_H

#include <stdbool.h>
#include <stdint.h>
#if defined(TMNX_XEMU_XID_HUB) && TMNX_XEMU_XID_HUB
#include <stddef.h>

/* Private xemu 0.8.140 (04ff7fb) profile, NOT hardware identification.
 * system/vl.c creates the four-port daughterboard on OHCI 1. The UI
 * binds both input sources as 1.<console bus>.<1: pad | 2,3: XMU>.
 * Validate both hubs instead of treating arbitrary ancestors as ports. */
static inline const UDEV_T* tmnxXidXemuHub(const HUB_DEV_T* hub, unsigned ports)
{
    if (!hub || hub->bNbrPorts != ports || !hub->iface || !hub->iface->udev)
        return NULL;
    const UDEV_T* const dev = hub->iface->udev;
    const DESC_DEV_T* const d = &dev->descriptor;
    return d->bDeviceClass == USB_CLASS_HUB && d->idVendor == 0x0409 &&
           d->idProduct == 0x55aa && d->bcdUSB == 0x0110 && d->bcdDevice == 0x0101
           ? dev : NULL;
}

static inline const UDEV_T* tmnxXidXemuPortDevice(const xid_dev_t* x, bool internalHub)
{
    const UDEV_T* const pad = x->iface->udev;
    if (!pad->parent || pad->parent->bNbrPorts != 3)
        return pad; /* unchanged stock validation below */
    if (!internalHub || pad->port_num != 1) return NULL;

    const UDEV_T* const controller = tmnxXidXemuHub(pad->parent, 3);
    if (!controller || controller == pad) return NULL;
    const UDEV_T* const board = tmnxXidXemuHub(controller->parent, 4);
    if (!board || board == controller || board == pad || board->parent || board->port_num != 1)
        return NULL;

    /* Use the literal USB/XID pairs from hw/xbox/xid-gamepad.c, not the
     * SDL device order or the S/Duke names of nxdk's subtype constants. */
    const DESC_DEV_T* const d = &pad->descriptor;
    const xid_descriptor* const xid = &x->xid_desc;
    if (d->bDeviceClass != 0 || d->idVendor != 0x045e || d->idVendor != x->idVendor ||
        d->idProduct != x->idProduct ||
        d->bcdUSB != 0x0110 || d->bcdDevice != 0x0100 || xid->bLength != 16 ||
        xid->bDescriptorType != 0x42 || xid->bcdXid != 0x0100 ||
        xid->bMaxInputReportSize != 20 || xid->bMaxOutputReportSize != 6 ||
        !((x->idProduct == 0x0202 && xid->bSubType == 1) ||
          (x->idProduct == 0x0289 && xid->bSubType == 2))) return NULL;
    return controller; /* the existing code verifies/maps its console bus */
}
#endif

/* The caller supplies the pinned nxdk xid_dev_t / UDEV_T / HUB_DEV_T
 * declarations (or equivalent test records). The XID list and its parent
 * links are borrowed only inside the caller's serialized SDL poll/lock.
 * Return a verified scalar Xbox root port, or 0; never an SDL index. */
static inline unsigned tmnxXidDirectPort(const xid_dev_t* x, bool internalHub)
{
    if (x->xid_desc.bType != XID_TYPE_GAMECONTROLLER || !x->iface || !x->iface->udev)
        return 0;
#if defined(TMNX_XEMU_XID_HUB) && TMNX_XEMU_XID_HUB
    const UDEV_T* const pad = tmnxXidXemuPortDevice(x, internalHub);
    if (!pad) return 0;
#else
    const UDEV_T* const pad = x->iface->udev;
#endif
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
#if defined(TMNX_XEMU_XID_HUB) && TMNX_XEMU_XID_HUB
    const HUB_DEV_T* board = NULL;
#endif
    for (const xid_dev_t* x = devices; x; x = x->next) {
        if (++entries > 4) return 0; /* the pinned XID list has at most four entries */
        const unsigned port = tmnxXidDirectPort(x, internalHub);
        if (port) {
#if defined(TMNX_XEMU_XID_HUB) && TMNX_XEMU_XID_HUB
            if (internalHub) {
                const HUB_DEV_T* root = x->iface->udev->parent;
                if (root->bNbrPorts == 3) root = root->iface->udev->parent;
                if (board && root != board) return 0; /* conflicting daughterboards */
                board = root;
            }
#endif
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
