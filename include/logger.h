#ifndef LOGGER_H
#define LOGGER_H

#include "state.h"
#include <filesystem>
#include <iosfwd>

// State Persistence using primitive variables
bool saveGameStateToFile(const char* filename,
                         int playerFloor, int playerRoom,
                         int energy, int time, int score,
                         const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
                         const bool objectives[NUM_OBJECTIVES], int emergencyTripsLeft,
                         const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                         const int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR]);

bool loadGameStateFromFile(const char* filename,
                           int& playerFloor, int& playerRoom,
                           int& energy, int& time, int& score,
                           char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                           bool objectives[NUM_OBJECTIVES], int& emergencyTripsLeft,
                           char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                           int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR]);

void writeGameSummaryReport(const char* filename,
                            int score, int remainingEnergy, int remainingTime,
                            const bool objectives[NUM_OBJECTIVES], bool victory);

const int auditWidth = 2 * MAX_LINE_LEN + 1;
using AuditLine = char[auditWidth];

bool addAuditLine(AuditLine*& rows, int& count, int& capacity, const char text[]);
void numberText(int value, char text[]);
bool appendText(char text[], const char part[]);
bool openOutput(const char* filename, std::filesystem::path& temporary, std::ofstream& out);
bool finishOutput(std::ofstream& out, const std::filesystem::path& temporary, const char* filename);
bool readWord(std::istream& input, char text[], int capacity);
bool readTag(std::istream& input, const char expected[]);
bool readValue(std::istream& input, int maximum, int& value);
bool readSymbol(std::istream& input, char& symbol);
int countSymbol(const char items[], int count, char symbol);
bool stateIsValid(int f, int r, int e, int t, int score, const char bag[], int n,
                  const bool goals[], int trips);
bool validRoomContents(const char cells[][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                       const int counts[][ROOMS_PER_FLOOR]);
bool matchesOriginalMap(const char cells[][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                        const int counts[][ROOMS_PER_FLOOR], const char bag[], int n, const bool goals[]);
void clearAudit();
void auditAction(const char prefix[], const char action[], int f, int r, int e, int t, int score, int trips);
bool readAudit(std::istream& input, AuditLine*& rows, int& count, int& capacity);

#endif // LOGGER_H
