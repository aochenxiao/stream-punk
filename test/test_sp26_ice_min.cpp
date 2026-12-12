// Minimal ICE reproducer for g++-16 C++26 reflection
// Compile: g++-16 -std=c++26 -freflection -c test_sp26_ice_min.cpp
// Crashes with: STATUS_HEAP_CORRUPTION

#include "stream-punk-reflection/StreamPunkReflection.hpp"

struct A1 { int x = 0; };
SP_REFLECT(A1, x)

struct A2 { int x = 0; double y = 0; };
SP_REFLECT(A2, x, y)

struct A3 { int a = 0; double b = 0; bool c = false; };
SP_REFLECT(A3, a, b, c)

struct A4 { int a = 0; double b = 0; bool c = false; std::string d; };
SP_REFLECT(A4, a, b, c, d)

struct A5 { int a = 0; double b = 0; bool c = false; std::string d; float e = 0; };
SP_REFLECT(A5, a, b, c, d, e)

struct A6 { int a = 0; double b = 0; bool c = false; std::string d; float e = 0; char f = 0; };
SP_REFLECT(A6, a, b, c, d, e, f)

struct A7 { int a = 0; double b = 0; bool c = false; std::string d; float e = 0; char f = 0; long g = 0; };
SP_REFLECT(A7, a, b, c, d, e, f, g)

struct A8 { int a = 0; double b = 0; bool c = false; std::string d; float e = 0; char f = 0; long g = 0; short h = 0; };
SP_REFLECT(A8, a, b, c, d, e, f, g, h)

int main() { return 0; }