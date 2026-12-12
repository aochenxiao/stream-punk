// ============================================================
// 元数据查看工具 — 解析 stream-punk-meta.bin 并打印可读格式
// 用法: cl /utf-8 /std:c++20 /EHsc dump_meta.cpp /I tools/sp-gen
//       .\dump_meta.exe
// ============================================================

#include <stream-punk/MetaData.hpp>
#include <iostream>
#include <iomanip>
#include <fstream>

// E_type 枚举名表（与 StreamPunk.hpp Xt_Type 宏展开一致）
const char* e_type_name(sp_meta::SpToken t) {
    switch (t) {
        case 0:  return "e_unknowType";
        // Data_options
        case 1:  return "e_op_position";
        case 2:  return "e_op_select";
        case 3:  return "e_op_deptr";
        case 4:  return "e_op_ranges_insert_one";
        case 5:  return "bg";
        case 6:  return "ed";
        // Xt_template
        case 7:  return "vector";
        case 8:  return "array";
        case 9:  return "string";
        case 10: return "bitset";
        case 11: return "deque";
        case 12: return "list";
        case 13: return "flist";
        case 14: return "set";
        case 15: return "uset";
        case 16: return "map";
        case 17: return "umap";
        case 18: return "sptr";
        case 19: return "wptr";
        case 20: return "uptr";
        case 21: return "opt";
        case 22: return "path";
        case 23: return "atomic";
        case 24: return "variant";
        case 25: return "tuple";
        // Xt_BasicType
        case 26: return "u8";
        case 27: return "u16";
        case 28: return "u32";
        case 29: return "u64";
        case 30: return "i8";
        case 31: return "i16";
        case 32: return "i32";
        case 33: return "i64";
        case 34: return "f32";
        case 35: return "f64";
        case 36: return "ch";
        case 37: return "ch8";
        case 38: return "ch16";
        case 39: return "ch32";
        case 40: return "bl";
        case 41: return "ptr";
        case 42: return "voidPtr";
        case 43: return "cst";
        case 44: return "dur";
        case 45: return "timepoint";
        case 46: return "Base";
        // Xt_CustomType
        case 47: return "AllBasicTypes";
        case 48: return "TemplateContainer";
        case 49: return "PointerContainer";
        case 50: return "ComplexTemplateNesting";
        case 51: return "ComprehensiveContainer";
        case 52: return "Child";
        case 53: return "SelfReferential";
        case 54: return "TemplateAndPointer";
        case 55: return "InheritanceAndSelfReference";
        case 56: return "MegaComplexClass";
        case 57: return "SuperComplexContainer";
        case 58: return "Test";
        case 59: return "MQTT";
        case 60: return "PointerDemo";
        case 61: return "ContainerDemo";
        case 62: return "NetworkSystem";
        case 63: return "Device";
        case 64: return "NetworkDevice";
        case 65: return "Sensor";
        case 66: return "TemperatureSensor";
        case 67: return "SmartHomeSystem";
        case 68: return "MultiLevelContainer";
        case 69: return "SptrTest";
        case 70: return "MousePosition";
        default: return "?";
    }
}

// 将 typeDesc 数组转为可读字符串
std::string desc_to_string(std::span<const sp_meta::SpToken> desc) {
    if (desc.empty()) return "[]";
    std::string s = "[";
    for (size_t i = 0; i < desc.size(); ++i) {
        if (i > 0) s += ", ";
        s += e_type_name(desc[i]);
        s += "(" + std::to_string(desc[i]) + ")";
    }
    s += "]";
    return s;
}

int main() {
    std::ifstream in("temp/stream-punk-meta.bin", std::ios::binary);
    if (!in.is_open()) {
        std::cerr << "错误: 无法打开 temp/stream-punk-meta.bin" << std::endl;
        return 1;
    }

    sp_meta::MetaFile meta = sp_meta::readMetaFile(in);

    std::cout << "=== 元数据文件结构 ===" << std::endl;
    std::cout << "格式: 小端序字节流" << std::endl;
    std::cout << std::endl;

    std::cout << "┌─ 文件头" << std::endl;
    std::cout << "│  magic:    0x" << std::hex << sp_meta::META_MAGIC << std::dec
              << " (\"SPMD\")" << std::endl;
    std::cout << "│  version:  " << sp_meta::META_VERSION << std::endl;
    std::cout << "│  typeCount: " << meta.types.size() << std::endl;
    std::cout << "│" << std::endl;

    for (size_t ti = 0; ti < meta.types.size(); ++ti) {
        auto& t = meta.types[ti];
        std::cout << "├─ Type[" << ti << "]" << std::endl;
        std::cout << "│  typeID:      " << t.typeID
                  << " (" << e_type_name(t.typeID) << ")" << std::endl;
        std::cout << "│  className:   \"" << t.className << "\"" << std::endl;
        std::cout << "│  baseName:    \"" << t.baseName << "\"" << std::endl;
        std::cout << "│  memberCount: " << t.members.size() << std::endl;
        for (size_t mi = 0; mi < t.members.size(); ++mi) {
            auto& m = t.members[mi];
            std::cout << "│  ├─ member[" << mi << "]" << std::endl;
            std::cout << "│  │  name:     \"" << m.name << "\"" << std::endl;
            std::cout << "│  │  typeDesc: " << desc_to_string(m.typeDesc) << std::endl;
            std::cout << "│  │  descLen:  " << m.typeDesc.size() << std::endl;
        }
        if (ti < meta.types.size() - 1) std::cout << "│" << std::endl;
    }
    std::cout << "└─ 文件尾" << std::endl;

    std::cout << std::endl;
    std::cout << "=== 二进制布局摘要 ===" << std::endl;
    std::cout << R"(
  [4B magic] [4B version] [4B typeCount]
  对每个 Type:
    [4B typeID] [2B nameLen] [nameLen B className]
    [2B baseNameLen] [baseNameLen B baseName]
    [2B memberCount]
    对每个 Member:
      [2B memberNameLen] [memberNameLen B memberName]
      [2B descLen] [descLen*4B typeDesc[]]
)" << std::endl;

    return 0;
}