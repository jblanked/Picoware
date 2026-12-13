# Picoware game creation studio roadmap

A creator should be able to start a project, build its scenes, give objects behavior, press Play, and run the same game on a Picoware device. The C++ desktop editor is the starting point. Pico Game Engine provides the game runtime. PicoGTA supplies a demanding example of a procedural 3D world, and two starter games will exercise both 2D and general-purpose 3D authoring.

## Where we are

The editor already places and transforms objects, imports meshes, textures and billboards, generates the full static PicoGTA map or individual blocks, previews a scene in a separate window, and exports a C++ level. The offline guide covers these workflows. The original Python studio also has asset creation tools worth reusing. The C++ header export needs a host game. The one-room project can also build a self-contained Picoware SD app with walking and collision for face-colored mesh scenes on flat ground.

The desktop editor supports 4,096 objects per scene. PicoGTA’s 100-block street and building layout uses 1,939. A creator can already open, edit and save that map. The C++ exporter still creates every placed object at level startup. Loading nearby objects on demand and measuring device budgets are the remaining large-world runtime work.

## Milestones

| Order | What the creator can do | First working example |
| --- | --- | --- |
| 1. Create a playable project | Choose a starter, set the opening scene, press Play, and build for one Picoware device. Give each project its own assets and scenes. Existing standalone scenes still open. | Make a one-room game from an existing scene and walk through it on both desktop and PicoCalc. Use this to establish the build and packaging path early. |
| 2. Author larger worlds | Edit a whole map while the runtime activates nearby objects as needed. Give objects stable identities so edits survive saving, reopening and travel. Show active object counts and measured device costs separately from the total placed. | Reconstruct the full PicoGTA street grid, customize one block, save, reopen, walk away and return. Check roads across block boundaries, object picking and collision. Record peak memory and frame times on PicoCalc. |
| 3. Make a game with rules | Author events in the inspector using triggers, conditions and actions. Add pickups, interaction prompts, messages, HUD indicators and scene transitions. Reserve C++ hooks for compiled games. | Place a key and a door in two rooms. The player can tell how to interact, why the door is locked and when they have the key. Run the same rules in desktop Play and on PicoCalc. |
| 4a. Author a 2D game | Lay out tiles, animate sprites, and add pickups, sound and a score display. | Finish a top-down collection game from its title screen through scoring and restart. |
| 4b. Author a 3D game | Build rooms with meshes and billboards, choose a player camera, and place obstacles and triggers. Reuse the same input, UI, sound, project and Play commands. | Finish a first-person exploration game by finding a key, opening a door, reaching the exit and restarting. Run both milestone 4 games on the desktop and PicoCalc. |
| 5. Package and share | Build a distributable game with its assets, report missing files at their source, and show build output. Add device presets as each one is verified. | Install the packaged game on a clean target, launch it from Picoware, and play through it without the editor or the developer’s asset library. |

## Milestones 6–9 · A calmer editor

The previous default 3D scene layout opened the Asset Library, object list, Transform inspector, 2D Layout and 3D View together. Box Select, Lasso and Snap appeared in both viewport toolbars. Export C++ shared the main strip with Play. Placing a crate took only a small part of that interface.

The design reference is Fusion’s large canvas, compact browser and tools that appear when the task calls for them. In Scene Studio, opening a project should choose the appropriate tools automatically. Play, Save and Undo should stay in familiar places across projects. [Autodesk Fusion desktop interface](https://help.autodesk.com/view/fusion360/ENU/?contextId=LP-STEPS-P13N-SNP-GS-OTH-CRD-1)

| Milestone | What changes for the creator | How we will check it |
| --- | --- | --- |
| 6. Give the scene the window | A 3D project opens with one large 3D canvas and a narrow scene browser. Gem Trail opens directly in its tile map. A labeled view control offers 2D Layout, 3D, Split and Quad where applicable. Keep the orientation gizmo in the corner. | Open Beacon Run and Gem Trail at 1280 × 720. The canvas takes most of the window in each. Switch a 3D scene to its 2D layout and back with its selection and camera intact. Check a detached view and an existing saved layout. |
| 7. Make placing and editing obvious | **Add Asset** opens the searchable library beside the canvas. Drag in a prop or double-click to place it. A compact tool strip groups selection and transforms. Selecting a prop reveals its properties, including exact values and events. Tile projects show brushes and sprite controls. | Starting from the canvas, place a crate, rotate it, set its height, undo and press Play. Repeat with a gem placement in the tile painter. A first-time user can find each action using visible labels. Existing shortcuts, right-click menus and detached panels still work. |
| 8. Bring testing and delivery within reach | Keep Play visible. Its adjacent menu offers a separate play window. A single labeled **Build** menu holds Install on PicoCalc, Package Game and exports. Play shows Pause and Stop. Build Output opens for results and can be reopened later. | Move a prop, press Play, stop, and install the edited game from the same scene. Package it from the same menu. Return to the same selection and view after each task. |
| 9. Verify the everyday workflows | Walk through both starter games on a fresh layout and a customized layout. Refine controls that are hard to find at laptop size or depend on an unexplained icon. Update the searchable offline walkthroughs and their screenshots as each milestone lands. | Have someone unfamiliar with the layout place a prop, add a pickup rule, paint a gem, find Quad View and install a game using the UI. Record where they hesitate and retest those steps. Check keyboard navigation and reopening a saved layout. |

Milestones 6–8 are implemented. On a fresh layout at 1280 × 720, Beacon Run’s 3D canvas grew from 422 × 490 to 1077 × 611 at the same camera framing. With Scene Objects, Asset Library and Transform now floating over the canvas, Beacon Run uses the full 1280 × 611 viewport even with all three panels open. Gem Trail opens directly in a 1280 × 630 tile painter. Desktop checks covered selection and camera retention across all four layouts, detaching a view, restoring a saved layout, editing a prop from its overlay, brush and object pies, undo, both Play modes and ZIP packaging. The new Build menu’s install route was exercised with a simulated USB transfer. Physical USB installation was verified in milestone 5. The next milestone is the first-time creator walkthrough. [Use canvas overlays and pie menus](help/15-workspace.html)

## Player feedback in milestone 3

1. Select the key and add a pickup rule. Choose **Show message** and enter “Picked up the brass key.” The message appears briefly while the player keeps moving.
2. In the project HUD, add an **Item indicator**, choose **Brass Key** and pick a screen corner. It appears while the player holds the item and updates automatically when inventory changes.
3. Select the door and give it an **Interact** prompt. Approaching the door shows the bound button and the word “Open”; walking away clears it. Trying the door without the key displays “Find the brass key.” With the key, the door opens into the next room.

Use the same screen-space HUD in 2D and 3D. Preview the prompt, message and item indicator together at PicoCalc resolution so the creator can check readability. The illustrated offline walkthrough is available under “Author events, interaction prompts and the inventory HUD”.

## Keep the workflow short

Use the first playable project to decide which settings deserve a place in the UI. A starter should supply working input, camera and build defaults. Keep Play for quick desktop checks and Install on PicoCalc for a deliberate hardware test. Each milestone should ship a small example and a searchable offline walkthrough with screenshots. Device memory and frame-time budgets should come from measurements on the named target.

The one-room workflow has passed in desktop Play, the Picoware PicoCalc simulator and on a physical PicoCalc with Pico 2 W. The physical test covered launch, walking, turning, wall collision, exit and relaunch with scripted input. The Key and Door game passed its locked door, pickup, inventory indicator, travel, exit and relaunch checks on PicoCalc. The Key and Door project includes editable touch and interaction events, inventory, messages, a HUD indicator and two linked rooms. Large-world runtime loading and device measurements are deferred.

Milestone 4a is playable. The [Gem Trail walkthrough](help/11-tile-games.html) covers painting tiles, drawing animated player and gem sprites, and exporting a top-down collection game. The editor, simulator and physical PicoCalc passed a four-gem playthrough and restart. Milestone 4b is playable. [Beacon Run](help/12-exploration.html) adds an editable first-person camera height, audible rules, an animated billboard exit, a completion message and a replay that resets both rooms. The desktop editor, PicoCalc simulator and physical PicoCalc passed the key, door, exit and restart checks. Milestone 5 is complete for PicoCalc (Pico 2 W) running Picoware MicroPython. [Package and share a game](help/13-packaging.html) creates a ZIP containing the installable app and player instructions. Build Output lists the included rooms and identifies the source of a failed build. Beacon Run and Gem Trail each passed a playthrough on a clean simulated card using only their extracted app. The packaged Beacon Run also passed installation, completion, restart and relaunch on a physical PicoCalc.

The editor can also [install the current game over USB](help/14-usb-install.html). The same command updates a previously installed game and checks the file on the PicoCalc SD card.

## Node presets and runtime work for later

The [current presets](help/23-node-editor.html#presets) expand into existing object events and ordered scene rules. The editor keeps the library, favorites and recent choices on the creator’s computer. A game can run without that library. Keep existing projects and saved groups readable as the runtime grows.

### First engine changes

| Capability | Presets it would unlock | First check |
| --- | --- | --- |
| Named flags and integer counters scoped to a scene or playthrough, with set, add and comparison operations | Collect three coins, multi-stage quest, score threshold, low shield crossing | Three pickups with the same name count separately. A shield drop from 3 to 1 crosses 2 once. Define when values reset. |
| Stable object IDs, event source and item identity, named signals and target references | Switch opens door, pressure plate, specific pickup, linked puzzle | Pick the target in the 3D view. Rename and reorder objects, duplicate the switch, then delete the target. Preserve valid links and report the broken one. |
| Independent controls for visibility, collision and interaction | Reveal bridge, disable trap, toggle barrier | A hidden bridge can be made solid and visible again. Changing one instance leaves others alone. |
| Compound AND, OR and NOT conditions with a single decision per event | Two-key door, alternate quest paths | Either key can open one door once. A second door requires both. Existing Missing item and independent rows only cover simple cases. |
| Delays, timers, cancellation and cooldowns | Timed door, countdown, repeating hazard, delayed message | Pause, resume, leave the room and restart while a timer is active. No stale action fires in a new room or run. Add Timers & Triggers when these operations ship. |

Start with a **Switch** example. Let the creator pick a target in the viewport, choose an interaction prompt and a toggle action, and optionally play a chime. Add auto-close after timers exist. Event IDs currently track event completion. A target needs an identity even when it has no event of its own.

### Follow-up runtime work

- Add enter and leave volumes for trigger zones. Track edge transitions so staying inside cannot repeat a one-shot action.
- Add checkpoints and respawn with room, position and view direction. Decide which pickups, counters and completed events survive. Treat persistent saves across launches separately and version the save data.
- Support counted inventory and atomic costs for shops and quest hand-ins. The current Quest giver lets the player keep Parcel. Scene rules can take an item, but a general interaction cannot reliably identify which prop fired.
- Add branching dialogue with player choices and state, plus seeded random choices for loot and encounter variants. Check repeatable test runs with a fixed seed.

### Compatibility checks before exposing new nodes

1. Extend the event or rule schema, validation and graph compilation together. Keep the allowed operations explicit for rooms, tiles and arenas. Check old scenes, saved groups and Visual Rules and Script round trips.
2. Keep desktop Play and the exported PicoCalc app in sync. Exercise the same small scene in both paths and compare action order, messages, state, transitions and restart. Include failed conditions and a missing target.
3. Export compact IDs and bounded runtime data. Measure heap and frame time with many links and concurrent timers in the simulator and on PicoCalc. Keep graph layout and library metadata out of the game.
