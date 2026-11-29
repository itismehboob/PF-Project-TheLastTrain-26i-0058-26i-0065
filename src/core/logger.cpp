#include "logger.h"
#include "util.h"

// File persistence for savegame.txt and game_summary.txt using primitive variables

#include "level.h"
#include "physics.h"
#include <climits>     // INT_MAX is the representable limit for a count.
#include <filesystem>  // Standard file I/O: create folders and replace a completed save.
#include <fstream>     // Standard file I/O: ifstream, ofstream, stream reads and writes.
#include <iostream>    // Standard I/O: cerr reports file errors.
using namespace std;

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>  // Windows I/O: MoveFileExW replaces an existing checkpoint.
#endif

static AuditLine* audit = nullptr;
static int auditCount = 0, auditCapacity = 0;
static bool auditComplete = true;

// Each new[] here has a matching delete[] on growth, failed load, or session exit.
bool addAuditLine(AuditLine*& rows, int& count, int& capacity, const char text[]) {
    if (count == capacity) {
        if (capacity == INT_MAX) return false;
        int next = capacity == 0 ? 8 : (capacity > INT_MAX / 2 ? INT_MAX : capacity * 2);
        AuditLine* larger;
        try {
            larger = new AuditLine[next];
        } catch (...) {
            return false;
        }
        for (int i = 0; i < count; ++i) copyText(larger[i], auditWidth, rows[i]);
        delete[] rows;
        rows = larger;
        capacity = next;
    }
    if (!copyText(rows[count], auditWidth, text)) return false;
    ++count;
    return true;
}

// All numbers printed in paths and audit rows are nonnegative.
void numberText(int value, char text[]) {
    int n = 0;
    do {
        text[n++] = static_cast<char>('0' + value % 10);
        value /= 10;
    } while (value > 0);
    for (int i = 0; i < n / 2; ++i) {
        char digit = text[i];
        text[i] = text[n - i - 1];
        text[n - i - 1] = digit;
    }
    text[n] = '\0';
}

bool appendText(char text[], const char part[]) {
    int used = textLength(text);
    return copyText(text + used, auditWidth - used, part);
}

// Standard filesystem operations are needed to install a save safely and to allow
// two writers to use different staging folders. Only a complete file replaces the old one.
bool openOutput(const char* filename, filesystem::path& temporary, ofstream& out) {
    if (!filename || !*filename) return false;
    filesystem::path target(filename), parent = target.parent_path();
    error_code ec;
    if (!parent.empty()) filesystem::create_directories(parent, ec);
    if (ec) return false;
    for (int i = 0; i < 1024; ++i) {
        char number[32];
        numberText(i, number);
        temporary = target;
        temporary += ".writing-";
        temporary += number;
        if (filesystem::create_directory(temporary, ec)) {
            out.open(temporary / "contents", ios::binary);
            if (out) return true;
            filesystem::remove(temporary, ec);
            return false;
        }
        if (ec && ec != errc::file_exists) return false;
    }
    return false;
}

bool finishOutput(ofstream& out, const filesystem::path& temporary, const char* filename) {
    out.close();
    bool ok = static_cast<bool>(out);
    filesystem::path staged = temporary / "contents";
    error_code ec;
    if (ok) {
#ifdef _WIN32
        ok = MoveFileExW(staged.c_str(), filesystem::path(filename).c_str(),
                         MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
        filesystem::rename(staged, filesystem::path(filename), ec);
        ok = !ec;
#endif
    }
    if (!ok) filesystem::remove(staged, ec);
    filesystem::remove(temporary, ec);
    return ok;
}

// Standard I/O: peek/get leave the separator in the stream so AUDIT can check
// where the first audit line starts. Our own helpers handle tokens and numbers.
bool readWord(istream& input, char text[], int capacity) {
    int next = input.peek();
    const int end = istream::traits_type::eof();
    while (next != end && isSpace(static_cast<char>(next))) {
        input.get();
        next = input.peek();
    }
    int length = 0;
    while (next != end && !isSpace(static_cast<char>(next))) {
        if (next == 0 || length == capacity - 1) return false;
        text[length++] = static_cast<char>(input.get());
        next = input.peek();
    }
    text[length] = '\0';
    return length > 0 && !input.bad();
}

bool readTag(istream& input, const char expected[]) {
    char text[MAX_NAME_LEN];
    return readWord(input, text, MAX_NAME_LEN) && stringEquals(text, expected);
}

bool readValue(istream& input, int maximum, int& value) {
    char token[MAX_LINE_LEN];
    if (!readWord(input, token, MAX_LINE_LEN)) return false;
    const char* cursor = token;
    return readNumber(cursor, maximum, value) && *cursor == '\0';
}

bool readSymbol(istream& input, char& symbol) {
    char token[2];
    if (!readWord(input, token, 2)) return false;
    symbol = token[0];
    return true;
}

int countSymbol(const char items[], int count, char symbol) {
    int total = 0;
    for (int i = 0; i < count; ++i) if (items[i] == symbol) ++total;
    return total;
}

bool stateIsValid(int f, int r, int e, int t, int score, const char bag[], int n,
                  const bool goals[], int trips) {
    if (!bag || !goals || !validRoom(f, r) || e < 0 || e > MAX_ENERGY || t < 0 || t > timeLimit ||
        score < 0 || score > scoreLimit || n < 0 || n > MAX_INVENTORY_CAPACITY || trips < 0 || trips > 3) return false;
    for (int i = 0; i < n; ++i)
        if (!portableItem(bag[i]) || hasItem(bag, i, bag[i])) return false;
    if (trips && !hasItem(bag, n, ENT_EMERGENCY_CARD)) return false;
    if (goals[OBJ_MASTER_KEY] != hasItem(bag, n, ENT_MASTER_KEY) ||
        goals[OBJ_LIFT_PASS] != hasItem(bag, n, ENT_LIFT_PASS) ||
        goals[OBJ_CAT_CARRIER] != hasItem(bag, n, ENT_CAT_CARRIER) ||
        goals[OBJ_TRAIN_KEY] != hasItem(bag, n, ENT_CABINET_TRAIN_KEY) ||
        goals[OBJ_LIFT2_ACTIVE] != goals[OBJ_FUSE_INSTALLED] ||
        goals[OBJ_FUSE_COLLECTED] != (hasItem(bag, n, ENT_FUSE) || goals[OBJ_FUSE_INSTALLED]) ||
        (goals[OBJ_FUSE_INSTALLED] && hasItem(bag, n, ENT_FUSE))) return false;
    if (goals[OBJ_CABINET_UNLOCKED] && !(goals[OBJ_CLUE_4] && goals[OBJ_CLUE_2] && goals[OBJ_CLUE_7])) return false;
    if (goals[OBJ_TRAIN_KEY] && !goals[OBJ_CABINET_UNLOCKED]) return false;
    if (goals[OBJ_CAT_SECURED] && !goals[OBJ_CAT_CARRIER]) return false;
    if (goals[OBJ_TRAIN_PREPARED] && !(goals[OBJ_TRAIN_KEY] && goals[OBJ_CAT_SECURED] &&
        goals[OBJ_PASSENGER_RESCUED] && goals[OBJ_FUSE_INSTALLED] && goals[OBJ_LIFT_PASS])) return false;
    if (goals[OBJ_MISSION_WON] && (goals[OBJ_MISSION_FAILED] || !goals[OBJ_TRAIN_PREPARED] || f != 5 || r != 2))
        return false;
    return goals[OBJ_MISSION_FAILED] || (e > 0 && t > 0);
}

bool validRoomContents(const char cells[][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                       const int counts[][ROOMS_PER_FLOOR]) {
    if (!cells || !counts) return false;
    for (int f = 0; f < NUM_FLOORS; ++f)
        for (int r = 0; r < ROOMS_PER_FLOOR; ++r) {
            if (counts[f][r] < 0 || counts[f][r] > MAX_ENTITIES_PER_ROOM) return false;
            for (int i = 0; i < counts[f][r]; ++i)
                if (stringEquals(getEntityName(cells[f][r][i]), "Unknown item")) return false;
        }
    return true;
}

bool matchesOriginalMap(const char cells[][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                        const int counts[][ROOMS_PER_FLOOR], const char bag[], int n, const bool goals[]) {
    char edges[NUM_FLOORS][ROOMS_PER_FLOOR - 1] = {};
    char original[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM] = {};
    int originalCounts[NUM_FLOORS][ROOMS_PER_FLOOR] = {};
    if (!loadBuildingMap("data/building.txt", edges, original, originalCounts)) return false;
    for (int f = 0; f < NUM_FLOORS; ++f)
        for (int r = 0; r < ROOMS_PER_FLOOR; ++r) {
            const char* first = original[f][r];
            const char* last = first + originalCounts[f][r];
            const char* saved = cells[f][r];
            for (int i = 0; i < counts[f][r]; ++i)
                if (countSymbol(first, originalCounts[f][r], saved[i]) == 0) return false;
            for (const char* p = first; p != last; ++p) {
                char item = *p;
                int expected = countSymbol(first, originalCounts[f][r], item);
                int actual = countSymbol(saved, counts[f][r], item);
                if (item == ENT_ENERGY_PACK || item == ENT_OBSERVATION_TOKEN || item == ENT_EMERGENCY_TOOLKIT) {
                    if (actual > expected) return false;
                    continue;
                }
                if (hasItem(bag, n, item) || (item == ENT_FUSE && goals[OBJ_FUSE_INSTALLED]) ||
                    ((item == ENT_PASSENGER || item == ENT_MEDICAL_KIT) && goals[OBJ_PASSENGER_RESCUED]) ||
                    (item == ENT_CAT && goals[OBJ_CAT_SECURED])) expected = 0;
                if (actual != expected) return false;
            }
        }
    return true;
}

void clearAudit() {
    delete[] audit;
    audit = nullptr;
    auditCount = auditCapacity = 0;
    auditComplete = true;
}

void auditAction(const char prefix[], const char action[], int f, int r, int e, int t, int score, int trips) {
    if (!auditComplete) return;
    AuditLine line = {};
    char number[32];
    if (auditCount == INT_MAX) {
        auditComplete = false;
        return;
    }
    numberText(auditCount + 1, line);
    bool fits = appendText(line, " | ") && appendText(line, prefix) && appendText(line, action);
    const char* const labels[] = {" | F", "-R", " | E=", " T=", " score=", " trips="};
    const int values[] = {f, r, e, t, score, trips};
    for (int i = 0; i < 6 && fits; ++i) {
        numberText(values[i], number);
        fits = appendText(line, labels[i]) && appendText(line, number);
    }
    if (!fits || !addAuditLine(audit, auditCount, auditCapacity, line)) {
        auditComplete = false;
        cerr << "Could not record this action in the session audit.\n";
    }
}

bool saveGameStateToFile(const char* filename, int playerFloor, int playerRoom, int energy, int time, int score,
                         const char inventory[], int inventoryCount, const bool objectives[], int emergencyTripsLeft,
                         const char roomEntities[][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                         const int entityCounts[][ROOMS_PER_FLOOR]) {
    if (!auditComplete || !stateIsValid(playerFloor, playerRoom, energy, time, score, inventory, inventoryCount, objectives,
                      emergencyTripsLeft) || !validRoomContents(roomEntities, entityCounts)) return false;
    ofstream out;
    filesystem::path temporary;
    if (!openOutput(filename, temporary, out)) return false;
    out << "LAST_TRAIN_SAVE 1\nPLAYER " << playerFloor << ' ' << playerRoom
        << "\nRESOURCES " << energy << ' ' << time << ' ' << score << "\nTRIPS " << emergencyTripsLeft
        << "\nINVENTORY " << inventoryCount;
    for (int i = 0; i < inventoryCount; ++i) out << ' ' << inventory[i];
    out << "\nOBJECTIVES";
    for (int i = 0; i < NUM_OBJECTIVES; ++i) out << ' ' << objectives[i];
    out << '\n';
    for (int f = 0; f < NUM_FLOORS; ++f)
        for (int r = 0; r < ROOMS_PER_FLOOR; ++r) {
            out << "ROOM " << f + 1 << ' ' << r + 1 << ' ' << entityCounts[f][r];
            for (int i = 0; i < entityCounts[f][r]; ++i) out << ' ' << roomEntities[f][r][i];
            out << '\n';
        }
    out << "AUDIT " << auditCount << '\n';
    for (int i = 0; i < auditCount; ++i) out << audit[i] << '\n';
    out << "END\n";
    return finishOutput(out, temporary, filename);
}

bool readAudit(istream& input, AuditLine*& rows, int& count, int& capacity) {
    int lines;
    if (!readTag(input, "AUDIT") || !readValue(input, INT_MAX, lines)) return false;
    AuditLine line;
    if (readLine(input, line, auditWidth) != 1) return false;
    trimWhitespace(line);
    if (line[0] != '\0') return false;
    for (int i = 0; i < lines; ++i) {
        if (readLine(input, line, auditWidth) != 1) return false;
        char number[32];
        numberText(i + 1, number);
        int digits = textLength(number);
        if (textLength(line) < digits + 3 || line[digits] != ' ' ||
            line[digits + 1] != '|' || line[digits + 2] != ' ') return false;
        line[digits] = '\0';
        bool numbered = stringEquals(line, number);
        line[digits] = ' ';
        if (!numbered) return false;
        for (int j = 0; line[j] != '\0'; ++j) {
            unsigned char c = static_cast<unsigned char>(line[j]);
            if (c < 32 || c > 126) return false;
        }
        if (!addAuditLine(rows, count, capacity, line)) return false;
    }
    if (!readTag(input, "END")) return false;
    char c;
    while (input.get(c)) if (!isSpace(c)) return false;
    return input.eof() && !input.bad();
}

bool loadGameStateFromFile(const char* filename, int& playerFloor, int& playerRoom, int& energy, int& time,
                           int& score, char inventory[], int& inventoryCount, bool objectives[], int& emergencyTripsLeft,
                           char roomEntities[][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM], int entityCounts[][ROOMS_PER_FLOOR]) {
    if (!filename || !inventory || !objectives || !roomEntities || !entityCounts) return false;
    ifstream input(filename);
    int version, f, r, e, t, points, trips, n;
    if (!input || !readTag(input, "LAST_TRAIN_SAVE") || !readValue(input, 1, version) || version != 1 ||
        !readTag(input, "PLAYER") || !readValue(input, NUM_FLOORS, f) || !readValue(input, ROOMS_PER_FLOOR, r) ||
        !readTag(input, "RESOURCES") || !readValue(input, MAX_ENERGY, e) || !readValue(input, timeLimit, t) ||
        !readValue(input, scoreLimit, points) || !readTag(input, "TRIPS") || !readValue(input, 3, trips) ||
        !readTag(input, "INVENTORY") || !readValue(input, MAX_INVENTORY_CAPACITY, n)) return false;
    char bag[MAX_INVENTORY_CAPACITY] = {};
    int bagCount = 0;
    for (int i = 0; i < n; ++i) {
        char item;
        if (!readSymbol(input, item) || !addItem(bag, bagCount, item)) return false;
    }
    if (!readTag(input, "OBJECTIVES")) return false;
    bool goals[NUM_OBJECTIVES] = {};
    for (int i = 0; i < NUM_OBJECTIVES; ++i) {
        int value;
        if (!readValue(input, 1, value)) return false;
        goals[i] = value == 1;
    }
    if (!stateIsValid(f, r, e, t, points, bag, n, goals, trips)) return false;
    char cells[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM] = {};
    int counts[NUM_FLOORS][ROOMS_PER_FLOOR] = {};
    for (int row = 0; row < NUM_FLOORS; ++row) {
        for (int col = 0; col < ROOMS_PER_FLOOR; ++col) {
            int fileFloor, fileRoom;
            int& count = counts[row][col];
            if (!readTag(input, "ROOM") || !readValue(input, NUM_FLOORS, fileFloor) ||
                !readValue(input, ROOMS_PER_FLOOR, fileRoom) || fileFloor != row + 1 || fileRoom != col + 1 ||
                !readValue(input, MAX_ENTITIES_PER_ROOM, count)) return false;
            for (int i = 0; i < count; ++i) if (!readSymbol(input, cells[row][col][i])) return false;
        }
    }
    if (!validRoomContents(cells, counts) || !matchesOriginalMap(cells, counts, bag, n, goals)) return false;
    AuditLine* loaded = nullptr;
    int loadedCount = 0, loadedCapacity = 0;
    if (!readAudit(input, loaded, loadedCount, loadedCapacity)) {
        delete[] loaded;
        return false;
    }
    // All checks passed. Replace the live state and its audit together.
    playerFloor = f;
    playerRoom = r;
    energy = e;
    time = t;
    score = points;
    emergencyTripsLeft = trips;
    inventoryCount = n;
    for (int i = 0; i < MAX_INVENTORY_CAPACITY; ++i) inventory[i] = i < n ? bag[i] : ENT_NONE;
    for (int i = 0; i < NUM_OBJECTIVES; ++i) objectives[i] = goals[i];
    copyRooms(cells, counts, roomEntities, entityCounts);
    clearAudit();
    audit = loaded;
    auditCount = loadedCount;
    auditCapacity = loadedCapacity;
    return true;
}

void writeGameSummaryReport(const char* filename, int score, int remainingEnergy, int remainingTime,
                            const bool objectives[], bool victory) {
    ofstream out;
    filesystem::path temporary;
    if (!auditComplete || !objectives || !openOutput(filename, temporary, out)) {
        cerr << "Could not open the session report.\n";
        return;
    }
    out << "THE LAST TRAIN\n" << (victory ? "VICTORY" : "DEFEAT") << "\nFinal score = " << score
        << "\nRemaining energy = " << remainingEnergy << "\nRemaining time = " << remainingTime << "\n\nObjectives\n";
    for (int i = 0; i < NUM_OBJECTIVES; ++i) out << (objectives[i] ? "[x] " : "[ ] ") << objectiveName(i) << '\n';
    out << "\nSession audit\n";
    for (int i = 0; i < auditCount; ++i) out << audit[i] << '\n';
    if (!finishOutput(out, temporary, filename)) cerr << "Could not finish the session report.\n";
}
