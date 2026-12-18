# Actual Marvel Arcade modifier access and conflicting edits

Source evidence: Game.exe SaveGame.IsArcadeModifierUnlocked, CharacterSelect.UpdateModifiers/OptionChanged/StateEditModifiers/RefreshSettingValues, CustomGameConfig/CustomGameProfile and GameInfo.get_DifficultySetting. This is not a second Vault ledger, save serialization or a generic options screen.

- The actual eleven row types are CustomGameSetting numeric entries 0 through 10: Difficulty, Freeplay, Concentration, SameCharacterPicks, OldSchoolSuper, HardFocus, FasterEnemies, DoubleHPEnemies, NoRefill, Vampire, LayoutChange. Count marker 11 is not a row. CharacterSelect.Init creates typed CustomGameDipswitchSelectionItem in that order and binds same typed Tag/OptionChanged callback. Owned authored text/controls remain in the live menu. SaveGame.IsArcadeModifierUnlocked takes enum ToString and matches exact CosmicVaultItem.Name in actual ordered GameSettings.CosmicVaultItems. **First matching name wins**, querying that GUID through the existing Vault unlock predicate (including its separate cheat). **No matching row gives unlocked** for a valid typed profile; no ItemType filter and no generic deny or wildcard. Compare verified ASCII enum spelling against exact prepared string, not localization or case-fold. Existing typed Vault metadata supplies the necessary Name/GUID order.
- CharacterSelect.UpdateModifiers actually called in Reset's local-host path, then typed SaveGame gate. When no typed save the gate has no row effects, not synthesized disabled/enabled values. For each present real setting row, write Disabled=!unlocked; only when locked and the *current live dipswitch value* is nonzero set the row to 0, ApplySwitchAnimation(true) then write LocalProfile[i]=0. Do not clear LocalProfile when the visible row is already zero, substitute saved value for live value, touch ActiveProfile, call RequestSave, or set edit-dirty from this function. Reset's prior per-host save request is a distinct owner operation.
- After actual user change callback, CustomGameConfig has a single symmetric incompatible pair: Concentration (2) and HardFocus (5). OptionChanged resets the counterpart to 0 regardless of whether the changed option was turned on or off and regardless of old counterpart value; it reads before and after setting and applies animation with their inequality. It then marks CharacterSelect.ModifiersChanged=true, even when no conflict or visible change in counterpart. No static lock recomputation, input wrap implementation, save or launch here.
- Arcade-exclusive row controls presentation uses real GameMode=Arcade, editor control button uses real NetworkManager.IsHost. StateEditModifiers Enter calls UpdateDescription, existing Focus, RefreshSettingValues from actual LocalProfile into live rows with no animated change, cancel-only active buttons and authored modifiers sound. Tick checks actual selection HasChanged for description. Leave clears focus and hides description parent, then if real typed local host and ModifiersChanged copies all eleven live values to LocalProfile, copies LocalProfile to ActiveProfile, sets SaveDisabled=false and RequestSave=true, builds actual existing CharacterSelectionContainer context message 11, writes actual CustomGameProfile and calls real packet14, then clears dirty. Leave/packet and launch ownership are not reproduced in this access module. Native save request isn't delivered wire or persistence proof.
- Gameplay only uses CustomGameConfig.IsActive outside false for modes not Arcade. In Arcade actual ActiveProfile IsActive treats Difficulty universally true; others are positive-value. GameInfo.DifficultySetting in Arcade reads ActiveProfile[Difficulty] directly, while non-Arcade uses base difficulty. Neither use a live option row or local profile interchangeably. The native main front end's shared menu/animation controls and existing real difficulty input are reusable, but its standard TMNT Options, generic difficulty/Survival settings/save and mode dispatch do not supply this live typed Vault gating or a local-to-active custom profile. No replacement controls/settings, callback spoof, input scheduler or networking in the staged code.

marvel_arcade_modifiers.[ch] is original source over the real typed Vault catalogue and current dipswitch/profile owners. Not wired, compiled, tested, played, exported or pushed.

The runtime interface takes only a neutral exact-length Vault name and
GUID from the same catalog row. Prep supplies that ordered projection;
the runtime does not import or embed the managed settings reader.

The [local handoff](marvel-arcade-launch-local.md) consumes the separately
resolved typed stage, real ActiveProfile and registered players. It is
not a fallback start-stage entry or network path.

[DoubleHP's existing combat owners](marvel-arcade-enemy-hp.md) stay
distinct: ordinary Enemy restores its own baseline; Boss and the hands
use separate authored player-count rules at their actual lifecycle sites.

[FasterEnemies](marvel-arcade-enemy-speed.md) takes effect in the live
Enemy movement query, not by modifying stored speeds or cooldowns.

[SameCharacterPicks](marvel-arcade-same-character-picks.md) is a
cross-player duplicate exception at the actual three select phases,
not a shortcut around owned selection, lock or entitlement checks.

[HardFocus and Concentration](marvel-arcade-energy-regen.md) use the
actual retained hero timer, effective energy setter, and existing ammo
continuation. No second timer or change to TMNT Ninja Power.
