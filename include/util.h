#ifndef UTIL_H
#define UTIL_H

#include <iosfwd>

// Helper utilities for clamping, string comparisons, and screen control
int clampInt(int val, int minVal, int maxVal);
void trimWhitespace(char* str);
bool stringEquals(const char* a, const char* b);
void printHeader(const char* title);
void clearScreen();

int textLength(const char text[]);
bool isSpace(char c);
bool copyText(char target[], int capacity, const char source[]);
int symbolIndex(const char symbols[], int count, char symbol);
bool containsSymbol(const char symbols[], char symbol);
bool portableItem(char symbol);
bool validRoom(int floor, int room);
int readLine(std::istream& input, char text[], int capacity);
bool readNumber(const char*& cursor, int maximum, int& value);
bool parseRoom(const char input[], int& floor, int& room);
const char* objectiveName(int index);

#endif // UTIL_H
