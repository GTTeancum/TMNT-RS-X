using System;
using System.Collections.Generic;

// Prep side only: use from the existing TMNTExtract/TANM pipeline when it is
// reading an explicitly selected Marvel asset. No second animation loader.
internal static class MarvelAnimationBinding
{
    // Retail Animator2dData.Init builds the case-insensitive animation index
    // by assignment in authored order. Keep every physical native row:
    // duplicate names affect lookup, not which rows/layout the packer emits.
    internal static bool TryResolve(
        string authoredSetIdentity,
        string packedSourceSetIdentity,
        IReadOnlyList<string> authoredRows,
        IReadOnlyList<string> packedRows,
        IReadOnlyList<int> packedSourceOrdinals,
        IReadOnlyList<string> typedIds,
        out int[] indices,
        out string fault)
    {
        indices = Array.Empty<int>();
        fault = "";
        if (string.IsNullOrEmpty(authoredSetIdentity) ||
            !string.Equals(authoredSetIdentity, packedSourceSetIdentity, StringComparison.Ordinal) ||
            authoredRows == null || packedRows == null || packedSourceOrdinals == null ||
            typedIds == null || authoredRows.Count != packedRows.Count ||
            packedRows.Count != packedSourceOrdinals.Count)
        {
            fault = "Missing or different authored asset identity or native row provenance.";
            return false;
        }

        var index = new Dictionary<string, int>(StringComparer.OrdinalIgnoreCase);
        for (int i = 0; i < authoredRows.Count; ++i)
        {
            string source = authoredRows[i];
            if (source == null || packedSourceOrdinals[i] != i ||
                !string.Equals(source, packedRows[i], StringComparison.Ordinal))
            {
                fault = $"Native animation row {i} is not the same authored row.";
                return false;
            }
            index[source] = i;
        }

        int[] staged = new int[typedIds.Count];
        for (int i = 0; i < typedIds.Count; ++i)
        {
            string id = typedIds[i];
            if (id == null)
            {
                fault = $"Missing typed animation reference at {i}.";
                return false;
            }
            // A serialized empty AnimationID is explicit absence, not
            // frame zero or a default clip. Unexpected unresolved IDs fail.
            if (id.Length == 0)
            {
                staged[i] = -1;
                continue;
            }
            if (!index.TryGetValue(id, out staged[i]))
            {
                fault = $"Typed animation reference {i} does not resolve.";
                return false;
            }
        }
        indices = staged;
        return true;
    }
}
