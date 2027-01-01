# SkinHairColor
<img width="1672" height="941" alt="Atardecer neón_ colores de piel y cabello" src="https://github.com/user-attachments/assets/ca0059ab-a59b-43c4-9014-f4c16d29364a" />

A small GTA VI mod that changes **only the skin tone and hair color** of Jason and Lucia, with no body or clothing features.

![Color picker with recent colors](docs/images/color-picker.jpg)

## Why this mod exists

I made it for myself. Some of my other mods conflicted with the original editor, and all I cared about was changing the color and tone of the skin and the color of the hair. So this version keeps just that.

## Screenshots

| Original | Skin tone and warmth changed |
| --- | --- |
| ![Original look](docs/images/original.jpg) | ![Lighter skin tone](docs/images/skin-changed.jpg) |

## Requirements

- GTA VI version 1.0.2.1, story mode
- [VISE](https://github.com/letilav0/VISE/releases) 1.1.0 or newer

## Install

1. Close the game.
2. If you use Modmee Character Editor, remove it first. Do not run both.
3. Download the latest `SkinHairColor` zip from the **Releases** page and extract it.
4. Copy the contents of its `plugins` folder into your game's `plugins` folder.

```
plugins/
  SkinHairColor.asi
  SkinHairColor.ini
  SkinHairColor_core/
    SkinHairColor_core.dll
```

## Menu

Press **F7** in game (default).

- While the menu is open the camera frames the character you are playing from the chest up, on the right side of the screen. The character stands still and looks ahead, and actions are blocked (pause still works)
- **Turn the character:** drag with the mouse on the picture, or Q/E. The mouse wheel zooms
- **Mouse:** click a row to select or press it, use `<` `>` or the wheel over a row to change it
- Up/Down selects a row, Left/Right changes it (hold Shift for steps of 1)
- **Hair part** picks All, Roots, Upper, Middle or Tips. Parts left at Original keep the game's color
- **Custom color** opens a hue wheel and a color square: click or drag in them (or arrows for the square, Q/E for the wheel). OK or Enter keeps, Cancel or Backspace cancels
- **Recent colors:** the last 5 colors you kept, under the wheel. Click one to use it again
- The mouse needs the game in windowed or borderless mode
- **Keep settings ON** saves your colors and applies them every time you play, while the mod is installed. **OFF** starts each game with the original colors
- **Menu key:** press Enter on it, then press the key you want. If you forget it, set `key=F7` in the ini file. You can type any key name there (`INSERT`, `HOME`, `PAGEUP`, `F10`, `K`...)
- The menu key or Backspace closes the menu

## Settings file

The menu writes `SkinHairColor.ini`. You can also edit it by hand, for example to type an exact hair color.

| Key | Values |
| --- | --- |
| `skin_tone` | -100 (lighter) to 100 (darker), 0 = original |
| `skin_warmth` | -100 to 100, 0 = original |
| `hair_root`, `hair_upper`, `hair_middle`, `hair_tips` | `#RRGGBB`, empty = original |
| `hair_color` | one color for the parts left empty |
| `beard_brow_color` | `#RRGGBB`, empty = original |

The in-game shading can make a hair color look a little different from the code you typed.

If something does not work, open an issue and attach `plugins/SkinHairColor.log`.

## Credits and license

Made by [@NatheJRosell](https://github.com/NatheJRosell) (idea, direction and in-game testing), with code written by Claude.

Based on [Modmee Character Editor](https://github.com/Modmee/modmee-character-editor) 0.43.8 by the Modmee contributors, modified in December 2026. The skin and hair techniques are their work. See `NOTICE.md` for further attributions.

Licensed under GPL-3.0-or-later (see `LICENSE`). If you share a build or a modified version, share its source under the same license.

Unofficial fan project, not affiliated with or endorsed by Rockstar Games, Take-Two or the Modmee authors.

portwatch-verify-tvveel1ayoat
