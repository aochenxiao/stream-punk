#include "test_common.hpp"

enum class NoUnderlying { ZERO, ONE, TWO };
enum class NegativeValues { MINUS_ONE = -1, MINUS_TWO = -2 };

TEST_SUITE("Enum") {

TEST_CASE("enum no underlying type") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    const NoUnderlying originalNoUnderlying = NoUnderlying::TWO;
    const NegativeValues originalNegative = NegativeValues::MINUS_TWO;

    out << originalNoUnderlying << originalNegative;

    NoUnderlying deserializedNoUnderlying{};
    NegativeValues deserializedNegative{};
    in >> deserializedNoUnderlying >> deserializedNegative;

    CHECK(static_cast<int>(deserializedNoUnderlying) ==
        static_cast<int>(originalNoUnderlying));
    CHECK(static_cast<int>(deserializedNegative) ==
        static_cast<int>(originalNegative));
}

TEST_CASE("enum size compatibility") {
    static_assert(sizeof(Sz) >= sizeof(NoUnderlying),
        "Sz must be large enough to hold enum values");

    enum class LargeEnum { VALUE = 0x7FFFFFFF };

    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    const LargeEnum originalLarge = LargeEnum::VALUE;
    out << originalLarge;

    LargeEnum deserializedLarge{};
    in >> deserializedLarge;

    CHECK(static_cast<int>(deserializedLarge) ==
        static_cast<int>(originalLarge));
}

TEST_CASE("enum default construction") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    enum class DefaultEnum { DEFAULT = 0, OTHER = 1 };

    DefaultEnum defaultConstructed{};

    out << defaultConstructed;

    DefaultEnum deserialized{};
    in >> deserialized;

    CHECK(static_cast<int>(deserialized) ==
        static_cast<int>(DefaultEnum::DEFAULT));
}

TEST_CASE("enum bitwise operations") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    enum class Flags {
        NONE = 0,
        READ = 1 << 0,
        WRITE = 1 << 1,
        EXECUTE = 1 << 2
    };

    Flags combined = static_cast<Flags>(
        static_cast<int>(Flags::READ) |
        static_cast<int>(Flags::WRITE)
        );

    out << combined;

    Flags deserialized{};
    in >> deserialized;

    CHECK(static_cast<int>(deserialized) ==
        static_cast<int>(combined));

    CHECK((static_cast<int>(deserialized) & static_cast<int>(Flags::READ)) != 0);
    CHECK((static_cast<int>(deserialized) & static_cast<int>(Flags::WRITE)) != 0);
    CHECK((static_cast<int>(deserialized) & static_cast<int>(Flags::EXECUTE)) == 0);
}

TEST_CASE("enum mixed types roundtrip") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    enum class Color : u8 { Red = 0, Green = 1, Blue = 2 };
    enum class Status : i32 { OK = 200, Error = 500 };

    out << Color::Green << Status::Error;

    Color c{};
    Status s{};
    in >> c >> s;

    CHECK(static_cast<int>(c) == static_cast<int>(Color::Green));
    CHECK(static_cast<int>(s) == static_cast<int>(Status::Error));
}

} // TEST_SUITE("Enum")