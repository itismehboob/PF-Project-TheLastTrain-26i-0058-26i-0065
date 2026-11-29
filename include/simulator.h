#ifndef SIMULATOR_H
#define SIMULATOR_H

#include "state.h"

// Lifecycle controllers using primitive variables
void runSimulation(int& playerFloor, int& playerRoom,
                   int& energy, int& time, int& score,
                   char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                   bool objectives[NUM_OBJECTIVES], int& emergencyTripsLeft,
                   char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                   char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                   int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR]);

bool handleMoveCommand(int targetFloor, int targetRoom,
                       int& currentFloor, int& currentRoom,
                       int& energy, int& time,
                       const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                       const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
                       int& emergencyTripsLeft, bool lift2Operational);

bool handleInspectCommand(int currentFloor, int currentRoom,
                          int& energy, int& time,
                          const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                          int entityCount,
                          bool objectives[NUM_OBJECTIVES], int& score);

bool handleCollectCommand(char itemSymbol, int currentFloor, int currentRoom,
                          int& energy, int& time, int& score,
                          char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                          int& entityCount,
                          char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                          bool objectives[NUM_OBJECTIVES]);

bool handleUseCommand(char itemSymbol, int currentFloor, int currentRoom,
                      int& energy, int& time, int& score,
                      char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                      bool objectives[NUM_OBJECTIVES]);

bool handleUnlockCabinetCommand(const char* code, int currentFloor, int currentRoom,
                                bool objectives[NUM_OBJECTIVES], int& score,
                                char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                                int& entityCount);

bool checkEndConditions(int energy, int time, const bool objectives[NUM_OBJECTIVES]);

bool reject(const char* reason);
int findEntity(const char items[], int count, char symbol);
void eraseEntity(char items[], int& count, char symbol);
int clueObjective(char symbol);
int pickupObjective(char symbol);
void lowerCase(char text[]);
char itemFromText(const char name[]);
void showHelp();
const char* edgeName(char edge);
void showExits(int floor, int room, const char edges[][ROOMS_PER_FLOOR - 1],
               const char bag[], int count, int trips, bool repaired);
void reconcileInitialItems(char cells[][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM], int counts[][ROOMS_PER_FLOOR],
                           const char bag[], int n, const bool goals[]);
bool playCommand(const char command[], const char arg[], int& floor, int& room,
                 int& energy, int& time, int& score, char inventory[], int& inventoryCount,
                 bool objectives[], int& emergencyTripsLeft,
                 const char connections[][ROOMS_PER_FLOOR - 1],
                 char roomEntities[][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM], int entityCounts[][ROOMS_PER_FLOOR]);
bool restoreCheckpoint(int& floor, int& room, int& energy, int& time, int& score,
                       char inventory[], int& count, bool objectives[], int& trips,
                       char items[][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM], int counts[][ROOMS_PER_FLOOR]);
void playSession(int& floor, int& room, int& energy, int& time, int& score, char inventory[], int& inventoryCount,
                 bool objectives[], int& emergencyTripsLeft, char connections[][ROOMS_PER_FLOOR - 1],
                 char roomEntities[][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM], int entityCounts[][ROOMS_PER_FLOOR]);

#endif // SIMULATOR_H
