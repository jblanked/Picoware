# Pico Scene Studio

**2.0.0-beta.1** · A C++ desktop editor for building, testing and sharing 2D and 3D games for Picoware.

![Pico Scene Studio with a sample project](help/images/new-game.png)

## First game

1. Open Studio. Choose **New Game… → 2D Collection Game** or **3D Exploration Game**.
2. Click **Next**, choose a new project folder and click **Create Project**. Press **F5** to play. Press **Stop** to return to the editor.
3. Choose **Build → Check PicoCalc Compatibility**. Then use **Package Game…** for a player ZIP, **Install on PicoCalc…** for USB, or **Project → Archive Project…** for an editable copy.

Press **F1** for the [offline guide](help/00-start.html). See [recovery and recent projects](help/28-project-tools.html), [project tools](help/29-project-browser.html), [release notes](CHANGELOG.md) and [roadmap](ROADMAP.md).

## Desktop packages

The desktop workflow builds Linux x86-64 AppImage, macOS app ZIP and Windows x64 ZIP candidates. A package is ready for its platform after its native checks succeed. The beta packages are unsigned for public distribution.

- **Linux** — Mark the AppImage executable and run it. If FUSE is unavailable, run with `APPIMAGE_EXTRACT_AND_RUN=1`.
- **macOS** — Extract the ZIP and open the app. CPU rendering is used on macOS.
- **Windows** — Extract the entire ZIP and run `bin\pico-scene-studio.exe`. Keep the DLLs and plugins alongside it.

Only USB installation needs [mpremote](https://pypi.org/project/mpremote/). The supported game target is Picoware MicroPython on PicoCalc with Pico 2 W. Use a firmware build with the native engine. The compatibility check builds in memory. Confirm actual memory use and playability on your device.

## Build from source

Use Git, CMake 3.20+, a C++17 compiler, Qt 6.5+ Widgets, Multimedia and Test, libarchive and zlib. The first configure downloads Pico Game Engine at `c2461ca4ce7937045d09f427815d40c08f79904d`. For an offline build, pass `-DFETCHCONTENT_SOURCE_DIR_PICO_ENGINE=/absolute/path/to/pico-game-engine` to CMake. No Python environment is required for the editor.

- **Linux** — Install the development packages for these dependencies. On Arch use `sudo pacman -S --needed base-devel git cmake qt6-base qt6-multimedia libarchive zlib`. For a desktop GPU, add OpenGL/EGL development libraries. Run `./start-editor.sh`.
- **macOS** — Install Xcode Command Line Tools, then `brew install cmake qt libarchive` and run `./start-editor.sh`.
- **Windows** — Use Visual Studio 2022 with Desktop development with C++, Qt MSVC x64 and vcpkg. Set `VCPKG_ROOT` to the vcpkg directory. Run `vcpkg install libarchive:x64-windows zlib:x64-windows` and then `start-editor.cmd` from an x64 Qt developer prompt with the Qt bin folder on PATH and `CMAKE_PREFIX_PATH` set to the Qt installation.

To run the checks and install a local Release build, use these commands from the editor source directory. Use the same toolchain and Qt configuration as your launcher.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix dist/stage
```

For Windows and macOS package staging, configure with `-DSTUDIO_DEPLOY_QT=ON`. Linux AppImage builds use `sh packaging/appimage.sh build dist/Studio.AppImage /path/to/runtime-x86_64` after installing squashfs-tools. The script verifies the [type 2 runtime](https://github.com/AppImage/type2-runtime/releases/tag/continuous) checksum. Review and update the pin when the upstream continuous release changes. Build Linux release artifacts on the oldest supported distribution and test them on a clean desktop.

Studio uses the same [GNU GPLv3 license](LICENSE) as Picoware. See [third-party notices](THIRD_PARTY.md).

To test the optional Blender bridge, run `python3 tests/blender_roundtrip.py` with Blender on PATH or append its executable path. Add `--interactive` on a desktop to also check startup and the return trip in a real Blender window. The test closes its own disposable window.

## Editor workflows

Use **Help → View Log…** in Studio or the Asset Editor to inspect recent activity. **Help → Open Log Folder** reveals `studio.log` and its previous copy. Logs stay local and can include file paths. See [diagnostics](help/15-workspace.html#log).

In **Asset Library**, filter by **All categories** or use **Set category…** to choose or create a group. Categories are local to your Studio profile and work with search, type filters and Favorites.

To edit a mesh in Blender 5.0 or newer, check **Options → Editor Settings… → Blender**, then select a model in the library and click **Edit in Blender…**. Studio includes the Picoware bridge. For a placed mesh, click the Blender icon beside **Asset Editor** on the **Design** toolbar. In Blender’s right sidebar (**N**), choose **Studio → Send to Studio**. Turn on **Close after send** to quit that session after a successful transfer. Save any .blend work first. See the [Blender guide](help/31-blender.html) for UV, texture and animation limits.

To open a saved project directly, pass its path, for example `./start-editor.sh "My Game/My Game.picoproject"`. Scene files (`.picoscene`) work the same way.

**Project → New Game…** previews ten editable projects, including **2D Maze Runner**, **3D Escape Room**, **3D Dungeon Explorer**, **3D Adventure Quest**, **3D Mystery Game** and **3D Arena Shooter**. Select a preset, click **Next**, choose a project name and parent folder, then click **Create Project**. Press **F5** to play. [New Game walkthrough](help/21-new-game.html)

**3D Arena Shooter** starts Pulse Circuit, a 22 × 16 arena with two side lanes, six cover blocks and up to five armed humanoid rivals. Move with WASD, turn with Left/Right or right-drag and fire with Space or a left click. On PicoCalc use the arrows and Center. A gold X shows a hit along with the rival’s remaining HP. A red X marks a rival out. The same pulse-pistol model appears in the asset library.

Double-click a free prop in **Scene Objects** to edit its **Trigger → Condition → Action** graph. All actions on one prop share the same trigger and condition. The Node Editor follows selection in both views. Follow matching inventory links from a key to its door or use **Copy logic** and **Paste logic** to reuse a behavior. Save a reusable object event without a destination with **Save Group**, then choose **Start from… → My Presets**, select it and click **Use preset**. Object edits enter scene history immediately. Renaming a unique pickup updates local object requirements. **Check rules** flags missing local item sources.

Use **Start from…** on a free prop to link **Readable note**, **Hidden clue** and **Objective complete** through inventory items. In **Scene rules → Node Library**, choose **Configure…** to set a score, shield value or message before inserting a group. Open **Gameplay → Node Library** or **Project → Node Library** to search the category tree. In 3D, choose **Use on prop…** for an object behavior or **Insert Group** for a scene rule. Both pickers share **Favorites**, **Recently Used** and **My Presets**. [Node preset examples](help/23-node-editor.html#presets)

Open **Gameplay → Node Editor** and choose **Scene rules** in 3D to connect triggers, conditions and actions in a panel below the scene or tile map. Click a dropdown or value on a node to edit it. Click **+** or drag a wire to empty space to add a compatible node. Double-click a header to zoom in and press **Home** to frame all nodes. Use **Dock** to move it to another edge, or **Return to canvas** to float it. **Apply** updates the scene without closing the panel. **Resume** applies pending scene rules before continuing Play. **Revert** reloads its rules. Reopen a hidden graph with **View → Node Editor**. **Save Group…** stores selected rules in the local **Node Library**. Insert a group in another project to customize an independent copy. The desktop editor saves scene rule node positions with the scene and exports the same ordered rules to PicoCalc. [Node Editor walkthrough](help/23-node-editor.html)

Choose **Gameplay → Visual Rules** to add and reorder rules or **Gameplay → Script** to edit the same rules as text. **Project → Gameplay and Logic…** also opens this editor. Rules travel with the scene into Play and the PicoCalc build. [Gameplay language and examples](help/22-gameplay.html)

Open a project and choose **Gameplay → Game Flow → Add Node → Title Menu Setup** to [connect a logo, menus, levels and credits](help/34-game-flow.html). Right-click a node and choose **Edit Logo**, **Edit Menu** or **Open Level**. Double-click to open it directly. **Play Game** follows the project graph. **F5** tests just the current scene. PicoCalc builds stream the current screen’s artwork from the app on SD.

Choose **Project → New One-Room Project…** to start a playable room. **Build → Build PicoCalc App…** produces a self-contained Picoware SD app for flat or terrain scenes with meshes and animated PWBB billboards. Studio automatically [bakes textured props to face colors](help/25-textures.html#picocalc) for PicoCalc and lists them in **Build Output**. The scene and library retain the textures. Copy the generated Python file to `picoware/apps/games/` and launch it under **Applications → Games**. Projects reopen their selected opening scene through **File → Open…**. [Project walkthrough](help/09-projects.html)

**Project → New Key and Door Project…** creates a playable two-room example. Select an object and open **Add event…** or **Edit event…** to author touch triggers, interaction prompts, item conditions, messages and room transitions. **Project → HUD Item Indicator…** displays an inventory item in a chosen corner. Desktop Play and the PicoCalc SD app remember pickups while travelling between scenes. [Events and HUD walkthrough](help/10-events.html)

**Project → New 3D Exploration Game…** creates Beacon Run. Set the first-person eye height on Player Start, pick up the key, unlock the second room and reach its animated exit beacon. Use the **Level exit** preset on any free prop to add your own completion message and restart. [3D exploration walkthrough](help/12-exploration.html)

**Project → New 2D Collection Game…** opens Gem Trail, a playable top-down tile map. Paint walls and gems, move the player start, and edit the two animation frames for the player and each gem. Press **F5**, then **Enter**, to play. **Build → Build PicoCalc App…** packages the edited map, sprites, score and pickup sound into one SD app. [2D tile game walkthrough](help/11-tile-games.html)

**Build → Install on PicoCalc…** builds the current game, transfers it over USB, verifies the file on the SD card, and restarts Picoware. If the SD file has different contents, confirm **Replace** or choose **Cancel** to keep it. If an older Apps copy could hide the new game, **Back Up and Install** keeps that copy under a backup name after verification. Open **Applications → Games** and select the name shown in **Build Output**. Names that lose characters during conversion, such as `Moon Run`, receive a stable suffix. The USB command needs `mpremote` on your computer (for example, `uv tool install mpremote`). [USB installation walkthrough](help/14-usb-install.html)

**Build → Package Game…** builds a ZIP for Picoware MicroPython on PicoCalc (Pico 2 W). Send the ZIP to a player. They unzip it and copy the included app into the SD card’s `picoware/apps/games/` folder. **Build → Build Output** shows which scenes were included, where the package was saved, or which object needs attention. [Packaging and installation walkthrough](help/13-packaging.html)

Press **F1** or choose **Help → Scene Studio Guide** to open the offline manual docked on the right. Use **Dock** to move [Help](help/15-workspace.html#dock-help) to another edge, or **Return to canvas** and **Detach window** to read it separately. Browse Contents or search the article text for a task, tool or shortcut. The guide includes examples and screenshots from the editor.

After **Continue to editor**, the editor shows a small village in the 3D view. The view selector also offers **2D Layout**, **Split** and **Quad View**. Right-click a prop for its pie menu or open the selection label on the canvas for exact values. [Canvas overlays and pie menus](help/15-workspace.html)

Use **File → New** for an empty scene. Click **Add Asset**, choose a sprite in **Asset Library** and click **Add to scene**, or double-click it. Drag its footprint in the layout or edit X, Y (height), Z, rotation and scale in the inspector. The gold arrow sets the player start. Scroll over the layout to zoom around the pointer. Drag empty space or middle-drag anywhere to pan. The 2D toolbar offers **Zoom In/Out** around the view center, **Frame Selection**, **Frame Scene**, **Full Map**, and **Show Grid**. Frame Selection fits the selected objects or player start. Frame Scene includes all objects and the start. Full Map restores the world bounds. Click an asset in either view to select its instance. Choose **Move**, **Rotate**, or **Scale** above the views. Drag a labeled arrow to move along its world axis (X/Z in the map, X/Y/Z in the preview), a colored ring to rotate about world X (red), Y (green), or Z (blue), or a colored square to scale along the object’s local X, Y, or Z axis. Drag the gold center square diagonally up-right to scale all dimensions proportionally. In the top view the separate Y grip adjusts height. The inspector and right-click transform dialog also accept exact scale values for each axis. Drag inside the rotation gizmo, between the rings, for free trackball rotation. The inspector and right-click transform dialog accept exact X, Y, and Z angles. Existing scenes open with their original Y rotation. Both views and the inspector update as you drag. In the 3D preview, drag the asset sideways or up and down. Hold **Shift** before dragging to keep its height fixed and move it across the ground plane. Drag upward to move it away from the camera, downward to bring it closer. Right-click it to edit its transform, replace its sprite, duplicate it or remove it.

Drag an asset from the library onto the layout or the 3D scene to place it at the pointer. To repeat a prop or a group, **Ctrl-drag** a selected object with the Move tool. Release to leave the copies selected. **Ctrl+D** also duplicates the selection, and **Delete** removes it when a viewport or the scene list has focus. Both commands are in **Edit**. City roads and lots use their grid placement tools.

Choose a spacing from **Snap** in the top strip to align placement and movement to the world grid. Both views share the setting. Axis rotation then moves in 15° steps. Choose **Off** for free movement, or enter an exact value in the inspector at any time. Press **F** in a viewport to frame its selection. **Edit → Undo / Redo** reverses or reapplies an edit, including an entire drag or group duplication in one step.

Choose **Box Select** and left-drag a rectangle, or choose **Lasso Select** and draw a loop. Both are in the **Select** menu above the canvas. **B** toggles between your last selection tool and your last transform tool. It starts with Box Select and Move. A new drag replaces the selection, **Shift** adds, **Ctrl** subtracts, and **Esc** cancels a drag. From any tool, **Ctrl + right-drag** draws an additive lasso and **Ctrl + Shift + right-drag** subtracts. Box and lasso selection in the layout include overlapping footprints. In shaded and wireframe modes, clicking a mesh picks the upper surface. The 3D and quad views select visible object pixels, including in Play. Highlights and the scene list stay in sync. Switch to **Move** to drag selected free props together. Grid placements keep their addresses. Inspector X/Y/Z edits move the free props together by an exact amount. Rotation, scale and reset edit the active object identified in Transform. **Remove** acts on the whole selection.

Use **Edit → Arrange** to align free props to the active X, Y or Z, distribute their origins evenly along any axis, or rotate and scale the selection around its average position. Groups containing billboards support Y rotation only. **Edit → Visibility** hides, isolates or locks objects during editing. Both menus also appear under **Select**. [Arrange and protect a row of crates](help/19-arrange.html) · [Align heights and tilt a group in Quad](help/20-arrange-3d.html)

Choose **Design → Asset Editor** to [model a prop](help/24-asset-editor.html), [paint a texture](help/25-textures.html), [animate parts](help/26-animation.html) or [draw and bake a billboard](help/27-billboards.html) directly in the scene editor. Select a free prop first to edit a copy in place. **File → Save Project…** writes a Sprite3D mesh with its matching `.editor` file and any UV and texture files. **File → Save to Library and Return to Scene** adds the copy to the library and applies the selected scope. **File → Export…** writes game files.

In a 3D room, use **Terrain → Terrain Editor…** to generate a walkable object. Choose **Save Terrain to Library…** to reuse it. Drag copies into a room, move, rotate or scale them and sculpt each independently. Play and the PicoCalc SD app use the highest surface at each position. Start with **16 × 16** and check performance on the device. [Terrain guide](help/33-terrain.html).

Right-click in **Asset Library** and choose **Generate Asset…** to create a tree, rock or building. Adjust the seed and shape in **Tools**, then **Save to Library** to keep the settings. **Bake to Mesh** switches to ordinary modeling tools. See the [procedural generator](help/32-generator.html).

The searchable **Asset Library** contains bundled sprites and your imports. [Right-click an asset](help/01-assets.html#menu) to place, edit, duplicate or organize it. **Delete from Library…** always asks for confirmation. It removes only the custom library entry and its preferences. Existing scene objects and original import files stay intact. **Import assets…** accepts PicoGTA mesh files (`.sprite3d`), UV maps (`.uv`), and textures (`.rgb565`). Keep companion files together with their original names. Studio validates [Blender texture bundles](help/01-assets.html#atlas) and preserves UV maps before an image is assigned. Choose a mesh to import its available skins, or choose one texture to import just that variant. Meshes without materials use their face colors. Imports persist across editor sessions, and saved scenes embed the assets they use. Reopen the panel from **View → Asset Library**.

In **Animation**, use **Bake in Studio** or **Bake in Blender…** to render a model’s poses. Review the views in **Billboard**, choose **Apply to this object** for a placed model and click **Save Billboard**. Edited sources prompt for review before saving older frames. See the [billboard workflow](help/27-billboards.html) for display timing, memory and Blender limits.

Use **Import assets…** for Picoware or Blender PWBB v1 billboard `.bin` files. Search **billboard** to see their thumbnails, then double-click one to place it at its authored world height. Y rotation controls the facing direction. Keep the Blender billboard metadata beside the binary to align its first view to the exported forward axis. The editor accepts a matching `.bin.json`, or `metadata.json` in a folder with one billboard. **Play** previews the file’s poses at its recorded frame rate. Saved scenes embed the frames and transparency masks.

The importer reads 40-byte triangle records, six little-endian float32 UV coordinates per triangle, and little-endian RGB565 textures of 64 × 64, 128 × 64 or 128 × 128 pixels. The desktop editor supports up to 2,048 triangles per mesh.

The layout covers PicoGTA’s 840 × 840 world (X/Z from −420 to +420). Major grid lines mark 84-unit road blocks. Search **road-flat** to place a straight, bend or hill at scale 1. A straight follows Z at 0° and X at 90°. When all four hill section files are together, importing a section also adds the complete **road-flat-hill**. Play mode follows the placed road surface and hill banks.

Use **City → Import PicoGTA models…** to select PicoGTA’s `src/assets` directory once. **Generate PicoGTA block…** adds the four bordering streets and up to 20 building lots at the given grid column and row (−5 through 4). Neighboring blocks share their border street. Building sizes and street-facing doors follow PicoGTA’s coordinate rules, and the generator leaves hill banks clear. Choose **City → Open full PicoGTA map…** to create an editable scene covering all 100 blocks. The static layout contains 220 roads and 1,719 buildings. A desktop scene holds up to 4,096 objects. C++ export constructs every placed object at startup; device memory depends on the assets and target.

**Add road segment…** and **Add building lot…** place individual grid elements. Right-click one and choose **Placement** to change its address, road profile or building model. A road starts at the given intersection and runs 84 units along positive X or Z. Its dashed line on the layout map shows the path center. Ordinary library props retain free transforms. C++ exports include the authored `gridObjects` addresses and `pico_studio::sampleRoad(placement, progress, laneOffset, sample)` for querying road position, elevation and grade. Grid placements are saved in version 6 scenes.

**Display → Ground Shadows** in the 3D view toggles the scene’s daylight shadows. In flat rooms made from face-colored meshes, the editor and PicoCalc SD app project the mesh silhouettes onto the floor and other props. The SD app bakes these shadows at build time. In PicoGTA scenes, meshes cast simplified bounds-based shadows and billboards cast their sun-facing animation mask onto the ground and PicoGTA roads. The switch is saved with the scene and carried into C++ export. Enable the engine’s alpha polygon callback for blended shadows on the target display.

Asset Library, Scene Objects and Transform float over the canvas. Drag a panel by its name to move it or use its lower-right grip to resize. Drag the title to a highlighted editor edge to dock the panel or choose a side from its **Dock** menu. Drag the divider to resize a dock and choose **Return to canvas** to float it again. Each overlay also has controls to collapse, detach to a separate window, and close. A detached panel has a **Return to canvas** button. Drag a 2D or 3D viewport’s title bar to undock that view. Reopen closed panels from **View**. The layout is remembered on exit. **View → Restore Default Layout** returns all panels to their original positions.

Choose **Options → Pie Menu Editor…** to customize nine wheels for scene objects, multiple objects, Player start, city placements, empty canvas, tile brushes, empty graph space, scene nodes and object nodes. Right-click a prop and choose **Nodes** to edit it, or right-click empty space and choose **Scene Nodes**. Right-click a node header for its commands. Drag a command onto a slice, or drag two slices onto one another to swap their positions. [Customize pie menus](help/17-pie-menus.html)

The main toolbar groups scene tools under **Design**, viewport controls under **View** and rules, object events and the HUD indicator under **Gameplay**. The **Build** menu shares its commands with the toolbar button. Tile games use **Tile Map** for brushes and **Gameplay** for rules. In each viewport, **Display** offers **Textured**, **Solid**, **Wireframe** and **Textured + Edges**. The 2D Layout also offers **Footprints**, its default. The tile painter has its own **Display** menu. Each workspace remembers its choice, and the 3D setting applies across Quad View. [Viewport shading comparison](help/18-display-modes.html)

Choose **Options → Editor Settings…** to preview five editor themes. **OK** saves the theme for future sessions. [Appearance walkthrough](help/16-appearance.html)

Choose **View → Quad View** (Ctrl+Alt+Q) or choose **Quad View** in the view selector to show Top, Left, Front, and 3D together. Middle-drag to pan and scroll to zoom in each fixed orthographic pane. Selecting or transforming an object updates all four views. Play uses the 3D pane. Toggle Quad View again to return to the layout map and 3D view.

The 3D editor opens in an elevated **Orthographic** view of the scene. The ground grid follows world X and Z at Y = 0. It hides objects on the far side of the floor. Use the projection command under **Display** or press **Numpad 5** to switch between Orthographic and Perspective. Middle-drag to pan and **Shift + middle-drag** to orbit. **Ctrl + Shift + middle-drag** zooms. Double-click the middle button to frame the scene. Use **Move** to place **Player start** and **Rotate** to aim its gold arrow or drag the green ring in either 3D View or 2D Layout. Enter an exact heading with **Transform → Rotation Y**. Click a signed axis in the upper-right gizmo to look from that direction. **Numpad 1 / 3 / 7** select front / right / top, and **Ctrl** selects the opposite side. The navigation overlay has **Zoom In/Out** controls for the orbit pivot. **Frame Selection** fits the selected objects or player start, **Frame Scene** fits the scene and start, and **Frame World** shows the editable world bounds. These controls keep each pane’s viewing direction in Quad View. **Show Grid** toggles the 3D construction lines independently of the layout map. Camera framing and grid controls are available while editing or paused. Right-drag to look, use WASD to fly, Q/E to descend or rise, and hold Shift to move faster. Hold the left and right mouse buttons together and drag up to raise the camera or down to lower it. Roll the mouse wheel toward you to zoom in at the pointer or away to zoom out.

Right-click a prop and choose **More… → Reset transform** to clear position, rotation, scale, or all transforms. The inspector also has a **Reset** menu. **Alt+G** clears its X/Y/Z position to the scene origin, **Alt+R** clears rotation, and **Alt+S** returns each scale to 1. **All transforms** applies all three.

Use the arrow beside **Play** and choose **Play in Separate Window** (F6) to walk the current scene while keeping the main 3D editing camera available. Press Esc in the game window to finish.

Click **Play** to start at the authored player start. Click a visible object to select it, drag it or its transform handles to edit, or right-click for the object menu. These edits carry over when you stop and save the scene. Walk with WASD or Up/Down and turn with Left/Right. Play renders the engine’s scene at 320 × 320. The desktop preview depth-tests each pixel for drawing and picking, including buildings partially hidden by a hill. Like PicoGTA, it paints the sky and ground behind the scene and draws road meshes over that backdrop. Walking checks the player's clearance against transformed object footprints at the current ground height. A blocked start stays selected and the status bar names the overlapping object. **Pause** returns to the editor camera while the game waits. Closing the 3D panel during embedded Play also pauses the session. **Resume** reopens the view and continues from the player's paused position. **Stop** returns to the editing camera you had before Play. Save and reopen editable scenes as `.picoscene` files.

**Export C++** embeds the level geometry and initial camera pose in a header. For an export named `village.hpp`, include it in a game project that has Pico Game Engine on its include path. Register the returned level before starting the game.

```cpp
#include "village.hpp"

bool addVillage(Game &game) {
    Level *village = scene_village::create(game);
    if (!village) return false;
    game.level_add(village);
    return true;
}
```

The game supplies its display, input and player movement. For textured scenes, deploy the exported `scene-assets/` folder to the game's storage at the same relative path. Enable the engine's textured triangle and storage callbacks. Set `ENGINE_MAX_TRIANGLES_PER_SPRITE` high enough for the largest mesh before building the engine.

Billboard C++ exports embed their RGB332 frames and masks. Enable the engine’s masked image callback (`ENGINE_LCD_BLIT_MASK`) on the target display. For animated billboards, call the generated scene namespace’s `setBillboardTime(*level, elapsedSeconds)` before rendering.
