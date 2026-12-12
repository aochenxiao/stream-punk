// Minimal ICE reproducer for g++-16 C++26 reflection
#include "stream-punk-reflection/StreamPunkReflection.hpp"
struct A1 { int x = 0; };
SP_REFLECT(A1, x)
int main() { return 0; }