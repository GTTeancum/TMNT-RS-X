using Paris.Engine.Audio;
using Paris.Engine.Data;
using Paris.Game.Data;

namespace MarvelRecovery
{
    // Unapplied prep hook: call only while the actual product bank list and
    // typed page/menu settings are live. Keeps borrowed identities, never
    // plays audio, opens banks, rewrites names, exports or assigns a stream.
    public static class MarvelCorpsMenuAudioDescriptor
    {
        public enum Resolution
        {
            Unavailable,
            NotFound,
            Found
        }

        public sealed class Match
        {
            public readonly MusicID RequestedObject;
            public readonly string RequestedKey;
            public readonly SoundEventInstance Event;
            public readonly string EventName;
            public readonly int EventOrdinal;

            internal Match(MusicID request, string key, SoundEventInstance instance,
                           string eventName, int ordinal)
            {
                RequestedObject = request;
                RequestedKey = key;
                Event = instance;
                EventName = eventName;
                EventOrdinal = ordinal;
            }
        }

        public static Resolution DescribePreview(
            AudioManager readyAudio, MusicCorpsFileInfo actualPage, out Match match)
        {
            return Describe(readyAudio, actualPage?.MusicID, out match);
        }

        public static Resolution DescribeEntry(
            AudioManager readyAudio, MenuSettings actualSettings, out Match match)
        {
            return Describe(readyAudio, actualSettings?.VaultCorpsFilesMusic, out match);
        }

        public static Resolution DescribeRestore(
            AudioManager readyAudio, MenuSettings actualSettings, out Match match)
        {
            return Describe(readyAudio, actualSettings?.VaultAchievementsMusic, out match);
        }

        private static Resolution Describe(
            AudioManager readyAudio, MusicID requested, out Match match)
        {
            match = null;
            var eventsInBankOrder = readyAudio?.FMODMusicEvents;
            string key = requested?.ID;
            if (eventsInBankOrder == null || key == null)
                return Resolution.Unavailable;

            // Preserve these exact CLR overloads and actual iteration order.
            string suffix = key.StartsWith("MUS") ? key : "/" + key;
            for (int i = 0; i < eventsInBankOrder.Count; ++i)
            {
                var instance = eventsInBankOrder[i];
                string eventName = instance?.Name;
                if (eventName == null)
                    return Resolution.Unavailable;
                if (eventName.EndsWith(suffix))
                {
                    match = new Match(requested, key, instance, eventName, i);
                    return Resolution.Found;
                }
            }
            return Resolution.NotFound;
        }
    }
}
