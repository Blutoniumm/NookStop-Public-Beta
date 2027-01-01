# NookStop Public Beta 1.06

NookStop is an independently developed Nintendo Switch homebrew toolkit for **Animal Crossing: New Horizons**. It brings together island and player information, save-data utilities, editing tools and quality-of-life features in one application.

## Features

- **Save and player tools** — view and edit Bells, bank savings, Nook Miles, tickets, inventory, home storage and other player data.
- **Villagers and recipes** — browse island residents and learned DIY recipes, with villager management tools.
- **Island Data** — inspect island information, passports, visitors and player houses; manage achievements, reactions and turnip history.
- **Museum** — view and manage fossil, art, fish, insect and sea-creature donations.
- **Island Map Editor** — edit island items, buildings, terrain and acres in a 3D island view or the flat grid.
- **Catalogue** — receive catalogue lists over local Wi-Fi and browse imported lists.
- **Backups and Island Dumper** — manage save backups, create an Island Dumper template, dump an island you are visiting and restore a completed dump.
- **Themes and settings** — choose visual themes and adjust animations, clock, music, sounds, contrast and automatic backups.
- **Online updates** — check GitHub releases, view release notes and download/install compatible updates from within NookStop. Downloads are checked against the published SHA-256 digest and the NRO's own title and version metadata before installation.

New in 1.06:

- **Redesigned Homebrew Menu icon** — refreshed astronaut cat artwork, brighter colours and a clear NookStop wordmark.

- **Updated interface** with illustrated home tiles, clear selection markers, labelled settings switches and themed panels. The map uses a folded map and pin. Backups uses a checked folder.

- **Favourites and recent items** in the item browser, saved separately from the game save.
- **Pocket loadouts** — save and reload up to eight sets of pocket contents. Loading a set changes the editor only; the normal confirmation and verified save process is still required to write to the game save.
- **Storage tools** to find items or sort them by name.
- **Missing-only view** for DIY recipes.
- **Villager friendship** viewing and editing for player 1, when the villager has a saved memory of that player.
- **Backup labels**, stored separately from backup contents, and clearer summaries before changes are saved.
- **Map editor improvements** — drag to pan, pinch to zoom, redo, and recently used brush items.
- **Flat (2D) map** — tiles are drawn at whole-number sizes with darker outlines where items meet, so the map stays readable. The smallest zoom is 6 px per tile. A tile-size label in the corner shows the current zoom.
- **Acres tab** — the preview is drawn at exactly 4× and centred, so it stays sharp. Acre types use plain names such as "Beach, south side" or "Sea, south-east corner", and the picker no longer shows internal codes.
- **New Year Fireworks theme** — a midnight fireworks theme in Settings > Theme, with a snowy town hall plaza, eight cheering animals with glow sticks, a local New Year countdown on 31 December, bunting, a "Happy New Year!" banner on the jetpack raccoon and dodos. Seasonal (auto) uses it from 31 December to 7 January. Press X in the theme picker for a full-screen preview. Press B or tap to return.
- **3D map colours** — deeper blue water, brighter waterfalls, warmer cliff faces and varied grass and tree greens.
- **Fix:** switching between Items, Buildings and Terrain, or between the ground and top layers, now always redraws the flat map instead of showing the previous view.

Lists support touch swipe scrolling, with scrollbars where more entries are available.

## Finding your way around

Open **Settings → Quick guide** for editing advice, controls and **What's new**.

| Where | What to press |
| --- | --- |
| Item browser | Press **ZR** or tap the star on the selected row to add or remove a favourite. Press **Minus** to cycle through All, Favourites and Recent. Recent shows the newest choices first. |
| Item search | Press **X** to search and **Y** to clear. If a list looks empty, clear the search and check the category. |
| Pockets | Press **Minus** for eight loadout slots. Loading replaces the contents in the editor. Review them before writing to the save. |
| Storage | Press **Minus** to find or sort items. Use **L/R** to change pages and **ZR** to review saving. Review the prompt before sorting. |
| Backups → Restore a backup | Highlight a backup and press **X** to label it. This screen restores one data file and its matching header. Use **Restore a dumped island** for a complete dump. |
| Map | Press **Minus** to undo or **ZL + Minus** to redo. Press **Plus** for the menu. |

## 3D map view

The map opens in 3D: cliffs, rivers, waterfalls, paths, trees, flowers, rocks, fences and buildings are drawn as a model of the island. Buildings are recognisable shapes, not copies of the game's models.

| To | Touch | Controller |
| --- | --- | --- |
| Look around | Drag | Move the cursor (D-pad or left stick) |
| Zoom | Pinch | Right stick up / down |
| Turn | Twist two fingers, or Spin buttons | Right stick left / right |
| Tilt | Tilt button | ZL + right stick |
| Jump to a building | Go to... button | + then Go to |
| Switch 3D / flat | 2D / 3D button | + then Switch view |

The `?` button shows the controls. The chosen view is remembered in `sdmc:/switch/nookstop/map3d.ini`.

## Villagers and villager replacement

NookStop includes a built-in villager reference list containing villager names and their internal game identifiers. This data supports the villager lookup and management features. The list is provided in the source tree as `source/villagers.txt`, with the application’s embedded lookup data in `source/embedded_data.h`.

Villager replacement uses matching files supplied by the user. Place the files for the villager you want to use in:

`sdmc:/switch/nookstop/Villagers/`

NookStop looks for the selected villager's matching `.nhv` or `.nhv2` file and `.nhvh` or `.nhvh2` file. Both parts are required for the replacement operation. The app will report that the files are missing or invalid if it cannot find a valid matching pair. Use files that correspond to the intended villager and keep the filenames consistent with the villager entry shown by NookStop.

## Icons and optional artwork

NookStop does not bundle a complete collection of villager portraits or item pictures. These are optional image assets that can be supplied separately on the SD card. The application continues to work without them and displays its built-in placeholder or menu artwork when an optional image is unavailable.

NookStop uses your PNGs first. Without an image it displays a category symbol for items or a cottage for a resident. Several items can share a symbol, so check the name and ID before editing.

Place optional PNG icon assets under:

`sdmc:/switch/nookstop/icons/`

- **Villager portraits:** `sdmc:/switch/nookstop/icons/villagers/<internal-name>.png` (or directly in `icons/`)
- **Item icons:** NookStop can look for PNGs by item ID or item name in the icons folder.
- **Menu artwork:** optional menu images are read from `sdmc:/switch/nookstop/icons/menu/`.

For villager portraits, use the villager's internal identifier/name expected by NookStop as the PNG filename. Keep the `villagers` subfolder name and file names as shown. Icon packs are optional and are not required for NookStop to launch or use its core features.

## NookStop data on the SD card

NookStop keeps its own preferences and helper data separately from the Animal Crossing save. These files are stored under `sdmc:/switch/nookstop/`, including:

- `settings.ini` — themes and application preferences.
- `favourites.txt` and `recent_items.txt` — item-browser lists.
- `loadout1.bin` through `loadout8.bin` — saved pocket loadouts.
- `backup_labels.txt` — names displayed for backup folders; the backup contents are not modified.
- `turnip_history.bin` — saved turnip-price history.
- `catalogue_lists/` — imported catalogue lists.
- `map/` — map-editor exports and imports.

These are NookStop's own files, not replacements for an independent backup of your Animal Crossing save. The `dump_template/` folder is different: it contains data copied from your own save and must not be shared.

## Island Dumper

Before using the Island Dumper, you **must create a dump template from your own save**:

1. Close Animal Crossing: New Horizons completely.
2. Open NookStop and go to **Backups → Make dump template**.
3. Confirm and allow NookStop to copy and check your save.
4. Start Animal Crossing, visit the island you want to dump, then open NookStop from the Album.
5. Follow the Island Dumper screen.

Templates are stored in `sdmc:/switch/nookstop/dump_template/`. Completed dumps are stored in `sdmc:/switch/nookstop/dumps/`. To restore a dump later, close the game and choose **Backups → Restore a dumped island**.

The template is made from your own save and contains your player data. **Do not share the `dump_template` folder.** Create a fresh template if your own save changes. The live dumper requires the console's `dmnt:cht` cheat-service module and uses the Animal Crossing 3.0.x save layout. NookStop's recognised save-header revisions are 3.0.0 through 3.0.3; the exact features available depend on the save checks performed by each tool. For game versions, see [Nintendo’s update history](https://www.nintendo.com/en-gb/Support/Nintendo-Switch/Game-Updates/How-to-Update-Animal-Crossing-New-Horizons-1745568.html). Keep the game running on the island being dumped while following the on-screen instructions; do not close the game until the dump operation has finished.

## Installation

1. Download `NookStop.nro` from the [GitHub Releases page](https://github.com/Blutoniumm/NookStop-Public-Beta/releases).
2. Copy it to `sdmc:/switch/nookstop/NookStop.nro` on your SD card.
3. Launch NookStop from the Homebrew Menu.

For the in-app updater to install a release automatically, the GitHub release must include the built NRO as a separate asset named exactly `NookStop.nro`. A ZIP-only release can still be installed manually, but it cannot be installed by the automatic updater. The updater also requires GitHub's release-asset SHA-256 digest to be present.

## Save safety

Make an independent copy of your Animal Crossing save before using save-editing features. NookStop currently recognises the 3.0.0–3.0.3 save-header revisions and the corresponding 3.0.x file layout; it does not claim compatibility with a future save-format change until that format has been checked. NookStop can create a backup before save writes when **Automatic backups** is enabled. It also reads back and verifies written data and attempts to restore the original data if verification fails. Turning automatic backups off skips the separate backup copy for ordinary edits. Read-back verification and rollback remain enabled. **Restore a dumped island** always makes and verifies a safety copy first. If that fails, the restore stops before writing.

Automatic backups are stored in `sdmc:/acnh_backup/`.

## Hardware testing

**Tested hardware:** Original Nintendo Switch V1. The author built and tested the final v1.06 UI and input audit build, including the redesigned launch icon, on 1 January 2027 and reported that everything was working correctly. Host-side regression checks and the limits of the reported hardware coverage are documented in [TESTING.md](TESTING.md). End-to-end installation through the live GitHub updater has not yet been verified for this release.

Nintendo Switch V2, Switch Lite, Switch OLED and Nintendo Switch 2 have not been independently tested or verified.

## Licence and acknowledgements

NookStop 1.06 was developed with help from Claude (made by Anthropic) and ChatGPT (made by OpenAI). The code was reviewed and tested by the author.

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
