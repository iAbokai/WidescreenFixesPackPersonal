<div align="center">

<img src="https://thirteenag.github.io/screens/gtasa/main2.jpg" width="760" alt="Grand Theft Auto: San Andreas - Fusion Fix">

**Grand Theft Auto: San Andreas Fusion Fix** adds proper widescreen support, unlocks every resolution, corrects HUD, FOV and cutscene letterboxing, and includes a range of quality-of-life improvements.

[Website](https://thirteenag.github.io/wfp#gtasa) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/GTASA.FusionFix/dllmain.cpp)

</div>

---

## Fixes

<table>
<tr>
<td width="58%" valign="middle">

- **Resolution** - unlocks all resolutions in Advanced Display Options, including ultrawide
- **Default Resolution** - a first start (no settings file) uses the desktop resolution, also with Windows display scaling above 100%
- **Aspect Ratio** - corrected for all rendered elements
- **HUD** - repositioned and scaled to match the active aspect ratio; configurable scale for HUD, radar, subtitles and weapon icons
- **Field of View** - corrected for widescreen
- **Cutscenes** - FOV and letterboxing adjust properly with the aspect ratio
- **Sky** - no longer distorts in widescreen, and optionally its color gradients are smooth, without visible bands (`SmoothSky`)

</td>
<td width="42%" valign="middle" align="center">

<img src="https://thirteenag.github.io/screens/gtasa/hud.jpg" width="360" alt="Widescreen HUD">

</td>
</tr>
</table>

---

## New Options

<table>
<tr>
<td width="58%" valign="middle">

- **In-game menu** - the fix's settings are in the game's own menu, in the main menu and in the pause menu. The field of view row sits on the **Advanced** screen of **Options > Display Setup** (after the game's Widescreen), and SMAA is a choice of the game's own **Anti Aliasing** row there; the game's Restore Defaults there resets them too. The menus' frame rate limit (**Frame Limiter Menu**) shares the line of the game's **Frame Limiter** on **Advanced**: the line shows the Frame Limiter, Enter switches it to the Frame Limiter Menu (and back), and leaving the screen shows the Frame Limiter again. The Frame Limiter Menu has a **Sync** choice (the default, after Off) that uses the Frame Limiter's limit for the menus too; while the Frame Limiter is Off it is not offered and Off is chosen, and turning the Frame Limiter on again chooses Sync if the menu limit was Off. Both rows show, under the adjust notice at the bottom right, that Enter or the left mouse button (the pad's A button) switches the Frame Limiter. Restore Defaults puts the Frame Limiter back to 60 FPS. Everything else is under **Options > Plugins**: the fix first, then every other plugin with settings (such as Fusion Rain Droplets and III.VC.SA.WindowedMode, which sets the window mode). Each plugin's page has its own Preset row (Vanilla, Recommended, Enhanced; press twice to apply), its settings and Restore defaults, with the selected setting's description at the bottom of the screen. Most settings apply at once, the others at the next start (the page then says so above its rows)
- **Settings** - stored in `GTASA.FusionFix.cfg` next to the `.asi`, which the fix writes on its first start with every setting grouped by topic, each on one line with a short note: what it does, what it accepts and, in brackets, the default. Change settings in the game, on fusionfix.io or in FusionFixHub (also while the game runs)
- **Plugins Menu** - `MAIN.PluginsMenu` in the settings file (on by default, after restart): turn it off to hide the **Plugins** row from the Options screen, in the main menu and the pause menu. Field of view, the menus' frame rate limit and Anti Aliasing stay on Display Setup and its Advanced screen; the other settings then change in the settings file or in FusionFixHub
- **Menu Rows** - `MAIN.FOVMenu` and `MAIN.CutsceneBordersMenu` in the settings file (both on by default, after restart): turn one off to hide its row (Field of View and Cutscene Borders on the Advanced screen of Display Setup); that setting then changes in the settings file or in FusionFixHub
- **Field of View** - a multiplier (0.5 to 2.0) of the gameplay cameras' field of view, on top of the widescreen correction; cutscenes keep theirs.
- **Skip Intro** - starts with the loading screen and the main menu, without the title screens and logo videos (on by default, after restart)
- **Videos** - the intro videos are never cut off or stretched: **Original Aspect** shows them as the game does, inside its 4:3 picture; **Fill** fits them to the whole screen
- **Animated Cutscene Borders** - the borders slide in and out
- **In-Game Options** - a Cutscene Borders mode (off, letterbox, pillarbox, or both) and the Frame Limiter option turned into a full FPS selector (off, 30 up to 240 FPS), both available right in the Display menu and also in the settings file, FusionFixHub and the presets. Above 30 FPS, mission countdowns and other timers, HUD flashing, the burning of an upside-down car, lightning, the spinning-down of vehicles and objects, and script-moved gates and doors keep the game's original speed
- **Subtitles** - large subtitle sizes stay on screen

</td>
<td width="42%" valign="middle" align="center">

<img src="https://thirteenag.github.io/screens/gtasa/menu.jpg" width="360" alt="In-game options">

</td>
</tr>
<tr>
<td colspan="2" valign="middle">

- **Mouse** - raw relative movement keeps the game's sensitivity and inverted-axis settings. Buttons, wheel and menu cursor keep their native behavior; GInput (and New 2 Player Deluxe) handle their own input when installed.
- **Compatibility** - controllers, button prompts and gamma are left to other mods (GInput, for example). The sprite and sun projection calls the game's own function, so another mod's hook on it still runs, and the scaled field of view follows a mod that changes the game's field of view (a driving camera, for example). New 2 Player Deluxe keeps the game's menus, so the plugin's menu rows, flavor text, draw distance bar and menu map fixes work with it as they do alone; its menu canvas and raw mouse stay off, and SMAA waits while the screen is split. New 2 Player Deluxe draws the game once per screen and gives each its own size, so before the HUD, the script text, the script menus and the 4:3 backgrounds are drawn the plugin follows that size again (the offsets and scales it made from the window's size are made anew, only when the size changed). On a screen taller than it is wide (each half of a vertical split with its 4:3 option off) the radar and the HUD keep the size and shape they have on the full screen; layouts centred on the screen that are wider than that half are cut off at its sides. With two players on one screen, the second player's weapon icon and ammo are placed in the first's column, on the second's own row. The sprite size (the sun, the moon, the coronas) and the script text and rectangles (the flying school screens) are hooked on every way the game's function can be reached, because New 2 Player Deluxe puts its own function in some of the calls and hooks the game's own for the others; a call that goes through two of those hooks is moved once (script text) or sized to the same size twice (sprites). With a mod that replaces the game's menus altogether (TrueMenu) loaded, the plugin leaves the menu code alone: its own menu rows and Plugins page entries, the menu map fix, the transparent menu, the menu canvas, the menu frame limit and the menu-only widescreen scaling are not applied, while the screen, HUD and field of view fixes of the game itself stay. A feature whose game code another mod has changed stops by itself: every start-up step and event handler is guarded, a crash inside one is caught and written to `GTASA.FusionFix.errors.log` next to the plugin as `file:line` plus the faulting address (the file exists only then), and while the game starts the plugin also notes the first hardware faults and exceptions it sees in `GTASA.FusionFix.startup.log`, which it deletes at the first frame, so the file stays only when the start did not finish; everything else keeps working. The code that finds the game state and the help message function falls back to the game's own addresses when another mod has changed the code the patterns look for
- **Results tables** - a standard script panel whose middle is near the middle of the screen (the black box of the flying school result, for example) is centred on the screen instead of on the 4:3 area; menus with selectable rows (shops, the gym) keep the game's placement
- **Trace** - for a problem that depends on another mod's screen handling, an empty file named `GTASA.FusionFix.trace` next to the plugin turns on `GTASA.FusionFix.trace.log` (at most 400 lines, rewritten at each start): the screen sizes the fix is asked to follow and who noticed, the results panel's properties, the size the game and the fix give to the first sprites (the sun and the moon among them) for each screen size, which addresses the sprite projection was hooked at, and the first script text and rectangle draws with the way they came. Without the empty file nothing is written
- **Update Notice** - optional, off by default: tells you once in game when a newer version of the fix is out
- **Keep Radio Station** (off in every preset) - every vehicle with a radio plays the station you listened to last (or keeps the radio off), instead of a station of its own; emergency vehicles, vehicles without a radio and stations set by a mission stay as they are

</td>
</tr>
<tr>
<td width="58%" valign="middle">

- **HUD Scaling** - configurable width and height scale for the HUD, radar and subtitles, and one more for the top-right block (clock, weapon, bars, money, wanted stars) on top of the HUD's; 1.0 keeps the HUD's size; the zone and vehicle name texts have a width and a height setting each, also on top of the HUD's
- **Weapon Icon** - optionally the weapon icon always keeps its proportions (`ProportionalWeaponIcon`); otherwise it is as tall as in the original game and only gets shorter while a raised health bar stays beside it. Optionally the money, wanted stars and timers stay in place when the maximum health is raised (`KeepMoneyAndWantedInPlace`), with the ammo inside the icon; with both off the layout is the original game's
- **Compact Health Bar** - optionally the health bar never gets longer than at the default maximum health, so nothing is pushed down; with `ProportionalWeaponIcon` it also sits in the breath bar's row and the money, wanted stars and timers move up after it, under water the breath bar takes the row over and the health bar returns on top of it, then fades out, when taking damage or being healed (`CompactHealthBar`; in two player mode each player has their own); on top of it, health past the default maximum can show as a second color covering the bar from the left, all of it at the highest possible maximum (`ExtraHealthColor`; its color is `ExtraHealthColorRGB`, `#F72627` by default)

</td>
<td width="42%" valign="middle" align="center">

<img src="https://thirteenag.github.io/screens/gtasa/scaling.jpg" width="360" alt="HUD scaling">

</td>
</tr>
<tr>
<td width="58%" valign="middle">

- **Transparent Menu** - makes the menu background transparent with a blur
- **AA Artifact Fix** - hides the 1px lines at the top and left of the screen caused by MSAA
- **Anti-Aliasing** - one row in Advanced Display Options: Off, SMAA, or the game's MSAA at 2x, 4x and 8x (as far as the graphics card supports). SMAA is not drawn on top of MSAA, so choosing it turns MSAA off

</td>
<td width="42%" valign="middle" align="center">

<img src="https://thirteenag.github.io/screens/gtasa/graphics.jpg" width="360" alt="Graphics options">

</td>
</tr>
<tr>
<td width="58%" valign="middle">

- **Crosshair Fix** - disables the small white dot shown while aiming with some weapons
- **Text Outline** - replaces text shadows with an outline
- **VCS Camera Shake** - enables GTA: Vice City Stories style camera shake in vehicles at high speed; **Shake Start Speed** and **Shake Intensity** set the speed it starts at and how strong it is

</td>
<td width="42%" valign="middle" align="center">

<img src="https://thirteenag.github.io/screens/gtasa/gameplay.webp" width="360" alt="Gameplay options">

</td>
</tr>
</table>

---

## Before / After

<div align="center">

| Before | After |
|:---:|:---:|
| <img src="https://thirteenag.github.io/screens/gtasa/main1.jpg" alt="Before 4:3"> | <img src="https://thirteenag.github.io/screens/gtasa/main2.jpg" alt="After 16:9"> |
| Original 4:3 output | Correct 16:9 aspect ratio with proper HUD and FOV |
| <img src="https://thirteenag.github.io/screens/gtasa/vanilla_stretched_ultra.jpg" alt="Before stretched ultrawide"> | <img src="https://thirteenag.github.io/screens/gtasa/vanilla_fixed_ultra.jpg" alt="After fixed ultrawide"> |
| The game would also be stretched in ultrawide | Fusion Fix makes it work with any aspect ratio |

| <img src="https://thirteenag.github.io/screens/gtasa/demo.webp" alt="Animated cutscene borders"><br>Animated cutscene borders |
|:---:|

</div>

---

## Installation

1. Download the `.zip` from this release.
2. Extract the contents directly into the game folder - the same folder as `gta-sa.exe`. The fix needs the 1.0 US executable of the game (the 1.0 US `gta_sa.exe`, also as `gta-sa.exe`); the Steam and Rockstar Games Launcher executables must be downgraded to it first.
3. Launch the game. Change the settings in **Options > Display Setup** and **Options > Plugins**, on fusionfix.io, or in FusionFixHub. The fix creates `scripts\GTASA.FusionFix.cfg` on its first start.

> [!NOTE]
> Installing [SilentPatch](https://silentsblog.com/mods/gta-sa/) is strongly recommended - it's the perfect companion to this fix and essentially required, fixing numerous bugs, crashes and progression issues.

<details>
  <summary> Non-Windows users (Proton/Wine) - click to expand </summary>
<br>

You need to tell Wine explicitly to use the correct DLL overrides required for this plugin. There's more than one way to achieve it.

**Method 1**: `WINEDLLOVERRIDES` variable lets you temporarily specify DLL overrides. It can be used from a command line as well as in the Steam launcher. In the case of the command line, simply prepend the usual start command with:

```
WINEDLLOVERRIDES="vorbisFile=n,b"
```

For Steam, head to the game's properties and set `LAUNCH OPTIONS` to `WINEDLLOVERRIDES="vorbisFile=n,b" %command%`.

**Method 2**: Use `winecfg` tool to make a permanent override for a specific Wine prefix. In case of Proton, Steam creates the Wine prefix for Grand Theft Auto: San Andreas in `$HOME/.steam/steam/steamapps/compatdata/12120/pfx`. Then you need to run `winecfg` with that path:

```
WINEPREFIX="$HOME/.steam/steam/steamapps/compatdata/12120/pfx" winecfg
```

Select the `Libraries` tab and fill the combo box with the name of the library you wish to override and hit `Add`. You can verify that it's been added to the list below with `(native, builtin)` suffix. Then close the window with the `OK` button.

Related Wine documentation:
* [More on DLL overrides](https://wiki.winehq.org/Wine_User's_Guide#DLL_Overrides)
* [More on WINEDLLOVERRIDES method](https://wiki.winehq.org/Wine_User's_Guide#WINEDLLOVERRIDES.3DDLL_Overrides)

</details>

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>

---

## Also check out: Project2DFX

<div align="center">

**[SA.Project2DFX](https://github.com/ThirteenAG/III.VC.SA.IV.Project2DFX/releases/tag/gtasa)** - a visual upgrade that pairs perfectly with this Fusion Fix. It adds the Project2DFX LOD corona effect to Grand Theft Auto: San Andreas, lighting up the entire state with thousands of distant lamppost and streetlight glows and greatly extending the draw distance.

[Download](https://github.com/ThirteenAG/III.VC.SA.IV.Project2DFX/releases/tag/gtasa) · [Website](https://fusionfix.io/p2dfx)

<img src="https://raw.githubusercontent.com/ThirteenAG/III.VC.SA.IV.Project2DFX/refs/heads/master/.github/docs/videos/sa_demo.webp" alt="SA.Project2DFX">

</div>
