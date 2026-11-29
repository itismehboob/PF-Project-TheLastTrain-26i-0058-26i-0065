#include "physics.h"
#include "util.h"

// Movement validation and resource adjustments without structures

#include "switches.h"
#include <climits>  // INT_MIN and INT_MAX describe the range of an int.
using namespace std;

// The brief sets the playing-time limit. The starting file gives 50 time.
const int timeLimit = 100;
// Each of the three clue digits earns SCORE_CLUE_FOUND once.
const int scoreLimit = SCORE_KEY_COLLECT + 3 * SCORE_CLUE_FOUND + SCORE_CABINET_UNLOCK
    + SCORE_TRAIN_KEY + SCORE_RESCUE_PASSENGER + SCORE_SECURE_CAT + SCORE_INSTALL_FUSE
    + SCORE_LIFT_PASS + SCORE_PREPARE_TRAIN + SCORE_MISSION_VICTORY;

bool validInventory(const char inventory[], int count) {
    return inventory != nullptr && count >= 0 && count <= MAX_INVENTORY_CAPACITY;
}

int findItemIndex(const char inventory[], int count, char itemSymbol) {
    if (!validInventory(inventory, count) || itemSymbol == ENT_NONE || itemSymbol == '\0') {
        return -1;
    }

    return symbolIndex(inventory, count, itemSymbol);
}

bool hasItem(const char inventory[], int inventoryCount, char itemSymbol) {
    return findItemIndex(inventory, inventoryCount, itemSymbol) >= 0;
}

bool addItem(char inventory[], int& inventoryCount, char itemSymbol) {
    if (!validInventory(inventory, inventoryCount) || inventoryCount == MAX_INVENTORY_CAPACITY) {
        return false;
    }
    if (itemSymbol == ENT_NONE || itemSymbol == '\0' || hasItem(inventory, inventoryCount, itemSymbol)) {
        return false;
    }

    inventory[inventoryCount] = itemSymbol;
    ++inventoryCount;
    return true;
}

bool removeItem(char inventory[], int& inventoryCount, char itemSymbol) {
    int index = findItemIndex(inventory, inventoryCount, itemSymbol);
    if (index == -1) {
        return false;
    }

    for (int i = index; i + 1 < inventoryCount; ++i) {
        inventory[i] = inventory[i + 1];
    }
    --inventoryCount;
    inventory[inventoryCount] = ENT_NONE;
    return true;
}

// Check the representable range before adding. Sir's clampInt takes an int.
int updatedValue(int current, int change, int limit) {
    if (change > 0 && current > INT_MAX - change) return limit;
    if (change < 0 && current < INT_MIN - change) return 0;
    return clampInt(current + change, 0, limit);
}

void applyResourceDelta(int& energy, int& time, int deltaEnergy, int deltaTime) {
    energy = updatedValue(energy, deltaEnergy, MAX_ENERGY);
    time = updatedValue(time, deltaTime, timeLimit);
}

void applyScoreDelta(int& score, int deltaScore) {
    score = updatedValue(score, deltaScore, scoreLimit);
}

bool isDirectlyConnected(int fromFloor, int fromRoom, int toFloor, int toRoom,
                         const char horizontalConn[][ROOMS_PER_FLOOR - 1], char& outConnType) {
    outConnType = CONN_NONE;
    if (horizontalConn == nullptr || !validRoom(fromFloor, fromRoom) ||
        !validRoom(toFloor, toRoom)) {
        return false;
    }

    if (fromFloor == toFloor) {
        int leftRoom;
        if (fromRoom + 1 == toRoom) {
            leftRoom = fromRoom;
        } else if (toRoom + 1 == fromRoom) {
            leftRoom = toRoom;
        } else {
            return false;
        }

        char edge = horizontalConn[fromFloor - 1][leftRoom - 1];
        if (edge != CONN_DOOR && edge != CONN_WINDOW && edge != CONN_LOCKED_DOOR) {
            return false;
        }
        outConnType = edge;
        return true;
    }

    if (fromRoom == 1 && toRoom == 1) {
        // The staircase between floors 3 and 4 is missing in both directions.
        bool stairsUp = toFloor == fromFloor + 1 && fromFloor != 3;
        bool stairsDown = fromFloor == toFloor + 1 && toFloor != 3;
        if (stairsUp || stairsDown) {
            outConnType = 'S';
            return true;
        }
        return false;
    }

    bool fromLift1Room = fromRoom == 2 || fromRoom == 3;
    bool toLift1Room = toRoom == 2 || toRoom == 3;
    if (fromLift1Room && toLift1Room && canUseLift1(fromFloor, toFloor) &&
        horizontalConn[fromFloor - 1][1] == '1' && horizontalConn[toFloor - 1][1] == '1') {
        outConnType = '1';
        return true;
    }

    // Check the physical Lift 2 route here. canTraverse checks the player's access.
    if (fromRoom == 4 && toRoom == 4 && canUseLift2(fromFloor, toFloor, true, 0)) {
        outConnType = '2';
        return true;
    }
    return false;
}

bool canTraverse(int targetFloor, int targetRoom, char connType,
                 const char inventory[], int inventoryCount, int emergencyTripsLeft, bool lift2Operational) {
    if (!validRoom(targetFloor, targetRoom) || !validInventory(inventory, inventoryCount)) {
        return false;
    }

    switch (connType) {
        case CONN_DOOR:
        case CONN_WINDOW:
            return true;

        case CONN_LOCKED_DOOR:
            return unlockFloor3Door(inventory, inventoryCount);

        case 'S':
            return targetRoom == 1;

        case '1':
            return (targetFloor == 1 || targetFloor == 2) && (targetRoom == 2 || targetRoom == 3);

        case '2': {
            bool isLift2Stop = targetFloor == 2 || targetFloor == 4 || targetFloor == 5;
            if (!isLift2Stop || targetRoom != 4) {
                return false;
            }
            if (lift2Operational) {
                return hasItem(inventory, inventoryCount, ENT_LIFT_PASS);
            }
            return emergencyTripsLeft > 0 && hasItem(inventory, inventoryCount, ENT_EMERGENCY_CARD);
        }

        default:
            return false;
    }
}
