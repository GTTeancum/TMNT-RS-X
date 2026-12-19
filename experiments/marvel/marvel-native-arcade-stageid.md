# Native StageID lookup without cooked data

The isolated policy reads through the genuine StageList and the actual StageID cache. The [prep boundary](marvel-native-arcade-stagelist-binding.md) is separate. No loader, registry or new stage owner.

First exact Name chooses its authored Index. The second ordered lookup re-reads the actual cache and returns first same Index, even if that row has a different name or Index is -1. Empty skips all cache/catalog reads. Cached non--1 skips the name scan. Text is never packed, normalized, or copied here. Existing MarvelProfileHeroText in marvel_profile_hero_rows.h already documents a canonical lossless length-bearing text view; if the actual owner already uses it, its exact comparison can back the callback, or the representation can later be placed in a neutral common header. Do not add a runtime dependency on that hero-profile header solely for its text type. Story's const char*/strcmp comparison is not generally reusable for embedded NUL (“exact” requires preserved length and equivalent decoding). The current authority callback avoids introducing any new text type.

Not wired. Review/source draft only, no project execution, builds, tests, emulator, export, or push.
