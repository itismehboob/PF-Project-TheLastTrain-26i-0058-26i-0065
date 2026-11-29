#ifndef PHYSICS_H
#define PHYSICS_H

#include "state.h"

// Movement validation, connectivity & resource adjustments
bool isDirectlyConnected(int fromF, int fromR, int toF, int toR,
                         const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                         char& outConnType);

bool canTraverse(int targetFloor, int targetRoom, char connType,
                 const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
                 int emergencyTripsLeft, bool lift2Operational);

void applyResourceDelta(int& energy, int& time, int deltaEnergy, int deltaTime);
void applyScoreDelta(int& score, int deltaScore);

bool hasItem(const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount, char itemSymbol);
bool addItem(char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount, char itemSymbol);
bool removeItem(char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount, char itemSymbol);

bool validInventory(const char inventory[], int count);
int findItemIndex(const char inventory[], int count, char itemSymbol);
int updatedValue(int current, int change, int limit);

extern const int timeLimit;
extern const int scoreLimit;

#endif // PHYSICS_H
