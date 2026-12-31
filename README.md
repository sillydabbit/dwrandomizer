# Dragon Warrior Randomizer - dabbit edition #

This is an unofficial fork of [mcgrew's Dragon Warrior Randomizer](https://github.com/mcgrew/dwrandomizer),
built on its 3.0.4 code. It adds a few new options, a spoiler log with an optional map, 53 more
hero sprites from the community, five more ending songs and a bigger end-of-game stats screen,
and keeps everything else from the main randomizer exactly as it was. If you want the official,
tuned experience, use [dwrandomizer.com](https://dwrandomizer.com/release).

**Generate a seed here: [sillydabbit.github.io/dwrandomizer](https://sillydabbit.github.io/dwrandomizer/)**, or
download the Windows app from the [latest release](https://github.com/sillydabbit/dwrandomizer/releases/latest).
The new options are mixed into the tabs where they fit best (Gameplay, Features, Shortcuts,
Challenge, Cosmetic). The title screen of every ROM it makes reads `DABBIT EDITION 1.4.0`.

For races, have everyone generate their seed on the same site - a ROM from this edition and one
from the main randomizer won't match once any of the new options is on. Compare checksums before
you start.

## New features ##

#### Stair Shuffle: Hard Mode ####
*Gameplay tab, under Stair Shuffle*

Cave entrances can lead to any floor of any dungeon instead of their own first floor. Charlock's
underground floors are included, but never its throne room or top floor (unless Short Charlock is
on). Every chest stays reachable, and the Dragonlord can still be reached from Charlock. The
spoiler log says which floor each entrance lands on.

It only applies when the stairs are shuffled: it's greyed out unless Stair Shuffle is on, and it
does nothing if a random Stair Shuffle rolls off. Based on mcgrew's unreleased Stair Shuffle
rework.

#### Progressive Equipment ####
*Challenge tab*

Weapons, armor and shields have to be bought in order: a shop will only sell you the next one up
from what you're wearing. If you try to skip ahead, the shopkeeper tells you which one you need
first. Every tier is guaranteed to be on sale somewhere, so the chain is never broken. With Random
Weapon Prices on, prices still rise tier by tier.

Erdrick's Sword and Erdrick's Armor follow the same rule - you need the Flame Sword and Magic
Armor first - and neither will ever be in the Tantegel Throne Room.

#### Oops All Treasure Guards ####
*Challenge tab*

Treasure Guards, turned all the way up: chests and search spots with items will have a mid-level
monster guarding them, not just the important ones. Step on the tile and you fight.
Beat a guard and it stays beaten; run away and you're put back on the tile you came from.

Never guarded: the chests in Tantegel's Throne Room (where you start), the Staff of Rain chest, and
any spot with nothing in it. The game's own encounter tiles (like the one at Hauksness) work as
they always have. Takes over from the regular Treasure Guards option when both are on.

Fights can now happen in towns, which the original game never does. Townspeople finish their
step before the fight starts, so they don't walk out of step afterwards.

#### Move Rainbow Bridge ####
*Challenge tab*

You can walk into Charlock from the start, like in Open Charlock, but the first bridge on the
Dragonlord's floor is gone. You still have to collect the quest items and use the Rainbow Drop at the gap
in the garden to bring it back and reach him.

This puts nearly all of Charlock's chests in play: the Stones, the Harp and Erdrick's Token can be in any of
them, so you may have to go in early. They are never in the beach chest behind the missing bridge, though
Erdrick's Sword or Armor still can be. It works with Short Charlock and Stair Shuffle. Open Charlock takes
the Rainbow Drop out of the game, so this does nothing with it on.

#### Guaranteed Gold Grind ####
*Shortcuts tab*

Guarantees a gold chest inside Tantegel Castle, so the classic gold grind - fill your chest list
somewhere, die, and reopen the castle's gold chests as often as you like - is always available
early. It never depends on a chest in Charlock. With Random Chest Locations on, the gold chest can
be in another room of the castle instead of the treasury.

#### Permanent Radiant ####
*Features tab*

At least a 7x7 area is always lit in dungeons, like a permanent RADIANT. Using a torch won't dim
it. When spell learning is randomized, RADIANT is taken out of the spells you can learn (the same
way Permanent Repel handles REPEL).

#### Tablet Cave Torch ####
*Features tab*

At least a 3x3 area is always lit in Tablet Cave (Erdrick's Cave), and only there - other caves are
unaffected. With Stair Shuffle on, the free light stays in Tablet Cave rather than following you
into a connected dungeon. Permanent Torch and Permanent Radiant both override this option.

#### Auto Save ####
*Features tab*

Saves your game to the third adventure log every 16 steps, so a hardware issue or a power failure
costs a few seconds of play instead of everything since your last visit to the King. To pick the game back up,
continue from **AUTO SAVE** on the adventure log menu. You start in Tantegel, as with any other save,
and the King goes back to saving in your own log, as always. If you were cursed, he turns you out of
the castle.

**Continuing from AUTO SAVE costs half your gold**, so that switching the power off isn't a free way
home after a gold grind. It doesn't count as a death. Your HP, MP, experience and items come back as they were, and continuing
from your own log is still free. The **OTHER STATS** page at the end shows **AUTO SAVE** and how many
times you continued from it, in place of your level. If you never did, the page doesn't change.

The third log is taken by the auto save, so new games can only use the first two, and the auto save is
always of the last game you played. It doesn't change the seed: everything is in the same place and the
checksum matches with it on or off. Inspired by and picked up from mcgrew's unreleased autosave feature.

#### Winter Theme ####
*Cosmetic tab*

Covers the world in snow. It's only a different look: the seed and the checksum are the same with it on
or off, and it can be combined with Alternate Theme.

Two issues with the original patch are fixed here: custom hero sprites keep their own colors, including
one already patched into your ROM, and the water and ice stay the right color after you use the Rainbow
Drop.

#### Alternate Theme ####
*Cosmetic tab*

New graphics for the forests, doors, barriers, shop and inn signs, town walls and a few other parts of
the map - the same tileset several community members already use. It's only a different look: the seed and
the checksum are the same with it on or off, and it can be combined with Winter Theme.

#### Longer flag strings ####
*Always on*

Flag strings can now be 32 characters instead of 24. The old 24 had almost no room left for new options;
the longer string fits Auto Save, Move Rainbow Bridge and the two themes, and leaves room for more. It only
gets longer when one of those is on, and your old flag strings still work.

#### Spoiler Log ####
*Cosmetic tab*

Also downloads `DWRando.<seed>.<flags>.spoiler.txt` with the ROM: where every key item is, every
chest and search spot (and what guards it), the entrances, shops, hero stats, enemies and encounter
tiles. Handy for practice, testing, or settling "where was the harp?".

It's built so it can't be used to cheat a race: a seed with the spoiler log on is a **different
game** from the same seed with it off (different checksum), the title screen says **SPOILERS**,
and the option is part of the flags, so it shows up in shared links.

#### Generate Map ####
*Cosmetic tab, needs Spoiler Log*

Also downloads `DWRando.<seed>.<flags>.map.png` with the spoiler log. It shows the whole overworld
in the game's own graphics:

- every castle, town and cave labeled, along with what's behind it;
- each encounter zone numbered, with a key of its monsters;
- the search spot circled with its coordinates.

The seed, flags and checksum are printed along the bottom.

It's greyed out until Spoiler Log is ticked, and off by default. It's part of the flags, so a shared
flag string or link turns it on or off for everyone, but it doesn't change the game: the seed plays
the same and the checksum matches with it on or off (only the flags printed on the title screen
differ). The map is only ever drawn for the ROM you just generated, and only if that ROM was made
with the spoiler log on.

#### Expanded stats screen ####
*Always on*

After the credits, three new pages join the stats loop:

- **KEY ITEMS / TIME** - each key item you found and the play time you first picked it up, in the
  order you found them. Your route through the seed, at a glance. When the seed has Magic Keys,
  the **Magic Key** is listed too. The recorded time is when you first leave the throne room
  holding a key. If you leave without one, it's when Magic Key first lands in your inventory. The
  page holds ten rows, so if you picked up all eleven items, the Fighter's Ring is left off.
- **SPELL / LEVEL / TIME** - each spell you learned, the level you learned it at, and when.
  Spells learned at the same level share one time, shown once on the first of them.
- **OTHER STATS** - the original stats plus **Steps** and the **Level** you finished at (or **AUTO
  SAVE**, if you ever continued from the [auto save](#auto-save)).

The Play Time on that page now shows every hundredth of a second; the original could only show 59
of the 100.

![KEY ITEMS / TIME](docs/images/stats-key-items.png)
![SPELL / LEVEL / TIME](docs/images/stats-spells.png)
![SPELL USAGE / OTHER STATS](docs/images/stats-other.png)

#### More ending music ####
*Always on*

Five more songs join the music the credits and stats screens pick from, now 24 in all:
**Ocean Waves**, **Inner Mountains** and **Tower in the Sky** from *Crystalis*, and the ending
themes of *The Legend of Zelda* and *Zelda II: The Adventure of Link*. Each one loops cleanly,
and the Zelda ending plays its opening once before looping. As before, the song is picked at
random each time you generate a ROM; it isn't part of the seed or the flags.

## Fixed in this edition ##

These bugs from the main randomizer are fixed here:

- **Rare unbeatable seeds:** Rimuldar could be placed where it can't be reached without a key you
  can't get.
- **Generation could hang** on some seeds, most often with Random Map off or on a very small map.
- **Repel in Dungeons was always on,** whether or not the option was ticked.
- **"searched" text glitch:** with Fast Text on, searching on a chest could print a cut-off line
  with a stray "4".
- **NPCs could walk out of step** after a Treasure Guards fight in a town.
- **Play Time hundredths:** the ending's Play Time could only show 59 of the 100 hundredths of a
  second.
- **Flash carts** couldn't open their in-game menu on the credits and stats screens.
- **OUTSIDE in Charlock with Stair Shuffle** could put you back on the throne room's stairs instead
  of outside Charlock, once you had climbed those stairs.
- **Missing chests:** with Random Chest Locations or rotated dungeons on, opening one chest could hide
  another at the same position on a different map until you went back to the overworld.
- **Chests that could never be opened:** with Random Chest Locations and rotated dungeons on, a chest
  rotated into a dungeon's top-left corner always looked opened, so its item could not be taken.
- **Continuing a save while cursed:** the King now turns you out of the castle, as he already did when you
  died or walked back in. Before, a hero who put on a cursed item inside Tantegel and saved could reload
  in the throne room and roam the castle freely.

## Known Issues ##

- **Dabbit edition ROMs and main-randomizer ROMs aren't interchangeable for races** (see above).
- **The Windows app is unsigned,** so Windows SmartScreen warns the first time you run it
  (More info, then Run anyway). There's no Linux or Mac build yet - use the web version.

## Credits ##

Please don't report dabbit edition problems to the main randomizer.

Built on the work of **mcgrew** and the Dragon Warrior Randomizer contributors. The "dabbit
edition" lettering uses **Annifont** by Annie de la Vega (freeware, non-commercial).

The 53 hero sprites added in this edition are by **Angel FM**, **sillydabbit**, **Zatrex17**,
**Dwedit** and **HoodyTwoShoes** - thank you. Most were made with **Avodroc42**'s sprite tool.

The Winter Theme is by **Cyberdark86**, with thanks to **Angel FM** and friends.
