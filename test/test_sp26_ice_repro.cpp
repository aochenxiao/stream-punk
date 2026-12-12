// Minimal ICE reproducer for g++-16 C++26 reflection
// Compile: g++-16 -std=c++26 -freflection -c test_sp26_ice_repro.cpp
// Crashes with: STATUS_HEAP_CORRUPTION / "free(): double free detected in tcache 2"

#include "stream-punk-reflection/StreamPunkReflection.hpp"

// Multiple SP_REFLECT types with various member counts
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

struct A9 { int a = 0; double b = 0; bool c = false; std::string d; float e = 0; char f = 0; long g = 0; short h = 0; unsigned i = 0; };
SP_REFLECT(A9, a, b, c, d, e, f, g, h, i)

struct A10 { int a = 0; double b = 0; bool c = false; std::string d; float e = 0; char f = 0; long g = 0; short h = 0; unsigned i = 0; long long j = 0; };
SP_REFLECT(A10, a, b, c, d, e, f, g, h, i, j)

struct A11 { int a = 0; double b = 0; bool c = false; std::string d; float e = 0; char f = 0; long g = 0; short h = 0; unsigned i = 0; long long j = 0; unsigned long k = 0; };
SP_REFLECT(A11, a, b, c, d, e, f, g, h, i, j, k)

struct A12 { int a = 0; double b = 0; bool c = false; std::string d; float e = 0; char f = 0; long g = 0; short h = 0; unsigned i = 0; long long j = 0; unsigned long k = 0; unsigned long long l = 0; };
SP_REFLECT(A12, a, b, c, d, e, f, g, h, i, j, k, l)

struct A13 { int a = 0; double b = 0; bool c = false; std::string d; float e = 0; char f = 0; long g = 0; short h = 0; unsigned i = 0; long long j = 0; unsigned long k = 0; unsigned long long l = 0; int8_t m = 0; };
SP_REFLECT(A13, a, b, c, d, e, f, g, h, i, j, k, l, m)

struct A14 { int a = 0; double b = 0; bool c = false; std::string d; float e = 0; char f = 0; long g = 0; short h = 0; unsigned i = 0; long long j = 0; unsigned long k = 0; unsigned long long l = 0; int8_t m = 0; uint8_t n = 0; };
SP_REFLECT(A14, a, b, c, d, e, f, g, h, i, j, k, l, m, n)

// Additional types with containers and pointers
struct B1 { std::vector<int> v; };
SP_REFLECT(B1, v)

struct B2 { std::map<int, std::string> m; };
SP_REFLECT(B2, m)

struct B3 { std::shared_ptr<int> p; };
SP_REFLECT(B3, p)

struct B4 { std::optional<int> o; };
SP_REFLECT(B4, o)

struct B5 { std::variant<int, double, std::string> v; };
SP_REFLECT(B5, v)

struct B6 { std::tuple<int, double, std::string> t; };
SP_REFLECT(B6, t)

// Nested structs
struct Inner1 { int x = 0; };
SP_REFLECT(Inner1, x)

struct Outer1 { Inner1 inner; std::string name; };
SP_REFLECT(Outer1, inner, name)

struct Inner2 { double val = 0; std::string tag; };
SP_REFLECT(Inner2, val, tag)

struct Outer2 { Inner2 a; Inner2 b; std::vector<Inner2> list; };
SP_REFLECT(Outer2, a, b, list)

// Enum types
enum class E1 : uint8_t { A, B, C };
enum class E2 : uint16_t { X = 0, Y = 100, Z = 65535 };
enum class E3 : uint32_t { V1 = 0, V2 = 1u << 16, V3 = 1u << 31 };
enum class E4 : uint64_t { W1 = 0, W2 = 1ull << 32, W3 = 1ull << 63 };

// Mix of everything
struct Complex {
    int id = 0;
    std::string name;
    std::vector<double> values;
    std::map<std::string, int> props;
    std::shared_ptr<Complex> next;
    std::optional<bool> flag;
    std::variant<int, std::string> data;
    E1 e1 = E1::A;
    E4 e4 = E4::W1;
};
SP_REFLECT(Complex, id, name, values, props, next, flag, data, e1, e4)

int main() {
    // Simple usage to trigger code generation
    A1 a1{42};
    auto d1 = sp26::to_binary(a1);
    auto r1 = sp26::from_binary<A1>(d1);

    Complex c;
    c.id = 1;
    c.name = "test";
    c.values = {1.0, 2.0, 3.0};
    auto dc = sp26::to_binary(c);
    auto rc = sp26::from_binary<Complex>(dc);

    return (r1.x == 42 && rc.id == 1) ? 0 : 1;
}