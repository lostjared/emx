# EMX editor and map viewer

Open `emx-editor.exe` to start with an untitled copy of Training Grounds. Press **F5** to try it, or use **File > New** for a blank map. Run `scroller.exe` to play Training Grounds directly. You can also drop a level file onto the viewer executable in Windows Explorer.

Keep the executables, DLLs, `platforms` and `assets` together. The Windows build uses Qt 6 Widgets for the editor.

## Starfall Crossing

Choose **File > Open**, select `assets/levels/starfall.lvl` with the default `level.gfx`, then press **F5**. Follow the lower route or jump between the high platforms for extra pickups. The green flag is in the launch gate at the far right of screen six.

The 480 by 45 map uses every terrain tile. The eight new tiles occupy IDs 15 through 22 in order. Canopy, sunstone, aqueduct and amethyst are solid. Cinder is lethal. Bulkhead, caution stripes and powerline are solid, so you can jump from the striped edges over the lava.

## Clockwork Depths

Open `assets/levels/clockwork.lvl` with `assets/img/level.gfx` and press **F5**. This 640 by 180 map spans eight screens across and four down. Head right through the blossom gardens. Follow the cyan stars down each shaft and reverse direction at the bottom. Cross the aqueduct, climb the brass clockworks and find the green flag in the lower-left vault. High platforms offer extra pickups and routes over the hazards.

The map uses all 31 terrain IDs. IDs 23 through 30 are rosebloom, heartwood, seaglass, ripple, clockgear, copper, obsidian and nova. The water ripples and nova stars are passable. The other six new tiles are solid.

## Play in a browser

Double-click `EMX-Player.html` or choose **Run > Open browser player** in the packaged Windows editor. Select **Play Starfall Crossing** to try the built-in level. The page includes the WebAssembly viewer and the demo, so it works offline. Use a browser with WebAssembly and `DecompressionStream` support.

To share a level, choose **File > Export** (Ctrl+E), select **Browser level package (.emxp)** and save. The editor exports a snapshot including unsaved edits and leaves your working file unchanged. Send the `.emxp` file to anyone with the player. They can select **Open package** or drop it onto the menu. The page unpacks it locally in memory.

The game fills the available window at 16:9, with black bars where needed. Use the desktop controls or the on-screen movement, jump and shoot buttons on touch devices. **Esc** or **×** returns to the menu to load another level.

### Level download page

Run `python -B web/gallery.py` from the repository root with Python 3. It builds `dist/EMX-Gallery/index.html`, six level packages, the screenshots and a ZIP of the levels. Preview the page by opening the generated HTML locally.

To publish the gallery, extract the contents of `dist/EMX-Gallery.zip` into the site's `/emx/` directory, alongside `EMX-Player.html`. Keep the `images/` and `levels/` directories intact. The archive contains its own `index.html` and leaves the player in place. The player links point to [the EMX web player](https://lostsidedead.biz/emx/EMX-Player.html).

Share a level with a link such as `EMX-Player.html?level=clockwork`. When served over HTTP or HTTPS the player loads the matching package from the adjacent `levels/` directory. Use one lowercase name without an extension. The available names are `clockwork`, `starfall`, `training`, `level2`, `brick` and `level1`. The player rejects unknown names, paths, URLs, duplicate level parameters and redirects. When opening the HTML directly from disk, use **Open package** or drag and drop instead.

The player and gallery share the map list in `web/catalog.py`. Rebuild both after changing the list. Each map needs a matching screenshot at `web/gallery/images/<map stem>.jpg`. A course has a finish flag. The older exploration maps have no finish flag. The gallery calls `brick.lvl` **Brick Run** to distinguish it from `level1.lvl`. Both maps retain their original internal title of **Level 1**.

### Font license

The viewers and exported levels use [DejaVu Sans Bold 2.37](https://github.com/dejavu-fonts/dejavu-fonts/releases/tag/version_2_37). Each `.emxp` includes the original font with its embedded Bitstream Vera and Arev license notices. The full upstream license is in `assets/img/FONT-LICENSE.txt` beside the font, in the gallery and levels ZIPs, and under **Font license** in the offline player.

### Package format

An `.emxp` file starts with `EMXP` and a 32-bit big-endian expanded size followed by a zlib stream. The expanded data starts with version byte `1`. Eight entries follow, each with a 32-bit big-endian byte length and its contents. In order, they hold the binary level, selected graphics package, hero graphics, enemy graphics, shot bitmap, font, selected background bitmap and star graphics. The final entry has zero length when the star effect is off. The expanded package limit is 96 MiB.

## Choose a graphics backend

Open **Run > Run settings** (Ctrl+Shift+R) and choose **Graphics backend**. Close the dialog and press **F5**. If a playtest is already running, stop it before starting the next one. The editor remembers your choice across sessions.

| Backend | Standalone viewer | Requirements |
| --- | --- | --- |
| SDL2 (default) | `scroller.exe` | SDL2 and SDL2_ttf |
| SDL3 / OpenGL | `scroller-gl.exe` | SDL3, SDL3_ttf and a driver supporting OpenGL 3.3 core |

Both viewers use the same maps, controls, graphics packages, resolution options and command-line arguments. The window title shows the active backend. If the OpenGL viewer is missing from the selected folder, the editor disables that choice and uses SDL2. If the driver cannot create an OpenGL context, check **View > Console** and select SDL2 in Run settings.

## Drawing a level

A screen is 80 by 45 tiles. Each tile is 16 pixels square. Keep the two-by-four area marked **Start** clear and put a platform below it. The first swatch clears terrain. A red marker is a hazard. Put a green flag in the player's path to finish the level.

| Key or gesture | Action |
| --- | --- |
| B / E | Paint / erase terrain. Ctrl+B changes the brush dimensions. |
| L / R / X | Drag a line, rectangle outline or filled box. Esc cancels a drag. |
| F | Fill matching terrain connected horizontally or vertically. |
| I or middle-click | Sample terrain and return to the pencil. |
| O / N | Place the selected object / enemy at its upper-left tile. |
| Right-click | Place an object with the pencil. Remove a sprite with Eraser, Object or Enemy. |
| G | Toggle the grid. |
| Ctrl+arrows | Pan one tile. Click or drag in the overview to jump across the map. |
| Ctrl+Z / Ctrl+Y | Undo / redo a gesture. The editor keeps 100 undo steps. |
| Ctrl+S / Ctrl+Shift+S | Save / Save As. Choose binary .lvl or text .txt. |
| Ctrl+E | Export a copy without changing the active file. |
| F5 or Ctrl+R | Start or stop a playtest using a temporary copy of current edits. |
| Ctrl+Shift+R | Set the graphics backend, viewer folder, playtest background and resolution. |

Terrain edits preserve sprites. One object or enemy can be placed at each anchor. Walkers and blue Patrollers fall straight down onto the first platform and turn at ledges or walls. The Patroller stays within ten tiles of her starting column. A Sentry moves vertically up to five tiles each way. A Hopper jumps forward after landing. The variants use tinted versions of the bundled enemy animation.

Maps store tile and sprite IDs. If using custom art, select the matching graphics package and bitmap again when opening the map. Use **Edit > Graphics packages** to build a package. Reserve the first tile for empty space. Maps may contain up to 4,194,304 tiles.

## Viewer controls

Move with the left and right arrows, jump with **A**, and hold **S** to fire up to eight shots per second while standing or walking. Firing pauses in the air and resumes on landing if you keep holding **S**. **Tab** pauses play and lets you pan with all four arrows. Tab again restores your position. **R** restarts and **Esc** exits. Reaching a finish flag shows your score and lets you replay.

The viewer accepts a map path on its own or named arguments. Individual options are optional.

```powershell
.\scroller.exe -l assets/levels/brick.lvl -g assets/img/level.gfx -b assets/img/backgrounds/bg2.bmp -r 1280x720
.\lvl-convert.exe -i assets/levels/training.lvl -o example.txt -t
.\lvl-convert.exe -i example.txt -o example.lvl -b
.\gfx-cmp.exe -l -i assets/img/level.gfx
```

## Build and test

Use CMake 3.20+, a C++20 compiler, Qt Widgets, SDL2 and SDL2_ttf. Qt Test enables the editor workflow tests. For example, in an x64 Visual Studio developer shell with Ninja and the vcpkg packages `qtbase`, `sdl2` and `sdl2-ttf` installed, run the following commands. Adjust the toolchain path for your machine.

```powershell
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=cl -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake
cmake --build build/release
ctest --test-dir build/release --output-on-failure
```

CMake builds the OpenGL viewer automatically when it finds SDL3, SDL3_ttf and OpenGL. For vcpkg, add `sdl3` and `sdl3-ttf`. Configure with `-DEMX_BUILD_SDL3=OFF` for an SDL2-only build. On a machine with an OpenGL display, configure with `-DEMX_TEST_OPENGL=ON` to test all six maps in OpenGL and launch both backends from the editor.

The build copies assets beside the executables. Keep personal maps outside the build tree so rebuilding cannot replace them with bundled examples. CTest uses the Qt offscreen platform and SDL dummy driver to check application startup, editing, save and reload, enemy movement, and rendering of all included maps.

### Build the WebAssembly player

From the repository root in WSL with Emscripten, CMake, Ninja and Python 3 installed, run the following commands. The first build may download the SDL2 and SDL2_ttf ports.

```sh
source $HOME/emsdk/emsdk_env.sh
emcmake cmake -S . -B build/wasm -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/wasm --target web-player
```

Open `build/wasm/web/index.html` locally or serve it on a static site. This single file contains the compiled game, scripts, styles and Starfall Crossing. To enable the editor's **Run > Open browser player** command, copy the file beside `emx-editor.exe` as `EMX-Player.html`.
