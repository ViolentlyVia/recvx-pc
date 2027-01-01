# Biorand++

## Unreleased
- CV:X: a character with another look no longer keeps the old hands. The game's hands are models of
  their own, hung on the wrists in scenes and part of every weapon; they showed through the new ones
  (Rodrigo's glove in the middle of somebody else's arm). What the hands hold stays. New seeds only.

## 1.3.0
- CV:X: the game's RANDOMIZER pages have the look of its new menus. The randomizer is the same.

## 1.2.1
- The version is the port's from here on (there is no 1.1).
- CV:X: the game's own title menu has RANDOMIZER, with BioRand's settings: presets, items, starting
  items, enemies, doors, music, and which characters can turn up. It runs cvx-rando-cli.
- CV:X: some pickups had another item's texture (a green herb that looked like the Lugers).
- cvx-rando-cli: `play`, `characters`, and options for the item mix, weapons, starting weapons
  and who can turn up. It needs about half the memory it did.

## 1.0.1
- CV:X random items: with a custom item pool, the random starting inventory only gets weapons
  ticked there (an unticked sniper rifle could still be a starting weapon).
- A new seed could not clear the random run's saves when OneDrive had made their folder
  read-only ("Access to the path is denied").

## 1.0.0
- Dark mode: the whole window, with a dark title bar. It follows Windows until you use the
  Dark mode toggle in the settings (Window); then your choice stays.
- cvx-rando-cli `generate --out <dir> --check`: plays the seed through and reads the written
  folder back (every pickup holds the item the logic put there, every door of the layout is in
  rando_doors.txt and none leads out of the run, the starting items are the ones the logic
  used); `generate` also prints the seed's share code.

## 0.9.95
- CV:X: every seed's title screen is BioRand's CV:X art, with the Biorand++ version at the top
  left (without a BioRand folder the title stays the game's).
- CV:X: with Change Player Character, the status screen shows the character's face (BioRand's
  portrait) and name.
- CV:X: more of Claire's and Chris's lines take their new character's voice (her answers to
  Rodrigo in the cell among them); a few lines' speakers corrected.
- CV:X random doors: RM_3150's gate stays open, so the way back through it is never cut off.
- CV:X random items: no key item in RM_9290's spot that never shows, or in Claire's cell, which
  stays shut once she leaves the first room; RM_9290's two spots behind the gate need the
  Crystal, as the gate does.

## 0.9.94
- CV:X: BioRand's "Change Player Character": Claire and Chris become BioRand characters (Random,
  or one you pick for each): their cutscene and gameplay models, their lines and their pain
  and death sounds. Converted players no longer blink into Claire or keep her ponytail.
- CV:X: NPCs that take a BioRand character's look speak with that character's voice (BioRand's
  clips; the subtitles keep the game's words).

## 0.9.93
- CV:X random doors with Claire start as a new game does: the opening, Claire waking in the
  cell and Rodrigo letting her out. The cell's door, the first of the game, is the first random
  door. Chris's runs keep their start. Every random-door seed gets a new layout.
- CV:X random doors: no layout where a door lets you into rooms you cannot get back out of with
  the keys you have (a door locked on one side only).
- Biorand++ gives back the memory a seed used once it is written (it stayed at about 5 GB).

## 0.9.92
- Biorand++ now ships with recvx-pc and has its version (0.9.92); it lives in recvx-pc's
  rando folder.
- CV:X random doors: the rooms the run reaches always lead back with the keys you have (seed
  985463 could walk into RM_9320 by the open side of its jewel door and not get out).
- CV:X: doors of the run's rooms that would lead out of the run are locked; bats count for the
  enemy sliders; a key is not placed in a room that only arms its lock when you enter.

## 0.2.0
- BioRand's window (3.3.2), with Resident Evil 1, 2 and 3 on BioRand's own randomizer, and
  Resident Evil Code: Veronica X on the CVX Randomizer for recvx-pc.
- CV:X: items (shuffle or a custom mix), starting inventory, enemies, random doors (one
  character, 1-4 segments), music from BioRand's other games, BioRand's title calls, NPC looks
  and voices, and BioRand's characters as NPC looks. Seeds are shared as CVX1- codes.
- CV:X enemies as in BioRand: a slider per kind, and random enemy placements (how many rooms
  have enemies, how many on average, save rooms or not).
- BioRand's data (for RE 1-3) and its music and characters (for CV:X) are read from BioRand's
  folder, set in the settings.
