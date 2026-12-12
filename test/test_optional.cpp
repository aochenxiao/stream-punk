#include "test_common.hpp"
#include <optional>
#include <filesystem>
#include <atomic>
#include <thread>

TEST_SUITE("Optional") {

TEST_CASE("optional basic") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::optional<int> opt_value(42);
    out << opt_value;

    std::optional<int> opt_value_in;
    in >> opt_value_in;

    CHECK(opt_value_in.has_value());
    CHECK(*opt_value_in == 42);
}

TEST_CASE("optional string") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::optional<std::string> opt_string("test");
    out << opt_string;

    std::optional<std::string> opt_string_in;
    in >> opt_string_in;

    CHECK(opt_string_in.has_value());
    CHECK(*opt_string_in == "test");
}

TEST_CASE("optional empty") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::optional<double> empty_opt;
    out << empty_opt;

    std::optional<double> empty_opt_in(3.14);
    in >> empty_opt_in;

    CHECK(!empty_opt_in.has_value());
}

TEST_CASE("optional large value") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::optional<i64> large_opt(1'000'000'000'000);
    out << large_opt;

    std::optional<i64> large_opt_in;
    in >> large_opt_in;

    CHECK(large_opt_in.has_value());
    CHECK(*large_opt_in == 1'000'000'000'000);
}

} // TEST_SUITE("Optional")

TEST_SUITE("FilesystemPath") {

TEST_CASE("filesystem path basic") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::filesystem::path unix_path("/home/user/docs/test.txt");
    out << unix_path;

    std::filesystem::path path_in1;
    in >> path_in1;

    CHECK(unix_path == path_in1);
}

TEST_CASE("filesystem path windows") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::filesystem::path windows_path("C:\\Users\\Admin\\Desktop\\test");
    out << windows_path;

    std::filesystem::path path_in2;
    in >> path_in2;

    CHECK(windows_path == path_in2);
}

TEST_CASE("filesystem path empty") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::filesystem::path empty_path;
    out << empty_path;

    std::filesystem::path path_in3;
    in >> path_in3;

    CHECK(path_in3.empty());
}

TEST_CASE("filesystem path long") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::filesystem::path max_path;
    for (int i = 0; i < 1000; ++i) {
        max_path /= "very_long_directory_name_";
    }
    out << max_path;

    std::filesystem::path path_in;
    in >> path_in;

    CHECK(max_path == path_in);
}

} // TEST_SUITE("FilesystemPath")

TEST_SUITE("Atomic") {

TEST_CASE("atomic basic") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::atomic<int> atomic_int(100);
    out << atomic_int;

    std::atomic<int> atomic_int_in(0);
    in >> atomic_int_in;

    CHECK(atomic_int_in.load() == 100);
}

TEST_CASE("atomic zero") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::atomic<int> zero_atomic(0);
    out << zero_atomic;

    std::atomic<int> zero_atomic_in(99);
    in >> zero_atomic_in;

    CHECK(zero_atomic_in.load() == 0);
}

TEST_CASE("atomic concurrent") {
    std::stringstream ss;
    O out{ ss };
    I in{ ss };

    std::atomic<int> counter(0);

    std::thread t1([&]() { counter.fetch_add(5); });
    std::thread t2([&]() { counter.fetch_add(10); });
    t1.join();
    t2.join();

    const int original_value = counter.load();
    out << counter;

    std::atomic<int> counter_in(0);
    in >> counter_in;

    CHECK(counter_in.load() == original_value);
}

} // TEST_SUITE("Atomic")