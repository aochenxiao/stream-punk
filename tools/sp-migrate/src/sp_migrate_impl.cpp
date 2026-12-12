// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT
// ============================================================
// sp_migrate_impl.cpp — sp-migrate 静态库实现
// 只编译一次：此后仅依赖"元数据存档"工作，不依赖业务 C++ 类型。
// 存档描述符使用稳定文本形式（见 sp_migrate.hpp 头部注释）。
// ============================================================

#include "sp_migrate/sp_migrate.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>
#include <string_view>

#include "stream-punk/StreamPunk.hpp"
#include "stream-punk/StreamPunkVersion.hpp"

namespace sp_migrate {

namespace {

constexpr uint32_t kMagic  = 0x53505656u;  // "SPVV"
constexpr uint32_t kFmtVer = 1u;
constexpr uint32_t kBadTok = 0xFFFFFFFFu;

using Tok = uint32_t;

// ---------------- token ↔ 稳定文本 ----------------

struct TokName { Tok tok; char const* name; };

// 标量（含字符与 bool）
constexpr TokName kScalarNames[] = {
    { static_cast<Tok>(sp::E_type::u8),  "u8"   }, { static_cast<Tok>(sp::E_type::u16), "u16" },
    { static_cast<Tok>(sp::E_type::u32), "u32"  }, { static_cast<Tok>(sp::E_type::u64), "u64" },
    { static_cast<Tok>(sp::E_type::i8),  "i8"   }, { static_cast<Tok>(sp::E_type::i16), "i16" },
    { static_cast<Tok>(sp::E_type::i32), "i32"  }, { static_cast<Tok>(sp::E_type::i64), "i64" },
    { static_cast<Tok>(sp::E_type::f32), "f32"  }, { static_cast<Tok>(sp::E_type::f64), "f64" },
    { static_cast<Tok>(sp::E_type::ch),  "ch"   }, { static_cast<Tok>(sp::E_type::ch8), "ch8" },
    { static_cast<Tok>(sp::E_type::ch16),"ch16" }, { static_cast<Tok>(sp::E_type::ch32),"ch32" },
    { static_cast<Tok>(sp::E_type::bl),  "bl"   },
};

// 带子描述符的复合前缀（takesCount = 需要长度参数，即 array）
struct PrefName { Tok tok; char const* name; bool takesCount; };
constexpr PrefName kPrefixNames[] = {
    { static_cast<Tok>(sp::E_type::vector), "vector", false },
    { static_cast<Tok>(sp::E_type::deque),  "deque",  false },
    { static_cast<Tok>(sp::E_type::list),   "list",   false },
    { static_cast<Tok>(sp::E_type::flist),  "flist",  false },
    { static_cast<Tok>(sp::E_type::set),    "set",    false },
    { static_cast<Tok>(sp::E_type::uset),   "uset",   false },
    { static_cast<Tok>(sp::E_type::map),    "map",    false },
    { static_cast<Tok>(sp::E_type::umap),   "umap",   false },
    { static_cast<Tok>(sp::E_type::opt),    "opt",    false },
    { static_cast<Tok>(sp::E_type::atomic), "atomic", false },
    { static_cast<Tok>(sp::E_type::array),  "array",  true  },
};

constexpr Tok kTokString = static_cast<Tok>(sp::E_type::string);
constexpr Tok kTokPath   = static_cast<Tok>(sp::E_type::path);
constexpr Tok kTokCh8    = static_cast<Tok>(sp::E_type::ch8);

inline bool isCustomTok(Tok t) {
    return t > static_cast<Tok>(sp::E_type::Base) &&
           t < static_cast<Tok>(sp::E_type::e_customType);
}
inline char const* scalarNameOf(Tok t) {
    for (auto const& s : kScalarNames) if (s.tok == t) return s.name;
    return nullptr;
}
inline Tok scalarTokOf(std::string_view name) {
    for (auto const& s : kScalarNames) if (name == s.name) return s.tok;
    return kBadTok;
}
inline PrefName const* prefixOf(Tok t) {
    for (auto const& p : kPrefixNames) if (p.tok == t) return &p;
    return nullptr;
}
inline Tok prefixTokOf(std::string_view name) {
    for (auto const& p : kPrefixNames) if (name == p.name) return p.tok;
    return kBadTok;
}

// ---------------- 文本 → token（递归下降） ----------------

struct Parser {
    std::string_view s;
    size_t pos = 0;
    std::vector<Tok> out;

    void skipWs() {
        while (pos < s.size() && (s[pos] == ' ' || s[pos] == '\t')) ++pos;
    }
    std::string_view readName() {
        skipWs();
        size_t b = pos;
        while (pos < s.size() && (isalnum(static_cast<unsigned char>(s[pos])) || s[pos] == '_'))
            ++pos;
        if (b == pos) throw Error("descriptor: expected type name at offset " + std::to_string(pos));
        return s.substr(b, pos - b);
    }
    uint64_t readNumber() {
        skipWs();
        size_t b = pos;
        uint64_t v = 0;
        while (pos < s.size() && isdigit(static_cast<unsigned char>(s[pos]))) {
            v = v * 10 + static_cast<uint64_t>(s[pos] - '0');
            ++pos;
        }
        if (b == pos) throw Error("descriptor: expected number at offset " + std::to_string(pos));
        return v;
    }
    void expect(char c) {
        skipWs();
        if (pos >= s.size() || s[pos] != c)
            throw Error(std::string("descriptor: expected '") + c + "' at offset " + std::to_string(pos));
        ++pos;
    }

    void parse() {
        skipWs();
        if (pos >= s.size()) throw Error("descriptor: unexpected end");
        if (s[pos] == '(') {
            ++pos;
            parse();
            expect(')');
            return;
        }
        std::string_view nv = readName();

        if (nv == "string") {
            if (pos < s.size() && s[pos] == ':') {
                ++pos;
                std::string_view cn = readName();
                Tok inner = scalarTokOf(cn);
                if (inner != kTokCh8 && inner != static_cast<Tok>(sp::E_type::u8) &&
                    inner != static_cast<Tok>(sp::E_type::ch))
                    throw Error(std::string("descriptor: unsupported string char '") + std::string(cn) + "'");
                out.push_back(kTokString); out.push_back(inner);
            } else {
                out.push_back(kTokString); out.push_back(kTokCh8);
            }
            return;
        }
        if (nv == "path") { out.push_back(kTokPath); return; }
        if (nv == "custom") {
            expect(':');
            uint64_t id = readNumber();
            if (id > 0xFFFFFFFFull) throw Error("descriptor: custom typeID too large");
            out.push_back(static_cast<Tok>(id));
            return;
        }
        Tok pt = prefixTokOf(nv);
        if (pt != kBadTok) {
            PrefName const* pref = prefixOf(pt);
            expect(':');
            if (pref->takesCount) {
                uint64_t n = readNumber();
                if (n > 0xFFFFFFFFull) throw Error("descriptor: array size too large");
                expect(':');
                out.push_back(pt);
                out.push_back(static_cast<Tok>(n));
                parse();
                return;
            }
            out.push_back(pt);
            if (pt == static_cast<Tok>(sp::E_type::map) || pt == static_cast<Tok>(sp::E_type::umap)) {
                parse();      // key（复合时需括号包裹）
                expect(',');
                parse();      // value（消费到串尾或 ')'）
            } else {
                parse();      // 单子内层
            }
            return;
        }
        Tok st = scalarTokOf(nv);
        if (st != kBadTok) { out.push_back(st); return; }

        throw Error(std::string("descriptor: unknown type '") + std::string(nv) + "'");
    }
};

// ---------------- token → 文本（递归生成） ----------------

inline bool isComplexText(std::string const& s) {
    return s.find(',') != std::string::npos || s.find('(') != std::string::npos;
}

std::string toStrImpl(std::vector<Tok> const& d, size_t& pos);

std::string toStrImpl(std::vector<Tok> const& d, size_t& pos) {
    if (pos >= d.size()) throw Error("descriptor: empty");
    Tok t = d[pos];
    if (char const* nm = scalarNameOf(t)) { ++pos; return nm; }
    if (t == kTokString) {
        Tok inner = d[pos + 1];
        pos += 2;
        if (inner == kTokCh8) return "string";
        char const* in = scalarNameOf(inner);
        if (!in) throw Error("descriptor: bad string inner token");
        return std::string("string:") + in;
    }
    if (t == kTokPath) { ++pos; return "path"; }
    if (isCustomTok(t)) { ++pos; return "custom:" + std::to_string(t); }

    PrefName const* pref = prefixOf(t);
    if (!pref) throw Error("descriptor: unsupported token " + std::to_string(t));

    if (pref->takesCount) {
        Tok n = d[pos + 1];
        pos += 2;
        std::string inner = toStrImpl(d, pos);
        return std::string("array:") + std::to_string(n) + ":" + (isComplexText(inner) ? "(" + inner + ")" : inner);
    }

    ++pos;
    if (t == static_cast<Tok>(sp::E_type::map) || t == static_cast<Tok>(sp::E_type::umap)) {
        size_t head = pos;
        size_t ks = sp_version::descSpan(d, head);
        std::vector<Tok> keyD(d.begin() + head, d.begin() + head + ks);
        std::vector<Tok> valD(d.begin() + head + ks, d.end());
        size_t p2 = 0;
        std::string k = toStrImpl(keyD, p2);
        p2 = 0;
        std::string v = toStrImpl(valD, p2);
        pos = d.size();
        return std::string(pref->name) + ":" +
               (isComplexText(k) ? "(" + k + ")" : k) + "," +
               (isComplexText(v) ? "(" + v + ")" : v);
    }
    std::string inner = toStrImpl(d, pos);
    return std::string(pref->name) + ":" + inner;
}

// ---------------- 存档二进制读写 ----------------

inline void putU32(std::vector<uint8_t>& o, uint32_t v) {
    std::array<uint8_t, 4> b;
    std::memcpy(b.data(), &v, 4);
    o.insert(o.end(), b.begin(), b.end());
}
inline void putStr(std::vector<uint8_t>& o, std::string const& s) {
    putU32(o, static_cast<uint32_t>(s.size()));
    o.insert(o.end(), s.begin(), s.end());
}

struct Rd {
    std::span<const uint8_t> d;
    size_t p = 0;
    uint32_t u32() {
        if (p + 4 > d.size()) throw Error("archive: truncated");
        uint32_t v; std::memcpy(&v, d.data() + p, 4); p += 4; return v;
    }
    std::string str() {
        uint32_t n = u32();
        if (p + n > d.size()) throw Error("archive: truncated string");
        std::string s(reinterpret_cast<const char*>(d.data() + p), n);
        p += n;
        return s;
    }
    void expectEnd() {
        if (p != d.size()) throw Error("archive: trailing bytes");
    }
};

// 序列化所有版本（按 typeID/structVer 排序）
std::vector<uint8_t> serializeMetaData(std::vector<TypeVersionMetaData> const& raw) {
    std::map<uint32_t, std::map<uint32_t, TypeVersionMetaData const*>> byType;
    for (auto const& v : raw) byType[v.typeID][v.structVer] = &v;

    std::vector<uint8_t> out;
    putU32(out, kMagic);
    putU32(out, kFmtVer);
    putU32(out, static_cast<uint32_t>(byType.size()));
    for (auto const& [tid, vers] : byType) {
        putU32(out, tid);
        putStr(out, vers.begin()->second->className);
        putU32(out, static_cast<uint32_t>(vers.size()));
        for (auto const& [sv, vd] : vers) {
            putU32(out, sv);
            putU32(out, static_cast<uint32_t>(vd->fields.size()));
            for (auto const& f : vd->fields) {
                putStr(out, f.name);
                putStr(out, f.desc);
            }
            putU32(out, static_cast<uint32_t>(vd->renames.size()));
            for (auto const& [oldName, newName] : vd->renames) {
                putStr(out, oldName);
                putStr(out, newName);
            }
        }
    }
    return out;
}

std::vector<TypeVersionMetaData> deserializeMetaData(std::span<const uint8_t> bytes) {
    Rd r{ bytes, 0 };
    if (r.u32() != kMagic) throw Error("archive: bad magic (not a sp-migrate versions.dat)");
    if (r.u32() != kFmtVer) throw Error("archive: unsupported format version");
    std::vector<TypeVersionMetaData> out;
    uint32_t nTypes = r.u32();
    out.reserve(nTypes);
    for (uint32_t i = 0; i < nTypes; ++i) {
        TypeVersionMetaData v;
        v.typeID = r.u32();
        v.className = r.str();
        uint32_t nVer = r.u32();
        for (uint32_t j = 0; j < nVer; ++j) {
            TypeVersionMetaData ver;
            ver.typeID = v.typeID;
            ver.className = v.className;
            ver.structVer = r.u32();
            uint32_t nF = r.u32();
            ver.fields.reserve(nF);
            for (uint32_t k = 0; k < nF; ++k) {
                FieldMeta f;
                f.name = r.str();
                f.desc = r.str();
                ver.fields.push_back(std::move(f));
            }
            uint32_t nR = r.u32();
            ver.renames.reserve(nR);
            for (uint32_t k = 0; k < nR; ++k) {
                std::string oldName = r.str();
                std::string newName = r.str();
                ver.renames.emplace_back(std::move(oldName), std::move(newName));
            }
            out.push_back(std::move(ver));
        }
    }
    r.expectEnd();
    return out;
}

// ---------------- 构建 registry（含自动 diff → changes） ----------------

sp_version::TypeVersionMeta toVersionMeta(TypeVersionMetaData const& vd) {
    sp_version::TypeVersionMeta m;
    m.typeID = vd.typeID;
    m.className = vd.className;
    m.structVer = vd.structVer;
    m.fields.reserve(vd.fields.size());
    for (auto const& f : vd.fields) {
        sp_version::VersionFieldMeta fm;
        fm.name = f.name;
        fm.desc = descriptorFromString(f.desc);
        // 自定义对象字段：desc 为单 token [typeID]，此时记 customTypeID
        if (fm.desc.size() == 1 && isCustomTok(fm.desc[0])) {
            fm.customTypeID = fm.desc[0];
        }
        m.fields.push_back(std::move(fm));
    }
    return m;
}

std::map<std::string, std::string> renamesMap(TypeVersionMetaData const& vd) {
    std::map<std::string, std::string> m;
    for (auto const& [o, n] : vd.renames) m[o] = n;
    return m;
}

} // namespace

// ---------------- 描述符文本化 ----------------

std::string descriptorToString(std::vector<uint32_t> const& desc) {
    size_t pos = 0;
    std::string s = toStrImpl(desc, pos);
    if (pos != desc.size())
        throw Error("descriptor: trailing tokens");
    return s;
}

std::vector<uint32_t> descriptorFromString(std::string const& s) {
    Parser p{ s, 0, {} };
    p.parse();
    p.skipWs();
    if (p.pos != s.size())
        throw Error("descriptor: trailing characters after '" + s + "'");
    return std::move(p.out);
}

// ---------------- Archive ----------------

struct Archive::Impl {
    sp_version::VersionSchemaRegistry registry;
    std::vector<TypeVersionMetaData> raw;      // 文本形式（可重存 / 供 list）
    std::vector<VersionInfo> versions;         // listVersions 输出
};

Archive::Archive() : impl_(std::make_unique<Impl>()) {}
Archive::~Archive() = default;
Archive::Archive(Archive&&) noexcept = default;
Archive& Archive::operator=(Archive&&) noexcept = default;

bool Archive::empty() const { return impl_->raw.empty(); }
size_t Archive::typeCount() const { return impl_->versions.size(); }

Archive buildArchive(std::vector<TypeVersionMetaData> const& versions) {
    Archive a;
    Archive::Impl& impl = *a.impl_;

    // 按 typeID / structVer 升序排列（先父后子），生成血缘与 changes
    std::map<uint32_t, std::map<uint32_t, TypeVersionMetaData const*>> byType;
    for (auto const& v : versions) byType[v.typeID][v.structVer] = &v;

    for (auto const& [tid, vers] : byType) {
        sp_version::TypeVersion const* prev = nullptr;
        for (auto const& [sv, vd] : vers) {
            sp_version::TypeVersion tv;
            tv.meta = toVersionMeta(*vd);
            tv.fingerprint = sp_version::computeFingerprint(tv.meta);
            if (prev) {
                tv.prevFingerprint = prev->fingerprint;
                tv.changes = sp_version::diffMeta(prev->meta, tv.meta, renamesMap(*vd));
            }
            prev = &impl.registry.publish(std::move(tv));
            impl.versions.push_back(VersionInfo{ tid, vd->className, sv, prev->fingerprint });
        }
    }
    impl.raw = versions;
    return a;
}

std::vector<uint8_t> archiveToBytes(Archive const& a) {
    return serializeMetaData(a.impl_->raw);
}

Archive archiveFromBytes(std::span<const uint8_t> bytes) {
    return buildArchive(deserializeMetaData(bytes));
}

Archive loadArchiveFile(std::string const& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) throw Error("cannot open archive: " + path);
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return archiveFromBytes(bytes);
}

void saveArchiveFile(Archive const& a, std::string const& path) {
    auto bytes = archiveToBytes(a);
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) throw Error("cannot write archive: " + path);
    f.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

std::vector<VersionInfo> listVersions(Archive const& a) {
    return a.impl_->versions;
}

// ---------------- 迁移 ----------------

namespace {

std::function<bool(std::string const&, sp_version::SpValue const&, sp_version::SpValue&)>
makeConvert(std::vector<ConvertRule> const& rules) {
    if (rules.empty()) return {};
    return [rules](std::string const& member, sp_version::SpValue const& src,
                   sp_version::SpValue& dst) -> bool {
        double fv = 0.0;
        if (!src.toF64(fv)) return false;
        for (auto const& r : rules) {
            if (!r.member.empty() && r.member != member) continue;
            dst = sp_version::SpValue(fv * r.scale);
            return true;
        }
        return false;
    };
}

} // namespace

Preview previewMigration(Archive const& a, uint32_t typeID, uint32_t fromVer,
                         uint32_t toVer, std::vector<ConvertRule> const& rules) {
    (void)rules;
    Archive::Impl const& impl = *a.impl_;
    auto const* src = impl.registry.findVersion(typeID, fromVer);
    if (!src)
        throw Error("preview: version not in archive (typeID=" + std::to_string(typeID) +
                    ", structVer=" + std::to_string(fromVer) + ")");
    auto const* dst = (toVer == 0) ? impl.registry.findVersion(typeID)
                                   : impl.registry.findVersion(typeID, toVer);
    if (!dst)
        throw Error("preview: target version not in archive (typeID=" + std::to_string(typeID) +
                    ", structVer=" + std::to_string(toVer) + ")");

    sp_version::VersionConfig cfg;
    bool forward = src->meta.structVer < dst->meta.structVer;
    auto const& chg = forward ? dst->changes : src->changes;
    for (auto const& c : chg) {
        if (c.kind == sp_version::FieldChange::Kind::Renamed) {
            if (forward) cfg.fieldRenames[c.oldName] = c.name;
            else cfg.fieldRenames[c.name] = c.oldName;
        }
    }
    auto p = sp_version::previewMigration(src->meta, dst->meta, cfg);
    return Preview{ p.dropped, p.filledDefault };
}

MigrateResult migrateBody(Archive const& a, uint32_t typeID, uint32_t fromVer,
                          std::span<const uint8_t> body, uint32_t toVer,
                          std::vector<ConvertRule> const& rules) {
    Archive::Impl const& impl = *a.impl_;
    auto const& reg = impl.registry;
    auto const* src = reg.findVersion(typeID, fromVer);
    if (!src)
        throw Error("migrate: version not in archive (typeID=" + std::to_string(typeID) +
                    ", structVer=" + std::to_string(fromVer) + ")");
    auto const* dst = (toVer == 0) ? reg.findVersion(typeID) : reg.findVersion(typeID, toVer);
    if (!dst)
        throw Error("migrate: target version not in archive (typeID=" + std::to_string(typeID) +
                    ", structVer=" + std::to_string(toVer) + ")");

    sp_version::SpValue v = sp_version::spValueFromBytes(body, src->meta, reg);
    auto r = sp_version::migrate(v, *src, *dst, reg, makeConvert(rules));
    auto newBody = sp_version::bytesFromSpValue(r.value, dst->meta, reg);
    auto rec = sp_version::packRecord(typeID, dst->meta.structVer, newBody);

    MigrateResult out;
    out.bytes = std::move(rec);
    out.dropped = r.dropped;
    out.filledDefault = r.filledDefault;
    return out;
}

MigrateResult migrateRecord(Archive const& a, std::span<const uint8_t> record,
                            uint32_t toVer, std::vector<ConvertRule> const& rules) {
    auto rv = sp_version::unpackRecord(record);
    return migrateBody(a, rv.header.typeID, rv.header.structVer, rv.body, toVer, rules);
}

} // namespace sp_migrate
