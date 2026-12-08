# Adding collector statues

The only plugin registration list is `CollectorStatues::Definitions` in [src/statue_definitions.h](src/statue_definitions.h). Opening, native Unidentified-label suppression, compiled item-class lookup, repeat-unique validation, natural drops and event rewards all read this list. Array sizes and the eligible-drop list follow its length. There is no separate twenty-item limit or two-award limit.

The catalog is compiled into the DLL. Changes require a Release rebuild; there is no editable runtime catalog. The TOML contains IHT metadata only.

## Register an item

Append one entry with a new, permanent, nonzero ID, an unused three- or four-character item code and one drop rule. These examples are illustrative and are not installed items:

```cpp
{31,D2RL::Items::MakeItemCode("s31"),Act(0)},
{42,D2RL::Items::MakeItemCode("g021"),Class(4,2000000)},
{43,D2RL::Items::MakeItemCode("g022"),Descent(11,20,10000,1000)},
{44,D2RL::Items::MakeItemCode("g023"),Cow()},
{45,D2RL::Items::MakeItemCode("g024"),{}}, // Opening only; no natural drop.
{46,D2RL::Items::MakeItemCode("g025"),Gamble(100000,250000)},
{47,D2RL::Items::MakeItemCode("g026"),Chest()},
{48,D2RL::Items::MakeItemCode("g027"),Cube()},
{49,D2RL::Items::MakeItemCode("g028"),Terror()},
{50,D2RL::Items::MakeItemCode("g029"),Shrine()},
```

IDs are independent of item codes and array positions. They need not be consecutive. Do not change or reuse the existing IDs/codes. Keep existing entries in order and append new ones, so the existing random-roll order is preserved when possible.

| Rule | Matching event | Default chance |
|---|---|---|
| `Descent(firstFloor, lastFloor, normal, checkpoint)` | Inclusive floor range, using the existing dungeon and checkpoint recognition | 1/10,000 ordinary; 1/1,000 checkpoint |
| `Act(zeroBasedAct, denominator)` | That campaign act in Hell, excluding Cow Level and all Descent areas | 1/1,000,000 |
| `Cow(denominator)` | Cow Level monsters in Hell | 1/1,000,000 |
| `Class(zeroBasedClass, denominator)` | Hell kills credited to that class, including its mercenaries/summons | 1/1,000,000 |
| `Gamble(denominator, goldPrice)` | Full stock generation/refresh at any gambler, every difficulty | 1/100,000; 250,000 gold |
| `Chest(denominator)` | First successful opening of a supported chest, every difficulty | 1/10,000 |
| `Cube(denominator)` | Successful native transmutation excluding gem/rune conversions, every difficulty | 1/10,000 |
| `Terror(denominator)` | Monster with native Desecrated state, every difficulty | 1/100,000 |
| `Shrine(denominator)` | Successful native shrine activation, every difficulty; depleted clicks and wells excluded | 1/1,000 |
| `{}` | Registered collectible with opening/tooltip handling, but no automatic drop | None |

Act indexes are 0Ã¢â‚¬â€œ4. Class indexes are Amazon 0, Sorceress 1, Necromancer 2, Paladin 3, Barbarian 4, Druid 5, Assassin 6 and Warlock 7. Supported dungeon floors remain 1Ã¢â‚¬â€œ60. These are validated game/dungeon limits, not statue-count limits. New game classes, dungeon structures or entirely new drop-source kinds require a separate compatibility/eligibility implementation.

Each matching statue receives its own independent roll. Multiple entries may share an act, class or floor range; this does not split or dilute the individual probabilities. Zero checkpoint denominator means use that entry's ordinary denominator on checkpoint kills too. Zero ordinary denominators, duplicate IDs/codes, malformed codes and invalid selectors fail the compile-time validation.

Multiple gambling registrations each roll once per complete generation and replace separate offers while stock slots are available. Partial refills do not roll. The fixed price belongs to that definition and is applied to the native gambling transaction only. Gambling item bases should also set the corresponding `gamble cost` in `misc.txt`. Cube currency exclusions follow the active `misc.txt`/`itemtypes.txt` hierarchy; these tables must remain available as loose files.

## Add the mod data and artwork

1. Append the base row to `misc.txt` and its matching Unique-quality row to `uniqueitems.txt`. Map columns by exact header names, preserve existing rows/order and use `*Creator=MadMike` where that column already exists. Check the code against every active item table, not just this plugin's list.
2. Follow the existing statue rows: one inventory column by two rows, no bonuses, native item use disabled, shared Intricate Box base name/artwork and `SkipName=1`. Give the unique row its own localization key and identified artwork; set `nolimit=1` so repeat copies remain unique. Keep the existing statue item type and ground-art conventions.
3. Add the display name in English and every other supported localization language. The plugin's shared localized `GrailerRLCollectorStatueOpen` instruction does not need another copy per statue.
4. Add the loose HD `.sprite` and `.lowend.sprite` artwork, classic `.dc6` fallback and required item-art mappings/ground definitions. Reuse the shared unopened-box sprites. Images remain mod assets and are not embedded in the DLL.

Every registered code must resolve in a supported compiled item bank and have exactly one repeat-enabled unique row. Incomplete or duplicated definitions disable drops rather than generating a wrong item. Incomplete per-bank class lookup also retains the normal Unidentified tooltip label. An opening-only entry still needs valid base/unique rows and artwork.

## Verify and install

Build the Release configuration outside the source tree using the existing SDK/toolchain. Run opening/feedback, drop-policy/native-placement, MASM-bridge, catalog-extension, native-audio and source-policy tests. The catalog tests use an expanded temporary list with sparse IDs, arbitrary three/four-character codes and more than two simultaneous awards; these are not game items.

Install in a separate development mod first. Use the loader's normal unidentified-unique spawning tools to check name/artwork, first-click opening, normal left-click movement, repeat copies and save/rejoin persistence. Source events can be exercised with a temporary private catalog using denominator 1; restore the intended probabilities and rebuild before installing in a regular-play mod or distributing. Opening-only registrations are tested through manual spawning.

Build and distribute only Release DLLs. The source contains no runtime debug/test commands or development traces. Ordinary automated tests remain available through `COLLECTOR_STATUES_BUILD_TESTS`.

Additional source rules use `Event(Source::ActBoss,2000)`, `Event(Source::Superunique,10000)`, `Event(Source::Rack,2000)`, `Event(Source::Breakable,100000)` and `Event(Source::Runeword,1000)`. All five defaults apply on every difficulty. Preserve original IDs 1–30. Classifying another object requires an explicit entry in `CollectorSources::Chest` or `CollectorSources::Breakable`, native-contract review, and separation/failure/repeat tests. Never classify an entire handler family as chests: those handlers also open corpses, stashes and breakables. See `OBJECT_SOURCES.md`.

Additional sources use `Event(Source::ActBoss,2000)`, `Event(Source::Superunique,10000)`, `Event(Source::Rack,2000)`, `Event(Source::Breakable,100000)` and `Event(Source::Runeword,1000)`. All five apply on every difficulty. Preserve original IDs 1–30. Classifying another object requires an explicit entry in `CollectorSources::Chest` or `CollectorSources::Breakable`, native-contract review, and separation/failure/repeat tests. Never classify an entire handler family as chests: those handlers also open corpses, stashes and breakables. See `OBJECT_SOURCES.md`.
