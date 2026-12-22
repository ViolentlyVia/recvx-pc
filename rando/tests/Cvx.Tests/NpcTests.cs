using Cvx.Formats;
using Cvx.Formats.Rdx;
using Cvx.Rando;
using Cvx.Rando.Data;
using Cvx.Rando.Items;
using Cvx.Rando.Npcs;

namespace Cvx.Tests;

public class NpcTests
{
    private static readonly RandoData Data = RandoData.Load();

    [Fact]
    public void TheCastLeavesClaireAndChrisAlone()
    {
        // the NPC shuffle never takes their cutscene models (91, 92): only the players' own
        // option changes them (Data.Npcs.Players)
        var types = Data.Npcs.Characters.SelectMany(c => c.Types).ToList();
        Assert.DoesNotContain(91, types);
        Assert.DoesNotContain(92, types);
        Assert.Equal(types.Count, types.Distinct().Count());
        Assert.Equal(new[] { 91, 92 }, Data.Npcs.Players.SelectMany(p => p.Types).Order());
        var voices = Data.Npcs.Characters.Concat(Data.Npcs.Players).Select(c => c.Voice).ToHashSet();
        Assert.All(Data.Npcs.Voices.Values.SelectMany(d => d.Values), v => Assert.Contains(v, voices));
    }

    [GameDataFact]
    public void EveryoneTakesAnotherLookAndVoice()
    {
        using var rooms = RoomArchive.Open(TestData.Open());
        var looksOf = Data.Npcs.Characters.ToDictionary(c => c.Name);
        foreach (var seed in new[] { 1, 2 })
        {
            var patcher = new ItemPatcher(Data, rooms);
            var result = new NpcRandomizer(Data, rooms, Rng.For(seed, "npcs")).Apply(patcher);
            Assert.All(result.Looks, x => Assert.NotEqual(x.Key, x.Value));
            Assert.Equal(result.Looks.Count, result.Looks.Values.Distinct().Count());
            Assert.Empty(result.KeptRooms);

            // each swapped line now has a line of the character whose look the speaker took
            var speaker = Data.Npcs.Voices.SelectMany(d => d.Value.Select(v => ((int.Parse(d.Key), v.Key), v.Value))).ToDictionary(x => x.Item1, x => x.Value);
            foreach (var v in result.Voices)
            {
                var who = Data.Npcs.Characters.Single(c => c.Voice == v.Speaker).Name;
                Assert.Equal(looksOf[result.Looks[who]].Voice, speaker[(v.FromDisc, v.FromEntry)]);
            }

            // and the rooms' entries have the new look's model
            var changed = patcher.ChangedRooms;
            foreach (var id in result.ChangedRooms.Take(8))
            {
                var after = RdxEnemyLayout.Read(changed[id]);
                Assert.True(after.IsConsistent, $"{id}");
                foreach (var e in after.Enemies)
                {
                    var who = Data.Npcs.Characters.FirstOrDefault(c => c.Types.Contains(e.Type));
                    if (who == null)
                        continue;
                    var look = looksOf[result.Looks[who.Name]].Look.Split(':');
                    var donor = RdxEnemyLayout.Read(rooms.ReadRoom(RoomId.ParseName(look[0]))).Enemies[int.Parse(look[1])];
                    Assert.True(e.Model.Span.SequenceEqual(donor.Model.Span), $"{id} enemy {e.Index}");
                }
            }
        }
    }

    [Fact]
    public void PlayersBecomeSomebodyOfTheList()
    {
        var library = new Cvx.Rando.Npcs.CharacterLibrary
        {
            Directory = "",
            Characters = new[] { "claire.recv", "hunk.re2", "jill.re3", "leon.re2" }.Select(id => new Cvx.Rando.Npcs.LibraryCharacter(id, "", null)).ToList(),
        };
        for (var seed = 0; seed < 50; seed++)
        {
            var settings = new Cvx.Rando.RandoSettings { Seed = seed, RandomPlayers = true, PlayerCharacters = ["claire.recv", "jill.re3"] };
            var looks = Cvx.Rando.Generator.PlayerLooks(settings, library);
            Assert.Equal("jill.re3", looks["Claire"]);      // never herself
            Assert.Equal("claire.recv", looks["Chris"]);    // nobody twice while others are left

            looks = Cvx.Rando.Generator.PlayerLooks(settings with { ClaireLook = Cvx.Rando.RandoSettings.OriginalLook, PlayerCharacters = ["leon.re2"] }, library);
            Assert.False(looks.ContainsKey("Claire"));
            Assert.Equal("leon.re2", looks["Chris"]);
        }
    }

    [GameDataFact]
    public void ExcludedCharactersGiveNobodyTheirLook()
    {
        using var rooms = RoomArchive.Open(TestData.Open());
        var result = Cvx.Rando.Generator.Generate(new Cvx.Rando.RandoSettings { Seed = 5, RandomNpcs = true, NpcExcluded = ["steve", "Alfred", "Alexia"] },
            Cvx.Rando.Data.RandoData.Load(), rooms);
        var looks = result.Npcs!.Looks;
        Assert.All(looks.Values, l => Assert.Contains(l, new[] { "Wesker", "Rodrigo" }));
        Assert.All(looks, x => Assert.NotEqual(x.Key, x.Value));
    }
}
