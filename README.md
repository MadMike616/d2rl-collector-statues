# Collector Statues

Current release: **1.4.7**. Windows x64; **D2RLoader 1.4.1-beta / Plugin ABI 5**. Built with PluginSDK 0.5.0, pinned to `8d6bf3633554800f0f870d9ae84fc1935ce223a3`. Existing native byte/layout validation remains enabled.

A D2RLoader plugin by **MadMike**. Version **1.4.7**, MIT licensed.

Adds opening and drop logic for 30 collectible statues supplied by compatible mod data. Statues have no stats, occupy one inventory column by two rows, and initially appear as an **Intricate Box**. Right-clicking reveals the individual statue, plays the game's identification sound and preserves the opened state between games. The shared box label and red Unidentified line are hidden on opened statues.

## Drop rules

Each chance is an independent extra roll per eligible event. Magic Find, treasure picks and player count do not alter these odds. Duplicate finds are allowed.

| Source | Statue | Chance |
|---|---|---|
| Descent floors 1â€“10 / 11â€“20 / 21â€“30 / 31â€“40 / 41â€“50 / 51â€“60 | Corresponding Catacombs / Jail / Crypt / Caves / Ice Caves / Lava statue | 0.01% (1 in 10,000) per monster |
| Actual Descent checkpoint boss | Corresponding floor statue | 0.1% (1 in 1,000), replacing the ordinary floor roll |
| Hell monsters in campaign acts Iâ€“V | Corresponding act statue | 0.0001% (1 in 1,000,000) |
| Hell Cow Level monsters | Wirt's Keepsake | 0.0001% (1 in 1,000,000) |
| Hell kills credited to a character, mercenary or summon | Matching character's class statue | 0.0001% (1 in 1,000,000) |
| Complete gambling-stock generation/refresh, any difficulty/NPC | The Blind Bargain | 0.001% (1 in 100,000); price 250,000 gold |
| Successful qualifying chest opening, any difficulty | The Vaultbound Warden | 0.01% (1 in 10,000) |
| Successful eligible Cube transmutation, any difficulty | The Horadric Artificer | 0.01% (1 in 10,000) |
| Terrorized monster, any difficulty | Warden of Dread | 0.001% (1 in 100,000) |
| Successful shrine activation, any difficulty | The Last Offering | 0.1% (1 in 1,000) |
| Campaign Andariel, Duriel, Mephisto, Diablo or Baal, any difficulty | Crown of Ruin | 0.05% (1 in 2,000) |
| Fixed superunique, any difficulty | Bearer of the Black Sigil | 0.01% (1 in 10,000) |
| Weapon/armor rack successfully producing equipment, any difficulty | The Last Quartermaster | 0.05% (1 in 2,000) |
| Registered breakable destroyed, any difficulty | The Dustbound Scavenger | 0.001% (1 in 100,000) |
| Valid runeword completed by final manual rune insertion, any difficulty | The Runebinder | 0.1% (1 in 1,000) |

Cow Level and Descent areas exclude act-statue rolls; class rolls remain eligible there in Hell. The Descent entrance has no floor-statue roll. Checkpoint escorts retain ordinary floor odds. Act-boss and superunique categories exclude Descent/Uber/Diablo Clone variants; act bosses receive only the act-boss roll among those two categories. Random uniques, champions and minions are not fixed superuniques. Existing act/class/Terror rolls remain independent.

Chest eligibility uses 54 explicit object definitions and expected operations. Breakables use a separate disjoint list of 29 definitions; corpses, coffins, hidden stashes and hollow logs qualify for neither. Failed or repeated interactions do not roll. Each newly destroyed barrel in an explosion chain receives one breakable roll. See [OBJECT_SOURCES.md](OBJECT_SOURCES.md) for all object IDs.

Cube gem/rune upgrades and downgrades are excluded, including custom types. Equipment crafting/repair recipes consuming gems or runes remain eligible. Empty racks and partial/invalid runewords do not roll. Loading an existing runeword does not roll. Cube and runeword boxes appear at the player's feet; object rewards use the source position.

Depleted shrine clicks and wells are excluded. Successfully activating a recharged shrine receives another roll. Gambling rolls once per full generated stock, shared across all gambling NPCs. Partial purchase refills do not roll. The statue costs exactly 250,000 gold, stays boxed after purchase and leaves its stock slot empty until a full refresh. Ordinary purchases retain native handling.

## Requirements and installation

Windows x64, D2RLoader Plugin ABI 5 and its required item, inventory, lifecycle, UI-thread, data-table and mutation services. Built with official SDK 0.5.0. Native profiles were requalified for D2R 3.4.0 build 95032 with D2RLoader 1.4.1-beta; SDK 0.5.0 / ABI 5 remains pinned to the approved revision. Exact native bytes/layouts and required service fields are checked; an unknown contract disables the affected source.

Install the Release DLL in `mods/<mod>/d2rloader/plugins/d2rl-collector-statues.dll` and restart the loader. Compatible mod tables, localization and loose artwork must also be installed; the DLL alone is not an item pack. The registration list uses item codes `s01`â€“`s30`, one unique row per code with `nolimit=1`, and localized unique names. Bases use `SkipName=1`, disabled native use and the shared box art. Name and instruction keys retain the existing mod-data interface. Extract required base game files with **Ladiks Casc Viewer**.

Missing metadata configuration is created with `[iht] exclude = false`. Either boolean is accepted, existing files are preserved, and this metadata is not an enable/disable switch. The source template is for documentation/build use; generated default TOMLs are not required distribution assets.

Natural drops support local offline games. Opening uses authoritative SDK callbacks; TCP/IP clients use host requests and acknowledgements. Client and host must use the same plugin/network protocol. Controller, shared-stash and TCP/IP combinations have not all received live validation.

## Build and verification

Use CMake 3.29+, MSVC x64, C++20, MASM and the exact SDK 0.5.0 package. Install/export the SDK package first and set `D2RLPlugin_DIR` to its installed package directory. Keep generated output outside this source tree.

```powershell
cmake -S . -B ../build-collector-statues -DD2RLPlugin_DIR="<SDK install>/lib/cmake/D2RLPlugin"
cmake --build ../build-collector-statues --config Release
```

A direct Developer Command Prompt build compiles the four C++ files with `/std:c++20 /O2 /DNDEBUG /MT`, assembles the three MASM files, compiles `plugin.rc` and links with `user32.lib` and `bcrypt.lib`. Seven automated suites use synthetic fixtures and real callbacks/production adapters. Enable them with `COLLECTOR_STATUES_BUILD_TESTS=ON`, then run CTest. Python is needed for fixture generation.

All seven suites pass, including native argument/result preservation, source eligibility, strict chest separation, repeat/failed-event guards, closed-box creation, opening/persistence, optional audio, complete hook admission and Grail-On socket-entry compatibility. Live testing confirmed all five new sources and the corrected breakable path. No temporary console commands, forced-drop overrides or diagnostic traces remain in source or the Release DLL. See [NATIVE_CONTRACT.md](NATIVE_CONTRACT.md) and [HOOK_INVENTORY.md](HOOK_INVENTORY.md).

Append future statues to [src/statue_definitions.h](src/statue_definitions.h), add matching data/localization/art and rebuild. See [EXTENDING_STATUES.md](EXTENDING_STATUES.md). Original PNGs for statues 26â€“30 remain in `assets/statues/`; generate HD, low-end and classic assets through `tools/export_statues.py` with an extracted Act I palette and an external output folder.

## Changes in 1.4.4

Adds five collectible sources: campaign act bosses, fixed superuniques, equipment racks, breakables and completed runewords. Chest drops now use explicit chest definitions. Native observers preserve the original socket entry used by Grail-On and observe barrel chains through their guarded recursive explosion call. All temporary source-testing commands are removed.

## Optional redistribution credit

If you redistribute this plugin or a modified version, credit to **MadMike** in your README or release description is appreciated. This credit is optional under the MIT License and is not an additional license condition. MIT's copyright and license notice requirements still apply.

The full audio witness was requalified for its single moved GetSoundRecord call; all other audio instructions/arguments are unchanged.

The full audio witness was requalified for its single moved GetResolvedValueC7 call. All other audio instructions and arguments are unchanged.


All 30 natural-source statue cases and opening behavior were confirmed in-game on 2026-12-08. The separate guaranteed-chance test build and console fixtures are not distributed. Individual negative controls and per-statue full-restart persistence were not separately itemized in the final report.

## Changelog

See [CHANGELOG.md](CHANGELOG.md) for release history.
