#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>
// StreamPunk.hpp 需要这些 STL 头文件在它之前被包含
#include <span>
#include <bitset>
#include <deque>
#include <forward_list>
#include <list>
#include <set>
#include <optional>
#include <chrono>
#include <atomic>
#include <filesystem>
#include "stream-punk/StreamPunkSchema.hpp"
#include "00-demo-types/Data.hpp"
#include "test_data_types.hpp"
#ifdef SP_ENABLE_ORM_TYPES
#include "test_orm_data.hpp"
#endif
using namespace sp;

class LocaleInitializer {
public:
    static void Initialize() {
        static bool initialized = []() {
            try {
                std::locale::global(std::locale("en_US.UTF-8"));
                std::cout.imbue(std::locale());
                return true;
            }
            catch (const std::exception& e) {
                std::cerr << "Locale init failed: " << e.what() << '\n';
                return false;
            }
        }();
        (void)initialized;
    }
    LocaleInitializer() { Initialize(); }
};

inline LocaleInitializer __locale_initializer;

int main(int argc, char** argv) {
    SpRegistry reg;
    INIT_StreamPunk(&reg);
    doctest::Context context(argc, argv);
    return context.run();
}