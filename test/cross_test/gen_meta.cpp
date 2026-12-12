// ============================================================
// SPOI 元数据生成器 — 从 Data.hpp 类型定义输出 stream-punk-meta.bin
// 用法: 编译后运行此程序，生成 temp/stream-punk-meta.bin
// ============================================================

#include <stream-punk/MetaData.hpp>
#include <00-demo-types/Data.hpp>
#include <fstream>
#include <filesystem>
#include <iostream>

using namespace sp;

int main() {
    auto bin = sp_meta::getMetaData<
        MousePosition, MQTT, Test, AllBasicTypes, Child,
        PointerDemo,         // 指针类型: raw_ptr, Sptr, Uptr, Wptr
        ShadowTestData,      // 容器/optional/嵌套结构体: vector, map, optional, MousePosition
        Device,              // 含 time_point 非基本类型
        NetworkDevice,       // 继承 Device: string, string, u16
        TemplateContainer,   // 全部 STL 容器: vector, deque, list, set, map, umap 等
        PointerContainer,    // 指针容器: raw_ptr, Sptr, Uptr
        ComplexTemplateNesting, // 嵌套容器: vector<vector<u64>>, map<string,vector<u32>>, set<vector<i64>>
        TemplateAndPointer   // 模板+指针组合: vector<int*>, map<string, Sptr<int>>
    >();

    std::filesystem::create_directories("temp");
    std::ofstream out("temp/stream-punk-meta.bin", std::ios::binary);
    if (!out.is_open()) {
        std::cerr << "错误: 无法创建 temp/stream-punk-meta.bin" << std::endl;
        return 1;
    }
    out.write(reinterpret_cast<const char*>(bin.data()), bin.size());
    out.close();

    std::cout << "元数据已生成: temp/stream-punk-meta.bin (" << bin.size() << " 字节)" << std::endl;
    return 0;
}