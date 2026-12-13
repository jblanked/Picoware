# Pico Scene Studio 2.0.0-beta.1

C++ desktop editor preview. Linux builds have been tested locally. Native macOS and Windows checks are pending. Create 2D and 3D games with ten starter projects, a model and billboard editor, visual rules, desktop Play and offline help.

- Organize library assets into local categories and filter them alongside Favorites.
- Edit static meshes in Blender 5.0 or newer through the bundled Picoware bridge and review the result with Undo.
- Bake animated billboards in Studio or Blender, preview and replace placed models, and check sampled frame memory. Billboard saves catch empty sheets and flag stale bakes.
- Create trees, rocks, buildings and terrain in the editor and save them in the library.
- Connect logos, menus, levels and credits in Game Flow. Right-click a node to open its editor.
- Reopen recent work, recover unsaved scenes and browse project rooms.
- Check PicoCalc compatibility, package a game under `picoware/apps/games/` or archive an editable project.
- Confirm the final filename before overwriting scenes and assets. SD apps use a Game_ prefix to avoid firmware module conflicts.

The target is Picoware MicroPython on PicoCalc with Pico 2 W. PicoCalc apps bake textures to one color per triangle. Use the C++ export for full textures and roads. Desktop rendering times and memory estimates do not establish device capacity. USB installation requires mpremote. GPU rendering requires desktop OpenGL 4.3. Use CPU on macOS.
