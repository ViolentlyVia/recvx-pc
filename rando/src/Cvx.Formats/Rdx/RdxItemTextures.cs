namespace Cvx.Formats.Rdx;

/// <summary>
/// Keeps a room's item textures in step with its item ids. The loader (<c>bhSetRDT</c>) reads
/// one texture entry for the first pickup of each item id and model version whose model has
/// textures, so changing pickup ids can change how many entries it reads and shift every texture
/// after them. Each pickup keeps its own model, so it keeps the texture it showed before.
/// </summary>
/// <remarks>
/// The game goes by the id alone (<c>sys->it_lp[id]</c>) and has version 0 everywhere; the
/// version is recvx-pc's (rando.ini version 2). Without it, two pickups given the same item
/// share the first one's texture: a herb with the Gold Lugers in it looked like the pair on the
/// door of the same room (RM_1080).
/// </remarks>
public static class RdxItemTextures
{
    /// <summary>The texture entry each pickup shows, -1 for a model without textures.</summary>
    public static int[] Shown(RdxFile file) =>
        Shown(RdxEnemyLayout.Read(file), [.. file.Items.ToArray().Select(i => (int)i.ItemId)], [.. file.Items.ToArray().Select(i => i.ModelVersion)]);

    private static int[] Shown(RdxEnemyLayout layout, IReadOnlyList<int> ids, IReadOnlyList<byte> versions)
    {
        var shown = new int[ids.Count];
        var entries = new Dictionary<(int, byte), int>();
        var next = layout.ItemTextureStart;
        for (var i = 0; i < ids.Count; i++)
        {
            shown[i] = -1;
            if (!layout.ItemModels[i].Textured)
                continue;
            if (!entries.TryGetValue((ids[i], versions[i]), out var entry))
                entries[(ids[i], versions[i])] = entry = next++;
            shown[i] = entry;
        }
        return shown;
    }

    /// <summary>
    /// <paramref name="patched"/> with its item texture entries rebuilt for its item ids, or
    /// <paramref name="patched"/> itself when the loader would read the same entries.
    /// </summary>
    /// <param name="originalIds">The room's item ids before they changed (the rest of the room is unchanged).</param>
    public static RdxFile Fix(RdxFile patched, IReadOnlyList<int> originalIds)
    {
        var layout = RdxEnemyLayout.Read(patched);
        var items = patched.Items.ToArray();
        if (items.Length != originalIds.Count || layout.ItemModels.Count != originalIds.Count)
            throw new InvalidDataException("The item tables differ in size.");

        var shown = Shown(layout, originalIds, [.. items.Select(i => i.ModelVersion)]);
        var oldCount = shown.Where(e => e >= 0).Distinct().Count();

        // The entries the loader will read for the new ids: an item's first look is version 0,
        // each other look the next one.
        var wanted = new List<int>();
        var looks = new Dictionary<int, List<int>>();
        for (var i = 0; i < items.Length; i++)
        {
            if (shown[i] < 0)
                continue;
            if (!looks.TryGetValue(items[i].ItemId, out var mine))
                looks[items[i].ItemId] = mine = [];
            var version = mine.IndexOf(shown[i]);
            if (version < 0)
            {
                version = mine.Count;
                mine.Add(shown[i]);
                wanted.Add(shown[i]);
            }
            items[i].ModelVersion = (byte)version;
        }
        if (wanted.SequenceEqual(Enumerable.Range(layout.ItemTextureStart, oldCount)) &&
            items.Select(i => i.ModelVersion).SequenceEqual(patched.Items.ToArray().Select(i => i.ModelVersion)))
            return patched;

        var groups = patched.Textures.Groups;
        var result = groups.Take(layout.ItemTextureStart).ToList();
        result.AddRange(wanted.Select(i => groups[i]));
        result.AddRange(groups.Skip(layout.ItemTextureStart + oldCount));

        var builder = patched.ToBuilder();
        builder.Items = [.. items];
        builder.Textures = RdxTextureList.FromGroups(patched.Textures.BaseOffset, result, patched.Textures.HeaderSize);
        return builder.ToFile();
    }
}
