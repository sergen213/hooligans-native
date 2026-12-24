# External research

All links were opened on 2026-12-23 unless a row says otherwise. Three levels of certainty are used:

- **Confirmed**: also read in our copy of the game (files, executable) or in the source code of the named project.
- **Source**: stated by a named source, plausible, not checked by us.
- **Report**: a single user's experience. Causes given for a report are hypotheses unless marked otherwise.

Nothing was downloaded from game download sites. Texts are summarised in our own words.

## The game

| Subject | Finding | Certainty and source |
|---|---|---|
| Names | *Hooligans: Storm Over Europe*; *Hooligans* in North America; *Hooligans: Europejska Zadyma* (Poland); *Фанаты. Шторм над Европой* (Russia) | Source: [PCGamingWiki][pcgw], [My Abandonware][maw], [Russian Wikipedia][ruwiki] |
| Developer, publishers | The Thirteenth Production (Netherlands), its own label DarXabre in Europe, Hip Interactive (Hip Games) in North America, Sold Out Software for a re-release; 1C in Russia | Source: [PCGamingWiki][pcgw], [Wikipedia][wiki], [Russian Wikipedia][ruwiki] |
| Release | January 2002 (25th or 31st); sites that name 2001 disagree | Source, contradictory: [PCGamingWiki][pcgw], [Neoseeker][neo] |
| Campaign | 11 missions, one after the other, chosen on a map of Europe | Confirmed: 11 level files and 11 sets of films; [Neoseeker][neo], [Tiscali Games][tiscali]. [Worthplaying][worth] says "about 15", which is wrong for our copies |
| Multiplayer | At most 4 players, 7 maps, 4 kinds of game: last man standing, highest score, hold the cup, beer drinking | Maps confirmed: 7 level files. Rest: the disc's manual, [Neoseeker][neo], [Tiscali Games][tiscali]. [Worthplaying][worth] counts 4 maps |
| Network | TCP/IP in a LAN; at least a 56k modem for internet play | Source: the disc's manual. Confirmed: `XIIIConnection.dll` imports Winsock 1.1 |
| Player units | Leader, Rat, Raver, Hooligan, Biker, Bulch. For hire: Chick and Suit. Supporters follow but take no orders | Source: the disc's manual, [Wikipedia][wiki] |
| Special abilities | Leader: chants, gathers a group. Rat: burglary. Raver: distracts with music. Biker: drives cars. Bulch: moves objects. Hooligan: explosives, no special | Source: the disc's manual, [Tiscali Games][tiscali] |
| Opponents | Rival firms, constables, riot police with vans | Source: the disc's manual, [Tiscali Games][tiscali] |
| Settings | 640x480, 800x600 (default) or 1024x768, through a separate settings program | Source: the disc's manual, [PCGamingWiki][pcgw]. The code accepts more sizes, see `docs/rendering-analysis.md` when it exists |
| System | Windows 95 to XP, Pentium II 300, 64 MB, 4 MB graphics memory, 300 to 600 MB disk space | Source: the disc's manual, [PCGamingWiki][pcgw] |
| Customising | Players can add 98x98 bitmaps as team logos to the `Logos` folder | Source: the disc's manual. The folder is in our copy |

The controls that the manual describes are the reference for input tests: left click and drag to select, Shift adds, Ctrl
removes, right click for the default order, right button held for the order buttons, Shift and right click to queue, Ctrl and
right click to run, number keys for leaders, Alt and number to join a leader, `~` for all units, Space for the panels, Esc for
the menu, T for chat, left click on the minimap to look and right click to send units.

## Editions

[My Abandonware][maw] is used only as a list of editions; whether its downloads are lawful or clean is not our question to
answer. One comment there claims that an image contains malware; no evidence is given.

| Edition | Copy protection | Known to us |
|---|---|---|
| Europe, English | SafeDisc 2.51.021 according to [PCGamingWiki][pcgw] | Confirmed: our file carries the SafeDisc marker with version 2.51.21 |
| USA, English | none according to [PCGamingWiki][pcgw] | Confirmed: no marker, ordinary sections. This is our reference edition |
| "RIP", English | removed by a third party | Films replaced by placeholders, patched executable. Not a reference |
| Czech, Polish, Russian | not known | Not available. Unverified |

## Reports of black screens, crashes and 2 FPS

| Report | Where |
|---|---|
| Black screen at the start on Windows 10, also inside DxWnd | [My Abandonware][maw] (2024), [DxWnd forum][dx1] (2017), [Internet Archive reviews][ia] (2021 to 2025) |
| About 2 FPS, or 0 to 1 FPS with correct sound | [My Abandonware][maw] (2024), [Internet Archive reviews][ia] (2023, 2025) |
| Slow on Windows 8 and newer, tested on Windows 10 1909 | [PCGamingWiki][pcgw] |
| Crash when the first mission is started | [DDrawCompat issue 229][ddc229] (2023), [cnc-ddraw issue 189][cnc189] |
| A disc copy does not start at all on Windows 10 | [VOGONS][vogons], [DxWnd forum][dx2] (2021) |
| Pointer feels sticky at 800x600, already in 2002 | [Multiplayer.it][mpit] |
| In borderless mode the loading picture stays although the level runs | [cnc-ddraw issue 189][cnc189], solved in a later build |
| Buildings missing after a saved game is loaded, mostly on the Italian map | [cnc-ddraw issue 189][cnc189]; the reporter remembers it from original systems |

### Explanations

There is no single cause. The sources name five different ones:

1. **Copy protection.** The European disc needs the SafeDisc driver, which Windows 10 and 11 do not load
   ([PCGamingWiki][pcgw]). Confirmed for the file, not for the behaviour. We do not run or repair that executable; the
   USA edition has no such protection.
2. **Damaged copies.** The author of DxWnd got a black screen with a RIP version, with and without his tool, and none with a full
   installation from a disc image ([DxWnd forum][dx1]). This fits our finding that the RIP version has placeholder films.
3. **Missing Indeo 5 codec.** The game crashes when the briefing film should start, because current Windows disables this codec.
   The authors of cnc-ddraw and DDrawCompat found this independently ([189][cnc189], [229][ddc229]). Confirmed: the films are
   Indeo 5. We decode them with FFmpeg, which contains its own decoder.
4. **DirectDraw on Windows 8 and newer.** DDrawCompat removes the slowness ([PCGamingWiki][pcgw],
   [Internet Archive reviews][ia]), so it comes from the way these systems emulate DirectDraw. *Hypothesis:* the program
   reads and writes surfaces with the CPU, and each access forces a copy between graphics card and memory. Our surfaces are
   ordinary memory, so this cause cannot occur here. That does not prove a good frame rate; it has to be measured.
5. **Wrong assumptions about the target rate.** The original draws 12 pictures per second. [PCGamingWiki][pcgw] measured this on
   Windows XP. The author of HooligansRTS notes a gate of 83 ms (`sim.js:63` of his published page, `ab5c7b154180`); our reading
   of the program agrees, a measurement of ours is still missing. One user cured
   his copy with DDrawCompat's limiter set to 15 per second ([Internet Archive reviews][ia]). A counter that shows 12 is
   therefore correct behaviour, not the 2 FPS fault.

Facts from the wrappers that matter for our DirectDraw code:

- cnc-ddraw has an entry for this game since [version 7.0][cnc7] (2024-11-02). It consists of one switch, `limit_gdi_handles`
  (`src/config.c:1145` at `279a057ee7e1`), which stops cnc-ddraw from creating a device context for each surface
  (`src/ddsurface.c:1547`). *Inference:* the game creates thousands of surfaces. Our surface table and any
  per-surface GPU object must cope with that.
- The game loads `ddraw.dll` at run time instead of importing it ([issue 189][cnc189]). Confirmed: `XIIIGame.dll` has no
  import of it and contains the matching error text.
- The author of cnc-ddraw had to repair Alt+Tab, windowed and borderless mode for this game: test these early.
- Another player reports a complete campaign with that build ([issue 189][cnc189]).

## Wrappers

| Project | Checked | Licence (from its file) | For this game | Use here |
|---|---|---|---|---|
| [cnc-ddraw](https://github.com/FunkyFr3sh/cnc-ddraw) | `279a057ee7e1`, 2026-08-30 | MIT | Entry in its configuration, see above | Facts. It is a Windows DLL |
| [DDrawCompat](https://github.com/narzoul/DDrawCompat) | `41439665b9b2`, 2026-10-13 | Permissive text without a notice condition (0BSD) | Issue 229; plays the films without outside help since version 0.5.0. No entry in the source | None. Needs Windows' own DirectDraw; its README excludes Wine and virtual machines |
| [dxwrapper](https://github.com/elishacloud/dxwrapper) | `4be432bb281e`, 2026-12-21 | zlib style, with parts under other licences | No mention in source or issues | None |
| [DxWnd](https://sourceforge.net/projects/dxwnd/) | forum only; the project page refused our request | not checked | Author's profile in the [forum][dx1]: defaults plus clipper on. A user says a profile is included in the program | None |

## Ports, remakes, tools

| Project | State | Use here |
|---|---|---|
| [DiegoNave/HooligansRTS](https://github.com/DiegoNave/HooligansRTS), `4af130543380`, 2026-12-21, MIT for code and documents | Fan-made browser remake of the multiplayer part, new code. Contains no game files; its Python tools read `.x13`, `.g13`, `.a13` and map files, with notes in `docs/REVERSE_ENGINEERING.md` | Best outside source for formats. Its notes separate decoded values from guesses. It confirms 11 campaign and 7 multiplayer maps |
| [diegonave.github.io](https://github.com/DiegoNave/diegonave.github.io), `ab5c7b154180`, no licence | Published version with converted game pictures | Do not use |
| [Maluku21700/ultra-soverholland](https://github.com/Maluku21700/ultra-soverholland) | Named as a clone of the game; the repository is empty | None |
| [Lutris entry](https://lutris.net/games/hooligans-storm-over-europe/) | A page without any install script | None |
| ["Windows 10 compatible" installer][ia] | Repackaged game with a `ddraw.dll`; its reviews report success and failure | Not downloaded |
| [playground.ru file](https://www.playground.ru/hooligans_storm_over_europe/file/hooligans_storm_over_europe_bez_lagov_na_novyh_os-1661700) | Two builds of a `ddraw.dll` against the slowness; comments are mixed | Not downloaded |

**No native Linux port, no re-implementation of the campaign and no maintained patch was found.** Searched: GitHub repositories
and code (`XIIIGame.dll`, `XIIIHooligans`, `XIIIConnection`, the title), web search with all four names, Lutris. The game is not
on Steam (store search without a result) and not on GOG (catalogue search without this title), so ProtonDB has no entry for it.

General RTS engines were considered: [OpenRA](https://github.com/OpenRA/OpenRA) (GPL-3.0) and
[Stratagus](https://github.com/Wargus/stratagus) (GPL-2.0) bring their own rules, path finding and network code. They cannot
reproduce this game's behaviour, and the original code already runs here.

## Material for comparison

| Source | Use |
|---|---|
| [Player's guide on Neoseeker](https://www.neoseeker.com/hooligans/faqs/47320-walkthrough.html) | Order of actions for mission tests |
| Recordings: [all missions](https://www.youtube.com/playlist?list=PLNGMk8mtRS4ASDkH8oOYNITg11ST9RqIm), [first mission on Windows 10](https://www.youtube.com/watch?v=hTUzHmAlK7M), [Russian version](https://www.youtube.com/playlist?list=PLiflD0fCXEJgSrKmqk_-A2TeTGC7gWj1U) | Found by search, not watched. Speed in a recording is no proof, the systems used are unknown |
| [DirectDraw reference](https://learn.microsoft.com/en-us/windows/win32/api/ddraw/) | Behaviour of the interfaces |

## Not reached

- **Wine Application Database**: protected against automated access; no statement about an entry.
- **MobyGames, GameSpot, Doupě.cz**: refused the request. Search excerpts agree with the table above (four kinds of multiplayer
  game, eleven missions) and were not used as the only source for anything.

## Not this game

Searches for "Hooligans" also return *Polana* and *Derbi* (other games about football fans), slot machines by
"Hooligans Studios", and web projects of student teams. None is related.

[pcgw]: https://www.pcgamingwiki.com/wiki/Hooligans:_Storm_Over_Europe
[maw]: https://www.myabandonware.com/game/hooligans-f6e
[wiki]: https://en.wikipedia.org/wiki/Hooligans:_Storm_Over_Europe
[ruwiki]: https://ru.wikipedia.org/wiki/Hooligans:_Storm_Over_Europe
[neo]: https://www.neoseeker.com/hooligans/
[worth]: https://worthplaying.com/article/2002/2/5/reviews/2202-pc-review-hooligans-storm-over-europe
[tiscali]: https://games.tiscali.cz/recenze/hooligans-storm-over-europe-recenze-229908
[mpit]: https://multiplayer.it/recensioni/hooligans-storm-over-europe.html
[dx1]: https://sourceforge.net/p/dxwnd/discussion/general/thread/1792347d/
[dx2]: https://sourceforge.net/p/dxwnd/discussion/general/thread/63fbe6113d/
[vogons]: https://www.vogons.org/viewtopic.php?t=79430
[ia]: https://archive.org/details/HooligansStormOverEuropeWindows10Compatible
[cnc189]: https://github.com/FunkyFr3sh/cnc-ddraw/issues/189
[cnc7]: https://github.com/FunkyFr3sh/cnc-ddraw/releases/tag/v7.0.0.0
[ddc229]: https://github.com/narzoul/DDrawCompat/issues/229
