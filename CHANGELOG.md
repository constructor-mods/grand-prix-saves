# Changelog

## 0.1.7
- Fixed the cause of the 0.1.6 crash: backing out of a new Grand Prix could empty your newest save, and the saves screen
  then showed blank cards.

## 0.1.6
- Fixed a crash when opening your saves after leaving a new Grand Prix, when the game had not loaded the save again.
- A save the game can't load is now passed over, and the next one is used. Before, a new Grand Prix could end up in it.

## 0.1.5
- Works with the F1 25 game update of 16 November 2026 (before, the saves cards were gone and the stock screen was back).

## 0.1.4
- Cheaper memory checks with Swofty Launcher 1.9.30 or newer (fewer small hitches).

## 0.1.3
- With no saves, Grand Prix now opens the saves screen with just the Create New card, instead of going straight to
  a new Grand Prix (for example after backing out of one, or deleting your last save).
- Fixed Create New sometimes doing nothing when pressed.

## 0.1.2
- Shows as tested on Steam in the launcher's Addon Browser, in the Utility category. Needs launcher 1.8.36 or newer.

## 0.1.1
- Saves from season boxes (like SWOFTY Seasons 2017) now show up. Before, only Create New was offered.
- Fixed a crash when deleting a save with F2.
- Deleting your last save now updates the screen straight away.

## 0.1.0
- First release.
- Up to 10 Grand Prix saves, one card each on the Grand Prix screen, with a Create New card under them.
- Create New starts a new Grand Prix in its own save, with no overwrite warning.
- F2 deletes the selected save; leaving a new Grand Prix before it starts keeps your saves.
