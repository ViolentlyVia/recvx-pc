using System.Buffers.Binary;
using Cvx.Formats.Models;
using Cvx.Formats.Rdx;

namespace Cvx.Rando.Npcs;

/// <summary>
/// The characters' hands. No body has any: they are models of their own, hung on the wrists,
/// alone or as the first part of what the hand holds (room objects the scene scripts link, and the
/// players' weapon files). A converted character has hands of their own on the forearms, so the
/// old ones are hidden; what they hold stays. Each part has one texture, which says whose it is
/// (npcs.json, "pieces"; Claire's ponytail and Wesker's glasses are such models too).
/// </summary>
public static class HandModels
{
    /// <summary>The weapon files of a player in SYSTEM.AFS (system.c: weapon + 30 * player + 20).</summary>
    public static IEnumerable<int> WeaponEntriesOf(string player) => Enumerable.Range(player == "Chris" ? 50 : 20, 30);

    /// <summary>
    /// Sets the hide flag of the model's objects that are drawn with these textures only. Nothing
    /// moves: one flag per object changes.
    /// </summary>
    /// <param name="model">An MLB model, from its "MDL".</param>
    /// <returns>How many objects it hid.</returns>
    public static int Hide(Span<byte> model, IReadOnlySet<string> textures)
    {
        if (!NjModel.IsChunkModel(model))
            return 0;
        var parsed = NjModel.Read(model);
        var objects = BinaryPrimitives.ReadUInt16LittleEndian(model[4..]) + BinaryPrimitives.ReadInt32LittleEndian(model[12..]);
        var hidden = 0;
        for (var i = 0; i < parsed.Objects.Count; i++)
        {
            var used = TexturesOf(parsed, parsed.Objects[i]);
            if (used.Count == 0 || !used.All(textures.Contains))
                continue;
            var flags = model[(objects + i * ObjectSize)..];
            BinaryPrimitives.WriteUInt32LittleEndian(flags, BinaryPrimitives.ReadUInt32LittleEndian(flags) | NjObject.EvalHide);
            hidden++;
        }
        return hidden;
    }

    /// <summary>The room with these pieces hidden in its objects' models (the same file when there are none).</summary>
    public static RdxFile HideInRoom(RdxFile room, IReadOnlySet<string> textures)
    {
        var pages = room.Models.Pages;
        // the room's page, one per enemy with a model, then one per object from the fifth
        var first = 1 + RdxEnemyLayout.Read(room).EnemyModelPages;
        var end = Math.Min(pages.Length, first + Math.Max(0, room.Objects.Length - 4));
        var hidden = 0;
        for (var i = first; i < end; i++)
        {
            var page = pages[i].ToArray();
            var at = page.AsSpan().IndexOf("MDL"u8);
            if (at < 0 || Hide(page.AsSpan(at), textures) is not (> 0 and var n))
                continue;
            hidden += n;
            pages[i] = page;
        }
        if (hidden == 0)
            return room;
        var builder = room.ToBuilder();
        builder.Models = RdxPageList.FromPages(room.Models.BaseOffset, pages, 64);
        return builder.ToFile();
    }

    /// <summary>
    /// A weapon file (<c>bhReadWeaponData</c>, dread.c: for each hand <c>[size][model][size][textures]</c>,
    /// the textures at the next 64 bytes when the size's top bit is set) with the hands hidden, or
    /// null when it is not one.
    /// </summary>
    public static byte[]? HideInWeapon(byte[] file, IReadOnlySet<string> textures)
    {
        var result = (byte[])file.Clone();
        var hidden = 0;
        var p = 0;
        for (var hand = 0; hand < 2; hand++)
        {
            if (p + 4 > file.Length)
                return null;
            var size = BinaryPrimitives.ReadInt32LittleEndian(file.AsSpan(p));
            p += 4;
            if (size < 0 || p + size + 4 > file.Length)
                return null;
            if (size != 0)
                hidden += Hide(result.AsSpan(p, size), textures);
            p += size;
            var entry = BinaryPrimitives.ReadUInt32LittleEndian(file.AsSpan(p));
            p += 4;
            if ((entry & 0x80000000) != 0)
                p = (p + 63) & ~63;
            p += (int)(entry & 0x7FFFFFFF);
        }
        return hidden == 0 ? null : result;
    }

    private const int ObjectSize = 0x34;    // NJS_CNK_OBJECT; its eval flags come first

    private static HashSet<string> TexturesOf(NjModel model, NjObject o)
    {
        var used = new HashSet<string>();
        var current = "";
        foreach (var chunk in o.Model?.Polygons ?? [])
        {
            if (chunk.Type == NjPolyChunk.TextureType)
                current = model.Textures is { } names && chunk.TextureId < names.Count ? names[chunk.TextureId] : "";
            else if (chunk.Kind == NjPolyKind.Strip)
                used.Add(current);
        }
        return used;
    }
}
