using System.Runtime.InteropServices;
using Cvx.Formats;
using Cvx.Rando.Data;
using Cvx.Rando.Items;
using Cvx.Rando.Setup;

namespace Cvx.Rando.Cli;

/// <summary>
/// <c>play</c>: what the game's own RANDOMIZER menu runs (pc_rando_menu.c). It makes a new seed,
/// and only when that is complete makes it the active one, as the app's Generate button does.
/// The game shows the last line written here, so each line says what is going on.
/// </summary>
internal static partial class Cli
{
    /// <summary>From this line on the game no longer offers to cancel (pc_rando_menu.c knows it).</summary>
    private const string Committing = "Finishing...";

    /// <summary>Seeds tried when one has no room for the key items.</summary>
    private const int Attempts = 5;

    private sealed class LineProgress : IProgress<string>
    {
        public void Report(string value) => Console.WriteLine(value);   // in order, unlike Progress<T>
    }

    private static int Play(Options options)
    {
        var game = new GameFolder(options.Require("game"));
        var data = options.Get("data") ?? game.DataDirectory;
        var partial = Path.Combine(game.Directory, GameFolder.RandoFolder, ".partial");

        // the player cancelled, or closed the game: leave no half-written seed (about 750 MB)
        using var stop = PosixSignalRegistration.Create(PosixSignal.SIGTERM, _ =>
        {
            TryDelete(partial);
            Environment.Exit(130);
        });

        try
        {
            Console.WriteLine("Reading the game's rooms...");
            GameFolder.DeleteFolder(new DirectoryInfo(partial));
            using var rooms = RoomArchive.Open(new GameData(data));
            var progress = new LineProgress();
            var library = Cvx.Rando.Music.MusicLibrary.Find(options.Get("biorand"), AppContext.BaseDirectory, game.Directory);

            var characters = Cvx.Rando.Npcs.CharacterLibrary.Find(options.Get("biorand"), AppContext.BaseDirectory, game.Directory);

            for (var attempt = 1; ; attempt++)
            {
                var seed = options.Get("seed") is { } s ? int.Parse(s) : NewSeed(game);
                var settings = ReadSettings(options, seed);
                GenerationResult result;
                try
                {
                    result = Generator.Generate(settings, RandoData.Load(), rooms, progress, library, characters);
                }
                catch (ItemPlacementException) when (attempt < Attempts && !options.Has("seed"))
                {
                    continue;
                }

                Generator.WriteMod(result, rooms, partial, progress);

                Console.WriteLine(Committing);
                game.Activate(partial, seed);
                Console.WriteLine($"Seed {seed} is ready");
                return 0;
            }
        }
        catch (Exception ex) when (ex is not (ArgumentException or FileNotFoundException or InvalidDataException or FormatException))
        {
            TryDelete(partial);
            var memory = ex is OutOfMemoryException || (ex as AggregateException)?.Flatten().InnerExceptions.Any(x => x is OutOfMemoryException) == true;
            Console.WriteLine(memory ? "error: Not enough free memory. Close other programs and try again." : $"error: {ex.Message}");
            return 1;
        }
    }

    /// <summary>
    /// <c>characters</c>: BioRand's characters for the game's menu, a line each: id, name, game
    /// (tabs between), the games in the order they came out and this one first.
    /// </summary>
    private static int ListCharacters(Options options)
    {
        string[] games = ["recv", "re1", "re2", "re3", "re0", "re1r", "resurv", "reout", "re4", "re5", "rerev1", "re6", "rerev2", "re7", "re2r", "re3r", "re8", "re4r"];
        static string Game(string id) => id[(id.IndexOf('.') + 1)..].Split('$')[0];
        int Order(string id) => Array.IndexOf(games, Game(id)) is var i && i < 0 ? games.Length : i;

        var library = Cvx.Rando.Npcs.CharacterLibrary.Find(options.Get("biorand"), AppContext.BaseDirectory, options.Get("game"));
        foreach (var c in (library?.Characters ?? []).OrderBy(c => Order(c.Id)).ThenBy(c => Game(c.Id), StringComparer.Ordinal).ThenBy(c => c.Id, StringComparer.Ordinal))
        {
            var name = c.Id == "ladyhunk.rerev1" ? "Lady Hunk" : c.Id == "williamg1.re2" ? "William G1" : c.Name[..c.Name.IndexOf(" (", StringComparison.Ordinal)] + (c.Id.Split('$') is [_, var variant] ? $" {variant}" : "");
            Console.WriteLine($"{c.Id}\t{name}\t{Cvx.Rando.Music.MusicLibrary.DisplayName(Game(c.Id))}");
        }
        return 0;
    }

    /// <summary>A seed without a folder: the active one's files are in use by the game.</summary>
    private static int NewSeed(GameFolder game)
    {
        int seed;
        do
            seed = Random.Shared.Next(0, 1_000_000);
        while (Directory.Exists(game.SeedDirectory(seed)));
        return seed;
    }

    private static void TryDelete(string directory)
    {
        try
        {
            GameFolder.DeleteFolder(new DirectoryInfo(directory));
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            // the next seed removes it
        }
    }
}
