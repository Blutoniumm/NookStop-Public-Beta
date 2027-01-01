# Changelog

## 1.06 — 1 January 2027

### Added

- Settings → Quick guide, with controls, editing advice and a way to reopen What's new.
- Favourites and recent items in the item browser, saved separately from the game save.
- Pocket loadouts: save and reload up to eight sets of pocket contents (editor only; writing to the save still uses the verified save process).
- Storage tools to find items or sort them by name.
- Missing-only view for DIY recipes.
- Villager friendship viewing and editing for player 1, when the villager has a saved memory of that player.
- Backup labels, stored separately from backup contents, and clearer summaries before changes are saved.
- Map editor: drag to pan, pinch to zoom, redo, and recently used brush items.
- Flat (2D) map: whole-number tile sizes, darker outlines where items meet, and a tile-size label showing the current zoom.
- New Year Fireworks theme in Settings > Theme: a snowy town hall plaza, eight cheering animals with glow sticks, a local New Year countdown on 31 December, bunting, a "Happy New Year!" banner on the jetpack raccoon, dodos and more fireworks. Seasonal (auto) uses it from 31 December to 7 January. Press X in the theme picker for a full-screen preview. Press B or tap to return.
- Acres tab: plain-English acre names in the picker and info panel (for example "Beach, south side", "Sea, south-east corner"). Internal codes are no longer shown.

### Changed

- Redesigned the Homebrew Menu launch icon with refreshed astronaut cat artwork, stronger contrast and a readable NookStop wordmark.

- Updated home tiles, statistics, menus, settings switches, selection outlines, prompts, map tabs and controller hints across themes.
- Tap the star on the selected item to toggle a favourite. Optional SD artwork takes priority over built-in category symbols.

- Recent items stay in newest-first order. Empty lists explain how to get started.
- Pocket loadouts and storage sorting ask before replacing or rearranging items.
- Backup lists show more than 64 entries and distinguish copies created in the same second.
- Restoring a dumped island requires a verified safety copy even when automatic backups are off.
- Restore checks cover matching headers, supported revisions and known save blocks.
- Acres preview is drawn at exactly 4x and centred, so it stays sharp.
- Acres preview now reads each acre's actual ground, so it matches the map and updates when terrain is painted.
- Smallest flat-map zoom is 6 px per tile. Previous 2 px and 4 px levels were removed because they were too small to read.
- 3D map colours: deeper blue water, brighter waterfalls, warmer cliff faces, brown ledge edges, and varied grass and tree greens.

### Fixed

- Removed the overlapping home A badge and kept the selection outline on the active tile. Matched home touch targets to the tiles.
- Bounded text in compact rows, keyboard, variant lists, headers and saved-result columns.
- Scoped swipe and tap behaviour to the relevant controls, suppressed multi-finger release taps, and preserved keyboard input on cancel.
- Added a visible Turnip Market buy-price button and touchscreen theme preview. Improved cancellation precedence.

- Map and Backups now use the correct home icons. Long screen titles keep clear of Back.
- Storage shows ZR for saving. L and R change pages.

- Cancelling the prompt to disable backups leaves them enabled.
- Long labels, item counts and footer controls have more room. Touch selection follows the scrolling rows.
- Corrected pocket navigation, map help visibility and 3D tile drawing order during rotation.
- Damaged pocket loadouts leave the current selection intact.
- The updater rejects incomplete NRO metadata before installation.
- Flat map no longer shows a stale view after switching tabs or layers. The cache key clashed for some tab, layer and zoom combinations.
- Acre picker and tap handling now match the drawn acre grid.
