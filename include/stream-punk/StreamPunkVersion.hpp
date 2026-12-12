// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT

#pragma once
// ============================================================
// StreamPunkVersion.hpp — 数据版本演进（X 宏版 / 第一阶段）
//
// 架构对应《数据版本演进设计.md》：
//   - 数据头            : packRecord / unpackRecord（[magic][formatVer][typeID][structVer]）
//   - SpValue 动态值节点 : 通用动态值树，双向翻译都在这一层完成
//   - 版本元数据        : captureTypeMeta<T>() / TypeVersionMeta / VersionSchemaRegistry
//   - 双向翻译器        : spValueFromBytes / bytesFromSpValue / migrate（§9 方向规则 + §10 值换算）
//
// 第一步实施范围（X 宏版）：
//   支持的成员类型：标量(Bool/整数/浮点/字符)、std::string/u8string/path、
//                  vector/deque/list/forward_list/set/unordered_set/array、
//                  map/unordered_map、optional、atomic、枚举、以及直接自定义对象字段。
//   暂不支持（将抛 SpVersionError）：指针、variant、tuple、bitset、chrono duration/timepoint
//                   、以及“容器内嵌自定义对象”。
//
// 用法示例：
//   using namespace sp_version;
//   auto srcMeta = captureTypeMeta<OldShape>();
//   auto dstMeta = captureTypeMeta<NewShape>();
//   VersionConfig cfg;
//   cfg.fieldRenames["score"] = "rank";   // 旧成员名 → 新成员名（三类必记录之一）
//   // 迁移单条记录（body 为旧版本 serial 布局的字节）
//   SpValue v = spValueFromBytes(oldBody, srcMeta, reg);
//   auto r  = migrate(v, srcMeta, dstMeta, cfg, reg);
//   auto newBody = bytesFromSpValue(r.value, dstMeta, reg);
//   // data header pack
//   auto record = packRecord(typeID, structVer, newBody);
//   // 读端
//   auto hdr = unpackRecord(record);      // hdr.body 为新版本布局字节
// ============================================================

#include <span>
#include <string>
#include <string_view>
#include <vector>
#include <array>
#include <map>
#include <unordered_map>
#include <set>
#include <optional>
#include <variant>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <stdexcept>
#include <functional>
#include <utility>
#include "stream-punk/StreamPunk.hpp"

// ============== 带结构指纹的 Framed 记录（兼容旧格式） ==============
// 旧数据仍然可以直接用 O/I 读写；需要自检时使用 writeFramed/readFramed。
// 布局（小端）：[magic u32][format u16][typeID u32][fingerprint u64][body]
namespace sp {

inline constexpr u32 kFramedRecordMagic  = 0x52465053u;   // "SPFR"
inline constexpr u16 kFramedRecordFormat = 1;

template<typename T>
inline void writeFramed(O& o, T const& v) {
    o << kFramedRecordMagic << kFramedRecordFormat
      << static_cast<Sz>(TypeID_t<T>::id) << structureFingerprint<T>();
    o << v;
}

template<typename T>
inline void readFramed(I& i, T& v) {
    u32 magic = 0;
    u16 format = 0;
    Sz  typeID = 0;
    u64 fingerprint = 0;
    i >> magic >> format >> typeID >> fingerprint;

    if (magic != kFramedRecordMagic) {
        throw SpDataError("readFramed: bad magic, not a framed StreamPunk record");
    }
    if (format != kFramedRecordFormat) {
        throw SpDataError("readFramed: unsupported framed record format");
    }
    if (typeID != static_cast<Sz>(TypeID_t<T>::id)) {
        throw SpDataError("readFramed: type id mismatch (data was written by another type)");
    }
    if (fingerprint != structureFingerprint<T>()) {
        throw SpDataError("readFramed: schema fingerprint mismatch (type layout changed)");
    }
    i >> v;
}

} // namespace sp

namespace sp_version {

using sp::Base;
using sp::O;
using sp::I;
using sp::SpWriter;
using sp::SpReader;
using sp::SpToken;
using sp::Sz;
using sp::StreamPunkVer;
// E_type 是命名空间（见 StreamPunk.hpp line 256），用命名空间别名访问其枚举值
namespace E_type = sp::E_type;

// ============== 错误类型 ==============

struct SpVersionError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// ============== 数据头（版本协议） ==============

constexpr uint32_t VERSION_MAGIC   = 0x53505631;   // "SPV1"
constexpr uint32_t VERSION_V0_LEGACY = 0;          // 无版本头的旧数据视为 structVer = 0

struct RecordHeader {
    uint32_t magic    = 0;
    uint32_t formatVer = 0;
    uint32_t typeID    = 0;
    uint32_t structVer = 0;
};

// 打包数据头 + body，返回完整记录字节流
template<typename BodyRange>
std::vector<uint8_t> packRecord(uint32_t typeID, uint32_t structVer, BodyRange const& body) {
    std::vector<uint8_t> out;
    auto push32 = [&](uint32_t v) {
        std::array<uint8_t, 4> b;
        std::memcpy(b.data(), &v, 4);
        out.insert(out.end(), b.begin(), b.end());
    };
    push32(VERSION_MAGIC);
    push32(StreamPunkVer);
    push32(typeID);
    push32(structVer);
    out.insert(out.end(), body.begin(), body.end());
    return out;
}

// 解析记录：返回头部信息 + body 区间
struct RecordView {
    RecordHeader header;
    std::span<const uint8_t> body;
};

inline RecordView unpackRecord(std::span<const uint8_t> data) {
    if (data.size() < 16) {
        throw SpVersionError("unpackRecord: record shorter than header (16 bytes)");
    }
    auto rd32 = [&](size_t off) {
        uint32_t v;
        std::memcpy(&v, data.data() + off, 4);
        return v;
    };
    RecordView rv;
    rv.header.magic      = rd32(0);
    rv.header.formatVer  = rd32(4);
    rv.header.typeID     = rd32(8);
    rv.header.structVer  = rd32(12);
    rv.body = data.subspan(16);
    if (rv.header.magic != VERSION_MAGIC) {
        throw SpVersionError("unpackRecord: bad magic, not a StreamPunk versioned record");
    }
    return rv;
}

inline RecordView unpackRecord(std::vector<uint8_t> const& data) {
    return unpackRecord(std::span<const uint8_t>(data));
}

// ============== SpValue 动态值节点 ==============

struct SpValue;
using SpValueSeq = std::vector<SpValue>;
using SpValueObj = std::map<std::string, SpValue>;

// 归一化的动态值：整数统一入 i64/u64，字符统一入 int，可选缺省为 monostate
struct SpValue {
    std::variant<
        std::monostate, bool, int64_t, uint64_t, float, double, int,
        std::string, SpValueSeq, SpValueObj
    > data = std::monostate{};

    SpValue() = default;
    template<typename T, std::enable_if_t<!std::is_same_v<std::decay_t<T>, SpValue>, int> = 0>
    explicit SpValue(T&& v) : data(std::forward<T>(v)) {}

    bool isNull()      const { return std::holds_alternative<std::monostate>(data); }
    bool isBool()      const { return std::holds_alternative<bool>(data); }
    bool isInt()       const { return std::holds_alternative<int64_t>(data) || std::holds_alternative<uint64_t>(data) || std::holds_alternative<int>(data) || std::holds_alternative<bool>(data); }
    bool isFloat()     const { return std::holds_alternative<float>(data) || std::holds_alternative<double>(data); }
    bool isString()    const { return std::holds_alternative<std::string>(data); }
    bool isSeq()       const { return std::holds_alternative<SpValueSeq>(data); }
    bool isObj()       const { return std::holds_alternative<SpValueObj>(data); }

    const SpValueSeq* seq() const { return std::get_if<SpValueSeq>(&data); }
    SpValueSeq*       seq()       { return std::get_if<SpValueSeq>(&data); }
    const SpValueObj* obj() const { return std::get_if<SpValueObj>(&data); }
    SpValueObj*       obj()       { return std::get_if<SpValueObj>(&data); }

    // 数值化：任意数值/字符/bool → (i64 或 f64 有效)
    bool toI64(int64_t& out) const {
        if (auto* p = std::get_if<int64_t>(&data)) { out = *p; return true; }
        if (auto* p = std::get_if<uint64_t>(&data)) { out = static_cast<int64_t>(*p); return true; }
        if (auto* p = std::get_if<int>(&data))      { out = *p; return true; }
        if (auto* p = std::get_if<bool>(&data))     { out = *p ? 1 : 0; return true; }
        if (auto* p = std::get_if<double>(&data))   { out = static_cast<int64_t>(*p); return true; }
        if (auto* p = std::get_if<float>(&data))    { out = static_cast<int64_t>(*p); return true; }
        return false;
    }
    bool toF64(double& out) const {
        if (auto* p = std::get_if<int64_t>(&data))   { out = static_cast<double>(*p); return true; }
        if (auto* p = std::get_if<uint64_t>(&data))  { out = static_cast<double>(*p); return true; }
        if (auto* p = std::get_if<int>(&data))       { out = *p; return true; }
        if (auto* p = std::get_if<bool>(&data))      { out = *p ? 1.0 : 0.0; return true; }
        if (auto* p = std::get_if<double>(&data))    { out = *p; return true; }
        if (auto* p = std::get_if<float>(&data))     { out = *p; return true; }
        return false;
    }
};

inline SpValue makeIntValue(int64_t v) { return SpValue(v); }
inline SpValue makeUIntValue(uint64_t v) { return SpValue(v); }
inline SpValue makeFloatValue(double v) { return SpValue(v); }

// ============== 版本元数据 ==============

struct VersionFieldMeta {
    std::string name;
    std::vector<SpToken> desc;      // 该字段的类型描述（自定义对象字段为 [typeID]）
    Sz customTypeID = 0;            // 自定义对象字段的目标类型 ID，否则为 0
};

struct TypeVersionMeta {
    uint32_t typeID = 0;
    std::string className;
    std::string baseName;
    uint32_t structVer = 0;
    std::vector<VersionFieldMeta> fields;
};

// ============== 正式化发布模型（第二阶段） ==============

// 字段变更记录（自动 diff + 手动改名合并后的结果，随元数据归档）
struct FieldChange {
    enum class Kind : uint8_t { Added, Removed, Renamed, TypeChanged };
    Kind kind = Kind::Added;
    std::string name;              // 新名（Added/Renamed/TypeChanged）
    std::string oldName;           // 旧名（Removed/Renamed）
    std::vector<SpToken> oldDesc;  // 变更前的类型描述
    std::vector<SpToken> newDesc;  // 变更后的类型描述
};

// 变更清单：只有改名需要声明（增/删/类型变化由自动 diff 得出）
struct ChangeList {
    std::map<std::string, std::string> renames;   // 旧成员名 → 新成员名
};

// 校验策略：Report 静默 / Warning 提示放行 / Error 阻止
enum class VerificationPolicy : uint8_t { Report, Warning, Error };
enum class ChangeSafety : uint8_t { Safe, Breaking };

// 已发布版本：元数据 + 结构指纹 + 血缘 + 变更清单
struct TypeVersion {
    TypeVersionMeta meta;
    uint64_t fingerprint = 0;        // 结构指纹（字段名+类型描述，不含默认值）
    uint64_t prevFingerprint = 0;    // 父版本指纹（首版为 0）
    std::vector<FieldChange> changes; // 相对父版本的变更（自动 diff + 手动改名）
};

// 结构指纹：FNV-1a 64，仅含字段名 + 类型描述串（不含默认值/类名/版本号）
inline uint64_t computeFingerprint(TypeVersionMeta const& m) {
    uint64_t h = 1469598103934665603ull;
    auto mix = [&](std::string_view s) {
        for (char c : s) { h ^= static_cast<uint8_t>(c); h *= 1099511628211ull; }
    };
    for (auto const& f : m.fields) {
        mix(f.name);
        mix("(");
        for (SpToken t : f.desc) {
            char buf[16];
            int n = std::snprintf(buf, sizeof buf, "%u", static_cast<unsigned>(t));
            mix(std::string_view(buf, static_cast<size_t>(n)));
            mix(",");
        }
        mix(")");
    }
    return h;
}

// 版本元数据仓库：typeID → (structVer → TypeVersion)，带发布锁
class VersionSchemaRegistry {
public:
    // 发布（发布锁）：同名同版本重复发布且指纹不同 → 抛 SpVersionError
    TypeVersion const& publish(TypeVersion tv) {
        auto& verMap = versions_[tv.meta.typeID];
        auto it = verMap.find(tv.meta.structVer);
        if (it != verMap.end()) {
            if (it->second.fingerprint != tv.fingerprint) {
                throw SpVersionError("publish: typeID=" + std::to_string(tv.meta.typeID) +
                                     " structVer=" + std::to_string(tv.meta.structVer) +
                                     " 已发布且结构指纹不同（疑似误改已发布定义）");
            }
            return it->second;   // 幂等
        }
        auto [pos, ok] = verMap.emplace(tv.meta.structVer, std::move(tv));
        return pos->second;
    }

    // 查找版本：structVer=0 取该 typeID 的最新版本
    TypeVersion const* findVersion(Sz typeID, uint32_t structVer = 0) const {
        auto it = versions_.find(typeID);
        if (it == versions_.end()) return nullptr;
        if (structVer == 0) {
            auto rit = it->second.rbegin();
            return (rit == it->second.rend()) ? nullptr : &rit->second;
        }
        auto vit = it->second.find(structVer);
        return (vit == it->second.end()) ? nullptr : &vit->second;
    }

    TypeVersionMeta const* findMeta(Sz typeID, uint32_t structVer = 0) const {
        auto const* tv = findVersion(typeID, structVer);
        return tv ? &tv->meta : nullptr;
    }

    size_t size() const { return versions_.size(); }

private:
    std::unordered_map<Sz, std::map<uint32_t, TypeVersion>> versions_;
};

namespace detail {
    // 与 StreamPunk.hpp 一致的自定义类型区间起点
    constexpr size_t CustomBegin = static_cast<size_t>(E_type::Base) + 1;
    constexpr size_t CustomEnd   = static_cast<size_t>(E_type::e_customType);
    inline bool isCustomToken(SpToken t) {
        return t >= static_cast<SpToken>(CustomBegin) &&
               t <  static_cast<SpToken>(CustomEnd);
    }

    // 自定义对象字段的判据（T10：显式 typeId 通道）。
    // 遗留通道的 typeID 是 E_type 枚举值，落在 [Base+1, e_customType) 区间内；
    // 显式通道（TypeID_t 显式特化，如 1001/2000）恰好永远在区间外，只查区间会把这类
    // 字段当标量读写 → 数据错乱。判据改为「区间内，或版本注册表里确实发布了该 typeID」。
    // 用「有元数据」而不是另建一张 ID 集合：这 4 个调用点紧接着就要 reg.findMeta，元数据
    // 缺失时它们必定抛「not registered」——「有元数据」正是这些路径能走通的前提，拿它当
    // 判据不会放宽任何能走通的路径；遗留区间仍然短路在前，遗留类型行为不变。
    inline bool isCustomFieldToken(SpToken t, VersionSchemaRegistry const& reg) {
        return isCustomToken(t) || reg.findMeta(static_cast<Sz>(t)) != nullptr;
    }

    template<typename M>
    VersionFieldMeta makeFieldMeta(std::string const& name) {
        VersionFieldMeta f;
        f.name = name;
        if constexpr (std::is_base_of_v<Base, M>) {
            // 自定义对象字段：desc 只记录其类型 ID，结构从注册表解析
            f.customTypeID = static_cast<Sz>(sp::TypeID_t<M>::id);
            f.desc = { static_cast<SpToken>(f.customTypeID) };
        } else {
            auto const& arr = sp::TypeDesc<M>::v;
            f.desc.assign(arr.begin(), arr.end());
        }
        return f;
    }

    template<typename Tuple, size_t... Is>
    std::vector<VersionFieldMeta> makeFieldsImpl(
        std::span<const char* const> names, std::index_sequence<Is...>) {
        std::vector<VersionFieldMeta> out;
        (out.push_back(makeFieldMeta<std::tuple_element_t<Is, Tuple>>(names[Is])), ...);
        return out;
    }
} // namespace detail

// 编译期捕获类型结构元数据（X 宏版）
template<typename T>
TypeVersionMeta captureTypeMeta(uint32_t structVer = 0) {
    TypeVersionMeta m;
    m.className = T::_className;
    m.baseName  = T::_baseName;
    m.typeID    = static_cast<uint32_t>(sp::TypeID_t<T>::id);
    m.structVer = structVer;

    constexpr size_t N = std::tuple_size_v<typename T::M::TypeList> - 1;
    auto names = T::_membersName;   // const char* const[]
    m.fields = detail::makeFieldsImpl<typename T::M::TypeList>(
        std::span<const char* const>(names, N), std::make_index_sequence<N>{});
    return m;
}

template<typename T>
void addType(VersionSchemaRegistry& reg) {
    TypeVersion tv;
    tv.meta = captureTypeMeta<T>();
    tv.fingerprint = computeFingerprint(tv.meta);
    reg.publish(std::move(tv));
}

// ============== 自动 diff / 变更分类 / 父版本核对 ==============

inline VersionFieldMeta const* findFieldMeta(TypeVersionMeta const& m, std::string const& name) {
    for (auto const& f : m.fields) if (f.name == name) return &f;
    return nullptr;
}

// 自动 diff：父版本 → 当前版本。改名由 renames（旧名→新名）识别，其余自动推导
inline std::vector<FieldChange> diffMeta(TypeVersionMeta const& prev, TypeVersionMeta const& cur,
                                         std::map<std::string, std::string> const& renames) {
    std::vector<FieldChange> out;
    std::map<std::string, std::string> rev;   // 新名 → 旧名
    for (auto const& kv : renames) rev[kv.second] = kv.first;

    for (auto const& cf : cur.fields) {
        auto rit = rev.find(cf.name);
        if (rit != rev.end()) {
            auto const* pf = findFieldMeta(prev, rit->second);
            if (pf) {
                out.push_back(FieldChange{ FieldChange::Kind::Renamed, cf.name, rit->second, pf->desc, cf.desc });
                continue;
            }
        }
        auto const* pf = findFieldMeta(prev, cf.name);
        if (pf) {
            if (pf->desc != cf.desc) {
                out.push_back(FieldChange{ FieldChange::Kind::TypeChanged, cf.name, "", pf->desc, cf.desc });
            }
        } else {
            out.push_back(FieldChange{ FieldChange::Kind::Added, cf.name, "", {}, cf.desc });
        }
    }
    for (auto const& pf : prev.fields) {
        bool renamed = renames.count(pf.name) && findFieldMeta(cur, renames.at(pf.name));
        bool still   = findFieldMeta(cur, pf.name);
        if (!renamed && !still) {
            out.push_back(FieldChange{ FieldChange::Kind::Removed, pf.name, "", pf.desc, {} });
        }
    }
    return out;
}

inline std::string describeChange(FieldChange const& c) {
    switch (c.kind) {
        case FieldChange::Kind::Added:      return "新增字段 '" + c.name + "'";
        case FieldChange::Kind::Removed:    return "删除字段 '" + c.name + "'";
        case FieldChange::Kind::Renamed:    return "字段改名 '" + c.oldName + "' → '" + c.name + "'";
        case FieldChange::Kind::TypeChanged:return "字段类型变化 '" + c.name + "'";
    }
    return "";
}

// 数值类型位宽（用于判断加宽/收窄）
inline int scalarWidth(SpToken t) {
    switch (t) {
        case E_type::i8: case E_type::u8: case E_type::ch8: case E_type::ch: return 8;
        case E_type::i16: case E_type::u16: case E_type::ch16: return 16;
        case E_type::i32: case E_type::u32: case E_type::f32: case E_type::ch32: return 32;
        case E_type::i64: case E_type::u64: case E_type::f64: return 64;
        default: return 0;
    }
}

// 变更是否安全方向：加字段/类型加宽 = 安全；删字段/类型收窄 = 破坏
inline ChangeSafety classifyChange(FieldChange const& c) {
    switch (c.kind) {
        case FieldChange::Kind::Added:   return ChangeSafety::Safe;
        case FieldChange::Kind::Removed: return ChangeSafety::Breaking;
        case FieldChange::Kind::Renamed: return ChangeSafety::Safe;   // 已声明改名
        case FieldChange::Kind::TypeChanged: {
            if (c.oldDesc.empty() || c.newDesc.empty()) return ChangeSafety::Breaking;
            int ow = scalarWidth(c.oldDesc[0]), nw = scalarWidth(c.newDesc[0]);
            if (ow == 0 || nw == 0) return ChangeSafety::Breaking;
            return nw >= ow ? ChangeSafety::Safe : ChangeSafety::Breaking;
        }
    }
    return ChangeSafety::Safe;
}

// 父版本核对：归档父版本 vs 当前代码里父类型定义（现算）
inline void verifyParent(TypeVersionMeta const& archived, TypeVersionMeta const& current,
                         VerificationPolicy policy) {
    if (computeFingerprint(archived) == computeFingerprint(current)) return;
    auto changes = diffMeta(archived, current, {});
    bool breaking = false;
    std::string detail;
    for (auto const& c : changes) {
        if (classifyChange(c) == ChangeSafety::Breaking) breaking = true;
        detail += "    - " + describeChange(c) + "\n";
    }
    std::string msg = "父版本定义与已发布归档不一致（可能误改了旧版定义）:\n" + detail;
    if (breaking) {
        if (policy == VerificationPolicy::Error) throw SpVersionError(msg);
        std::fprintf(stderr, "[StreamPunkVersion] WARNING: %s\n", msg.c_str());
    } else {
        if (policy == VerificationPolicy::Warning) {
            std::fprintf(stderr, "[StreamPunkVersion] NOTE: %s\n", msg.c_str());
        }
    }
}

// 正式发布入口：生成新版本元数据并写入归档。
//   PrevT 为父类型（用于现算核对父定义是否被改）；父类型已删时用 void。
//   prev 必须指向归档中已发布的父版本（血缘校验）。
template<typename T, typename PrevT = void>
TypeVersion const& publishTypeMeta(VersionSchemaRegistry& reg, uint32_t structVer,
                                   TypeVersion const* prev = nullptr,
                                   ChangeList const& changes = {},
                                   VerificationPolicy policy = VerificationPolicy::Warning) {
    TypeVersion tv;
    tv.meta = captureTypeMeta<T>(structVer);
    tv.fingerprint = computeFingerprint(tv.meta);

    if (prev) {
        auto const* archived = reg.findVersion(prev->meta.typeID, prev->meta.structVer);
        if (!archived || archived->fingerprint != prev->fingerprint) {
            throw SpVersionError("publishTypeMeta: 父版本未归档或与归档不一致（必须使用已发布的父版本）");
        }
        tv.prevFingerprint = prev->fingerprint;
        if constexpr (!std::is_void_v<PrevT>) {
            auto curPrev = captureTypeMeta<PrevT>(structVer - 1);
            verifyParent(prev->meta, curPrev, policy);
        }
        tv.changes = diffMeta(prev->meta, tv.meta, changes.renames);
    }

    return reg.publish(std::move(tv));
}

// ============== 字节读取器 / 写入器（sp:: 序列化格式） ==============

// 底层后端：内存 buffer
struct MemReader final : SpReader {
    const uint8_t* p = nullptr;
    size_t n = 0;
    size_t pos = 0;
    MemReader(std::span<const uint8_t> s) : p(s.data()), n(s.size()) {}
    void read(void* dst, size_t size) override {
        if (size > n - pos) throw SpVersionError("version body ended unexpectedly (EOF)");
        std::memcpy(dst, p + pos, size);
        pos += size;
    }
};
struct MemWriter final : SpWriter {
    std::vector<uint8_t>& out;
    explicit MemWriter(std::vector<uint8_t>& o) : out(o) {}
    void write(const void* src, size_t size) override {
        auto* p = static_cast<const uint8_t*>(src);
        out.insert(out.end(), p, p + size);
    }
};

inline SpToken tokenOf(std::vector<SpToken> const& d, size_t pos) {
    if (pos >= d.size()) {
        throw SpVersionError("version: malformed type descriptor (token out of range)");
    }
    return d[pos];
}

// 返回类型描述符从 pos 开始所占据的 token 数量（前缀编码，可解析嵌套）
inline size_t descSpan(std::vector<SpToken> const& d, size_t pos) {
    if (pos >= d.size()) return 0;
    SpToken t = d[pos];
    switch (t) {
        // 标量（含字符、bool、path、voidPtr）
        case E_type::u8: case E_type::i8: case E_type::ch: case E_type::ch8:
        case E_type::bl:
        case E_type::u16: case E_type::i16: case E_type::ch16:
        case E_type::u32: case E_type::i32: case E_type::f32: case E_type::ch32:
        case E_type::u64: case E_type::i64: case E_type::f64:
        case E_type::path:
        case E_type::voidPtr:
            return 1;
        case E_type::string:
            return 2; // [string, char]
        case E_type::bitset:
            return 2; // [bitset, N]
        case E_type::array: // [array, N, elem]
            return 2 + descSpan(d, pos + 2);
        case E_type::vector: case E_type::deque: case E_type::list: case E_type::flist:
        case E_type::set: case E_type::uset:
        case E_type::atomic: case E_type::opt:
        case E_type::ptr: case E_type::sptr: case E_type::wptr: case E_type::uptr:
        case E_type::cst:
            return 1 + descSpan(d, pos + 1);
        case E_type::map: case E_type::umap: {
            size_t ks = descSpan(d, pos + 1);
            return 1 + ks + descSpan(d, pos + 1 + ks);
        }
        case E_type::tuple: case E_type::variant: {
            size_t total = 1;
            size_t p = pos + 1;
            while (p < d.size() && d[p] != static_cast<SpToken>(E_type::ed)) {
                total += descSpan(d, p);
                p = total;
            }
            if (p < d.size()) total += 1; // 结尾 ed
            return total;
        }
        case E_type::dur:
            return 1 + descSpan(d, pos + 1) + 2; // [dur, Rep, num, den]
        case E_type::timepoint:
            return 1 + descSpan(d, pos + 1);
        default:
            if (detail::isCustomToken(t)) return 1; // [typeID]
            return 1;
    }
}

// ============== 数组/序列/映射的辅助解析 ==============

namespace detail {
    // 序列容器：单元素类型描述的区间
    inline bool isSequenceKind(SpToken t) {
        return t == E_type::vector || t == E_type::deque || t == E_type::list ||
               t == E_type::flist || t == E_type::set || t == E_type::uset;
    }
    inline bool isMapKind(SpToken t) {
        return t == E_type::map || t == E_type::umap;
    }

    inline bool isStringLikeToken(SpToken t) {
        return t == E_type::string || t == E_type::path;
    }
}

// ============== SpValue 的默认值（§9：目标端新增字段填默认值） ==============

namespace detail {
    inline bool isScalarToken(SpToken t) {
        switch (t) {
            case E_type::u8: case E_type::u16: case E_type::u32: case E_type::u64:
            case E_type::i8: case E_type::i16: case E_type::i32: case E_type::i64:
            case E_type::f32: case E_type::f64:
            case E_type::ch: case E_type::ch8: case E_type::ch16: case E_type::ch32:
            case E_type::bl:
                return true;
            default:
                return false;
        }
    }
}

// 依据目标字段描述构造默认 SpValue
inline SpValue defaultValue(std::vector<SpToken> const& d, VersionSchemaRegistry const& reg) {
    if (d.empty()) return SpValue();
    SpToken t = d[0];
    using detail::isScalarToken;
    if (isScalarToken(t)) {
        if (t == E_type::bl) return SpValue(false);
        return (t == E_type::f32 || t == E_type::f64)
                 ? SpValue(0.0)
                 : SpValue(int64_t(0));
    }
    if (t == E_type::string || t == E_type::path) return SpValue(std::string());
    if (t == E_type::opt) return SpValue();              // 可选缺省 → monostate（无值）
    if (t == E_type::atomic) {
        // 递归内层
        std::vector<SpToken> inner(d.begin() + 1, d.end());
        return defaultValue(inner, reg);
    }
    if (detail::isSequenceKind(t) || detail::isMapKind(t) || t == E_type::array) {
        return SpValue(SpValueSeq{});
    }
    if (detail::isCustomFieldToken(t, reg)) {
        auto const* m = reg.findMeta(static_cast<Sz>(t));
        if (!m) {
            throw SpVersionError("defaultValue: custom type " + std::to_string(t) + " not registered");
        }
        // 生成一个所有字段均为缺省值的对象
        SpValueObj obj;
        for (auto const& f : m->fields) {
            obj[f.name] = defaultValue(f.desc, reg);
        }
        return SpValue(std::move(obj));
    }
    throw SpVersionError("defaultValue: unsupported type descriptor token " + std::to_string(t));
}

// ============== 标量读写 ==============

namespace detail {
    inline void makeScalarValue(SpToken t, SpValue& out, int64_t iv, double fv) {
        switch (t) {
            case E_type::f32: out.data = static_cast<float>(fv); return;
            case E_type::f64: out.data = fv; return;
            case E_type::bl:  out.data = fv != 0.0 ? true : (iv != 0); return;
            case E_type::u8:  case E_type::u16: case E_type::u32: case E_type::u64:
                out.data = static_cast<uint64_t>(iv); return;
            default:
                out.data = static_cast<int64_t>(iv); return;
        }
    }

    // 从字节流读一个标量
    inline SpValue readScalar(I& i, SpToken t) {
        using sp::u8;  using sp::u16; using sp::u32; using sp::u64;
        using sp::i8;  using sp::i16; using sp::i32; using sp::i64;
        using sp::f32; using sp::f64; using sp::ch;  using sp::ch8;
        using sp::ch16; using sp::ch32; using sp::bl;
        switch (t) {
            case E_type::u8:  { u8  v; i >> v; return SpValue(int64_t(v)); }
            case E_type::u16: { u16 v; i >> v; return SpValue(int64_t(v)); }
            case E_type::u32: { u32 v; i >> v; return SpValue(int64_t(v)); }
            case E_type::u64: { u64 v; i >> v; return SpValue(v); }
            case E_type::i8:  { i8  v; i >> v; return SpValue(int64_t(v)); }
            case E_type::i16: { i16 v; i >> v; return SpValue(int64_t(v)); }
            case E_type::i32: { i32 v; i >> v; return SpValue(int64_t(v)); }
            case E_type::i64: { i64 v; i >> v; return SpValue(int64_t(v)); }
            case E_type::f32: { f32 v; i >> v; return SpValue(v); }
            case E_type::f64: { f64 v; i >> v; return SpValue(v); }
            case E_type::ch:  { ch  v; i >> v; return SpValue(int(v)); }
            case E_type::ch8: { ch8 v; i >> v; return SpValue(int(v)); }
            case E_type::ch16:{ ch16 v; i >> v; return SpValue(int(v)); }
            case E_type::ch32:{ ch32 v; i >> v; return SpValue(int(v)); }
            case E_type::bl:  { bl  v; i >> v; return SpValue(bool(v)); }
            default:
                throw SpVersionError("readScalar: unsupported scalar token " + std::to_string(t));
        }
    }

    // 写出一个标量
    inline void writeScalar(O& o, SpToken t, SpValue const& v) {
        double fv = 0.0; int64_t iv = 0;
        bool hasF = v.toF64(fv);
        (void)hasF; v.toI64(iv);
        using sp::u8;  using sp::u16; using sp::u32; using sp::u64;
        using sp::i8;  using sp::i16; using sp::i32; using sp::i64;
        using sp::f32; using sp::f64; using sp::ch;  using sp::ch8;
        using sp::ch16; using sp::ch32; using sp::bl;
        switch (t) {
            case E_type::u8:  { u8  v = static_cast<u8>(iv);  o << v; return; }
            case E_type::u16: { u16 v = static_cast<u16>(iv); o << v; return; }
            case E_type::u32: { u32 v = static_cast<u32>(iv); o << v; return; }
            case E_type::u64: { u64 v = static_cast<u64>(iv); o << v; return; }
            case E_type::i8:  { i8  v = static_cast<i8>(iv);  o << v; return; }
            case E_type::i16: { i16 v = static_cast<i16>(iv); o << v; return; }
            case E_type::i32: { i32 v = static_cast<i32>(iv); o << v; return; }
            case E_type::i64: { i64 v = static_cast<i64>(iv); o << v; return; }
            case E_type::f32: { f32 v = static_cast<f32>(fv); o << v; return; }
            case E_type::f64: { f64 v = static_cast<f64>(fv); o << v; return; }
            case E_type::ch:  { ch  v = static_cast<ch>(iv);  o << v; return; }
            case E_type::ch8: { ch8 v = static_cast<ch8>(iv); o << v; return; }
            case E_type::ch16:{ ch16 v = static_cast<ch16>(iv); o << v; return; }
            case E_type::ch32:{ ch32 v = static_cast<ch32>(iv); o << v; return; }
            case E_type::bl:  { bl  v = static_cast<bl>(fv != 0.0); o << v; return; }
            default:
                throw SpVersionError("writeScalar: unsupported scalar token " + std::to_string(t));
        }
    }

    // 字符串 / path：格式为 [u32 len][len 字节]
    inline SpValue readStringLike(I& i, SpToken charTok) {
        Sz len; i >> len;
        std::string s(len, '\0');
        if (len) i.r->read(s.data(), len);
        return SpValue(std::move(s));
    }
    inline void writeStringLike(O& o, SpToken charTok, SpValue const& v) {
        (void)charTok;
        std::string const* s = std::get_if<std::string>(&v.data);
        if (!s) throw SpVersionError("writeStringLike: value is not a string");
        o << static_cast<Sz>(s->size());
        if (!s->empty()) o.w->write(s->data(), s->size());
    }
} // namespace detail

// ============== 递归读写：SpValue ⇄ 字节 ==============

namespace detail {
    SpValue readValue(I& i, std::vector<SpToken> const& d, size_t pos,
                      VersionSchemaRegistry const& reg);
    void    writeValue(O& o, SpValue const& v, std::vector<SpToken> const& d, size_t pos,
                      VersionSchemaRegistry const& reg);

    inline SpValue readValue(I& i, std::vector<SpToken> const& d, size_t pos,
                             VersionSchemaRegistry const& reg) {
        if (pos >= d.size()) throw SpVersionError("readValue: descriptor empty");
        SpToken t = d[pos];
        if (isScalarToken(t)) return readScalar(i, t);

        if (isStringLikeToken(t)) {
            // [string, char] 或 [path]
            SpToken inner = (t == E_type::string) ? d[pos + 1] : E_type::ch8;
            if (inner != E_type::u8 && inner != E_type::ch8 && inner != E_type::ch) {
                throw SpVersionError("readValue: wide-string members not supported in version migration");
            }
            return readStringLike(i, inner);
        }
        if (t == E_type::opt) {
            bool has; i >> has;
            if (!has) return SpValue();
            return readValue(i, d, pos + 1, reg);
        }
        if (t == E_type::atomic) {
            return readValue(i, d, pos + 1, reg);
        }
        if (isSequenceKind(t)) {
            Sz n; i >> n;
            std::vector<SpToken> elem(d.begin() + 1, d.end());
            SpValueSeq seq; seq.reserve(n);
            for (Sz k = 0; k < n; ++k) seq.push_back(readValue(i, elem, 0, reg));
            return SpValue(std::move(seq));
        }
        if (t == E_type::array) {
            Sz n; i >> n; // array 也有长度前缀
            std::vector<SpToken> elem = { d[pos + 2] };
            SpValueSeq seq; seq.reserve(n);
            for (Sz k = 0; k < n; ++k) seq.push_back(readValue(i, elem, 0, reg));
            return SpValue(std::move(seq));
        }
        if (isMapKind(t)) {
            Sz n; i >> n;
            size_t head = pos + 1;
            size_t ks = descSpan(d, head);
            std::vector<SpToken> keyD(d.begin() + head, d.begin() + head + ks);
            std::vector<SpToken> valD(d.begin() + head + ks, d.end());
            SpValueSeq seq; seq.reserve(n);
            for (Sz k = 0; k < n; ++k) {
                SpValue key = readValue(i, keyD, 0, reg);
                SpValue val = readValue(i, valD, 0, reg);
                seq.push_back(SpValue(SpValueSeq{ key, val }));
            }
            return SpValue(std::move(seq));
        }
        if (isCustomFieldToken(t, reg)) {
            auto const* m = reg.findMeta(static_cast<Sz>(t));
            if (!m) {
                throw SpVersionError("readValue: custom type " + std::to_string(t) + " not registered");
            }
            SpValueObj obj;
            for (auto const& f : m->fields) {
                obj[f.name] = readValue(i, f.desc, 0, reg);
            }
            return SpValue(std::move(obj));
        }
        throw SpVersionError("readValue: unsupported type descriptor token " + std::to_string(t));
    }

    inline void writeValue(O& o, SpValue const& v, std::vector<SpToken> const& d, size_t pos,
                           VersionSchemaRegistry const& reg) {
        if (pos >= d.size()) throw SpVersionError("writeValue: descriptor empty");
        SpToken t = d[pos];
        if (isScalarToken(t)) { writeScalar(o, t, v); return; }

        if (isStringLikeToken(t)) {
            SpToken inner = (t == E_type::string) ? d[pos + 1] : E_type::ch8;
            if (inner != E_type::u8 && inner != E_type::ch8 && inner != E_type::ch) {
                throw SpVersionError("writeValue: wide-string members not supported in version migration");
            }
            writeStringLike(o, inner, v);
            return;
        }
        if (t == E_type::opt) {
            bool has = !v.isNull();
            o << has;
            if (has) writeValue(o, v, d, pos + 1, reg);
            return;
        }
        if (t == E_type::atomic) { writeValue(o, v, d, pos + 1, reg); return; }
        if (isSequenceKind(t)) {
            auto* seq = v.seq();
            if (!seq) throw SpVersionError("writeValue: expected sequence");
            o << static_cast<Sz>(seq->size());
            std::vector<SpToken> elem(d.begin() + 1, d.end());
            for (auto const& e : *seq) writeValue(o, e, elem, 0, reg);
            return;
        }
        if (t == E_type::array) {
            auto* seq = v.seq();
            if (!seq) throw SpVersionError("writeValue: expected array sequence");
            o << static_cast<Sz>(seq->size()); // array 也有长度前缀
            std::vector<SpToken> elem = { d[pos + 2] };
            for (auto const& e : *seq) writeValue(o, e, elem, 0, reg);
            return;
        }
        if (isMapKind(t)) {
            auto* seq = v.seq();
            if (!seq) throw SpVersionError("writeValue: expected map sequence of pairs");
            o << static_cast<Sz>(seq->size());
            size_t head = pos + 1;
            size_t ks = descSpan(d, head);
            std::vector<SpToken> keyD(d.begin() + head, d.begin() + head + ks);
            std::vector<SpToken> valD(d.begin() + head + ks, d.end());
            for (auto const& p : *seq) {
                auto const* pair = p.seq();
                if (!pair || pair->size() != 2) throw SpVersionError("writeValue: map pair malformed");
                writeValue(o, (*pair)[0], keyD, 0, reg);
                writeValue(o, (*pair)[1], valD, 0, reg);
            }
            return;
        }
        if (isCustomFieldToken(t, reg)) {
            auto const* m = reg.findMeta(static_cast<Sz>(t));
            if (!m) {
                throw SpVersionError("writeValue: custom type " + std::to_string(t) + " not registered");
            }
            auto const* obj = v.obj();
            if (!obj) throw SpVersionError("writeValue: expected object");
            for (auto const& f : m->fields) {
                auto it2 = obj->find(f.name);
                if (it2 == obj->end()) throw SpVersionError("writeValue: object missing field '" + f.name + "'");
                writeValue(o, it2->second, f.desc, 0, reg);
            }
            return;
        }
        throw SpVersionError("writeValue: unsupported type descriptor token " + std::to_string(t));
    }
} // namespace detail

// ============== 对象级读写（record body） ==============

inline SpValue readObjectBody(I& i, TypeVersionMeta const& meta, VersionSchemaRegistry const& reg) {
    SpValueObj obj;
    for (auto const& f : meta.fields) {
        obj[f.name] = detail::readValue(i, f.desc, 0, reg);
    }
    return SpValue(std::move(obj));
}
inline void writeObjectBody(O& o, SpValue const& v, TypeVersionMeta const& meta,
                            VersionSchemaRegistry const& reg) {
    auto const* obj = v.obj();
    if (!obj) throw SpVersionError("writeObjectBody: expected object");
    for (auto const& f : meta.fields) {
        auto it = obj->find(f.name);
        if (it == obj->end()) throw SpVersionError("writeObjectBody: object missing field '" + f.name + "'");
        detail::writeValue(o, it->second, f.desc, 0, reg);
    }
}

// record body 字节 → SpValue
inline SpValue spValueFromBytes(std::span<const uint8_t> body, TypeVersionMeta const& meta,
                                VersionSchemaRegistry const& reg) {
    MemReader r(body);
    I in(r);
    return readObjectBody(in, meta, reg);
}
inline SpValue spValueFromBytes(std::vector<uint8_t> const& body, TypeVersionMeta const& meta,
                                VersionSchemaRegistry const& reg) {
    return spValueFromBytes(std::span<const uint8_t>(body), meta, reg);
}

// SpValue → record body 字节
inline std::vector<uint8_t> bytesFromSpValue(SpValue const& v, TypeVersionMeta const& meta,
                                             VersionSchemaRegistry const& reg) {
    std::vector<uint8_t> out;
    MemWriter w(out);
    O o(w);
    writeObjectBody(o, v, meta, reg);
    return out;
}

// ============== 双向翻译器数据中心（转换） ==============

// 值换算规则（§10 优先级链的可扩展入口）
struct VersionConfig {
    // 三类必记录之一：旧成员名 → 新成员名
    std::map<std::string, std::string> fieldRenames;
    // 用户自定义字段换算（成员级，优先级最高）；返回 true 表示已处理
    std::function<bool(std::string const& member, SpValue const& src, SpValue& dst)> convert;
};

namespace detail {
    inline bool descEquals(std::vector<SpToken> const& a, std::vector<SpToken> const& b) {
        return a == b;
    }

    // 数值类型转换（§10 全局默认表：加宽/收窄，bool/字符↔整数，整数↔浮点）
    inline bool convertNumeric(SpValue const& src, SpToken dstTok, SpValue& out) {
        if (!src.isInt() && !src.isFloat() && !src.isBool()) return false;
        if (!isScalarToken(dstTok)) return false;
        double fv = 0.0; int64_t iv = 0;
        src.toF64(fv); src.toI64(iv);
        makeScalarValue(dstTok, out, iv, fv);
        return true;
    }

    // 递归值换算：srcDesc 描述的值 → 按 dstDesc 表示
    SpValue convertValue(SpValue const& src, std::vector<SpToken> const& srcD,
                         std::vector<SpToken> const& dstD, VersionConfig const& cfg,
                         VersionSchemaRegistry const& reg, std::string const& member);

    inline SpValue convertValueImpl(SpValue const& src, std::vector<SpToken> const& srcD,
                                    std::vector<SpToken> const& dstD, VersionConfig const& cfg,
                                    VersionSchemaRegistry const& reg, std::string const& member) {
        if (srcD.empty() || dstD.empty())
            throw SpVersionError("convertValue: empty descriptor for member '" + member + "'");
        SpToken st = srcD[0], dt = dstD[0];

        // 自定义对象字段的 desc 只有一个 typeID，真实布局在注册表里：desc 相同不代表布局
        // 相同（旧值可能是加字段之前的形状），所以这类字段不能走「desc 相同即直通」，必须
        // 走下面的注册表递归，才能把目标端新增的字段补上默认值。
        // shortcut: 嵌套类型的 structVer 不在 desc 里，旧字节只能按注册表中最新的嵌套元数据
        //           解析；要按版本读旧嵌套布局，需让 desc 携带嵌套 structVer。
        bool const bothCustom = detail::isCustomFieldToken(st, reg) &&
                                detail::isCustomFieldToken(dt, reg);

        // 相同描述 → 直通
        if (descEquals(srcD, dstD) && !bothCustom) return src;

        // 自定义对象 → 自定义对象（同 typeID）递归逐字段
        if (bothCustom) {
            if (st == dt) {
                auto const* dstMeta = reg.findMeta(static_cast<Sz>(st));
                if (!dstMeta) throw SpVersionError("convertValue: custom type not registered");
                auto const* srcObj = src.obj();
                SpValueObj out;
                for (auto const& f : dstMeta->fields) {
                    // 精确同名直通
                    if (srcObj) {
                        auto sit = srcObj->find(f.name);
                        if (sit != srcObj->end()) { out[f.name] = sit->second; continue; }
                    }
                    out[f.name] = defaultValue(f.desc, reg);
                }
                return SpValue(std::move(out));
            }
            throw SpVersionError("convertValue: custom type change (typeID " +
                                 std::to_string(st) + " → " + std::to_string(dt) +
                                 ") requires manual record in member '" + member + "'");
        }

        // optional → optional：递归内层
        if (st == E_type::opt && dt == E_type::opt) {
            if (src.isNull()) return SpValue();
            return convertValueImpl(src, std::vector<SpToken>(srcD.begin()+1, srcD.end()),
                                    std::vector<SpToken>(dstD.begin()+1, dstD.end()),
                                    cfg, reg, member);
        }

        // 数值换算
        if (isScalarToken(st) && isScalarToken(dt)) {
            SpValue out;
            if (convertNumeric(src, dt, out)) return out;
        }

        // 字符串直通（★ string/path，不含宽字符）
        if (isStringLikeToken(st) && isStringLikeToken(dt)) {
            return src;
        }

        // 序列 → 序列（同 kind）元素级换算
        if (isSequenceKind(st) && isSequenceKind(dt) && st == dt) {
            std::vector<SpToken> sElem(srcD.begin()+1, srcD.end());
            std::vector<SpToken> dElem(dstD.begin()+1, dstD.end());
            auto const* srcSeq = src.seq();
            SpValueSeq out;
            if (srcSeq) { out.reserve(srcSeq->size()); for (auto const& e : *srcSeq) out.push_back(convertValue(e, sElem, dElem, cfg, reg, member)); }
            return SpValue(std::move(out));
        }
        // array → array（同 kind）
        if (st == E_type::array && dt == E_type::array && st == dt) {
            std::vector<SpToken> sElem = { srcD[2] };
            std::vector<SpToken> dElem = { dstD[2] };
            auto const* srcSeq = src.seq();
            SpValueSeq out;
            if (srcSeq) { out.reserve(srcSeq->size()); for (auto const& e : *srcSeq) out.push_back(convertValue(e, sElem, dElem, cfg, reg, member)); }
            return SpValue(std::move(out));
        }
        // map → map（同 kind）按 (k,v) 换算 v（保持 k）
        if (isMapKind(st) && isMapKind(dt) && st == dt) {
            auto const* srcSeq = src.seq();
            SpValueSeq out;
            if (srcSeq) {
                size_t sHead = 1; size_t sKs = descSpan(srcD, sHead);
                std::vector<SpToken> sValD(srcD.begin()+sHead+sKs, srcD.end());
                size_t dHead = 1; size_t dKs = descSpan(dstD, dHead);
                std::vector<SpToken> dValD(dstD.begin()+dHead+dKs, dstD.end());
                out.reserve(srcSeq->size());
                for (auto const& p : *srcSeq) {
                    auto const* pair = p.seq();
                    SpValueSeq np; np.reserve(2);
                    if (pair && pair->size() == 2) {
                        np.push_back((*pair)[0]);
                        np.push_back(convertValue((*pair)[1], sValD, dValD, cfg, reg, member));
                    }
                    out.push_back(SpValue(std::move(np)));
                }
            }
            return SpValue(std::move(out));
        }

        throw SpVersionError("版本演进：成员 '" + member + "' 无法从当前类型换算到目标类型（源 desc 与目标 desc 不匹配），"
                             "请在 VersionConfig 中补一条成员级转换规则");
    }

    inline SpValue convertValue(SpValue const& src, std::vector<SpToken> const& srcD,
                                std::vector<SpToken> const& dstD, VersionConfig const& cfg,
                                VersionSchemaRegistry const& reg, std::string const& member) {
        // 成员级规则优先（§10）
        if (cfg.convert) {
            SpValue out;
            if (cfg.convert(member, src, out)) return out;
        }
        return convertValueImpl(src, srcD, dstD, cfg, reg, member);
    }
} // namespace detail

// ============== 双向翻译器（§9 方向规则 + 改名映射） ==============

struct MigrateResult {
    SpValue value;                       // 迁移后的目标布局 SpValue
    std::vector<std::string> dropped;    // 源端有、目标端没有 → 被丢弃的字段
    std::vector<std::string> filledDefault; // 目标端新增、源端缺省 → 填默认值的字段
};

// 在源端中查找“目标字段 dstName”的对应源字段名：
//   - 正向：dstName 是某条改名的“新名”，找其“旧名”
//   - 反向：dstName 是某条改名的“旧名”，取对应“新名”
inline std::optional<std::string> resolveSourceName(std::string const& dstName,
                                                    VersionConfig const& cfg,
                                                    std::map<std::string, SpValue> const& srcObj) {
    // 反向：dstName 若为旧名，其源端真名是重命名后的新名
    {
        auto it = cfg.fieldRenames.find(dstName);
        if (it != cfg.fieldRenames.end()) {
            if (srcObj.count(it->second)) return it->second;
        }
    }
    // 正向：找出把某旧名重命名为 dstName 的旧名
    for (auto const& kv : cfg.fieldRenames) {
        if (kv.second == dstName && srcObj.count(kv.first)) return kv.first;
    }
    // 未改名：同名直通
    if (srcObj.count(dstName)) return dstName;
    return std::nullopt;
}

inline MigrateResult migrate(SpValue const& v, TypeVersionMeta const& srcMeta,
                             TypeVersionMeta const& dstMeta, VersionConfig const& cfg,
                             VersionSchemaRegistry const& reg) {
    auto const& srcObj = *v.obj();
    std::set<std::string> consumed;

    SpValueObj out;
    MigrateResult res;

    for (auto const& dstF : dstMeta.fields) {
        auto srcName = resolveSourceName(dstF.name, cfg, srcObj);
        if (srcName) {
            auto it = srcObj.find(*srcName);
            auto const& srcF = *std::find_if(srcMeta.fields.begin(), srcMeta.fields.end(),
                [&](auto const& f){ return f.name == *srcName; });
            out[dstF.name] = detail::convertValue(it->second, srcF.desc, dstF.desc, cfg, reg, dstF.name);
            consumed.insert(*srcName);
        } else {
            out[dstF.name] = defaultValue(dstF.desc, reg);
            res.filledDefault.push_back(dstF.name);
        }
    }

    for (auto const& srcF : srcMeta.fields) {
        if (!consumed.count(srcF.name)) {
            res.dropped.push_back(srcF.name);
        }
    }

    res.value = SpValue(std::move(out));
    return res;
}

// 已发布版本之间的迁移：改名映射自动从较新版本的 changes 提取，无需手动 cfg
inline MigrateResult migrate(SpValue const& v, TypeVersion const& srcVer,
                             TypeVersion const& dstVer, VersionSchemaRegistry const& reg,
                             std::function<bool(std::string const&, SpValue const&, SpValue&)> const& convert = {}) {
    VersionConfig cfg;
    bool forward = srcVer.meta.structVer < dstVer.meta.structVer;
    auto const& chg = forward ? dstVer.changes : srcVer.changes;
    for (auto const& c : chg) {
        if (c.kind == FieldChange::Kind::Renamed) {
            if (forward) cfg.fieldRenames[c.oldName] = c.name;
            else cfg.fieldRenames[c.name] = c.oldName;
        }
    }
    cfg.convert = convert;
    return migrate(v, srcVer.meta, dstVer.meta, cfg, reg);
}

// 单条 record body 的完整迁移：旧布局字节 → 新布局字节
inline std::vector<uint8_t> migrateBody(std::span<const uint8_t> oldBody,
                                        TypeVersionMeta const& srcMeta,
                                        TypeVersionMeta const& dstMeta,
                                        VersionConfig const& cfg,
                                        VersionSchemaRegistry const& reg) {
    SpValue v = spValueFromBytes(oldBody, srcMeta, reg);
    auto r = migrate(v, srcMeta, dstMeta, cfg, reg);
    return bytesFromSpValue(r.value, dstMeta, reg);
}

inline bool dstHasField(TypeVersionMeta const& m, std::string const& name) {
    for (auto const& f : m.fields) if (f.name == name) return true;
    return false;
}
inline bool srcHasField(TypeVersionMeta const& m, std::string const& name);

// 迁移预览（安全网，§9/§14.8）：列出将被丢弃与将被填默认值的字段，供执行前确认
struct MigrationPreview {
    std::vector<std::string> dropped;
    std::vector<std::string> filledDefault;
};
inline MigrationPreview previewMigration(TypeVersionMeta const& srcMeta,
                                         TypeVersionMeta const& dstMeta,
                                         VersionConfig const& cfg) {
    MigrationPreview p;
    // 目标端新增（源端找不到对应）→ 填默认值
    for (auto const& f : dstMeta.fields) {
        std::optional<std::string> match;
        if (cfg.fieldRenames.count(f.name) && srcHasField(srcMeta, cfg.fieldRenames.at(f.name))) {
            match = cfg.fieldRenames.at(f.name);          // 反向：旧名→新名映射
        }
        for (auto const& kv : cfg.fieldRenames) {
            if (kv.second == f.name && srcHasField(srcMeta, kv.first)) match = kv.first; // 正向
        }
        if (!match && srcHasField(srcMeta, f.name)) match = f.name;
        if (!match) p.filledDefault.push_back(f.name);
    }
    // 源端独占（目标端无对应）→ 丢弃
    for (auto const& f : srcMeta.fields) {
        std::optional<std::string> used;
        if (cfg.fieldRenames.count(f.name) && dstHasField(dstMeta, cfg.fieldRenames.at(f.name))) {
            used = cfg.fieldRenames.at(f.name);
        }
        for (auto const& kv : cfg.fieldRenames) {
            if (kv.first == f.name && dstHasField(dstMeta, kv.second)) used = kv.second;
        }
        if (!used && dstHasField(dstMeta, f.name)) used = f.name;
        if (!used) p.dropped.push_back(f.name);
    }
    return p;
}

inline bool srcHasField(TypeVersionMeta const& m, std::string const& name) {
    for (auto const& f : m.fields) if (f.name == name) return true;
    return false;
}

} // namespace sp_version