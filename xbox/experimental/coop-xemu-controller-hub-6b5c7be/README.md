# Experimental xemu controller-hub resolver

Source preflight only. Nothing here changes the default Xbox build. The patch
targets [PR #1 at 6b5c7be](https://github.com/GTTeancum/TMNT-RS-X/tree/6b5c7be7e89d6bbf9f1b069cc395645aa601bc85).
Patch SHA-256: `11ea5d38bcbd22de0641da0498bc937c8ac7e04157201ecc3a825b5a5d70a8c8`.

Check from a clean copy of that commit, with this patch beside the checkout:

```sh
git apply --check --whitespace=error ../xemu-controller-hub.patch
```

After review, apply only in an isolated test copy. Follow the base commit's
`xbox/README.md` instructions for the pinned SDK. The added switch is
`XEMU_XID_HUB=1` alongside `LOCAL_COOP=1`. It affects only runtime compilation.
The default and ordinary co-op paths stay off this profile.

## Why this exists

xemu 0.8.140 places a three-port expansion hub below its four-port daughterboard.
Its UI routes the pad through leaf 1 and reserves leaves 2 and 3 for expansion.
The original co-op check requires the immediate parent to be the motherboard
hub or no hub, so the usual UI path fails before opening the controller. The
candidate validates this one extra hop, both hub descriptors, a matching virtual
Duke/S XID and unique console-root/instance identity. It never substitutes an
SDL index or a keyboard for a physical root. First admission still determines
the seat; a reconnect is bound to its previous console port.

Offline tests exercised representative USB records, SDL input and native object
compilation. They are not proof of the prior session's topology or a live fix.
Verify the title transition and four independent inputs on the normal UI path.
Physical S/Duke hub identities remain unknown; do not enable this profile by
default or infer a hardware fix.

## Pinned public sources

- xemu 0.8.140: [daughterboard](https://github.com/xemu-project/xemu/blob/04ff7fb4a750496e311498550bfb8ce5f54b7534/system/vl.c#L3100-L3102),
  [controller path](https://github.com/xemu-project/xemu/blob/04ff7fb4a750496e311498550bfb8ce5f54b7534/ui/xemu-input.c#L739-L769),
  [hub](https://github.com/xemu-project/xemu/blob/04ff7fb4a750496e311498550bfb8ce5f54b7534/hw/usb/dev-hub.c#L126-L160)
  and [pad descriptors](https://github.com/xemu-project/xemu/blob/04ff7fb4a750496e311498550bfb8ce5f54b7534/hw/xbox/xid-gamepad.c#L64-L126).
- [nxdk XID driver](https://github.com/XboxDev/nxdk/blob/848bc0e9b4cfbc07905b95acd63d7a08f82f89dc/lib/usb/libusbohci_xbox/xid_driver.c),
  [USB parent assignment](https://github.com/XboxDev/libusbohci/blob/6a0c5fefbcd9db53f4a27ee10df99f93d5bce745/src_core/hub.c#L491-L492)
  and [nxdk SDL console-port walk](https://github.com/XboxDev/nxdk-sdl/blob/2554902f7bbf469449216ee25f88016421271cd8/src/joystick/xbox/SDL_xboxjoystick.c#L133-L179).
