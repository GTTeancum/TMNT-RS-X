using System;

// Prep-only. Feed the typed GetSelectionZone result and actual manager list count.
// No I/O, actor templates, unlock guesses, or static navigation edges.
internal static class MarvelCharacterSelectionGeometry
{
    internal readonly record struct Anchor(int CatalogIndex, int X, int Y);

    internal static Anchor[] Project(int zoneX, int zoneY, int zoneWidth,
                                     int zoneHeight, int catalogCount)
    {
        // Unsupported malformed/empty preparation input, rather than fake geometry.
        const int size = 28;
        const int gap = 4;
        if (catalogCount <= 0 || zoneWidth < size || zoneHeight <= 0)
            throw new ArgumentOutOfRangeException(nameof(catalogCount),
                "Requires the original nonempty catalog and usable selection zone.");

        int columns = (int)Math.Min(Math.Ceiling((float)catalogCount / 2f),
                                    zoneWidth / size);
        int rowCount = (int)Math.Ceiling((float)catalogCount / (float)columns);
        int fullHeight = rowCount * size + (rowCount - 1) * gap;
        int y = zoneY + (int)((float)(zoneHeight - fullHeight) * .5f);
        var result = new Anchor[catalogCount];
        for (int index = 0; index < catalogCount; y += size + gap)
        {
            int widthCount = Math.Min(columns, catalogCount - index);
            int fullWidth = widthCount * size + (widthCount - 1) * gap;
            int x = (int)((float)zoneX + (float)(zoneWidth - fullWidth) * .5f);
            for (int col = 0; col < widthCount; col++, index++, x += size + gap)
                result[index] = new Anchor(index, x, y);
        }
        return result;
    }
}
