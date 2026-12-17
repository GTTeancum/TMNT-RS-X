# Experimental Xbox controller topology diagnostic

Standalone source patch against TMNT-RS-X PR #1 at
`6b5c7be7e89d6bbf9f1b069cc395645aa601bc85`. This is an observer for the
stock local co-op resolver, not a change to which pads it accepts. Do not
apply it on top of the separate xemu resolver experiment or enable it by default.

In a clean copy of the pinned base, check the patch before applying it:

```sh
git apply --check --whitespace=error ../xid-topology-diagnostic.patch
```

The patch adds a private build option, `XID_TOPOLOGY_DIAGNOSTICS=1`, which
requires `LOCAL_COOP=1`. Use the pinned nxdk prerequisites documented in
`xbox/README.md`. Verify an existing DbgPrint receiver before any separately
authorized console test. This patch sets up no debug transport or capture file.

## Reading the trace

The initial inventory and observed attachments share a cap of 12 snapshots
and 156 lines. Idle scans and detach-only changes are silent. Rows use
snapshot-local ordinals, not raw UIDs, serial numbers, pointers or input states.

- `xid-scan` reports the motherboard hub flag and XID/SDL counts. `tail=1`
  means the XID list was incomplete (bounded or cyclic); `last=1` marks the cap.
- `xid-device` reports the stored XID descriptor fields. `body=0` means header
  only, 1 includes the base fields and 2 includes alternate product IDs.
- `xid-path` lists leaf-to-root nodes as
  `flags/port/downstream-count/class/VID:PID/bcdUSB/bcdDevice`.
  Flags 1 and 2 mean device present and descriptor header valid, respectively.
  End codes: 1 reached the OHCI root attachment, 2 missing leaf,
  3 missing hub device, 4 parent cycle, 5 depth limit.
- `xid-route` shows the SDL index, XID ordinal or 0, number of matches,
  resolver root, candidate seat and outcome. Status codes: 0 unobserved,
  1 unmapped, 2 invalid SDL ID, 3 root rejected, 4 existing/unavailable seat,
  5 open failed, 6 opened ID mismatch, 7 attached.

Only records exposed by the pinned USB stack can be observed. A missing XID
row does not establish what happened earlier during USB enumeration. The
first snapshot does not trace later retries under the same identity. The SDK
does not retain actual XID descriptor transfer length.

## Verification

Offline sanitizer checks covered controller and hub shapes, malformed
records, stable seats and neutral reconnect. Switch-off i386 runtime objects
matched the pinned originals except for timestamps. Opt-in added no new
undefined symbols. No title or physical console was run for this patch.

Patch SHA-256:
`237174deb349b2f8ecabba287aa4c4e60f9ec13d1e78f3afb97241615fc9d1bb`.
