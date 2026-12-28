<p align="center"><img src="bilder/logo.png" width="112" alt=""></p>
<h1 align="center">Klappora</h1>
<p align="center">A modern menu for the Nintendo DS Lite with a SuperCard DSONEi.<br><b>English</b> · <a href="README.de.md">Deutsch</a></p>

![Home, games, cheats, files and the light theme](bilder/uebersicht-en.png)

<p align="center"><a href="video/klappora-en.mp4"><img src="video/vorschau-en.jpg" width="720" alt="Watch the Klappora trailer"></a><br><a href="video/klappora-en.mp4">▶ Watch the trailer (32 seconds, with sound)</a></p>

Klappora replaces the ageing interface of the SuperCard DSONE**i** (and DSONE SDHC) with a fast, tidy system made for two screens. Use it with buttons or the stylus. The original system stays on the card and is always one button away.

The name combines the German *klappen*, to fold, with *aurora*.

## What it does

- **Pick up where you left off:** home screen with a clock, your last game, favourites and recent games
- **Library:** finds every game on the card, with icons, search, filters and covers
- **Wi-Fi transfer:** move files to the card from a phone or computer in the browser, no app needed
- **Cheats:** 761,663 searchable cheats for 4,305 game versions
- **Safe saves:** four save slots per game and an automatic backup before every start
- **Files:** copy, move, rename, multi-select and a trash
- **Your look:** light, dark or by time of day, eight accent colours, your own wallpaper
- **Five languages:** English, German, French, Spanish, Italian
- **Also:** in-menu game guides, PIN lock, power saving, launching other homebrew

> **Status:** version 1.2.0, then still named LumenOS, runs on a real DS Lite with a DSONEi. 1.3.0 mainly brings the new name and has only been tested in an emulator so far. Cards other than the DSONEi and DSONE SDHC are not supported.

## Installation

You need a DS Lite, a SuperCard DSONEi or DSONE SDHC, and a memory card formatted as FAT32. Klappora writes nothing to the SuperCard's own memory.

1. Back up the whole memory card on a computer.
2. Keep the existing `SCFW.SC` somewhere safe and put a copy at `/_klappora/eos/SCFW.SC`. Leave the `_dsone` folder as it is.
3. Extract the package from the **Releases** page to the root of the card. The new `SCFW.SC` replaces the old one.
4. For DS games with cheats: download [nds-bootstrap](https://github.com/DS-Homebrew/nds-bootstrap/releases) and copy `nds-bootstrap-release.nds` to `/_nds/`. Without it, DS games start through the original system.
5. For GBA files: copy `GBARunner2_arm7dldi_ds.nds` to `/_nds/`.

Klappora does not include these programs, any games or the original system.

**At power-on:** hold B to start the original system, hold START to jump into your last game.

**Back to the original:** copy the old `SCFW.SC` back to the root of the card.

**Updating:** back up `_klappora/usrcheat.dat` and `_klappora/programme.ini` if you changed them. `usrcheat.dat` also stores which cheats are switched on. Then extract the new package over the old one.

**Coming from LumenOS:** extract the package the same way. On first start, Klappora takes over everything in `/_lumen`: settings, PIN, favourites, backups, covers, trash and your cheats.

## Cheats

**Games → X → Cheats** lists the entries for a game. X searches, A toggles, Y turns all of them off. The database takes up 60 MB.

- Cheats only work with nds-bootstrap. The original system has its own cheat feature and reads the database from `/_dsone/usrcheat.dat`.
- On the DS Lite, nds-bootstrap accepts at most 7 KB of cheats per game. The percentage in the top right shows how much is used.
- Games are recognised by game code and checksum, so translated or modified versions are often not found.
- A cheat can crash a game or damage a save. Make a copy with **Back up save** first.
- To use a newer edition of the [database](https://gbatemp.net/threads/deadskullzjrs-nds-i-cheat-databases.488711/), copy it to the card as `/_klappora/usrcheat.dat`.
- Codes that bypass copy protection have been removed.

## Transferring files over Wi-Fi

![Transfer on the DS and in the browser](bilder/wlan-en.png)

Open **Extras → Wi-Fi transfer** and choose a network. Then scan the QR code on the top screen with your phone, or open the address shown on a computer and enter the code. Files go both ways, and you can create folders, rename and delete. If the connection drops, the transfer resumes where it stopped, as long as the page stays open and the transfer is still running on the DS.

**The DS Lite does not support WPA, WPA2 or WPA3.** This is a hardware limit. It needs a network without a password or with WEP, on 2.4 GHz:

- **Android:** turn on a hotspot with security set to "None" and the 2.4 GHz band. The phone itself then opens the page.
- **Router:** an open guest network whose devices may talk to each other. This is often blocked by default.
- **iPhone:** its own hotspot always uses WPA and does not work. The phone and the DS can share an open network, though.

On an open network the transfer is not encrypted. The six-digit code keeps strangers away from the card, but not from listening in. Turn the open network off again afterwards. The server only runs while the page is open on the DS. The system files are protected, and deleted or replaced files go to the trash.

## Compared with the original system

| Evolution OS | Klappora |
|---|---|
| File list, copy, cut, paste, delete | **Files** page, plus multi-select, rename, new folder and trash |
| Save slots 0–3 | game menu (X) → save slot |
| Save size / type | detected automatically, can be set in the game menu |
| Cheats | game menu → Cheats, works with nds-bootstrap |
| Text guides | game menu → Read guide (`Game.txt` next to `Game.nds`), remembers your place |
| In-game menu, hotkey | nds-bootstrap's menu, configurable buttons |
| Language, brightness, skins | 5 languages, 4 levels, light/dark, 8 colours, your own picture |
| Start the GBA cartridge | Extras |
| TXT, BMP | built in |
| DPG video, plugins | with a program of your choice, set in `/_klappora/programme.ini` |

**Only in the original system:** real-time save and load, slow motion, GBA link and rumble, the download-play patch, SD speed and the clean/patch modes. These features are part of its closed game core. It opens from the game menu or Extras in the game's folder, where you pick the game once more.

## Building

`./build.sh` uses an installed [BlocksDS](https://blocksds.skylyrac.net) or its Docker image and creates `build/Klappora-<version>.zip`.

| Folder | Contents |
|---|---|
| `starter/` | small `SCFW.SC` that loads the menu or the original |
| `source/`, `arm7/` | the menu (`BOOT.NDS`) |
| `web/` | the page for Wi-Fi transfers |
| `loader/`, `common/` | launching other NDS programs with a DLDI driver |
| `tools/` | generators for fonts, icons, logo and the cheat database |
| `test/` | headless melonDS runner, test card and Wi-Fi checks |

The code and its comments are in German. Issues and pull requests in English or German are welcome. Please include your card model, the version (Extras → About Klappora) and what you did last. Do not post games or links to them.

## Legal

Klappora is an independent hobby project. It is not affiliated with, endorsed or supported by Nintendo, the maker of the SuperCard or any other company named here. Nintendo DS, Game Boy Advance, SuperCard and all other trademarks belong to their owners and are used only to describe compatibility.

The project contains no games, no firmware and no codes that bypass copy protection. Only use software and games you have the rights to. Use at your own risk, without any warranty. The games in the screenshots are made up.

**Licence:** GPL-3.0-or-later, see [LICENSE](LICENSE). Bundled components and the cheat database have their own licences: [LIZENZEN.md](LIZENZEN.md).
