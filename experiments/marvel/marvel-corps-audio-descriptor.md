# Actual Corps typed audio ingress and current-track owner

Source only. This does not change the native audio engine, play any sound, open any bank, create assets or infer a native current-track witness.

## Exact descriptor input

- The genuine input is MusicCorpsFileInfo.MusicID (concrete Paris.Game.Data type and nested typed MusicIDReadWriter) for the actual selected page; MenuSettings.VaultCorpsFilesMusic for initial entry and VaultAchievementsMusic for restore. The latter two are independent actual MusicID fields. Paris.Engine.Data.MenuSettingsReadWriter reads the real typed MusicID for each. Page's MusicID object reference is the preview toggle identity; it is not replaced with emitted track SID or event index.
- AudioManager.LoadBank initializes actual SoundEventInstance instances and adds music instances to its ordered list; public FMODMusicEvents returns that list. SoundEventInstance.Init obtains its Name from the actual event description path and existing runtime normalizer. When switching, PlayMusic uses the requested ID string; prep must not use MusicID.GetIndex/GetMusicIDByName here (that helper scans for exact event name, a distinct lookup). Actual PlayMusic uses key.StartsWith("MUS") to retain key else prefixes "/", then first actual Event.Name.EndsWith(suffix), using original CLR overloads and list order. Do not independently sort names, compare ignoring case or search filenames/manifest by substring.
- MarvelCorpsMenuAudioDescriptor.cs is an unapplied exact prep projection at that existing post-bank-load typed seam. It borrows source MusicID and SoundEventInstance references plus exact requested key and matched Name/ordinal. No guessed track name or media mapping; no-match is distinct from provider unavailable, invalid list, and successful event match. This requires the actual completed bank list under its real lifetime and culture. It does not authorize starting the donor title, capture, conversion/export, or code execution. The native stream must still have a verified independent mapping from that exact event to an owned prepared media key and lifetime before being playable.

## Current track/fade no-enable boundary

- AudioManager.PlayMusic compares requested key with CurrentMusicName via String inequality and switches if different or allowResume=false. Switch sets _currentSongLoop, calls StopMusic(0.2f), which delegates to SoundEventInstance.Stop(true), clears current event and name synchronously if an old event existed. SoundEventInstance.Stop(true) selects FMOD AllowFadeout, not a source-owned 0.2-second wait. Source then resolves first event in actual list, resets its marker, immediately starts it, assigns requested key as CurrentMusicName and sets current event before UpdateMusicVolume. If no event matches, it does not assign a new current name. Same exact key and resume=true skip switch. The Corps four-arg call has an empty intro and true,true,1f; this descriptor captures neither transport nor actual audio output.
- Native main source/audio.c playStream uses case-insensitive physical stream identity, a serial 0.2-second renderer fade with gNextSong queued until the previous stream stops, and may asynchronously open the next file. audioCurrentMusic returns empty while stopping. Reuse stream callback for qualified product playback, but do not bind that return value blindly to managed CurrentMusicName, treat requested/queued names as started, or add a shadow cached key or second fade loop. A trustworthy compatible observation/descriptor bridge is not available until the actual assets and provider can report those events. Leave the existing native fade sequence intact.
- Title source cross-check: MainMenu.StateTitleScreen requests authored PressAnyButtonMusic, current-name gated; on admitted title input it changes state then emits PressAnyButtonSound. MainMenu.StateMainMenu uses authored MainMenuMusic on separate state/tick gates; Extras state's actual switch-around request uses VaultAchievementsMusic. Vault menu cursor and unlock sounds use actual typed Menu settings rather than a generic native confirm; this patch deliberately does not bind title or SFX. Corpus track keys and actual bank audio are not included.

No production hookup, save edits, binaries, playback, builds, tests, exports, or push.

A stop and same-Tick background correction can dispatch the same
replacement request twice. Native may replace the pending slot with that
request, but this path does not reset the fade accumulator. Do not infer
fade starvation from the repeat. Conversely the getter can expose the
replacement key while asynchronous open is still pending. A validated
call into the void native play API is a dispatch, not proof of audio.
