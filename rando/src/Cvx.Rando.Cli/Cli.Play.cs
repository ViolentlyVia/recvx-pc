using System.Runtime.InteropServices;
using Cvx.Formats;
using Cvx.Rando.Data;
using Cvx.Rando.Items;
using Cvx.Rando.Setup;

namespace Cvx.Rando.Cli;

/// <summary>
/// <c>play</c>: what the game's own RANDOM GAME menu runs (pc_rando_menu.c). It makes a new seed,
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

            for (var attempt = 1; ; attempt++)
            {
                var seed = options.Get("seed") is { } s ? int.Parse(s) : NewSeed(game);
                var settings = ReadSettings(options, seed);
                GenerationResult result;
                try
                {
                    result = Generator.Generate(settings, RandoData.Load(), rooms, progress, library, null);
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
