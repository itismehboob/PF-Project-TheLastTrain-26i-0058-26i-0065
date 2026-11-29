#include "viewer_iface.h"
#include "util.h"

// Terminal UI and dashboard rendering using primitive parameters

#include "level.h"
#include "physics.h"
#include <iostream>  // Standard I/O: cout and cerr display the map and status.
using namespace std;

void drawMap(int playerFloor, int playerRoom, const char edges[][ROOMS_PER_FLOOR - 1]) {
    printHeader("Building");
    for (int f = NUM_FLOORS; f >= 1; --f) {
        cout << "  ";
        for (int r = 1; r <= ROOMS_PER_FLOOR; ++r) {
            bool here = f == playerFloor && r == playerRoom;
            cout << (here ? '[' : ' ') << 'F' << f << "-R" << r << (here ? ']' : ' ');
            if (r < ROOMS_PER_FLOOR) {
                char edge = edges[f - 1][r - 1];
                if (edge == '1') cout << " L1 ";
                else if (edge == CONN_NONE) cout << "    ";
                else cout << '-' << edge << "--";
            }
        }
        cout << '\n';
    }
    cout << "[ ] current room   D door   W window   L locked door   # wall\n"
              << "Stairs at R1: F1/F2, F2/F3, F4/F5.\n"
              << "L1: F1/F2, R2 or R3.  L2: R4 on F2, F4 and F5.\n";
}

void renderAsciiBuilding(int playerFloor, int playerRoom) {
    char edges[NUM_FLOORS][ROOMS_PER_FLOOR - 1] = {};
    char items[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM] = {};
    int counts[NUM_FLOORS][ROOMS_PER_FLOOR] = {};
    if (!loadBuildingMap("data/building.txt", edges, items, counts)) {
        cerr << "Could not read the building map.\n";
        return;
    }
    drawMap(playerFloor, playerRoom, edges);
}

void renderDashboard(int playerFloor, int playerRoom, int energy, int time, int score,
                     const char inventory[], int inventoryCount, int emergencyTripsLeft) {
    static const char* const names[NUM_FLOORS][ROOMS_PER_FLOOR] = {
        {"Entrance Lobby", "Reception", "Waiting Area", "Utility Room"},
        {"Lounge", "Archive", "Lab", "Meeting Room"},
        {"Stairwell Annex", "Security Vestibule", "Animal Room", "Control Room"},
        {"First Aid Station", "Medical Room", "Maintenance Corridor", "Office"},
        {"Security Room", "Train Boarding Platform", "Storage Room", "Observation Deck"}
    };
    if (!validRoom(playerFloor, playerRoom)) return;
    cout << "\nF" << playerFloor << "-R" << playerRoom << "  |  " << names[playerFloor - 1][playerRoom - 1] << '\n'
         << "Energy " << energy << "   Time " << time << "   Score " << score << '/' << scoreLimit
         << "   Emergency trips " << emergencyTripsLeft << '\n'
         << "Inventory: ";
    if (!inventory || inventoryCount < 0 || inventoryCount > MAX_INVENTORY_CAPACITY) {
        cout << "unavailable\n";
        return;
    }
    if (inventoryCount == 0) cout << "empty";
    for (int i = 0; i < inventoryCount; ++i) {
        if (i > 0) cout << (i % 2 == 0 ? "\n           " : ", ");
        cout << getEntityName(inventory[i]) << " [" << inventory[i] << ']';
    }
    cout << '\n';
}

void renderRoomDetails(int floor, int room,
                       const char roomEntities[][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM], int entityCount) {
    if (!roomEntities || !validRoom(floor, room) || entityCount < 0 || entityCount > MAX_ENTITIES_PER_ROOM) return;
    cout << "F" << floor << "-R" << room << " contains";
    if (entityCount == 0) cout << " no items";
    for (int i = 0; i < entityCount; ++i) {
        char symbol = roomEntities[floor - 1][room - 1][i];
        cout << (i == 0 ? " " : ", ") << getEntityName(symbol) << " [" << symbol << ']';
    }
    cout << ".\n";
}

void renderObjectivesChecklist(const bool objectives[]) {
    if (!objectives) return;
    printHeader("Objectives");
    for (int i = 0; i < NUM_OBJECTIVES; ++i)
        cout << (objectives[i] ? "[x] " : "[ ] ") << objectiveName(i) << '\n';
}
