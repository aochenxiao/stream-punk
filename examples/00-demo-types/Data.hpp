#pragma once
#include "00-demo-types/customData.hpp"  // 先注册 demo 类型（覆盖库默认的 Xt_CustomType）
#include <stream-punk/StreamPunk.hpp>
#include <stream-punk/StreamPunkJson.hpp>
#include <array>
#include <forward_list>
#include <bitset>
#include <cstring>
#include <optional>
#include <filesystem>
#include <atomic>
#include <variant>
#include <tuple>
// 平台检测宏（替代 boost/predef.h，消除对 Boost 的依赖）
// OS
#if defined(_WIN32)
#  define SP_OS_WINDOWS 1
#else
#  define SP_OS_WINDOWS 0
#endif
#if defined(__APPLE__) && defined(__MACH__)
#  include <TargetConditionals.h>
#  if TARGET_OS_IOS
#    define SP_OS_IOS 1
#    define SP_OS_MACOS 0
#  else
#    define SP_OS_IOS 0
#    define SP_OS_MACOS 1
#  endif
#else
#  define SP_OS_MACOS 0
#  define SP_OS_IOS 0
#endif
#if defined(__linux__) && !defined(__ANDROID__)
#  define SP_OS_LINUX 1
#else
#  define SP_OS_LINUX 0
#endif
#if defined(__ANDROID__)
#  define SP_OS_ANDROID 1
#else
#  define SP_OS_ANDROID 0
#endif
#if defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__) || defined(__bsdi__) || defined(__DragonFly__)
#  define SP_OS_BSD 1
#else
#  define SP_OS_BSD 0
#endif
// Architecture
#if defined(__x86_64__) || defined(_M_AMD64)
#  define SP_ARCH_X86_64 1
#else
#  define SP_ARCH_X86_64 0
#endif
#if defined(__i386__) || defined(_M_IX86)
#  define SP_ARCH_X86 1
#else
#  define SP_ARCH_X86 0
#endif
#if defined(__aarch64__) || defined(_M_ARM64)
#  define SP_ARCH_ARM64 1
#else
#  define SP_ARCH_ARM64 0
#endif
#if defined(__arm__) || defined(_M_ARM)
#  define SP_ARCH_ARM 1
#else
#  define SP_ARCH_ARM 0
#endif
#if defined(__ppc__) || defined(__powerpc__) || defined(_M_PPC)
#  define SP_ARCH_PPC 1
#else
#  define SP_ARCH_PPC 0
#endif
// Compiler
#if defined(_MSC_VER)
#  define SP_COMP_MSVC _MSC_VER
#else
#  define SP_COMP_MSVC 0
#endif
#if defined(__clang__)
#  define SP_COMP_CLANG 1
#else
#  define SP_COMP_CLANG 0
#endif
#if defined(__GNUC__) && !defined(__clang__) && !defined(__INTEL_COMPILER)
#  define SP_COMP_GNUC (__GNUC__ * 10000000 + __GNUC_MINOR__ * 100000 + __GNUC_PATCHLEVEL__)
#else
#  define SP_COMP_GNUC 0
#endif
#if defined(__INTEL_COMPILER)
#  define SP_COMP_INTEL __INTEL_COMPILER
#else
#  define SP_COMP_INTEL 0
#endif

namespace sp {

constexpr inline u32 currDataVer = makeVersion(0, 0, 1, 0);

// 机器特性描述
#pragma pack(push, 1)  // 1字节对齐
struct StreamPunkMachineInfo {
    enum E_os {
        e_os_unknow = 0,
        e_os_win    ,
        e_os_mac    ,
        e_os_linux  ,
        e_os_ios    ,
        e_os_android,
        e_os_bsd    ,
    };

    enum E_cpu {
        e_cpu_unknow = 0,
        e_cpu_x86   ,
        e_cpu_X86_64,
        e_cpu_arm   ,
        e_cpu_arm64 ,
        e_cpu_ppc   ,
    };

    enum E_compiler {
        e_compiler_unknow = 0,
        e_compiler_msvc ,
        e_compiler_gcc  ,
        e_compiler_clang,
        e_compiler_intel,
    };

    u8 endian:1         ;   // 字节序：0=小端, 1=大端
    u8 os:7             ;   // 操作系统 (E_os)
    u8 cpu              ;   // CPU架构类型 (E_cpu)
    u8 wordByteCount    ;   // 程序字长的字节数
    u8 compiler         ;   // 编译器类型 (E_compiler)
    
    u32 compilerVer     ;   // 编译器版本
    u32 dataVer         ;   // 数据版本

    void init() {
        std::memset(this, 0, sizeof(StreamPunkMachineInfo));

        if constexpr (std::endian::native == std::endian::little) {
            endian = 0;
        }
        else if constexpr (std::endian::native == std::endian::big) {
            endian = 1;
        }

        wordByteCount = sizeof(void*);

        if      constexpr (SP_OS_WINDOWS ) os = e_os_win;
        else if constexpr (SP_OS_MACOS   ) os = e_os_mac;
        else if constexpr (SP_OS_LINUX   ) os = e_os_linux;
        else if constexpr (SP_OS_IOS     ) os = e_os_ios;
# if defined(SP_OS_ANDROID)
        else if constexpr (SP_OS_ANDROID ) os = e_os_android;
# endif
        else if constexpr (SP_OS_BSD     ) os = e_os_bsd;
        else os = e_os_unknow;

        if      constexpr (SP_ARCH_X86_64) cpu = e_cpu_X86_64;
        else if constexpr (SP_ARCH_X86   ) cpu = e_cpu_x86;
# if defined(SP_ARCH_ARM64)
        else if constexpr (SP_ARCH_ARM64 ) cpu = e_cpu_arm64;
# endif
        else if constexpr (SP_ARCH_ARM   ) cpu = e_cpu_arm;
        else if constexpr (SP_ARCH_PPC   ) cpu = e_cpu_ppc;
        else cpu = e_cpu_unknow;

        uint32_t compVerRaw = 0;
        if      constexpr (SP_COMP_MSVC  ) {
            compiler = e_compiler_msvc;
            compVerRaw = SP_COMP_MSVC;
        }
        else if constexpr (SP_COMP_CLANG ) {
            compiler = e_compiler_clang;
            compVerRaw = SP_COMP_CLANG;
        }
        else if constexpr (SP_COMP_GNUC  ) {
            compiler = e_compiler_gcc;
            compVerRaw = SP_COMP_GNUC;
        }
        else if constexpr (SP_COMP_INTEL ) {
            compiler = e_compiler_intel;
            compVerRaw = SP_COMP_INTEL;
        }
        else {
            compiler = e_compiler_unknow;
        }
        if (compVerRaw != 0) {
            uint32_t major = compVerRaw / 10000000;
            uint32_t minor = (compVerRaw % 10000000) / 100000;
            uint32_t patch = (compVerRaw % 100000) / 1000;
            compilerVer = (major << 24) | (minor << 16) | (patch << 8);
        }
        dataVer = currDataVer;
    }
};
#pragma pack(pop)
inline O& operator<<(O& s, const StreamPunkMachineInfo& v) { s.w->write(reinterpret_cast<char const*>(&v), sizeof(v)); return s; }
inline I& operator>>(I& s, StreamPunkMachineInfo& v) { s.r->read(reinterpret_cast<char*>(&v), sizeof(v)); return s; }


/*
    这是单元测试的一部分 也是一个使用示例
*/

struct AllBasicTypes : public Base {
#define Xt_AllBasicTypes(X__) \
    X__(bl  , b     , false) \
    X__(i8  , i8_v  , 0) \
    X__(u8  , u8_v  , 0) \
    X__(i16 , i16_v , 0) \
    X__(u16 , u16_v , 0) \
    X__(i32 , i32_v , 0) \
    X__(u32 , u32_v , 0) \
    X__(i64 , i64_v , 0) \
    X__(u64 , u64_v , 0) \
    X__(f32 , f     , 0.0f) \
    X__(f64 , d     , 0.0) \
    X__(ch  , c     , 0) \
    X__(ch8 , c8    , 0) \
    X__(ch16, c16   , 0) \
    X__(ch32, c32   , 0) \

    AllBasicTypes() = default;
    UseData(AllBasicTypes);
    UseDataJson(AllBasicTypes);
};
REGISTER_JSON_TYPE(AllBasicTypes);

struct TemplateContainer : public Base {

#define Xt_TemplateContainer(X__) \
    X__(std::string, s, "") \
    X__(std::u8string, u8s, u8"") \
    X__(std::vector<int>, vec, {}) \
    X__(std::deque<double>, deq, {}) \
    X__(std::list<std::string>, lst, {}) \
    X__(std::forward_list<u16>, shortForwardList, {}) \
    X__(std::set<unsigned>, uintSet, {}) \
    X__(std::unordered_set<std::string>, stringHashSet, {}) \
    X__(std::map<int DH std::string>, intStringMap, {}) \
    X__(std::unordered_map<std::string DH float>, stringFloatHashMap, {})
	
    TemplateContainer() = default;
    UseData(TemplateContainer);
    UseDataJson(TemplateContainer);
};
REGISTER_JSON_TYPE(TemplateContainer);

struct ComplexTemplateNesting : public Base {

 	using NestedVector = std::vector<std::vector<std::vector<u64>>>;
 	using ArrayOfVectors = std::vector<std::vector<f32>>;
 	using MapOfVectors = std::map<std::string, std::vector<u32>>;
    using SetOfVectors = std::set<std::vector<i64>>;

 	using NestedTuple = std::tuple<u16,std::tuple<f64, std::string>,std::vector<std::tuple<i32, f32>>>;
 	using OptionalCollection = std::vector<std::optional<std::string >>;
 	using VariantVector = std::vector<std::variant<u8, f64, std::string>>;
 		
#define Xt_ComplexTemplateNesting(X__) \
 	X__(NestedVector, nestedVectors, {}) \
 	X__(ArrayOfVectors, arrayVectors, {}) \
 	X__(MapOfVectors, mapVectors, {}) \
 	X__(SetOfVectors, setVecs, {}) \
 	 		    
 	ComplexTemplateNesting() = default;
 	UseData(ComplexTemplateNesting);
 	UseDataJson(ComplexTemplateNesting);
};
REGISTER_JSON_TYPE(ComplexTemplateNesting);

struct ComprehensiveContainer : public Base {
#define Xt_ComprehensiveContainer(X__) \
    X__(std::vector<Sptr<AllBasicTypes>>, vec_sptr_all_basic, {}) \
    X__(std::deque<Uptr<TemplateContainer>>, deq_uptr_template_container, {}) \
    X__(std::list<std::string>, list_string, {}) \
    X__(std::forward_list<Sptr<ComplexTemplateNesting>>, flist_sptr_complex, {}) \
    X__(std::set<int>, set_int, {}) \
    X__(std::unordered_set<std::string>, uset_string, {}) \
    X__(std::map<std::string DH Sptr<AllBasicTypes>>, map_str_sptr_all_basic, {}) \
    X__(std::unordered_map<int DH Uptr<TemplateContainer>>, umap_int_uptr_template_container, {}) \
    X__(Wptr<ComprehensiveContainer>, self_wptr, {}) \
    X__(Sptr<ComprehensiveContainer>, self_sptr, {}) \

    ComprehensiveContainer() = default;
    UseData(ComprehensiveContainer);
    UseDataJson(ComprehensiveContainer);
};
REGISTER_JSON_TYPE(ComprehensiveContainer);

struct PointerContainer : public Base {
#define Xt_PointerContainer(X__) \
    X__(int*, raw_ptr, nullptr) \
    X__(Sptr<int>, shared_ptr_int, {}) \
    X__(Uptr<int>, unique_ptr_int, {})

    PointerContainer() = default;
    UseData(PointerContainer);
    UseDataJson(PointerContainer);
};
REGISTER_JSON_TYPE(PointerContainer);

struct Child : public AllBasicTypes {
#define Xt_Child(X__) \
    X__(int, child_field, 100)

    Child() = default;
    UseDataBase(Child, AllBasicTypes);
    UseDataJsonBase(Child, AllBasicTypes);
};
REGISTER_JSON_TYPE(Child);

struct SelfReferential : public Base {
#define Xt_SelfReferential(X__) \
    X__(Sptr<SelfReferential>, self_ptr, {})

    SelfReferential() = default;
    UseData(SelfReferential);
    UseDataJson(SelfReferential);
};
REGISTER_JSON_TYPE(SelfReferential);

struct TemplateAndPointer : public Base {
#define Xt_TemplateAndPointer(X__) \
    X__(std::vector<int*>, v_raw_ptr, {}) \
    X__(std::map<std::string DH Sptr<int>>, m_str_shared_ptr, {})

    TemplateAndPointer() = default;
    UseData(TemplateAndPointer);
    UseDataJson(TemplateAndPointer);
};
REGISTER_JSON_TYPE(TemplateAndPointer);

struct InheritanceAndSelfReference : public Child {
#define Xt_InheritanceAndSelfReference(X__) \
    X__(Sptr<InheritanceAndSelfReference>, self_ptr, {})

    InheritanceAndSelfReference() = default;
    UseDataBase(InheritanceAndSelfReference, Child);
    UseDataJsonBase(InheritanceAndSelfReference, Child);
};
REGISTER_JSON_TYPE(InheritanceAndSelfReference);

struct MegaComplexClass : public Child {
#define Xt_MegaComplexClass(X__) \
	X__(std::vector<Sptr<TemplateAndPointer>>, complex_vector, {}) \
	X__(SelfReferential*, raw_self_ref_ptr, nullptr) \
	X__(Sptr<MegaComplexClass>, self_ptr, {})

	MegaComplexClass() = default;
	UseDataBase(MegaComplexClass, Child);
	UseDataJsonBase(MegaComplexClass, Child);
};
REGISTER_JSON_TYPE(MegaComplexClass);

struct SuperComplexContainer : public Base {
    // 从最内层向外逐层定义别名
    using PathSet = std::set<std::filesystem::path>;
    using PathSetDeque = std::deque<PathSet>;
    using ArrayType = std::array<char, 8>;
    using VariantElement = std::variant<ArrayType, PathSetDeque>;
    using VariantList = std::list<VariantElement>;
    using ComplexTuple = std::tuple<
        std::shared_ptr<SelfReferential>,  // 假设Sptr=std::shared_ptr
        std::unique_ptr<PointerContainer>, // 假设Uptr=std::unique_ptr
        VariantList
    >;
    using OptionalTuple = std::optional<ComplexTuple>;
    using ComplexVector = std::vector<OptionalTuple>;
    using ComplexMap = std::map<std::string, ComplexVector>; // 关键：作为成员类型

#define Xt_SuperComplexContainer(X__) \
    X__(std::bitset<64>, bits, {}) \
    X__(std::optional<int>, opt_int, {}) \
    X__(std::filesystem::path, file_path, {}) \
    X__(int, atomic_placeholder, 0) \
    X__(Sptr<Test>, sptr_test, {}) \
    X__(Wptr<Test>, wptr_test, {}) \
    X__(Uptr<Test>, uptr_test, {}) \
    X__(std::tuple<double DH std::string DH bool>, tuple_member, {}) \
    X__(std::map<std::string DH std::unordered_map<int DH double>>, map_of_umaps, {}) \
    X__(std::variant<int DH std::string DH Sptr<AllBasicTypes>>, variant_member, {}) \
    X__(std::deque<std::list<std::forward_list<int>>>, deq_list_flist, {}) \
    X__(std::vector<std::array<std::string DH 5>>, vec_arr_str, {}) \
    X__(std::set<std::vector<std::string>>, set_of_usets, {}) \
    X__(ComplexMap, kitchen_sink, {})

	SuperComplexContainer() = default;
	UseData(SuperComplexContainer);
	UseDataJson(SuperComplexContainer);
};
REGISTER_JSON_TYPE(SuperComplexContainer);

// 注意, 禁止关于Base的菱形继承!
struct Test :public Base {

#define Xt_Test(X__) \
X__(std::string, name     ,{}) \
X__(std::string, pwd      ,{}) \
X__(std::string, gateWay  ,{}) \
X__(std::string, mask     ,{}) \
X__(std::string, ip       ,{}) \
X__(std::string, dns1     ,{}) \
X__(std::string, dns2     ,{}) \

    Test() = default;
    UseData(Test);
    UseDataJson(Test);
};
REGISTER_JSON_TYPE(Test);

struct MQTT :public Base {
#define Xt_MQTT(X__) \
X__(std::string, host, {}) \
X__(std::string, user, {}) \
X__(std::string, pwd , {}) \

    MQTT() = default;
    UseData(MQTT);
    UseDataJson(MQTT);
};
REGISTER_JSON_TYPE(MQTT); // struct MQTT


// 包含各种指针类型的类
struct PointerDemo : public Base {
#define Xt_PointerDemo(X__) \
    X__(Test*,         rawPtr,       nullptr) \
    X__(Sptr<MQTT>,    sharedPtr,    {}) \
    X__(Uptr<Test>,    uniquePtr,    {}) \
    X__(Wptr<PointerDemo>, weakSelf, {})  // 自引用weak_ptr 

    PointerDemo() = default;
    PointerDemo& operator=(PointerDemo const& v_) = default;
    PointerDemo& operator=(PointerDemo&& v_) = default;
    PointerDemo(PointerDemo const& v_) = default;
    PointerDemo(PointerDemo&& v_) = default;

    UseData(PointerDemo);
    UseDataJson(PointerDemo);
};
REGISTER_JSON_TYPE(PointerDemo);

// 包含容器和指针的类
struct ContainerDemo : public Base {
    /*
        X__(std::map<std::string, Uptr<MQTT>>, mqttConfigs, {}) 会报错
        原因是宏的逗号识别问题.
        解决方法:
            1.使用using 给带逗号的类型起一个别名
            2.使用DH 代替 逗号','
    */
    using mqttUptrMap = std::map<std::string, Uptr<MQTT>>;

#define Xt_ContainerDemo(X__) \
    X__(std::vector<Sptr<Test>>     , testPtrs, {}) \
    X__(Sptr<ContainerDemo>         , selfContainer, {}) \
    X__(std::unordered_set<Base*>   , allObjects, {}) \
    X__(mqttUptrMap                 , mqttConfigs, {}) \
    X__(std::map<std::string DH Uptr<MQTT>> , mqttConfigs2, {}) \
    
    ContainerDemo() = default;
    UseData(ContainerDemo);
    UseDataJson(ContainerDemo);
};
REGISTER_JSON_TYPE(ContainerDemo);



// 更复杂的嵌套结构
struct NetworkSystem : public Base {
#define Xt_NetworkSystem(X__) \
    X__(Sptr<ContainerDemo>,  mainContainer,   {}) \
    X__(std::vector<Wptr<Test>>, activeTests,   {}) \
    X__(std::list<Uptr<MQTT>>,  mqttInstances,  {}) \
    X__(std::deque<Sptr<PointerDemo>>, demos,  {})

    NetworkSystem() = default;
    UseData(NetworkSystem);
    UseDataJson(NetworkSystem);
};
REGISTER_JSON_TYPE(NetworkSystem);


// 基础设备类
struct Device : public Base {
#define Xt_Device(X__) \
    X__(std::string, deviceId, "unknown") \
    X__(std::string, manufacturer, "") \
    X__(std::chrono::system_clock::time_point, lastSeen, {})

    Device() = default;
    UseData(Device);
    UseDataJson(Device);
};
REGISTER_JSON_TYPE(Device);

// 网络设备 - 继承自Device
struct NetworkDevice : public Device {
#define Xt_NetworkDevice(X__) \
    X__(std::string, ipAddress, "0.0.0.0") \
    X__(std::string, macAddress, "00:00:00:00:00:00") \
    X__(u16, port, 0)

    NetworkDevice() = default;
    UseDataBase(NetworkDevice,Device);
    UseDataJsonBase(NetworkDevice,Device);
};
REGISTER_JSON_TYPE(NetworkDevice);

// 传感器设备 - 继承自Device
struct Sensor : public Device {
#define Xt_Sensor(X__) \
    X__(f64, currentValue, 0.0) \
    X__(f64, minValue, 0.0) \
    X__(f64, maxValue, 100.0) \
    X__(std::chrono::milliseconds, samplingInterval, std::chrono::milliseconds(1000))

    Sensor() = default;
    UseDataBase(Sensor,Device);
    UseDataJsonBase(Sensor,Device);

    // 虚函数示例
    virtual f64 getNormalizedValue() const {
        return (currentValue - minValue) / (maxValue - minValue);
    }
};
REGISTER_JSON_TYPE(Sensor);

// 温度传感器 - 继承自Sensor
struct TemperatureSensor : public Sensor {
#define Xt_TemperatureSensor(X__) \
    X__(bool, isCelsius, true) \
    X__(f64, calibrationOffset, 0.0)

    TemperatureSensor() = default;
    UseDataBase(TemperatureSensor, Sensor);
    UseDataJsonBase(TemperatureSensor, Sensor);

    // 重写虚函数
    f64 getNormalizedValue() const override {
        f64 value = currentValue;
        if (!isCelsius) {
            // 转换为摄氏温度
            value = (value - 32) * 5 / 9;
        }
        return (value - minValue) / (maxValue - minValue);
    }
};
REGISTER_JSON_TYPE(TemperatureSensor);

// 智能设备集合类
struct SmartHomeSystem : public Base {
#define Xt_SmartHomeSystem(X__) \
    X__(std::vector<Sptr<Device>>, allDevices, {}) \
    X__(std::map<std::string DH Sptr<Sensor>>, sensors, {}) \
    X__(Sptr<TemperatureSensor>, mainThermostat, nullptr) \
    X__(Sptr<NetworkSystem>, network, nullptr)

    SmartHomeSystem() = default;
    UseData(SmartHomeSystem);
    UseDataJson(SmartHomeSystem);
};
REGISTER_JSON_TYPE(SmartHomeSystem);

// 复杂的多态容器类
struct MultiLevelContainer : public Base {
#define Xt_MultiLevelContainer(X__) \
    X__(Sptr<Base>, baseObj, nullptr) \
    X__(std::vector<Sptr<Device>>, deviceList, {}) \
    X__(std::map<std::string DH Sptr<Sensor>>, sensorMap, {}) \
    X__(Sptr<MultiLevelContainer>, selfRef, nullptr)

    MultiLevelContainer() = default;
    UseData(MultiLevelContainer);
    UseDataJson(MultiLevelContainer);
};
REGISTER_JSON_TYPE(MultiLevelContainer);


struct SptrTest :public Base {
#define Xt_SptrTest(X__) \
    X__(Sptr<std::vector<Sptr<Device>>>, test1, nullptr) \

    SptrTest() = default;
    UseData(SptrTest);
    UseDataJson(SptrTest);
};
REGISTER_JSON_TYPE(SptrTest);


struct MousePosition : public Base {
#define Xt_MousePosition(X__) \
    X__(i32, x, 0) \
    X__(i32, y, 0) \

    MousePosition() = default;
    UseData(MousePosition);
    UseDataJson(MousePosition);
};
REGISTER_JSON_TYPE(MousePosition);

// 影子模式增量更新测试专用结构体
struct ShadowTestData : public Base {
#define Xt_ShadowTestData(X__) \
    X__(std::vector<i32>, numbers, {}) \
    X__(std::map<i32 DH std::string>, items, {}) \
    X__(std::optional<i32>, optVal, std::nullopt) \
    X__(MousePosition, pos, {})

    ShadowTestData() = default;
    UseData(ShadowTestData);
};

} // namespace sp

