#include "simulator.h"
#include "physics.h"
#include "switches.h"
#include "logger.h"
#include "viewer_iface.h"
#include "util.h"

// Modular simulation loop using primitive variables

#include "level.h"
#include <iostream>  // Standard I/O: cin reads player input. cout and cerr display messages.
using namespace std;

bool reject(const char* reason) {
    cout << reason << '\n';
    return false;
}

int findEntity(const char items[], int count, char symbol) {
    if (!items || count < 0 || count > MAX_ENTITIES_PER_ROOM) return -1;
    return symbolIndex(items, count, symbol);
}

void eraseEntity(char items[], int& count, char symbol) {
    int i = findEntity(items, count, symbol);
    if (i < 0) return;
    for (; i + 1 < count; ++i) items[i] = items[i + 1];
    items[--count] = ENT_NONE;
}

int clueObjective(char symbol) {
    if (symbol == ENT_CLUE_4) return OBJ_CLUE_4;
    if (symbol == ENT_CLUE_2) return OBJ_CLUE_2;
    if (symbol == ENT_CLUE_7) return OBJ_CLUE_7;
    return -1;
}

int pickupObjective(char symbol) {
    switch (symbol) {
        case ENT_MASTER_KEY: return OBJ_MASTER_KEY;
        case ENT_FUSE: return OBJ_FUSE_COLLECTED;
        case ENT_LIFT_PASS: return OBJ_LIFT_PASS;
        case ENT_CABINET_TRAIN_KEY: return OBJ_TRAIN_KEY;
        case ENT_CAT_CARRIER: return OBJ_CAT_CARRIER;
        default: return -1;
    }
}

void lowerCase(char text[]) {
    for (int i = 0; text[i]; ++i) {
        if (text[i] >= 'A' && text[i] <= 'Z') text[i] = static_cast<char>(text[i] - 'A' + 'a');
    }
}

char itemFromText(const char name[]) {
    if (name[0] && !name[1]) return name[0];
    if (stringEquals(name, "key") || stringEquals(name, "master")) return ENT_MASTER_KEY;
    if (stringEquals(name, "pack")) return ENT_ENERGY_PACK;
    if (stringEquals(name, "toolkit")) return ENT_EMERGENCY_TOOLKIT;
    if (stringEquals(name, "pass")) return ENT_LIFT_PASS;
    if (stringEquals(name, "kit") || stringEquals(name, "medkit")) return ENT_MEDICAL_KIT;
    if (stringEquals(name, "card")) return ENT_EMERGENCY_CARD;
    if (stringEquals(name, "carrier")) return ENT_CAT_CARRIER;
    if (stringEquals(name, "token")) return ENT_OBSERVATION_TOKEN;
    if (stringEquals(name, "train key") || stringEquals(name, "cabinet")) return ENT_CABINET_TRAIN_KEY;
    if (stringEquals(name, "passenger")) return ENT_PASSENGER;
    for (int i = 0; entitySymbols[i]; ++i) {
        char symbol = entitySymbols[i];
        char fullName[MAX_NAME_LEN];
        if (copyText(fullName, MAX_NAME_LEN, getEntityName(symbol))) {
            lowerCase(fullName);
            if (stringEquals(name, fullName)) return symbol;
        }
    }
    return ENT_NONE;
}

void showHelp() {
    printHeader("Commands");
    cout << "move F3-R2 or move 3 2    Travel to a connected room.\n"
            "inspect                   Search the room for items and clues.\n"
            "collect NAME or SYMBOL    Pick up an item, e.g. collect kit.\n"
            "use kit / carrier / fuse  Treat the passenger, secure the cat or fix Lift 2.\n"
            "unlock CODE               Open the cabinet after finding all three clues.\n"
            "prepare / board           Prepare the train, then board at F5-R2.\n"
            "map / exits               View the building or routes from this room.\n"
            "status / goals            Check resources, inventory or objectives.\n"
            "save / load / pause       Save, restore, or save and leave.\n"
            "quit                      Abandon the mission (defeat).\n";
}

const char* edgeName(char edge) {
    switch (edge) {
        case CONN_DOOR: return "door";
        case CONN_WINDOW: return "window";
        case CONN_LOCKED_DOOR: return "key door";
        case 'S': return "stairs";
        case '1': return "Lift 1";
        case '2': return "Lift 2";
        default: return "closed";
    }
}

void showExits(int floor, int room, const char edges[][ROOMS_PER_FLOOR - 1],
               const char bag[], int count, int trips, bool repaired) {
    cout << "Exits";
    int shown = 0;
    for (int f = 1; f <= NUM_FLOORS; ++f)
        for (int r = 1; r <= ROOMS_PER_FLOOR; ++r) {
            char edge;
            if (!isDirectlyConnected(floor, room, f, r, edges, edge)) continue;
            if (shown % 2 == 0) cout << '\n';
            ++shown;
            cout << "  F" << f << "-R" << r << " (" << edgeName(edge);
            if (!canTraverse(f, r, edge, bag, count, trips, repaired)) cout << ", locked";
            cout << ')';
        }
    cout << '\n';
}

bool handleMoveCommand(int targetFloor, int targetRoom, int& currentFloor, int& currentRoom,
                       int& energy, int& time, const char horizontalConn[][ROOMS_PER_FLOOR - 1],
                       const char inventory[], int inventoryCount, int& emergencyTripsLeft, bool lift2Operational) {
    char edge;
    if (!isDirectlyConnected(currentFloor, currentRoom, targetFloor, targetRoom, horizontalConn, edge))
        return reject("No direct passage. Type exits to see the routes.");
    if (!canTraverse(targetFloor, targetRoom, edge, inventory, inventoryCount, emergencyTripsLeft, lift2Operational)) {
        if (edge == CONN_LOCKED_DOOR) return reject("The locked door needs the master key.");
        if (lift2Operational) return reject("Lift 2 needs the lift pass.");
        return reject("Lift 2 needs a repair or an emergency card with a trip left.");
    }
    int de = COST_MOVE_ORDINARY_ENERGY, dt = COST_MOVE_ORDINARY_TIME;
    if (edge == CONN_WINDOW) { de = COST_MOVE_WINDOW_ENERGY; dt = COST_MOVE_WINDOW_TIME; }
    if (edge == '1' || edge == '2') { de = COST_MOVE_LIFT_ENERGY; dt = COST_MOVE_LIFT_TIME; }
    if (edge == '2' && !lift2Operational) --emergencyTripsLeft;
    currentFloor = targetFloor;
    currentRoom = targetRoom;
    applyResourceDelta(energy, time, de, dt);
    cout << "Took " << edgeName(edge) << " to F" << targetFloor << "-R" << targetRoom << ".\n";
    return true;
}

bool handleInspectCommand(int floor, int room, int& energy, int& time,
                          const char roomEntities[][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM], int entityCount,
                          bool objectives[], int& score) {
    if (!validRoom(floor, room) || !roomEntities || !objectives || entityCount < 0 || entityCount > MAX_ENTITIES_PER_ROOM)
        return false;
    applyResourceDelta(energy, time, COST_INSPECT_ENERGY, COST_INSPECT_TIME);
    renderRoomDetails(floor, room, roomEntities, entityCount);
    for (int i = 0; i < entityCount; ++i) {
        char symbol = roomEntities[floor - 1][room - 1][i];
        int goal = clueObjective(symbol);
        if (goal >= 0 && !objectives[goal]) {
            objectives[goal] = true;
            applyScoreDelta(score, SCORE_CLUE_FOUND);
            cout << "Recorded clue " << symbol << ".\n";
        }
    }
    return true;
}

bool handleCollectCommand(char item, int floor, int room, int& energy, int& time, int& score,
                          char roomEntities[][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM], int& entityCount,
                          char inventory[], int& inventoryCount, bool objectives[]) {
    if (!validRoom(floor, room) || !roomEntities || !objectives || !inventory) return false;
    char* items = roomEntities[floor - 1][room - 1];
    if (findEntity(items, entityCount, item) < 0) return reject("That item is not here. Type inspect to search.");
    if (item == ENT_ENERGY_PACK || item == ENT_EMERGENCY_TOOLKIT || item == ENT_OBSERVATION_TOKEN) {
        int de = 0, dt = 0;
        if (item == ENT_ENERGY_PACK) de = BONUS_ENERGY_PACK;
        if (item == ENT_EMERGENCY_TOOLKIT) de = BONUS_EMERGENCY_TOOLKIT;
        if (item == ENT_OBSERVATION_TOKEN) dt = BONUS_OBSERVATION_TOKEN;
        applyResourceDelta(energy, time, de, dt);
    } else {
        if (!portableItem(item)) return reject("Clues are found by inspection. Use equipment on people, animals and panels.");
        if (item == ENT_CABINET_TRAIN_KEY && !objectives[OBJ_CABINET_UNLOCKED]) return reject("The cabinet is locked.");
        int goal = pickupObjective(item);
        if ((goal >= 0 && objectives[goal]) || !addItem(inventory, inventoryCount, item))
            return reject("You already collected it, or your inventory is full.");
        if (goal >= 0) objectives[goal] = true;
        if (item == ENT_MASTER_KEY) applyScoreDelta(score, SCORE_KEY_COLLECT);
        if (item == ENT_LIFT_PASS) applyScoreDelta(score, SCORE_LIFT_PASS);
        if (item == ENT_CABINET_TRAIN_KEY) applyScoreDelta(score, SCORE_TRAIN_KEY);
        applyResourceDelta(energy, time, COST_ITEM_PICKUP_ENERGY, COST_ITEM_PICKUP_TIME);
    }
    eraseEntity(items, entityCount, item);
    cout << "Collected " << getEntityName(item) << ".\n";
    return true;
}

bool handleUseCommand(char item, int floor, int room, int& energy, int& time, int& score,
                      char inventory[], int& inventoryCount, bool objectives[]) {
    if (!validRoom(floor, room) || !objectives || !inventory) return false;
    if (item == ENT_FUSE || item == ENT_CONTROL_PANEL) {
        if (floor != 3 || room != 4 || !installFuseControlPanel(inventory, inventoryCount, objectives, score))
            return reject("Use the unused fuse at the control panel in F3-R4.");
        cout << "Fuse installed. Lift 2 now runs with a lift pass.\n";
    } else if (item == ENT_MEDICAL_KIT || item == ENT_PASSENGER) {
        if (floor != 4 || room != 1 || objectives[OBJ_PASSENGER_RESCUED] || !removeItem(inventory, inventoryCount, ENT_MEDICAL_KIT))
            return reject("The injured passenger needs a medical kit in F4-R1.");
        objectives[OBJ_PASSENGER_RESCUED] = true;
        applyScoreDelta(score, SCORE_RESCUE_PASSENGER);
        cout << "Passenger treated and rescued.\n";
    } else if (item == ENT_CAT_CARRIER || item == ENT_CAT) {
        if (floor != 3 || room != 3 || objectives[OBJ_CAT_SECURED] || !hasItem(inventory, inventoryCount, ENT_CAT_CARRIER))
            return reject("Bring the cat carrier to the stranded cat in F3-R3.");
        objectives[OBJ_CAT_SECURED] = true;
        applyScoreDelta(score, SCORE_SECURE_CAT);
        cout << "Cat secured in the carrier.\n";
    } else if (item == ENT_CABINET_TRAIN_KEY) {
        if (floor != 5 || room != 2 || objectives[OBJ_TRAIN_PREPARED] || !hasItem(inventory, inventoryCount, item) ||
            !objectives[OBJ_PASSENGER_RESCUED] || !objectives[OBJ_CAT_SECURED] ||
            !objectives[OBJ_FUSE_INSTALLED] || !hasItem(inventory, inventoryCount, ENT_LIFT_PASS))
            return reject("Prepare at F5-R2 with the train key and lift pass, after both rescues and the fuse repair.");
        objectives[OBJ_TRAIN_PREPARED] = true;
        cout << "Train prepared. Type board at the platform.\n";
    } else {
        return reject("Use kit, carrier, fuse or train key. The master key and lift cards work during movement.");
    }
    applyResourceDelta(energy, time, COST_ITEM_USE_ENERGY, COST_ITEM_USE_TIME);
    return true;
}

bool handleUnlockCabinetCommand(const char* code, int floor, int room, bool objectives[], int& score,
                                char roomEntities[][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM], int& entityCount) {
    if (!objectives || !roomEntities || floor != 5 || room != 1 ||
        findEntity(roomEntities[4][0], entityCount, ENT_CABINET_TRAIN_KEY) < 0 || objectives[OBJ_CABINET_UNLOCKED])
        return reject("There is no locked cabinet to open here.");
    if (!verifyCabinetCode(code, objectives)) return reject("The cabinet needs all three discovered clues and the correct code.");
    objectives[OBJ_CABINET_UNLOCKED] = true;
    applyScoreDelta(score, SCORE_CABINET_UNLOCK);
    cout << "Cabinet unlocked. The train key is available to collect.\n";
    return true;
}

bool checkEndConditions(int energy, int time, const bool objectives[]) {
    return energy <= 0 || time <= 0 || (objectives && (objectives[OBJ_MISSION_WON] || objectives[OBJ_MISSION_FAILED]));
}

void reconcileInitialItems(char cells[][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM], int counts[][ROOMS_PER_FLOOR],
                           const char bag[], int n, const bool goals[]) {
    for (int f = 0; f < NUM_FLOORS; ++f)
        for (int r = 0; r < ROOMS_PER_FLOOR; ++r) {
            char* items = cells[f][r];
            for (int i = counts[f][r] - 1; i >= 0; --i) {
                char item = items[i];
                if (hasItem(bag, n, item) || (item == ENT_FUSE && goals[OBJ_FUSE_INSTALLED]) ||
                    ((item == ENT_PASSENGER || item == ENT_MEDICAL_KIT) && goals[OBJ_PASSENGER_RESCUED]) ||
                    (item == ENT_CAT && goals[OBJ_CAT_SECURED])) eraseEntity(items, counts[f][r], item);
            }
        }
}

bool playCommand(const char command[], const char arg[], int& floor, int& room,
                 int& energy, int& time, int& score, char inventory[], int& inventoryCount,
                 bool objectives[], int& emergencyTripsLeft,
                 const char connections[][ROOMS_PER_FLOOR - 1],
                 char roomEntities[][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM], int entityCounts[][ROOMS_PER_FLOOR]) {
    int& entityCount = entityCounts[floor - 1][room - 1];
    char* items = roomEntities[floor - 1][room - 1];
    if (stringEquals(command, "move") || stringEquals(command, "go")) {
        int nextFloor, nextRoom;
        if (!parseRoom(arg, nextFloor, nextRoom)) return reject("Use move F3-R2 or move 3 2.");
        return handleMoveCommand(nextFloor, nextRoom, floor, room, energy, time, connections, inventory,
                                 inventoryCount, emergencyTripsLeft, objectives[OBJ_LIFT2_ACTIVE]);
    }
    if ((stringEquals(command, "inspect") || stringEquals(command, "search")) && arg[0] == '\0')
        return handleInspectCommand(floor, room, energy, time, roomEntities, entityCount, objectives, score);
    if (stringEquals(command, "collect") || stringEquals(command, "take")) {
        char item = itemFromText(arg);
        if (item == ENT_NONE) return reject("Use collect followed by an item name or symbol.");
        if (!handleCollectCommand(item, floor, room, energy, time, score, roomEntities, entityCount,
                                  inventory, inventoryCount, objectives)) return false;
        if (item == ENT_EMERGENCY_CARD) emergencyTripsLeft = 3;
        return true;
    }
    if (stringEquals(command, "unlock")) {
        if (!handleUnlockCabinetCommand(arg, floor, room, objectives, score, roomEntities, entityCount)) return false;
        applyResourceDelta(energy, time, COST_ITEM_USE_ENERGY, COST_ITEM_USE_TIME);
        return true;
    }
    if (stringEquals(command, "use") || (stringEquals(command, "prepare") && arg[0] == '\0') ||
        (stringEquals(command, "rescue") && stringEquals(arg, "passenger")) || (stringEquals(command, "secure") && stringEquals(arg, "cat"))) {
        char item = stringEquals(command, "prepare") ? ENT_CABINET_TRAIN_KEY : itemFromText(arg);
        if (!handleUseCommand(item, floor, room, energy, time, score, inventory, inventoryCount, objectives)) return false;
        if (item == ENT_MEDICAL_KIT || item == ENT_PASSENGER) eraseEntity(items, entityCount, ENT_PASSENGER);
        if (item == ENT_CAT_CARRIER || item == ENT_CAT) eraseEntity(items, entityCount, ENT_CAT);
        return true;
    }
    if (stringEquals(command, "board") && arg[0] == '\0') {
        if (floor != 5 || room != 2 || !objectives[OBJ_TRAIN_PREPARED]) return reject("Prepare the train at F5-R2 before boarding.");
        objectives[OBJ_MISSION_WON] = true;
        applyScoreDelta(score, SCORE_PREPARE_TRAIN + SCORE_MISSION_VICTORY);
        cout << "Everyone is aboard. The last train departs.\n";
        return true;
    }
    if (stringEquals(command, "quit") && arg[0] == '\0') {
        objectives[OBJ_MISSION_FAILED] = true;
        cout << "Mission abandoned.\n";
        return true;
    }
    return reject("Unknown command or extra input. Type help for the command list.");
}

bool restoreCheckpoint(int& floor, int& room, int& energy, int& time, int& score,
                       char inventory[], int& count, bool objectives[], int& trips,
                       char items[][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM], int counts[][ROOMS_PER_FLOOR]) {
    if (!loadGameStateFromFile("out/savegame.txt", floor, room, energy, time, score, inventory,
                               count, objectives, trips, items, counts)) {
        return reject("Could not load out/savegame.txt. Check that a valid checkpoint exists.");
    }
    cout << "Checkpoint restored.\n";
    return true;
}

void playSession(int& floor, int& room, int& energy, int& time, int& score, char inventory[], int& inventoryCount,
                 bool objectives[], int& emergencyTripsLeft, char connections[][ROOMS_PER_FLOOR - 1],
                 char roomEntities[][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM], int entityCounts[][ROOMS_PER_FLOOR]) {
    char line[MAX_LINE_LEN + 2];
    bool resumed = false;
    while (floor == 0 && room == 0) {
        cout << "Choose a starting room (e.g. F1-R1), Enter for F4-R2, or load: ";
        int status = readLine(cin, line, sizeof line);
        if (status == 0 || cin.bad()) return;
        clearScreen();
        if (status < 0) {
            cout << "Choose a reachable room from F1-R1 through F5-R4.\n";
            continue;
        }
        trimWhitespace(line);
        lowerCase(line);
        if (stringEquals(line, "quit")) return;
        if (stringEquals(line, "load") || stringEquals(line, "resume")) {
            resumed = restoreCheckpoint(floor, room, energy, time, score, inventory, inventoryCount, objectives,
                                        emergencyTripsLeft, roomEntities, entityCounts);
            continue;
        }
        int startFloor = 4, startRoom = 2;
        if ((line[0] && !parseRoom(line, startFloor, startRoom)) ||
            !validateStartingRoom(startFloor, startRoom, connections)) {
            cout << "Choose a reachable room from F1-R1 through F5-R4.\n";
            continue;
        }
        floor = startFloor;
        room = startRoom;
    }
    if (!validateStartingRoom(floor, room, connections)) {
        cerr << "Invalid start or checkpoint room.\n";
        return;
    }
    if (!resumed) {
        reconcileInitialItems(roomEntities, entityCounts, inventory, inventoryCount, objectives);
        auditAction("", "START", floor, room, energy, time, score, emergencyTripsLeft);
    }
    cout << "Type help for commands.\n";
    bool showDashboard = true, listExits = true;
    while (true) {
        if (showDashboard) renderDashboard(floor, room, energy, time, score, inventory, inventoryCount, emergencyTripsLeft);
        if (listExits) showExits(floor, room, connections, inventory, inventoryCount, emergencyTripsLeft, objectives[OBJ_LIFT2_ACTIVE]);
        if (checkEndConditions(energy, time, objectives)) break;
        showDashboard = false;
        listExits = false;
        cout << "\n> ";
        int status = readLine(cin, line, sizeof line);
        clearScreen(); // Redraw after Enter so the result stays visible until the next command.
        bool endOfInput = status == 0 || cin.bad();
        if (endOfInput) copyText(line, sizeof line, "pause");
        trimWhitespace(line);
        lowerCase(line);
        bool valid = (status >= 0 || endOfInput) && textLength(line) < MAX_LINE_LEN;
        for (int i = 0; line[i]; ++i) {
            if (line[i] == '\t') line[i] = ' ';
            unsigned char c = static_cast<unsigned char>(line[i]);
            if (c < 32 || c > 126) valid = false;
        }
        if (!valid) {
            reject("Enter a short text command.");
            auditAction("REJECT ", "invalid input", floor, room, energy, time, score, emergencyTripsLeft);
            continue;
        }
        if (!line[0]) {
            showDashboard = true;
            continue;
        }

        // Split a working copy so the audit can keep the full command.
        char command[MAX_LINE_LEN];
        copyText(command, MAX_LINE_LEN, line);
        char* arg = command;
        while (*arg && *arg != ' ') ++arg;
        if (*arg) *arg++ = '\0';
        trimWhitespace(arg);
        if (!arg[0]) {
            if (stringEquals(command, "help")) { showHelp(); continue; }
            if (stringEquals(command, "map")) { renderAsciiBuilding(floor, room); continue; }
            if (stringEquals(command, "goals") || stringEquals(command, "objectives")) {
                renderObjectivesChecklist(objectives);
                continue;
            }
            if (stringEquals(command, "status") || stringEquals(command, "inventory")) { showDashboard = true; continue; }
            if (stringEquals(command, "exits")) { listExits = true; continue; }
            if (stringEquals(command, "save") || stringEquals(command, "pause")) {
                bool saved = saveGameStateToFile("out/savegame.txt", floor, room, energy, time, score, inventory,
                                                 inventoryCount, objectives, emergencyTripsLeft, roomEntities, entityCounts);
                if (saved) cout << "Checkpoint saved.\n";
                else reject("Could not save out/savegame.txt. Check that the output folder is writable.");
                if (endOfInput) {
                    if (saved) cout << "Mission paused at the end of input.\n";
                    return;
                }
                if (saved && stringEquals(command, "pause")) return;
                continue;
            }
            if (stringEquals(command, "load") || stringEquals(command, "resume")) {
                if (restoreCheckpoint(floor, room, energy, time, score, inventory, inventoryCount,
                                       objectives, emergencyTripsLeft, roomEntities, entityCounts)) {
                    showDashboard = true;
                    listExits = true;
                }
                continue;
            }
        }
        bool success = playCommand(command, arg, floor, room, energy, time, score, inventory,
                                   inventoryCount, objectives, emergencyTripsLeft, connections, roomEntities, entityCounts);
        auditAction(success ? "OK " : "REJECT ", line, floor, room, energy, time, score, emergencyTripsLeft);
        showDashboard = success;
        listExits = success && (stringEquals(command, "move") || stringEquals(command, "go"));
    }
    if (!objectives[OBJ_MISSION_WON]) objectives[OBJ_MISSION_FAILED] = true;
    if (energy == 0 || time == 0) cout << (energy == 0 ? "Energy exhausted.\n" : "Time exhausted.\n");
    printHeader(objectives[OBJ_MISSION_WON] ? "VICTORY" : "DEFEAT");
    cout << "Final score " << score << '/' << scoreLimit << ". Energy " << energy << ". Time " << time << ".\n";
    writeGameSummaryReport("out/game_summary.txt", score, energy, time, objectives, objectives[OBJ_MISSION_WON]);
}

void runSimulation(int& floor, int& room, int& energy, int& time, int& score, char inventory[], int& inventoryCount,
                   bool objectives[], int& emergencyTripsLeft, char connections[][ROOMS_PER_FLOOR - 1],
                   char roomEntities[][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM], int entityCounts[][ROOMS_PER_FLOOR]) {
    clearAudit();
    playSession(floor, room, energy, time, score, inventory, inventoryCount, objectives, emergencyTripsLeft,
                connections, roomEntities, entityCounts);
    clearAudit();
}
