#include "test_common.hpp"
#include <cstring>

TEST_SUITE("Machine Info") {

inline bool operator==(const StreamPunkMachineInfo& lhs,
                       const StreamPunkMachineInfo& rhs) {
    return memcmp(&lhs, &rhs, sizeof(StreamPunkMachineInfo)) == 0;
}

TEST_CASE("machine info init") {
    StreamPunkMachineInfo info;
    info.init();

#if __cplusplus >= 202002L
    if constexpr (std::endian::native == std::endian::little) {
        CHECK(info.endian == 0);
    } else if constexpr (std::endian::native == std::endian::big) {
        CHECK(info.endian == 1);
    }
#endif

    CHECK(info.wordByteCount == sizeof(void*));
    CHECK(info.dataVer == currDataVer);

#if BOOST_OS_WINDOWS
    CHECK(info.os == StreamPunkMachineInfo::e_os_win);
#elif BOOST_OS_MACOS
    CHECK(info.os == StreamPunkMachineInfo::e_os_mac);
#elif BOOST_OS_LINUX
    CHECK(info.os == StreamPunkMachineInfo::e_os_linux);
#elif BOOST_OS_IOS
    CHECK(info.os == StreamPunkMachineInfo::e_os_ios);
#elif BOOST_OS_ANDROID
    CHECK(info.os == StreamPunkMachineInfo::e_os_android);
#elif BOOST_OS_BSD
    CHECK(info.os == StreamPunkMachineInfo::e_os_bsd);
#else
    CHECK(info.os == StreamPunkMachineInfo::e_os_unknow);
#endif

#if BOOST_ARCH_X86_64
    CHECK(info.cpu == StreamPunkMachineInfo::e_cpu_X86_64);
#elif BOOST_ARCH_X86
    CHECK(info.cpu == StreamPunkMachineInfo::e_cpu_x86);
#elif BOOST_ARCH_ARM64
    CHECK(info.cpu == StreamPunkMachineInfo::e_cpu_arm64);
#elif BOOST_ARCH_ARM
    CHECK(info.cpu == StreamPunkMachineInfo::e_cpu_arm);
#elif BOOST_ARCH_PPC
    CHECK(info.cpu == StreamPunkMachineInfo::e_cpu_ppc);
#else
    CHECK(info.cpu == StreamPunkMachineInfo::e_cpu_unknow);
#endif
}

TEST_CASE("machine info serialization") {
    StreamPunkMachineInfo src;
    src.init();

    std::stringstream ss;
    {
        O out{ ss };
        out << src;
    }

    StreamPunkMachineInfo dest;
    {
        I in{ ss };
        in >> dest;
    }

    CHECK(src == dest);
}

TEST_CASE("machine info invalid deserialize") {
    std::string shortData(sizeof(StreamPunkMachineInfo) - 1, '\0');
    std::stringstream shortStream(shortData);
    I in_short{ shortStream };
    StreamPunkMachineInfo dest;

    CHECK_THROWS_AS(in_short >> dest, sp::SpDataError);
}

TEST_CASE("machine info bitfield boundaries") {
    StreamPunkMachineInfo info;
    info.endian = 1;
    info.os = StreamPunkMachineInfo::e_os_bsd;
    info.cpu = StreamPunkMachineInfo::e_cpu_ppc;
    info.compiler = StreamPunkMachineInfo::e_compiler_intel;

    std::stringstream ss;
    {
        O out{ ss };
        out << info;
    }

    StreamPunkMachineInfo result;
    {
        I in{ ss };
        in >> result;
    }

    CHECK(result.endian == 1);
    CHECK(result.os == StreamPunkMachineInfo::e_os_bsd);
    CHECK(result.cpu == StreamPunkMachineInfo::e_cpu_ppc);
    CHECK(result.compiler == StreamPunkMachineInfo::e_compiler_intel);
}

} // TEST_SUITE("Machine Info")