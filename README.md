# NookStop Public Beta 1.05

NookStop is an independently developed Nintendo Switch homebrew toolkit for **Animal Crossing: New Horizons**. It brings together island and player information, save-data utilities, editing tools and quality-of-life features in one application.

## Features

- **Save and player tools** — view and edit Bells, bank savings, Nook Miles, tickets, inventory, home storage and other player data.
- **Villagers and recipes** — browse island residents and learned DIY recipes, with villager management tools.
- **Island Data** — inspect island information, passports, visitors and player houses; manage achievements, reactions and turnip history.
- **Museum** — view and manage fossil, art, fish, insect and sea-creature donations.
- **Island Map Editor** — edit island items, buildings, terrain and acres.
- **Catalogue** — receive catalogue lists over local Wi-Fi and browse imported lists.
- **Backups and Island Dumper** — manage save backups, create an Island Dumper template, dump an island you are visiting and restore a completed dump.
- **Themes and settings** — choose visual themes and adjust animations, clock, music, sounds, contrast and automatic backups.
- **Online updates** — check GitHub releases, view release notes and download/install compatible updates from within NookStop.

Lists now support touch swipe scrolling, with scrollbars to show when more entries are available.

## Island Dumper

Before using the Island Dumper, you **must create a dump template from your own save**:

1. Close Animal Crossing: New Horizons completely.
2. Open NookStop and go to **Backups → Make dump template**.
3. Confirm and allow NookStop to copy and check your save.
4. Start Animal Crossing, visit the island you want to dump, then open NookStop from the Album.
5. Follow the Island Dumper screen.

Templates are stored in `sdmc:/switch/nookstop/dump_template/`. Completed dumps are stored in `sdmc:/switch/nookstop/dumps/`. To restore a dump later, close the game and choose **Backups → Restore a dumped island**.

The template is made from your own save and contains your player data. **Do not share the `dump_template` folder.** Create a fresh template if your own save changes. The live dumper requires the console's `dmnt:cht` cheat-service module and supports the Animal Crossing 3.0.x game layout.

## 🐾 Adding your own villagers and icons

NookStop doesn't include villager files or pictures. Add your own to these folders on your SD card, creating any that don't exist.

```text
sdmc:/switch/nookstop/
├── Villagers/
│   ├── Cyrano.nhv2
│   └── Cyrano.nhvh2
└── icons/
    ├── villagers/
    │   └── ant00.png
    └── 1234.png
```

### Villagers and houses

To replace or add a villager, you need **both** files in `Villagers/`:

- **Villager:** `.nhv2` or `.nhv`
- **House:** `.nhvh2` or `.nhvh`

Name them after the villager, for example `Cyrano.nhv2` and `Cyrano.nhvh2`.

### Villager icons

Put PNG files in `icons/villagers/`, named with the villager's **internal ID**, not their display name. For example, Cyrano is `ant00.png` and Antonio is `ant01.png`.

The full list of IDs is in [`source/villagers.txt`](source/villagers.txt).

### Item icons

Put PNG files directly in `icons/`, named with the item's ID number (`1234.png`) or its exact item name.
## Installation

1. Download `NookStop.nro` from the [GitHub Releases page](https://github.com/Blutoniumm/NookStop-Public-Beta/releases).
2. Copy it to `sdmc:/switch/nookstop/NookStop.nro` on your SD card.
3. Launch NookStop from the Homebrew Menu.

## Save safety

Make an independent copy of your Animal Crossing save before using save-editing features. NookStop can create a backup before save writes when **Automatic backups** is enabled. It also reads back and verifies written data and attempts to restore the original data if verification fails. Turning automatic backups off skips the backup copy, but does not disable read-back verification or rollback.

Automatic backups are stored in `sdmc:/acnh_backup/`.

## Hardware testing

**Previously tested hardware:** Original Nintendo Switch V1.

The v1.05 release should be marked as hardware-tested only after this version has been tested on-console. Nintendo Switch V2, Switch Lite, Switch OLED and Nintendo Switch 2 have not been independently tested or verified.

## Licence and acknowledgements

NookStop-authored components are licensed under **GPL-3.0-or-later**. The full licence is included in [`COPYING`](COPYING).

Third-party components, embedded fonts and their required notices are documented in [`CREDITS.txt`](CREDITS.txt), [`FONT_LICENSES.txt`](FONT_LICENSES.txt) and the relevant source files.

Luna, NHSE and ACNH Save Editor are acknowledged in `CREDITS.txt` as research and reference projects only; this does not imply their source code is included in NookStop.

NookStop is an independent fan-made homebrew project. It is not affiliated with, endorsed by or sponsored by Nintendo or the creators of Animal Crossing. Animal Crossing: New Horizons is a trademark of Nintendo.

## Building from source

A configured devkitPro Nintendo Switch homebrew toolchain is required. The project uses devkitA64, libnx, SDL2, SDL2_ttf, FreeType, HarfBuzz, libpng, bzip2, zlib and libcurl.

With `DEVKITPRO` set to your devkitPro installation, run:

```sh
make
```

The build produces `NookStop.nro`. Run `make clean` to remove generated build files.
