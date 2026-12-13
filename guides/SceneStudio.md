# Pico Scene Studio

Create 2D and 3D games for Picoware with the C++ desktop editor. The editor runs independently of the [Desktop Simulator](Simulator.md) and firmware build.

## Start from the Picoware repository

Install the [desktop build dependencies](../scene_studio/README.md#build-from-source) first. The launcher configures a Release build in `build/scene-studio`, fetches the pinned Pico Game Engine on first use and builds changes before launch.

Linux or macOS

```sh
sh tools/run-scene-studio.sh
```

Windows from the Qt developer command prompt

```bat
tools\run-scene-studio.cmd
```

Pass a project or scene path as an argument to reopen it. Set `PICOWARE_STUDIO_BUILD_DIR` to use another build location.

## Organize and edit models

1. Open **Design → Add Asset**, select a crate and use **Set category…** to group it with other props. The category filter works alongside search and Favorites.
2. Open **Options → Editor Settings… → Blender** to check the detected executable or choose Blender 5.0 or newer.
3. Select the crate in **Asset Library** and click **Edit in Blender…**. Studio uses the [Picoware bridge](../tools/blender_picoware_ai/) in a separate Blender session. For a placed mesh, use the Blender icon beside **Asset Editor** on the **Design** toolbar. The docked **Blender** tab below the Asset Editor canvas shows the connection status. Click **Cancel** or press **Esc** in Studio to keep the draft and leave Blender open. In Blender’s right sidebar (**N**), choose **Studio → Send to Studio**. Enable **Close after send** to quit the session once Studio accepts the mesh. Save .blend work first. Review the draft, then click **Save to Library**. See the [Blender guide](../scene_studio/help/31-blender.html) for supported edits.

Choose **Project → Game Flow → Add Node → Title Menu Setup** to [connect screens and levels](../scene_studio/help/34-game-flow.html). Right-click a node for **Edit Logo**, **Edit Menu** or **Open Level**, then choose **Save Flow** and **Play Game**. F5 tests the current scene. The PicoCalc app follows the same graph.

For textured props, choose **Build → Check PicoCalc Compatibility**. **Build Output** lists the models Studio automatically [bakes to face colors](../scene_studio/help/25-textures.html#picocalc) for PicoCalc. Each triangle gets one color in the app. The scene and library keep the original textures.

In a 3D room, use **Terrain → Terrain Editor…** to generate a walkable object. Choose **Save Terrain to Library…** to reuse it. Drag copies into a room, move, rotate or scale them and sculpt each independently. Play and the PicoCalc SD app use the highest surface at each position. Start with **16 × 16** and check performance on the device. [Terrain guide](../scene_studio/help/33-terrain.html).

Right-click in **Asset Library** and choose **Generate Asset…** to create a tree, rock or building. Adjust the seed and shape in **Tools**, then **Save to Library** to keep the settings. **Bake to Mesh** switches to ordinary modeling tools. See the [procedural generator](../scene_studio/help/32-generator.html).

Right-click an entry in **Asset Library** to edit, duplicate or organize it. **Delete from Library…** asks for confirmation every time. It keeps existing scene objects and original import files. Built-in assets are protected. See [library commands](../scene_studio/help/01-assets.html#menu).

To replace a model with a billboard, select it and choose **Design → Asset Editor → Animation**. The **Animation** toolbar groups **Bake in Studio** and **Bake in Blender…** together. Set the frame size and views in **Inspector**, then click either bake command. Review the directions and poses, choose **Apply to this object** and click **Save Billboard**. See [billboard editing](../scene_studio/help/27-billboards.html) for the full workflow.

## Make your first game

1. Choose **New Game… → 2D Collection Game**, click **Next**, name the game **GemTrail** and click **Create Project**.
2. Press **F5**, then **Enter**. Collect the four gems. Press **Stop** and choose **Build → Check PicoCalc Compatibility**.
3. Choose **Build → Package Game…**. The ZIP contains `picoware/apps/games/Game_GemTrail.py` and instructions for a PicoCalc with Pico 2 W running Picoware MicroPython. For USB use **Install on PicoCalc…** with mpremote. Open **Applications → Games → Game_GemTrail** on the device.

The simulator needs LCD bindings that match the firmware. If startup reports a missing `set_background` method, the simulator display adapter needs updating. Studio’s own Play command runs independently.

For a simulator test on Linux or macOS, set up the [Desktop Simulator](Simulator.md) and copy the exported app to `simulator/sdcard/picoware/apps/games/`. Run the following from the Picoware root.

```sh
sh tools/run-micropython-desktop.sh --viewer --board picocalc-pico2w --game Game_GemTrail
```

Check speed, audio and memory on your physical device before distributing a game. **F1** opens the [offline guide](../scene_studio/help/00-start.html). Use **Project → Archive Project…** for an editable backup.
