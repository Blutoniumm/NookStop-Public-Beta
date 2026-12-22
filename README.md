# NookStop Public Beta 1.04

NookStop is an independently developed Nintendo Switch homebrew toolkit for **Animal Crossing: New Horizons**. It brings together island and player information, save-data utilities, editing tools and quality-of-life features in one application.

The project is designed to make it easier to inspect and manage your island, work with your save data, and explore the information stored in your game.

## Features

- **Currency** — view and edit Bells, bank savings, Nook Miles and hotel tickets.
- **Inventory** — edit pockets, browse items and manage home storage.
- **Villagers** — view residents and use the villager replacement tools.
- **DIY Recipes** — browse learned recipes.
- **Island Data** — view island information, player passport, visitors and player houses; manage turnip history, achievements and reactions.
- **Museum** — view and manage fossil, art, fish, insect and sea-creature donations.
- **Island Map Editor** — work with island items, buildings, terrain and acres.
- **Catalogue** — receive catalogue.ac lists over your local Wi-Fi and browse imported lists.
- **Backups** — restore save backups, manage backup files, create an Island Dumper template and restore a dumped island.
- **Themes and settings** — choose the visual theme and adjust animations, clock, music, sounds, contrast and automatic backups.
- **Online updates** — check GitHub releases and, when a compatible NookStop release asset is available, download and install an update from the application.

## Island Dumper

The Island Dumper can export the island you are currently visiting into a save-format dump that can later be restored through NookStop.

**Before using it, you must create a dump template from your own save:**

1. Close Animal Crossing: New Horizons completely.
2. Open NookStop and go to **Backups → Make dump template**.
3. Confirm the operation and let NookStop copy and check your save.
4. The template is stored at `sdmc:/switch/nookstop/dump_template/`.
5. Start Animal Crossing, visit the island you want to dump, then open NookStop from the Album.
6. Follow the Island Dumper screen to create the dump.

Completed dumps are saved under `sdmc:/switch/nookstop/dumps/`. NookStop verifies the files before keeping a completed dump. To use one later, close the game, open NookStop and choose **Backups → Restore a dumped island**.

The template is made from your own save and contains your player data. **Do not share the `dump_template` folder.** If your own save is updated, create a fresh template before dumping again. The live dumper requires the console's `dmnt:cht` cheat-service module and supports the Animal Crossing 3.0.x game layout.

## Installation

1. Download the `NookStop.nro` release asset from the [GitHub Releases page](https://github.com/Blutoniumm/NookStop-Public-Beta/releases).
2. Copy it to `sdmc:/switch/nookstop/NookStop.nro` on your SD card.
3. Launch NookStop from the Homebrew Menu.

You need a Nintendo Switch capable of running homebrew and the Homebrew Menu. NookStop checks the expected save layout and refuses unsupported layouts rather than writing to them.

## Save safety

Make an independent copy of your Animal Crossing save before using save-editing features. NookStop creates a backup before save writes when **Automatic backups** is enabled. It also reads back and verifies written data and attempts to restore the original data if verification fails. Turning automatic backups off skips the backup copy, but does not disable read-back verification or rollback.

Automatic backups are stored in `sdmc:/acnh_backup/`.

## Hardware testing

**Tested:** Original Nintendo Switch V1.

NookStop has been built and tested on an original Nintendo Switch V1 console. Nintendo Switch V2, Switch Lite, Switch OLED and Nintendo Switch 2 have not yet been independently tested or verified.

## Licence and disclaimer

NookStop-authored components are licensed under **GPL-3.0-or-later**. The full licence is included in [`COPYING`](COPYING). Third-party components and required notices are documented in [`CREDITS.txt`](CREDITS.txt), [`FONT_LICENSES.txt`](FONT_LICENSES.txt) and the relevant source files.

The embedded Lilita One and Titan One fonts are distributed under the SIL Open Font Licence 1.1. Their notices and the full font licence are included in `FONT_LICENSES.txt`.

NookStop is an independent fan-made homebrew project. It is not affiliated with, endorsed by or sponsored by Nintendo or the creators of Animal Crossing. Animal Crossing: New Horizons is a trademark of Nintendo.

## Building from source

A configured devkitPro Nintendo Switch homebrew toolchain is required. The project uses devkitA64, libnx, nacptool, SDL2, SDL2_ttf, FreeType, HarfBuzz, libpng, bzip2 and libcurl.

With `DEVKITPRO` set to your devkitPro installation, run:

```sh
make
```

The build produces `NookStop.nro`. Run `make clean` to remove generated build files.
