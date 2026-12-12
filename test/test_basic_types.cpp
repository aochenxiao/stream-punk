#include "test_common.hpp"

TEST_SUITE("Basic Types") {

template <typename T>
void test_basic_type(T value) {
    std::stringstream stream;
    printType<T>();
    O o{ stream };
    o << value;
    CHECK(stream.str().size() == sizeof(T));
    stream.seekg(0);
    T result;
    I i{ stream };
    i >> result;
    CHECK(static_cast<size_t>(stream.tellg()) == sizeof(T));

    if constexpr (std::is_floating_point_v<T>) {
        if (std::isnan(value)) {
            CHECK(std::isnan(result));
        } else if (std::isinf(value)) {
            CHECK(std::isinf(result));
            CHECK(std::signbit(value) == std::signbit(result));
        } else {
            CHECK(compare_floating(value, result));
        }
    } else {
        CHECK(value == result);
    }
}

template <typename T>
void test_boundary_values() {
    test_basic_type(std::numeric_limits<T>::min());
    test_basic_type(std::numeric_limits<T>::max());
    if constexpr (std::is_signed_v<T>) {
        test_basic_type(std::numeric_limits<T>::lowest());
    }
}

template <typename T>
void test_type_values(std::initializer_list<T> values) {
    std::stringstream stream;
    printType<T>();
    std::vector<T> testValue(values.begin(), values.end());
    O o{ stream };
    for (const auto& value : values) {
        o << value;
    }
    std::vector<T> inputValue(values.size());
    I i{ stream };
    for (auto& value : inputValue) {
        i >> value;
    }
    for (size_t j = 0; j < inputValue.size(); ++j) {
        auto& value = testValue[j];
        auto& result = inputValue[j];
        if constexpr (std::is_floating_point_v<T>) {
            if (std::isnan(value)) {
                CHECK(std::isnan(result));
            } else if (std::isinf(value)) {
                CHECK(std::isinf(result));
                CHECK(std::signbit(value) == std::signbit(result));
            } else {
                CHECK(compare_floating(value, result));
            }
        } else {
            CHECK(value == result);
        }
    }
}

TEST_CASE("u8 边界值和典型值") {
    test_boundary_values<u8>();
    test_type_values<u8>({ 0, 1, 127, 128, 255 });
}

TEST_CASE("u16 边界值和典型值") {
    test_boundary_values<u16>();
    test_type_values<u16>({ 0, 255, 256, 1000, 65535 });
}

TEST_CASE("u32 边界值和典型值") {
    test_boundary_values<u32>();
    test_type_values<u32>({ 0, 65535, 65536, 1000000, 4294967295 });
}

TEST_CASE("u64 边界值和典型值") {
    test_boundary_values<u64>();
    test_type_values<u64>({
        0, 65535, 65536, 4294967295, 4294967296, 18446744073709551615ULL
    });
}

TEST_CASE("有符号整数类型 边界值和典型值") {
    test_boundary_values<i8>();
    test_boundary_values<i16>();
    test_boundary_values<i32>();
    test_boundary_values<i64>();

    test_type_values<i8>({ -128, -127, -1, 0, 1, 127 });
    test_type_values<i16>({ -32768, -1000, 0, 1000, 32767 });
    test_type_values<i32>({ -2147483648, -1000000, 0, 1000000, 2147483647 });
}

TEST_CASE("浮点数类型 边界值和特殊值") {
    test_boundary_values<f32>();
    test_boundary_values<f64>();

    test_type_values<f32>({
        0.0f, 1.0f, -1.0f, 0.1f, -0.1f, 123.456f, -123.456f,
        std::numeric_limits<f32>::min(), std::numeric_limits<f32>::denorm_min()
    });

    test_type_values<f64>({
        0.0, 1.0, -1.0, 0.1, -0.1, 123.456789, -123.456789,
        std::numeric_limits<f64>::min(), std::numeric_limits<f64>::denorm_min()
    });

    test_basic_type(std::numeric_limits<f32>::infinity());
    test_basic_type(-std::numeric_limits<f32>::infinity());
    test_basic_type(std::numeric_limits<f32>::quiet_NaN());

    test_basic_type(std::numeric_limits<f64>::infinity());
    test_basic_type(-std::numeric_limits<f64>::infinity());
    test_basic_type(std::numeric_limits<f64>::quiet_NaN());
}

TEST_CASE("bool 类型") {
    test_basic_type(true);
    test_basic_type(false);

    std::stringstream stream;
    O o{ stream };
    o << true << false << true << false;
    CHECK(stream.str().size() == 4 * sizeof(bl));

    stream.seekg(0);
    I i{ stream };
    bl b1, b2, b3, b4;
    i >> b1 >> b2 >> b3 >> b4;
    CHECK(b1 == true);
    CHECK(b2 == false);
    CHECK(b3 == true);
    CHECK(b4 == false);
}

TEST_CASE("混合类型序列化往返") {
    std::stringstream stream;
    O o(stream);
    o << static_cast<u8>(65)
      << static_cast<u16>(1024)
      << static_cast<i32>(-50000)
      << static_cast<f32>(3.14159f)
      << static_cast<f64>(2.718281828459045)
      << true
      << static_cast<u64>(123456789012345);

    size_t expected_size = sizeof(u8) + sizeof(u16) + sizeof(i32) +
        sizeof(f32) + sizeof(f64) + sizeof(bl) + sizeof(u64);
    CHECK(stream.str().size() == expected_size);

    stream.seekg(0);
    I i(stream);
    u8 c; u16 s; i32 n; f32 f; f64 d; bl b; u64 l;
    i >> c >> s >> n >> f >> d >> b >> l;

    CHECK(c == 65);
    CHECK(s == 1024);
    CHECK(n == -50000);
    CHECK(compare_floating(f, 3.14159f));
    CHECK(compare_floating(d, 2.718281828459045));
    CHECK(b == true);
    CHECK(l == 123456789012345);
}

TEST_CASE("对齐测试") {
    std::stringstream stream;
    O o(stream);
    o << static_cast<u8>('X') << static_cast<u32>(0xCAFEBABE);
    CHECK(static_cast<size_t>(stream.tellp()) == sizeof(u8) + sizeof(u32));

    stream.seekg(0);
    I i(stream);
    u8 c; u32 v;
    i >> c >> v;
    CHECK(c == 'X');
    CHECK(v == 0xCAFEBABE);
}

TEST_CASE("空流读取") {
    std::stringstream empty_stream;
    I i(empty_stream);
    u8 value{};
    CHECK_THROWS_AS(i >> value, sp::SpDataError);
}

TEST_CASE("所有基础类型一次性往返") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    u8 a = 255;
    u16 b = 65535;
    u32 c = 4294967295;
    u64 d = 18446744073709551615ULL;
    i8 e = -128;
    i16 f = -32768;
    i32 g = -2147483648;
    i64 h = -9223372036854775807LL;
    f32 i = 3.1415926f;
    f64 j = 2.718281828459045;
    ch k = 'Z';
    bl l = true;
    bl m = false;

    out << a << b << c << d << e << f << g << h << i << j << k << l << m;

    u8 a1; u16 b1; u32 c1; u64 d1;
    i8 e1; i16 f1; i32 g1; i64 h1;
    f32 i1; f64 j1; ch k1; bl l1; bl m1;

    in >> a1 >> b1 >> c1 >> d1 >> e1 >> f1 >> g1 >> h1 >> i1 >> j1 >> k1 >> l1 >> m1;

    CHECK(a == a1);
    CHECK(b == b1);
    CHECK(c == c1);
    CHECK(d == d1);
    CHECK(e == e1);
    CHECK(f == f1);
    CHECK(g == g1);
    CHECK(h == h1);
    CHECK(i == i1);
    CHECK(j == j1);
    CHECK(k == k1);
    CHECK(l == l1);
    CHECK(m == m1);
}

} // TEST_SUITE("Basic Types")