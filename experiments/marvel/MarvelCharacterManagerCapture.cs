using System;
using Paris.Engine.Context;
using Paris.Game.System;

// Opt-in prep only. Caller must already mount, verify and record the actual
// Marvel content/profile/runtime view. Never call after modifying the manager.
internal static class MarvelCharacterManagerCapture
{
    internal sealed class Row
    {
        public int CatalogIndex { get; private set; }
        public byte ListPriority { get; private set; }
        public string InternalName { get; private set; }
        public string ActorTemplate { get; private set; }
        public string AnimationSetPath { get; private set; }

        internal Row(int index, byte priority, string name, string actor, string anim)
        {
            CatalogIndex = index;
            ListPriority = priority;
            InternalName = name;
            ActorTemplate = actor;
            AnimationSetPath = anim;
        }
    }

    internal static Row[] Snapshot()
    {
        var context = ContextManager.Singleton;
        if (context == null || context.GlobalContentManager == null ||
            !Object.ReferenceEquals(context.ContentManager, context.GlobalContentManager))
            throw new InvalidOperationException("Requires the verified global product content view.");

        var characters = CharacterManager.Singleton.Characters;
        if (characters == null || characters.Count == 0)
            throw new InvalidOperationException("Original character loader returned no catalog.");
        var rows = new Row[characters.Count];
        for (int i = 0; i < rows.Length; i++)
        {
            var c = characters[i];
            if (c == null || c.Disabled ||
                (i != 0 && c.ListPriority < rows[i - 1].ListPriority))
                throw new InvalidOperationException("Unexpected catalog row at original index " + i);
            rows[i] = new Row(i, c.ListPriority, c.InternalName, c.ActorTemplate,
                              c.AnimationSetPath);
        }
        return rows;
    }
}
