#include "util.h"

// Primitive helper utilities, clamping, and screen control

#include "state.h"
#include <iostream>  // Standard I/O: terminal output and raw characters from an input stream.
using namespace std;

int textLength(const char text[]) {
    int length = 0;
    while (text[length] != '\0') ++length;
    return length;
}

bool isSpace(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}

int clampInt(int val, int minVal, int maxVal) {
    if (val < minVal) return minVal;
    if (val > maxVal) return maxVal;
    return val;
}

bool stringEquals(const char* a, const char* b) {
    if (!a || !b) return false;
    int i = 0;
    while (a[i] != '\0' && a[i] == b[i]) ++i;
    return a[i] == b[i];
}

void trimWhitespace(char* text) {
    if (!text) return;
    int first = 0;
    while (isSpace(text[first])) ++first;
    int end = textLength(text);
    while (end > first && isSpace(text[end - 1])) --end;
    int length = end - first;
    for (int i = 0; i < length; ++i) text[i] = text[first + i];
    text[length] = '\0';
}

void printHeader(const char* title) {
    cout << "\n=== " << (title ? title : "") << " ===\n";
}

void clearScreen() {
    cout << "\x1b[2J\x1b[H";
}

bool copyText(char target[], int capacity, const char source[]) {
    if (!target || !source || capacity <= 0) return false;
    int length = textLength(source);
    if (length >= capacity) return false;
    for (int i = 0; i <= length; ++i) target[i] = source[i];
    return true;
}

int symbolIndex(const char symbols[], int count, char symbol) {
    for (int i = 0; i < count; ++i) {
        if (symbols[i] == symbol) return i;
    }
    return -1;
}

bool containsSymbol(const char symbols[], char symbol) {
    return symbolIndex(symbols, textLength(symbols), symbol) >= 0;
}

bool portableItem(char symbol) {
    return containsSymbol("<*(%$^@", symbol);
}

bool validRoom(int floor, int room) {
    return floor >= 1 && floor <= NUM_FLOORS && room >= 1 && room <= ROOMS_PER_FLOOR;
}

// Return 1 for a line, 0 for end of input, or -1 for invalid input.
// Built-in I/O: get() reads one character. The loop drains an oversized line.
int readLine(istream& input, char text[], int capacity) {
    int length = 0;
    bool gotInput = false, invalid = false, pendingCR = false;
    char c;
    while (input.get(c)) {
        gotInput = true;
        if (c == '\n') break;
        if (pendingCR) {
            if (length < capacity - 1) text[length++] = '\r';
            else invalid = true;
        }
        pendingCR = c == '\r';
        if (pendingCR) continue;
        if (c == '\0' || length >= capacity - 1) invalid = true;
        else text[length++] = c;
    }
    text[length] = '\0';
    if (invalid || input.bad()) return -1;
    return gotInput ? 1 : 0;
}

// Read one nonnegative decimal integer and leave cursor at the next character.
bool readNumber(const char*& cursor, int maximum, int& value) {
    while (isSpace(*cursor)) ++cursor;
    bool minus = *cursor == '-';
    if (minus || *cursor == '+') ++cursor;
    if (*cursor < '0' || *cursor > '9') return false;
    int number = 0;
    while (*cursor >= '0' && *cursor <= '9') {
        int digit = *cursor - '0';
        if (number > maximum / 10 || (number == maximum / 10 && digit > maximum % 10)) return false;
        number = number * 10 + digit;
        ++cursor;
    }
    if (minus && number != 0) return false;
    value = number;
    return true;
}

bool parseRoom(const char input[], int& floor, int& room) {
    char text[MAX_LINE_LEN];
    if (!copyText(text, MAX_LINE_LEN, input)) return false;
    trimWhitespace(text);
    int f, r;
    if (textLength(text) == 5 && (text[0] == 'F' || text[0] == 'f') &&
        text[2] == '-' && (text[3] == 'R' || text[3] == 'r')) {
        f = text[1] - '0';
        r = text[4] - '0';
    } else {
        const char* cursor = text;
        if (!readNumber(cursor, NUM_FLOORS, f) || !isSpace(*cursor) ||
            !readNumber(cursor, ROOMS_PER_FLOOR, r) || *cursor != '\0') return false;
    }
    if (!validRoom(f, r)) return false;
    floor = f;
    room = r;
    return true;
}

const char* objectiveName(int index) {
    static const char* const names[NUM_OBJECTIVES] = {
        "Master key collected", "Clue 4 found", "Clue 2 found", "Clue 7 found",
        "Cabinet unlocked", "Train key acquired", "Fuse collected", "Fuse installed",
        "Lift pass collected", "Lift 2 repaired", "Passenger rescued", "Cat carrier collected",
        "Cat secured", "Train prepared", "Mission won", "Mission failed"
    };
    if (index < 0 || index >= NUM_OBJECTIVES) return "Unknown";
    return names[index];
}
