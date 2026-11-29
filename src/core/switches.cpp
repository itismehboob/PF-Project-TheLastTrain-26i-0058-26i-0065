#include "switches.h"
#include "util.h"

// Door lock mechanics, lifts, and cabinet verification without structures

#include "physics.h"
using namespace std;

bool canUseLift1(int fromFloor, int toFloor) {
    return (fromFloor == 1 && toFloor == 2) || (fromFloor == 2 && toFloor == 1);
}

bool canUseLift2(int fromFloor, int toFloor, bool lift2Operational, int emergencyTripsLeft) {
    bool fromStop = fromFloor == 2 || fromFloor == 4 || fromFloor == 5;
    bool toStop = toFloor == 2 || toFloor == 4 || toFloor == 5;
    return fromFloor != toFloor && fromStop && toStop && (lift2Operational || emergencyTripsLeft > 0);
}

bool unlockFloor3Door(const char inventory[], int inventoryCount) {
    return hasItem(inventory, inventoryCount, ENT_MASTER_KEY);
}

bool installFuseControlPanel(char inventory[], int& inventoryCount, bool objectives[], int& score) {
    if (!objectives || objectives[OBJ_FUSE_INSTALLED] || !removeItem(inventory, inventoryCount, ENT_FUSE))
        return false;
    objectives[OBJ_FUSE_COLLECTED] = true;
    objectives[OBJ_FUSE_INSTALLED] = true;
    objectives[OBJ_LIFT2_ACTIVE] = true;
    applyScoreDelta(score, SCORE_INSTALL_FUSE);
    return true;
}

bool verifyCabinetCode(const char* enteredCode, const bool objectives[]) {
    return objectives && objectives[OBJ_CLUE_4] && objectives[OBJ_CLUE_2] && objectives[OBJ_CLUE_7] &&
           stringEquals(enteredCode, "427");
}
