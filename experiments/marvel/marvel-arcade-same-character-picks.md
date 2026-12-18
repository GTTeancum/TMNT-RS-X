# SameCharacterPicks: only the cross-seat duplicate exception

Two managed owners compute the same value:
`CharacterSelectionContainer.get_AllowSameCharacterPicks` and
`CharacterSelectionPanel.DisableSelectedHeroes` (entry). Read actual
GameInfo mode. Only Arcade reads the current CustomGameConfig.ActiveProfile
SameCharacterPicks slot (3); a positive signed value permits duplicates and
short-circuits both catalog reads. Otherwise read CharacterManager.Characters.Count,
then actual authored EngineSettings.MaxPlayers; permit strictly below twice that
cap (signed I4 arithmetic). Equality still disallows duplicates. The catalog
shortage exception applies even outside Arcade. This is the complete registered
CharacterManager list, not unlocked characters, grid children, connected pads,
registered PlayerManager count or physical actors. Neither editor LocalProfile
nor a player's save is the option source. The editor may publish Local into
Active through its existing dirty Leave path; this adapter reads but never
copies, clears, saves or overrides either profile.

Use the extra condition only at these real sites, without making a
frame-wide cached policy or altering the owners:

- Container Tick waits for PlayerManager.Synched, then performs its existing
  ValidateSelection before any panel ticks. That validator first checks mode=0,
  then skips its cross-player duplicate pass if permitted. Otherwise it tests
  registered typed player IDs in descending order from MaxPlayers-1, comparing
  with earlier IDs in descending order. For an in-range higher-ID hero row
  matching an earlier player's current row, clear that row and the remaining
  higher-ID hero rows through their real CharacterIndex setter (Int32.MaxValue).
  Afterwards update every panel attached to the affected PlayerID. No same-seat
  duplicate check, actor change, saved hero deletion or copy belongs here.
- During each panel Tick, DisableSelectedHeroes independently reads the permit
  before its normal flag initialization. Keep its grid reset and local locked
  animator checks, or typed save-based carousel Hidden pass, unchanged. Only
  skip another registered player's claims when permitted; the same PlayerID
  still enters the claim loop. Grid claim handling still requires a local
  PlayerInfo and sets Disabled plus existing tint for a typed animated tag;
  the carousel still hides corresponding parts. The resulting live controls
  still validate normally and refresh on a real repair. No bypass of DLC,
  unlocks, own main/partner exclusion, or ordinary confirmation gates.
- Container Tick calls ValidateCharacterChanges after all panel ticks. Dequeue
  every changed panel, then query the permit separately for that entry. If
  disallowed, visit other panels in panel array order. On each exact live
  current-index match, invoke the actual CharacterManager next-available
  selector using that affected panel's own save and forward=true; feed result
  through that panel's real CurrentSelection setter. Do not deduplicate the
  queue, re-read the permit per target panel, reorder repair, or repair the
  panel which queued the record.

The native TMNT `source/frontend.c` `availableCharacter` searches its own
`gChars` and save-based `heroLock`, and `panelTick` consumes it in
`PANEL_SELECT_CHARACTER`. It is not a catalog owner or cross-seat admission
hook. Existing native panel, animation/lock and input owners remain unchanged;
the isolated bool cannot enable the product. Bind only when the existing
opt-in Marvel panel/container bridge can supply the actual catalog + engine cap
and live Arcade state, and can observe its real registration and queue phases.
Projectile pool/network use is not included. No build, test, execution, asset
export, default/native edits or push.
