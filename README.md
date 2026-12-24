# More Saved Outfits and Rename

GTA VI single-player mod (VISE plugin), for game v1.0.2.1.

![More Saved Outfits and Rename](screenshots/cover.png)

**Download:** see [Releases](../../releases) (`More-Saved-Outfits-and-Rename-1.2.0.zip`, with checksums).

![Saved Outfits menu: typed names, 31/31 outfits created](screenshots/saved-outfits.jpg)

![RENAME window: type any name](screenshots/rename-window.jpg)

The wardrobe only holds 10 saved outfits per character, and RENAME only offers a
list of ready-made names. With this mod:

  * Each character can have up to 31 saved outfits: you choose, from 10 to 31
    (20 by default). They sit in the game's own Saved Outfits menu, and you save,
    wear, rename and delete them like the first 10.
  * RENAME opens a window in the style of the game's own menus, where you type
    any name you want (24 characters, accents included).
  * Works with your existing save and for both Jason and Lucia.

Everything happens in memory while the game runs. No game file is modified, and
this download contains no game files, code or assets.

## Read this first

Outfits number 11 and up only exist while the mod is there. If you remove the mod,
or lower the number, the game drops the outfits above the limit the next time it
saves. Back up your save before installing, and before removing.

## Requirements

  * GTA VI v1.0.2.1, played on PC with a runner that loads VISE.
  * VISE with its ViceHook.dll (it is in the VISE package). Tested with VISE 0.9.0,
    0.9.7 and 0.9.8. The Luau runtime is not needed.
  * A keyboard, to type names.
  * Your own copy of the game.

Tested in game on LMB, VODKA and larp 1.4. Not tested on other runners yet:
feedback welcome.

## Install

Easy way:

1. Close the game and extract the whole zip anywhere.
2. Double-click Install.cmd. It looks for your LMB and VODKA installs (and other
   VISE runners), shows which ones have VISE, and installs where you choose.
   If yours is not listed, pick [B] and select the folder that contains
   vise_core.dll (VODKA: the vodka.exe folder; LMB: the bin folder).
   The installer is a plain PowerShell script (installer\install.ps1): it only
   copies the 2 files below, nothing else. On update it keeps your settings.

By hand:

1. Close the game.
2. Find your VISE folder: the one that contains vise_core.dll and plugins\
   (LMB: the bin folder; VODKA: the vodka.exe folder).
3. Copy the "plugins" folder from this zip into it, so you get:
   ```
   plugins\saved_outfits.asi
   plugins\saved_outfits.txt
   ```

## Settings

plugins\saved_outfits.txt:

```
saved_outfits=20      from 10 to 31 (31 is the most the game's save can hold)
rename=1              1: type any name. 0: the game's own list of names
```

Restart the game after changing them. Raise the number whenever you want; before
lowering it, read the warning above. Only want the free names? Use saved_outfits=10.

## Renaming

Wardrobe > Outfits > Saved Outfits, pick an outfit, press RENAME, type, then:

```
Enter    save the name    (controller: A / Cross)
Esc      cancel           (controller: B / Circle)
empty    back to "Outfit 1, 2, 3..."
```

Not allowed: `~ < > { } \ %`   (the game could read them as codes)

You can paste a name with Ctrl+V. Backspace never closes the window while there
is text; once the name is empty, your Back key closes it.

The window is in the game's language: English, French, German, Italian, Spanish
and Portuguese. In any other language it is in English.

Your names are in plugins\saved_outfits_names.txt. The save game only holds a
number for each name, so keep this file with your saves: without it, the outfits
you renamed all show as "Outfit". Nothing else is lost.

## Uninstall

Back up your save first (see the warning at the top). Close the game, run
Install.cmd, pick your install and choose [R]emove. Or delete by hand
plugins\saved_outfits.asi, .txt and .log.
saved_outfits_names.txt is kept, in case you install the mod again. Without the
mod, outfits you renamed may show an empty name: rename them with the game's list.

## Files and logs

```
plugins\saved_outfits.asi         the plugin (C++, source in src\)
plugins\saved_outfits.txt         your settings
plugins\saved_outfits_names.txt   the names you typed, written by the plugin
plugins\saved_outfits.log         log, written by the plugin
```

If something does not work, saved_outfits.log says what was found and changed.
The plugin checks every place before writing; if the game is not the version it
expects, or another mod changed the same place, it leaves that part alone and
says so in the log.

## How it works

  1. The game has a list of named places for saved outfits, 10 of them. The plugin
     adds its own to the list each time the game builds it. The game then saves and
     loads them like the others.
  2. Four game scripts check "is this a saved outfit?" against those 10 names. The
     plugin makes them accept the new ones, once the scripts have fully loaded.
  3. Each row of the menu is an item of the game's catalogue. The plugin asks the
     game which catalogue is in use (another mod may have replaced it), adds rows
     to it in memory and answers for them. It does so where the game asks for an item,
     not in the shared function itself, so that mods which take their own hook off
     and put it back there (ExtendedShops with VISE 0.9.5 or newer) cannot remove it.
  4. The game stores a name as a number, never as text. A typed name gets a new
     number, and the plugin gives the text when the game looks that number up.

## Known limits

  * Only works with game version 1.0.2.1.
  * On a controller, A / Cross and B / Circle close the RENAME window, but the name
    is typed on the keyboard, and the window only shows Enter and Esc.
  * Other mods still see the keys you type in the RENAME window: a mod with a
    letter as its shortcut may react.
  * Known problem: with frame generation on, and no other mod that draws through
    VISE (Kerosene and Hair Control do), the RENAME window can be invisible and
    still hold your keys. Esc should close it (not tested in game). If you get
    this, set rename=0: RENAME then opens the game's own list of names.
  * On some setups VISE cannot read the game's texts. An outfit with one of the
    game's ready-made names then opens with an empty box: type a name, or press
    Enter to leave it as it is.
  * Mods that change the wardrobe's saved outfits, or the "shared" script in the
    same places, may conflict. Tested together with Extended Trunk Outfits,
    Kerosene, Wardrobe Studio 1.0.8 (needs version 1.0.1 or newer of this mod) and
    ExtendedShops 1.3.0 (needs version 1.1.1 or newer of this mod).
  * With ExtendedShops 1.3.0, some saved outfits were emptied when the wardrobe
    was opened, in my tests. It happens without this mod too
    ([reported](https://github.com/iMex6K/ExtendedShops/issues/829)). Back up your save.

## Building from source

Visual Studio 2022 (x64 tools): run `src\build.bat`, which produces
saved_outfits.asi. sites.h lists the script places: no game bytes, only hashes of
the original bytes (to recognise each place) and the bytes the mod writes.

## Thanks

To JGtm, for the RENAME window in the game's language, for the fixes to accents,
Caps Lock and Ctrl+V, for the idea of giving it the look of the game's menus, and
for the controller buttons (#7) and keeping the name when nothing changed (#8).

To WorstPirateYouEverSeen, for the report and logs on ExtendedShops (#6).

## Disclaimer

Fan-made, free, single-player only. Do not use online. Not affiliated with or
endorsed by Rockstar Games or Take-Two Interactive. Grand Theft Auto and GTA VI
are trademarks of Take-Two Interactive. Use at your own risk.

License: MIT (see [LICENSE](LICENSE)). Parts of input_shield.h come from Kerosene, also
MIT (see [THIRD-PARTY.txt](THIRD-PARTY.txt)).
