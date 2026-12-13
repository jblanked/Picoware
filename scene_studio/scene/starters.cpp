#include "project.hpp"

namespace {
Scene chamber() {
    Scene room;
    room.spawn = {-2.8, 0};
    room.objects = {
        {"wall-segment", {0, -3}, 0, {2, 1.6, 1}, 1.2},
        {"wall-segment", {0, 3}, 0, {2, 1.6, 1}, 1.2},
        {"wall-segment", {-4, 0}, 90, {1.5, 1.6, 1}, 1.2},
        {"wall-segment", {4, 0}, 90, {1.5, 1.6, 1}, 1.2}};
    return room;
}

Scene pulseCircuit() {
    Scene room;
    room.arena.emplace();
    room.rules = {QJsonArray{"out","score","2","heal","2"},
                  QJsonArray{"out","score","2","message","Shield boost!"},
                  QJsonArray{"out","score","4","message","One rival left!"}};
    room.shadows = false;
    room.spawn = {-9,0};
    room.eyeHeight = 1.2;
    for (int sign : {-1,1}) {
        room.objects.append({"circuit-wall", {0,8.*sign},0,{5.5,1,1}});
        room.objects.append({"circuit-wall", {11.*sign,0},90,{4,1,1}});
        // Keep the center and both outer lanes clear for continuous movement.
        room.objects.append({"circuit-cover", {-5.3,3.35*sign},0,{1.7,1,1}});
        room.objects.append({"circuit-cover", {-1.,2.45*sign},0,{1,1,2.1}});
        room.objects.append({"circuit-cover", {5.,2.35*sign},0,{1,1,2}});
    }
    for (QPointF p : {QPointF(-4.55,0), {-2.35,-2.16}, {2.6,4.35}, {8.45,-4.65}, {9.2,2.4}})
        room.objects.append({"humanoid",p,90});
    return room;
}

Scene oneRoomScene() {
    Scene room = chamber();
    room.objects.append({"wooden-table", {1.8, 0.6}, 0, {2, 2, 2}});
    room.objects.append({"crate", {2, -1.5}});
    return room;
}

Scene keyRoomScene(bool pickupChime) {
    Scene room=oneRoomScene();
    room.spawn={-.92,0};
    Object key{"brass-key", {-.1,-1.15}, 0, {1,1,1}, .9};
    key.event={"touch",{},{},"Brass Key","Picked up the brass key.",{},{},"key",true,true};
    key.event.sound = pickupChime;
    Object door{"wooden-door",{.55,.23}};
    door.event={"interact","Open","Brass Key",{},{},"Find the brass key.","scenes/second.picoscene","door"};
    room.objects.append(key); room.objects.append(door);
    room.hud={"Brass Key","Top left"};
    return room;
}

Scene secondRoom(bool exploration) {
    Scene second=oneRoomScene();
    second.objects.last().asset="tree";
    Object back{"wooden-door",{-.55,0}};
    back.event={"interact","Return",{},{},{},{},"scenes/main.picoscene","return"};
    if (exploration) {
        back.position = {-2.8,-2.1};
        const QString beacon = exitBeaconAsset().key();
        Object exit{beacon, {1,0}, 0, {1,1,1}, .4};
        exit.event={"interact","Finish",{},{},"You found the exit!",{},{}, "exit",false,false,true,true};
        second.objects.append(exit);
    }
    second.objects.append(back);
    return second;
}

TileGame mazeRunner() {
    auto game = TileGame::starter();
    game.title = "Maze Runner";
    game.rows = {
        "#################", "#P#*...........*#", "#.#####.###.#####",
        "#.....#...#.....#", "#####.###.#####.#", "#*..#.#*..#...#.#",
        "###.#.#####.#.#.#", "#...#.....#.#...#", "#.#######.#.###.#",
        "#......*#...#...#", "#.###.#######.###", "#..*#..........*#",
        "#################"};
    game.frames = {
        "00333300" "03333330" "03111130" "03121130" "00333300" "00222200" "00300300" "03300000",
        "00333300" "03333330" "03111130" "03121130" "00333300" "00222200" "00300300" "00000330",
        "00011000" "00022000" "02222220" "01211210" "00211200" "00222200" "02200220" "00000000",
        "00022000" "00011000" "02111120" "00211200" "00211200" "00222200" "00200200" "00000000"};
    return game;
}

// Each prop uses one ordinary, editable event. IDs only need to be unique within its scene.
ObjectEvent &interact(Scene &room, Object object, QString id, QString prompt) {
    object.event.trigger = "interact";
    object.event.id = id;
    object.event.prompt = prompt;
    room.objects.append(std::move(object));
    return room.objects.last().event;
}

void requireItem(ObjectEvent &event, QString item, QString hint) {
    event.required = item;
    event.otherwise = hint;
}

void finish(ObjectEvent &event, QString message) {
    event.finish = event.sound = true;
    event.message = message;
}

Scene escapeRoom() {
    Scene room = chamber();
    room.hud.item = "Cell Key";
    room.objects.append({"pillar", {2.9,-2.1}, 0, {.7,.8,.7}});
    auto &note = interact(room, {"wooden-table", {-.75,0}, 0, {2,2,2}}, "note", "Read note");
    note.give = "Note";
    note.message = "Try the crate by the pillar.";
    interact(room, {"crate", {1.7,1.8}}, "decoy", "Search").message = "Only dust. Check the table.";
    auto &box = interact(room, {"crate", {1.7,-1.7}}, "key", "Search");
    requireItem(box, "Note", "Read the note on the table.");
    box.give = "Cell Key";
    box.message = "Cell key found!";
    box.once = box.sound = true;
    auto &door = interact(room, {"wooden-door", {3.7,0}}, "exit", "Unlock");
    requireItem(door, "Cell Key", "Locked. Look for a note.");
    finish(door, "You escaped the cell!");
    return room;
}

void dungeon(PlayWorld &world, Scene &hall) {
    hall = chamber();
    hall.hud.item = "Vault Key";
    for (double z : {-1.35, 1.35})
        hall.objects.append({"pillar", {0,z}, 0, {.8,.8,.8}});
    interact(hall, {"wooden-door", {2.9,-1.55}}, "crypt", "Enter crypt").destination = "scenes/crypt.picoscene";
    auto &gate = interact(hall, {"wooden-door", {2.9,1.55}}, "gate", "Enter vault");
    requireItem(gate, "Vault Key", "Find the key in the crypt.");
    gate.destination = "scenes/vault.picoscene";

    Scene crypt = chamber();
    crypt.objects.append({"wall-segment", {.4,-.8}, 90, {1,1.35,1}, 1.02});
    crypt.objects.append({"rock", {2.9,1.95}, 0, {2,2,2}});
    Object key{"brass-key", {2.4,-1.55}, 0, {1.5,1.5,1.5}, .9};
    key.event = {"touch",{},{},"Vault Key","Take the key to the vault.",{},{},"key",true,true,false,true};
    crypt.objects.append(key);
    interact(crypt, {"wooden-door", {-2.8,-2.3}, -90}, "back", "Return to hall").destination = world.entry;
    world.rooms.insert("scenes/crypt.picoscene", crypt);

    Scene vault = chamber();
    for (double z : {-1.6,1.6})
        vault.objects.append({"crate", {2,z}, 0, {1.5,1.5,1.5}});
    auto &treasure = interact(vault, {exitBeaconAsset().key(), {1,0}, 0, {1,1,1}, .4}, "relic", "Claim relic");
    finish(treasure, "The lost relic is yours!");
    world.rooms.insert("scenes/vault.picoscene", vault);
}

void quest(PlayWorld &world, Scene &camp) {
    camp = chamber();
    camp.hud.item = "Parcel";
    camp.objects.append({"tree", {1.8,-1.8}});
    camp.objects.append({"tree", {2.6,-.6}, 0, {1.2,1.2,1.2}});
    auto &courier = interact(camp, {"humanoid", {-.6,-.35}, 90}, "courier", "Talk");
    requireItem(courier, "Parcel", "Bring my parcel from the grove.");
    finish(courier, "Parcel delivered. Thank you!");
    interact(camp, {"wooden-door", {2.8,1.35}}, "grove", "Visit grove").destination = "scenes/grove.picoscene";

    Scene grove = chamber();
    for (auto pos : {QPointF(-.65,-1.8), QPointF(.7,1.05), QPointF(2.6,-2), QPointF(2.5,1.7)})
        grove.objects.append({"tree", pos, 0, {1.2,1.2,1.2}});
    auto &parcel = interact(grove, {"crate", {1.9,-.85}, 15, {.8,.8,.8}}, "parcel", "Take parcel");
    parcel.give = "Parcel";
    parcel.message = "Return to the courier.";
    parcel.remove = parcel.sound = true;
    interact(grove, {"wooden-door", {-2.8,2.3}, 90}, "back", "Return to camp").destination = world.entry;
    world.rooms.insert("scenes/grove.picoscene", grove);
}

void mystery(PlayWorld &world, Scene &gallery) {
    gallery = chamber();
    gallery.hud.item = "Evidence";
    auto &stand = interact(gallery, {"pillar", {-.55,0}, 0, {1,.33,1}}, "stand", "Inspect stand");
    stand.give = "Trail";
    stand.message = "Clay tracks lead to the store.";
    auto &keeper = interact(gallery, {"humanoid", {1.6,-1.65}, 115}, "keeper", "Talk");
    requireItem(keeper, "Evidence", "Missing statue! Check the stand.");
    finish(keeper, "Case closed! The statue is safe.");
    auto &store = interact(gallery, {"wooden-door", {2.7,1.4}}, "store", "Enter store");
    requireItem(store, "Trail", "Inspect the empty stand first.");
    store.destination = "scenes/store.picoscene";

    Scene storage = chamber();
    auto &log = interact(storage, {"wooden-table", {-.55,0}, 0, {2,2,2}}, "log", "Read ledger");
    log.give = "Ledger";
    log.message = "Statue packed by the stones.";
    storage.objects.append({"rock", {2.55,1.95}, 0, {2,2,2}});
    interact(storage, {"crate", {1.4,-1.45}}, "decoy", "Inspect").message = "Only straw inside.";
    auto &evidence = interact(storage, {"crate", {1.4,1.45}}, "statue", "Inspect");
    requireItem(evidence, "Ledger", "Read the ledger on the table.");
    evidence.give = "Evidence";
    evidence.message = "Statue found. Tell the keeper.";
    evidence.remove = evidence.sound = true;
    interact(storage, {"wooden-door", {-2.8,-2.3}, -90}, "back", "Return to gallery").destination = world.entry;
    world.rooms.insert("scenes/store.picoscene", storage);
}
}

PlayWorld starterWorld(Starter starter) {
    PlayWorld world;
    world.entry = "scenes/main.picoscene";
    Scene opening;
    switch (starter) {
    case Starter::Room: opening = oneRoomScene(); break;
    case Starter::KeyDoor:
    case Starter::Exploration:
        opening = keyRoomScene(starter == Starter::Exploration);
        world.rooms.insert("scenes/second.picoscene", secondRoom(starter == Starter::Exploration));
        break;
    case Starter::Tiles: opening.tiles = TileGame::starter(); break;
    case Starter::Maze: opening.tiles = mazeRunner(); break;
    case Starter::Escape: opening = escapeRoom(); break;
    case Starter::Dungeon: dungeon(world, opening); break;
    case Starter::Quest: quest(world, opening); break;
    case Starter::Arena: opening = pulseCircuit(); break;
    case Starter::Mystery: mystery(world, opening); break;
    }
    world.hud = opening.hud;
    world.rooms.insert(world.entry, opening);
    return world;
}
