# Unapplied catalog-only insertion for the data preparation utility

No loader, export, build, or title launch was executed. Apply only to a separately bound, opt-in host tool, not TMNT's normal exporter/runtime.

## Exact observation point

The retail authority is the result of the real lazy Paris.Game.System.CharacterManager.Singleton in an equivalent mounted-content view. The accessor checks _instance; the constructor resolves Characters via global ParisContentManager, visits native DirectoryInfo.GetFiles then GetDirectories recursively, checks each full file through the active manager's manifest, derives its stock relative extensionless key and invokes the real generic content load. It skips null/disabled and uses List.Sort with a single Byte.CompareTo on ListPriority. Characters is the actual list, not a separately enumerated collection. Observe immediately after construction, before any filtering. ActorTemplate, AnimationSetPath, InternalName and ListPriority getters are plain reads. CharacterManager.Init invokes Setup only in EditorMode; the separate CharacterManagerPreload explicitly calls Setup, which initializes animators and creates global actor pools. None of these calls is needed to observe metadata.

Reuse TMNTExtract Program.cs dependency locator, private install/Content-relative cwd, settings reading and project-owned serializers; insert the isolated command immediately after the Marvel content bootstrap and BEFORE SkipCharacters or entering the ordinary command switch. Current SkipCharacters can itself trigger the lazy load and mutate the cached list. No standard TMNT levels/menu/actor extraction, scene or title-start code belongs in this command. The separately compiled helper must bind this installation's Game.exe, ParisEngine.dll, ParisSerializers.dll and FNA.dll in a fresh process. TMNTExtract.csproj currently hardcodes TMNT.exe; do not run its compiled default binary against Marvel via GameDir. Marvel Helpers is Paris.Engine.Helper.Helpers; the real Paris constructor sets PROJECT_NAME to Game and current thread culture en-US. The services-only GameContextManager constructor binds the singleton but does not populate mainThread or the preloaded-name registry as the real Game overload does; retain the correct originals where required for load equivalence. Keep the real content manifest checks: in MCI non-raw FileExists reads Content/manifest.json and maps entries under install-relative Content. No File.Exists substitutions or manual path normalization.

Do not call Paris.StartInit as a bootstrap shortcut: it starts multiple services, global preloading, and a context switch. It also sets the real global-name registry and enables/selects debug, language and VO asset packs BEFORE CharacterManager's explicit access at 0x284. The content loader conditionally applies those replacements unless EditorMode, and LoadFromDLC checks the actual DLC pack list even in serializing mode. An archive inventory alone does not establish the effective mounts. A base-only view can be documented if overrides are verified absent; otherwise reproduce the real effective packs/profile before touching lazy Singleton or abort. Other unexecuted host dependencies include DebugSettings singleton (Load dereferences it), actual settings/registry values and serializer activation. Nothing here claims a complete headless bootstrap.

## Thin insertion, unapplied

After verified Marvel-only content bootstrap and before any other character commands:

    var rows = MarvelCharacterManagerCapture.Snapshot();
    // Existing local writer writes one array in this order. No sort,
    // dictionaries, key normalization, actor loading or publication.

The companion source is typed and read-only; it snapshots without I/O. It rejects absent/inconsistent rows and preserves exact key spellings. Duplicate/equal keys remain in original order and are not coalesced.

## Tie-order limitation

The retail game and engine declare .NET Framework 4.7; the usual TMNTExtract target is net8.0. Both native directory enumeration and the target BCL's sort can affect ties. Record product/engine/serializer identity, runtime, filesystem/installation provenance and effective profile alongside the ordered snapshot. A real snapshot is authoritative for that exact mounted view, not a portable canonical rank. A retail-equivalent Windows cloud run (or independently established equivalence of actual input order and sort behavior) is required to claim Windows retail tie parity. Nothing was run for this task.
