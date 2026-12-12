// Minimal ICE reproducer for g++-16 C++26 reflection
// Compile: g++-16 -std=c++26 -freflection -c this_file.cpp
// Crashes with: STATUS_HEAP_CORRUPTION (0xC0000374)

#include "stream-punk-reflection/StreamPunkReflection.hpp"

struct A1 { int x = 0; };
SP_REFLECT(A1, x)

struct A2 { int x = 0; double y = 0; };
SP_REFLECT(A2, x, y)

struct A3 { int a = 0; double b = 0; bool c = false; };
SP_REFLECT(A3, a, b, c)

int main() { return 0; }