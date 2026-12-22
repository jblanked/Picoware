## PicoGTA
A 3D open-world driving game built with the Pico Game Engine. Roam the procedurally generated "Pico City," walk or drive through its grid of roads, and play online with others.

Alpha release review: https://www.youtube.com/watch?v=zxukkEPQQzA

---

### Connect Online
- Discord: https://discord.gg/5aN9qwkEc6
- YouTube: https://www.youtube.com/@jblanked
- Instagram: https://www.instagram.com/jblanked
- Other: https://www.jblanked.com/social/

---

### Features
- Procedural city: A grid of roads, sidewalks, and buildings ("Pico City") is generated procedurally at startup.
- Walk or drive: Toggle between walking and driving. Car driving has acceleration, braking, and reverse; collision checks keep you out of traffic and pedestrians.
- Living streets: AI traffic drives along lanes through intersections; pedestrians walk sidewalks and cross streets.
- Day/Night Cycle: In-game time ticks continuously and the environment and sky change with it.
- Minimap: Live map of nearby roads and buildings, with player heading and dots for remote players.
- Online Multiplayer: HTTP lobbies (create or join 4-player lobbies) plus real-time play over a websocket, syncing up to 3 remote players' position, heading, and car state.

### Controls
- Up/Down: Drive forward / brake and reverse (or walk forward / back)
- Left/Right: Steer while driving (strafe while walking)
- Center Button: Enter vehicle / exit vehicle (when near a car)
- Back Button: Open/Close Game Menu

### Installation
This project has two configuration files: `config.hpp` and `engine_config.hpp`. The former is for game-specific settings, while the latter is for engine-specific settings. Both files are located in the `src` directory and are required to be configured before building the game (otherwise you'll encounter compilation errors). More details can be found [here](Configuration.md). Set your desired settings in both files, then compile and run the game!

### Current Platforms
- PicoCalc: https://github.com/jblanked/Picoware
