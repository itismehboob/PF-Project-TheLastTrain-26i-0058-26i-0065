#include "level.h"
#include "physics.h"
#include "util.h"
#include <fstream> 
#include <iostream>
using namespace std;

const char entitySymbols[] = "<)\\4*~;(!%$27^@&";

const char* getEntityName(char symbol) {
    
    const char* names[] = {
        "Master key", "Energy pack", "Emergency toolkit", "Clue 4",
        "Fuse", "Cat", "Control panel", "Lift pass", "Injured passenger",
        "Medical kit", "Emergency access card", "Clue 2", "Clue 7",
        "Cabinet / train key", "Cat carrier", "Observation token"
    };
    int index = symbolIndex(entitySymbols, textLength(entitySymbols), symbol);
    if (index < 0) return "Unknown item";
    return names[index];
}

bool validateStartingRoom(int startFloor, int startRoom, const char horizontalConn[][ROOMS_PER_FLOOR - 1]) {
    if (!horizontalConn || !validRoom(startFloor, startRoom)) return false;

    int floors[TOTAL_ROOMS] = {1}, rooms[TOTAL_ROOMS] = {1};
    bool visited[NUM_FLOORS + 1][ROOMS_PER_FLOOR + 1] = {};
    visited[1][1] = true;
    int count = 1;
    for (int i = 0; i < count; ++i) {
        if (floors[i] == startFloor && rooms[i] == startRoom) return true;
        for (int f = 1; f <= NUM_FLOORS; ++f) {
            for (int r = 1; r <= ROOMS_PER_FLOOR; ++r) {
                char connection;
                if (visited[f][r]) continue;
                if (isDirectlyConnected(floors[i], rooms[i], f, r, horizontalConn, connection)) {
                    visited[f][r] = true;
                    floors[count] = f;
                    rooms[count] = r;
                    ++count;
                }
            }
        }
    }
    return false;
}


void copyRooms(const char source[][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM], const int counts[][ROOMS_PER_FLOOR],
               char target[][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM], int targetCounts[][ROOMS_PER_FLOOR]) {
    for (int f = 0; f < NUM_FLOORS; ++f) {
        for (int r = 0; r < ROOMS_PER_FLOOR; ++r) {
            targetCounts[f][r] = counts[f][r];
            for (int i = 0; i < MAX_ENTITIES_PER_ROOM; ++i) {
                target[f][r][i] = source[f][r][i];
            }
        }
    }
}

bool loadBuildingMap(const char* filename, char horizontalConn[][ROOMS_PER_FLOOR - 1],
                     char roomEntities[][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM], int entityCounts[][ROOMS_PER_FLOOR]) {
    if (!filename || !horizontalConn || !roomEntities || !entityCounts) return false;
    ifstream file(filename);
    if (!file) return false;

    char edges[NUM_FLOORS][ROOMS_PER_FLOOR - 1] = {};
    char items[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM] = {};
    const int symbolCount = sizeof(entitySymbols) - 1;
    int counts[NUM_FLOORS][ROOMS_PER_FLOOR] = {}, totals[symbolCount] = {};
    int packFloor = 0, packRoom = 0, floorsRead = 0, status;
    bool seen[NUM_FLOORS] = {}, stairs[3] = {}, lift[NUM_FLOORS] = {};
    bool previousLift = false;
    char row[MAX_LINE_LEN], contents[MAX_LINE_LEN];

    while ((status = readLine(file, row, MAX_LINE_LEN)) == 1) {
        
        int leftWall = -1;
        for (int i = 0; row[i] && row[i] != 'F'; ++i) {
            if (row[i] == '|') leftWall = i;
        }
        trimWhitespace(row);
        if (!row[0] && floorsRead) break; // The legend follows the blank line.
        int length = textLength(row);
        bool liftHere = length >= 2 && stringEquals(row + length - 2, "L2");
        bool liftAbove = previousLift;
        previousLift = liftHere;
        if (length >= 5 && row[0] == 'S' && row[1] >= '1' && row[1] <= '3' &&
            row[2] == '-' && row[3] == '-' && row[4] == '-') {
            stairs[row[1] - '1'] = true;
        }

        int pos = 0;
        while (row[pos] && row[pos] != 'F') ++pos;
        if (!row[pos]) continue;  // Title, staircase or separator line.
        int floor = row[pos + 1] - '0';
        if (!validRoom(floor, 1) || seen[floor - 1] || leftWall < 0) return false;
        int f = floor - 1;

        // Upar wali line: F3-R2 ke baad W ho to room 2 aur 3 ke beech window hai.
        for (int r = 0; r < ROOMS_PER_FLOOR; ++r) {
            char expected[] = "F0-R0";
            expected[1] = '0' + floor;
            expected[4] = '1' + r;
            for (int i = 0; expected[i]; ++i) {
                if (row[pos++] != expected[i]) return false;
            }
            while (isSpace(row[pos])) ++pos;
            if (r == ROOMS_PER_FLOOR - 1) break;
            char edge = row[pos];
            if (edge == 'L' && row[pos + 1] == '1' && floor <= 2 && r == 1) {
                edges[f][r] = '1';
                pos += 2;
            } else if (edge == 'F') {
                edges[f][r] = CONN_NONE; // Next room starts with no connection symbol.
            } else {
                if (!containsSymbol("DWL#|", edge)) return false;
                edges[f][r] = edge == '|' ? CONN_NONE : edge;
                ++pos;
            }
            while (isSpace(row[pos])) ++pos;
        }
        if (row[pos] != '|') return false;
        lift[f] = liftHere || (floor == NUM_FLOORS && liftAbove);

        // Neeche wali line: do | ke darmiyan jo symbols hain woh ek hi room ke items hain.
        if (readLine(file, contents, MAX_LINE_LEN) != 1) return false;
        if (leftWall >= textLength(contents) || contents[leftWall] != '|') return false;
        pos = leftWall + 1;
        for (int r = 0; r < ROOMS_PER_FLOOR; ++r) {
            while (contents[pos] != '|') {
                char item = contents[pos++];
                if (!item) return false; // Missing closing wall.
                if (isSpace(item)) continue;
                int index = symbolIndex(entitySymbols, symbolCount, item);
                if (index < 0 || counts[f][r] == MAX_ENTITIES_PER_ROOM) return false;
                items[f][r][counts[f][r]] = item;
                ++counts[f][r];
                ++totals[index];
                if (item == ENT_ENERGY_PACK) { packFloor = f; packRoom = r; }
            }
            ++pos;
        }
        seen[f] = true;
        ++floorsRead;
    }

    if (status < 0 || floorsRead != NUM_FLOORS) return false;
    if (!stairs[0] || !stairs[1] || !stairs[2]) return false;
    if (edges[0][1] != '1' || edges[1][1] != '1') return false;
    if (!lift[1] || !lift[3] || !lift[4]) return false;
    for (int i = 0; entitySymbols[i]; ++i) {
        if (entitySymbols[i] == ENT_ENERGY_PACK) {
            // The starter draws a single ')' for the pair of energy packs.
            if (totals[i] == 1 && counts[packFloor][packRoom] < MAX_ENTITIES_PER_ROOM) {
                int& count = counts[packFloor][packRoom];
                items[packFloor][packRoom][count] = ENT_ENERGY_PACK;
                ++count;
                ++totals[i];
            }
            if (totals[i] != 2) return false;
        } else if (totals[i] != 1) return false;
    }
    for (int f = 0; f < NUM_FLOORS; ++f) {
        for (int r = 0; r < ROOMS_PER_FLOOR; ++r) {
            if (!validateStartingRoom(f + 1, r + 1, edges)) {
                cerr << "Unreachable room F" << f + 1 << "-R" << r + 1 << ".\n";
                return false;
            }
        }
    }
    for (int f = 0; f < NUM_FLOORS; ++f)
        for (int r = 0; r < ROOMS_PER_FLOOR - 1; ++r) horizontalConn[f][r] = edges[f][r];
    copyRooms(items, counts, roomEntities, entityCounts);
    return true;
}

bool loadInitialState(const char* filename, int& playerFloor, int& playerRoom, int& energy, int& time,
                      int& score, char inventory[], int& inventoryCount, bool objectives[], int& emergencyTripsLeft) {
    if (!filename || !inventory || !objectives) return false;
    ifstream file(filename);
    if (!file) return false;

    // Har line mein ek setting hai. Misal: INITIAL_TIME: 50.
    enum Field { Energy, Time, Score, MaxEnergy, MaxTime, Passenger, Cat, Cabinet, Key,
                 Fuse, Pass, Prepared, AtTrain, Status, Room, Inventory, Clues, FieldCount };
    const char* names[FieldCount] = {
        "INITIAL_ENERGY", "INITIAL_TIME", "INITIAL_SCORE", "MAX_ENERGY", "MAX_TIME",
        "PASSENGER_RESCUED", "CAT_RESCUED", "CABINET_UNLOCKED", "TRAIN_KEY_COLLECTED",
        "FUSE_INSTALLED", "LIFT_PASS_COLLECTED", "TRAIN_PREPARED", "PLAYER_AT_TRAIN",
        "GAME_STATUS", "START_ROOM", "INITIAL_INVENTORY", "CLUES_COLLECTED"
    };
    const int limits[] = {MAX_ENERGY, timeLimit, scoreLimit, MAX_ENERGY, timeLimit};
    const int goals[] = {OBJ_PASSENGER_RESCUED, OBJ_CAT_SECURED, OBJ_CABINET_UNLOCKED, OBJ_TRAIN_KEY,
                         OBJ_FUSE_INSTALLED, OBJ_LIFT_PASS, OBJ_TRAIN_PREPARED};
    const int clueGoals[] = {OBJ_CLUE_4, OBJ_CLUE_2, OBJ_CLUE_7};
    bool seen[FieldCount] = {}, flags[NUM_OBJECTIVES] = {}, atTrain = false;
    int numbers[5] = {}, floor = 0, room = 0, count = 0, status;
    char bag[MAX_INVENTORY_CAPACITY] = {}, line[MAX_LINE_LEN];

    while ((status = readLine(file, line, MAX_LINE_LEN)) == 1) {
        trimWhitespace(line);
        if (!line[0]) continue;
        int colon = symbolIndex(line, textLength(line), ':');
        if (colon < 0) return false;
        line[colon] = '\0';
        char* value = line + colon + 1;
        trimWhitespace(line);
        trimWhitespace(value);
        if (!line[0] || !value[0]) return false;
        int field = 0;
        while (field < FieldCount && !stringEquals(line, names[field])) ++field;
        if (field == FieldCount) continue;
        if (seen[field]) return false;
        seen[field] = true;

        if (field <= MaxTime) {
            const char* digit = value;
            if (!readNumber(digit, limits[field], numbers[field]) || *digit != '\0') return false;
        } else if (field <= AtTrain) {
            bool yes = stringEquals(value, "YES");
            if (!yes && !stringEquals(value, "NO")) return false;
            if (field == AtTrain) atTrain = yes;
            else flags[goals[field - Passenger]] = yes;
        } else if (field == Status) {
            if (!stringEquals(value, "NOT_STARTED")) return false;
        } else if (field == Room) {
            if (!stringEquals(value, "PLAYER_SELECTS") && !parseRoom(value, floor, room)) return false;
        } else if (!stringEquals(value, "NONE")) {
            // Only INITIAL_INVENTORY and CLUES_COLLECTED contain lists of symbols.
            bool found = false;
            for (int i = 0; value[i]; ++i) {
                char item = value[i];
                if (item == ',' || isSpace(item)) continue;
                found = true;
                if (field == Inventory) {
                    if (!portableItem(item) || !addItem(bag, count, item)) return false;
                } else {
                    int clue = symbolIndex("427", 3, item);
                    if (clue < 0 || flags[clueGoals[clue]]) return false;
                    flags[clueGoals[clue]] = true;
                }
            }
            if (!found) return false;
        }
    }
    if (status < 0) return false;
    for (int i = 0; i < FieldCount; ++i) if (!seen[i]) return false;
    if (numbers[Energy] > numbers[MaxEnergy] || numbers[Time] > numbers[MaxTime]) return false;
    if (atTrain) {
        if (floor && (floor != 5 || room != 2)) return false;
        floor = 5;
        room = 2;
    }

    // A carried item and its objective must agree before the game starts.
    const char gear[] = {ENT_MASTER_KEY, ENT_FUSE, ENT_LIFT_PASS, ENT_CABINET_TRAIN_KEY, ENT_CAT_CARRIER};
    const int owned[] = {OBJ_MASTER_KEY, OBJ_FUSE_COLLECTED, OBJ_LIFT_PASS, OBJ_TRAIN_KEY, OBJ_CAT_CARRIER};
    for (int i = 0; i < 5; ++i) {
        if (hasItem(bag, count, gear[i])) flags[owned[i]] = true;
        else if (flags[owned[i]] && !addItem(bag, count, gear[i])) return false;
    }
    if (flags[OBJ_FUSE_INSTALLED]) {
        if (hasItem(bag, count, ENT_FUSE)) return false;
        flags[OBJ_FUSE_COLLECTED] = true;
        flags[OBJ_LIFT2_ACTIVE] = true;
    }
    bool allClues = flags[OBJ_CLUE_4] && flags[OBJ_CLUE_2] && flags[OBJ_CLUE_7];
    if (flags[OBJ_CABINET_UNLOCKED] && !allClues) return false;
    if (flags[OBJ_TRAIN_KEY] && !flags[OBJ_CABINET_UNLOCKED]) return false;
    if (flags[OBJ_CAT_SECURED] && !flags[OBJ_CAT_CARRIER]) return false;
    bool ready = flags[OBJ_TRAIN_KEY] && flags[OBJ_PASSENGER_RESCUED] && flags[OBJ_CAT_SECURED]
                 && flags[OBJ_FUSE_INSTALLED] && flags[OBJ_LIFT_PASS];
    if (flags[OBJ_TRAIN_PREPARED] && !ready) return false;

    playerFloor = floor;
    playerRoom = room;
    energy = numbers[Energy];
    time = numbers[Time];
    score = numbers[Score];
    inventoryCount = count;
    for (int i = 0; i < MAX_INVENTORY_CAPACITY; ++i) inventory[i] = i < count ? bag[i] : ENT_NONE;
    for (int i = 0; i < NUM_OBJECTIVES; ++i) objectives[i] = flags[i];
    emergencyTripsLeft = hasItem(bag, count, ENT_EMERGENCY_CARD) ? 3 : 0;
    return true;
}
