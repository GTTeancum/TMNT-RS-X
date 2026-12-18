using System;

internal static class MarvelCombatReactionValue
{
    private enum Reaction : int
    {
        EndOfAntic = 0,
        StartOfRecovery = 1,
        Shoot = 2,
        Hurt = 3,
        ArmorOff = 4,
        Landed = 5,
        TeamSpecialHold = 6,
    }

    private static readonly char[] Fields = { ':' };

    internal readonly struct Decoded
    {
        internal readonly int State;
        internal readonly string Anchor;
        internal bool HasAnchor { get { return Anchor != null; } }

        internal Decoded(int state, string anchor)
        {
            State = state;
            Anchor = anchor;
        }
    }

    // A non-Type1 or invalid string is rejected by the prep boundary. A
    // valid string whose first field isn't recognized is accepted as state 0.
    internal static bool TryDecode(int actualCustomType, string verifiedOwnedDecodedValue,
        out Decoded result)
    {
        result = default(Decoded);
        if (actualCustomType != 1 || !IsDecodedString(verifiedOwnedDecodedValue))
            return false;

        string[] fields = verifiedOwnedDecodedValue.Split(Fields, StringSplitOptions.None);
        Reaction state;
        if (fields.Length == 0 || !Enum.TryParse<Reaction>(fields[0], out state))
            state = Reaction.EndOfAntic;
        string anchor = fields.Length > 1 ? fields[1] : null;
        result = new Decoded((int)state, anchor);
        return true;
    }

    private static bool IsDecodedString(string text)
    {
        if (text == null)
            return false;
        for (int i = 0; i < text.Length; ++i)
        {
            char ch = text[i];
            if (char.IsHighSurrogate(ch))
            {
                if (++i == text.Length || !char.IsLowSurrogate(text[i]))
                    return false;
            }
            else if (char.IsLowSurrogate(ch))
                return false;
        }
        return true;
    }
}
