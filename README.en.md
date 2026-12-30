# Milkfrog · A desktop pet for Codex

[简体中文](README.md) · **English** · [Personal use at work is allowed](#licensing-and-personal-use-at-work)

In a pink nightcap, Milkfrog types along while you work and sneaks a cookie during breaks.

**[Download Milkfrog v1.0.0 (ZIP)](https://github.com/pinskyrobin/codex-milkfrog/releases/download/v1.0.0/milkfrog-v1.0.0.zip)** · [Release notes](https://github.com/pinskyrobin/codex-milkfrog/releases/tag/v1.0.0)

![Milkfrog typing, eating a cookie, waving, running, and looking around](preview/milkfrog.gif)

The preview shows five animations side by side. Only one Milkfrog appears on your desktop.

## Install Milkfrog in Codex

These instructions cover macOS versions of the Codex desktop app that support local custom pets. The [milkfrog](milkfrog/) folder contains everything you need. You can skip the build tools if you just want the pet.

1. Extract [`milkfrog-v1.0.0.zip`](https://github.com/pinskyrobin/codex-milkfrog/releases/download/v1.0.0/milkfrog-v1.0.0.zip) to get the `milkfrog` folder.
2. In Finder, press **⌘ ⇧ G** and enter `~/.codex`. If you set `CODEX_HOME`, open that directory instead. Create a folder named `pets` there if it doesn't exist.
3. Copy the entire `milkfrog` folder into `pets`. If a folder with that name already exists, move it outside `pets` as a backup first.
4. In Codex, open **Settings → Pets** and select **奶蛙**. That's Milkfrog's display name, even in English. If the list hasn't refreshed, let any active tasks finish, then quit and reopen the app.
5. If the pet is hidden, enter `/pet` in the composer or choose **Show pet** from the command menu. Enter `/pet` again to hide it.

The two files should sit directly inside `milkfrog`. With the default settings, the folder should look like this.

```text
~/.codex/pets/milkfrog/
├── pet.json
└── spritesheet.webp
```

### If you already cloned the repository

Run these commands from the repository root, then follow steps 4 and 5 above. If the destination folder already exists, the commands stop before copying any files.

```sh
pets="${CODEX_HOME:-$HOME/.codex}/pets"
mkdir -p "$pets" &&
  mkdir "$pets/milkfrog" &&
  cp milkfrog/pet.json milkfrog/spritesheet.webp "$pets/milkfrog/"
```

## Use and troubleshoot Milkfrog

- **Resize or move the pet.** Open **Settings → Pets → Customize** and adjust **Pet size**. Drag the pet to move it.
- **If Milkfrog is missing**, check that both files are directly inside `pets/milkfrog/` and that your app version and workspace support custom pets. See the [OpenAI guide to pets](https://developers.openai.com/codex/pets).
- **Restore your previous pet.** Select it in Settings. To uninstall Milkfrog, delete the `pets/milkfrog/` folder after switching.

## Rebuild from source

The renderer uses your CPU to draw all 77 frames from a 3D model. It runs locally without Blender, a dedicated GPU, or external images.

### Set up the build tools

On macOS, install [Node.js](https://nodejs.org/) 22.12 or later with npm and a C++17 compiler. If you don't have Apple's Command Line Tools, run `xcode-select --install` and finish the installation. To use a different compiler, set `CXX` to the path of its executable.

Run these commands from the repository root.

```sh
npm ci
npm run build
npm test
```

Run `npm ci` before your first build and whenever dependencies change. After editing the source, run `npm run build`. The build validates the new [sprite sheet](milkfrog/spritesheet.webp) and [animated preview](preview/milkfrog.gif) before replacing the files in the repository. Your installed pet stays unchanged until you copy the new files into Codex.

Run `npm test` on its own to check the existing files without rendering them again. It checks the pet ID, image dimensions, occupied cells, transparency, margins, and GIF frame count. You can safely delete the compiler output and intermediate frames in `build/`.

### Customize the appearance and animations

Most changes happen in [src/milkfrog.cpp](src/milkfrog.cpp). Search for the names below to find the relevant code. The x-axis points right, y points down, and z points toward the viewer.

| Feature | Search for | What to change |
| --- | --- | --- |
| Nightcap colors | `pink`, `hatBand`, `frost` | Set the RGB values for the cap, band, and pom-pom, respectively. Each channel ranges from 0 to 255. |
| Body and face | `radius()`, `base()` | Adjust the body outline, eye size, and curve of the smile. |
| Shoulders and legs | `arm()`, `foot()`, `join()` | Adjust the limb curves and how smoothly they blend into the body. |
| Cookie and laptop | `Render::props()` | Change the position, shape, or material of each prop. If you move the cookie, check the hand position controlled by `nibble` in `render()`. |
| Movement and gaze | `tracks`, `render()` | Adjust the poses, travel directions, and pupil offsets. |
| Preview content and speed | `makePreview()` in [src/build.cjs](src/build.cjs) | Edit `poses` or `delay`. The GIF speed affects only the preview. |

**Give Milkfrog a light blue nightcap.** Change the color definitions to `pink{130, 186, 247}`, `hatBand{163, 207, 255}`, and `frost{220, 239, 255}`. Run `npm run build` and open `preview/milkfrog.gif` to see the result.

**Keep the hands closer to the keyboard.** Find `16 * lift` in `render()` and change `16` to `10`. To change which four poses appear in the typing loop, edit row 7 of `tracks`, counting from zero. The default is `{Type, {2, 5, 8, 11}}`. Each number selects one of 25 points in the motion cycle, from 0 to 24. Check the waiting and review animations too, since they share the same base pose.

### Update the installed pet

Check the preview, then copy both files from `milkfrog/` into the installed folder, replacing the previous files. To keep a backup, copy the old folder outside `pets` first. If you installed an earlier version under a different folder name, select the new version before moving the old folder out of `pets` to avoid duplicate entries.

To change the name or description in the pet list, edit `displayName` or `description` in [milkfrog/pet.json](milkfrog/pet.json). Keep both the folder name and `id` set to `milkfrog`. For a metadata-only change, run `npm test` and copy just the updated configuration file.

## Sprite sheet layout

Codex V3 uses a transparent, lossless 1536 × 3536 WebP with 8 columns and 17 rows. Each cell measures 192 × 208 pixels. Row and column numbers start at zero. Keep each action in its assigned cells and leave unused cells fully transparent.

| Rows | Columns | Action |
| --- | --- | --- |
| 0 | 0–3, 6 | Idle cookie animation in columns 0–3 and a neutral gaze in column 6 |
| 1–2 | 0–3 | Run right, then left |
| 3–8 | 0–3 | Wave, jump, react to failure, wait for input, work, review results |
| 9–10 | 0–7 | Look in 16 directions, starting straight up and moving clockwise in 22.5° steps |
| 11–16 | 0–3 | Run up, down, up-right, up-left, down-right, down-left |

The `cells()` function in [src/validate.cjs](src/validate.cjs) defines which cells contain frames. Open the full sprite sheet to inspect the animations omitted from the preview GIF.

## Licensing and personal use at work

**You can use Milkfrog on your work computer.** Employees and freelancers may install, run, modify, and rebuild Milkfrog as a personal desktop companion on their own or employer-provided computers, including during paid work. You don't have to publish personal changes or display credit on screen. Follow your employer's software policies on work devices.

| Material | License | Sharing requirements |
| --- | --- | --- |
| [Source code](src/) and compiled versions | [Project-specific MIT-NC 1.0](LICENSE) | You may use, modify, and distribute the software for noncommercial purposes. Include the full `LICENSE` file to preserve the copyright notice, permissions, and disclaimer. |
| Original content the project can license in the [pet assets](milkfrog/) and [previews](preview/) | [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/) | Share only for noncommercial purposes. Give credit, link to the source and license, retain applicable notices, and indicate changes. Share adaptations under terms allowed by the ShareAlike provision. |

Personal use at work does not automatically cover organization-wide deployment or distribution to others. Selling the pet, bundling it with commercial products or services, or using it for commercial promotion requires separate permission. The project's custom MIT-NC license restricts commercial use. The standard MIT License does not apply.

This unofficial fan project licenses only the rights its contributors can grant. Rights in the original characters and reference works remain with their respective holders. See [LICENSE](LICENSE) for the full terms.

You can use the following credit when sharing the original assets. If you adapt them, add a description of your changes.

> [Milkfrog (奶蛙)](https://github.com/pinskyrobin/codex-milkfrog) © pinskyrobin · [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/)
