// 示例 22：数据版本演进（X 宏版）
// 展示 StreamPunkVersion.hpp：
//   旧版本数据 (structVer=1) → 新版本 (structVer=2) 的迁移（旧→新 / 新→旧）
//   涉及：加字段、删字段、改名字段、类型换算、容器元素换算、可选成员、数据头。

#include <cstdio>
#include <vector>
#include <map>
#include <optional>
#include <sstream>
#include "stream-punk/StreamPunk.hpp"
#include "stream-punk/StreamPunkVersion.hpp"

using namespace sp;
using namespace sp_version;

// Base::fromJsonStream 的 stub 定义（虚函数声明在 StreamPunk.hpp，定义在 StreamPunkJson.hpp）
void sp::Base::fromJsonStream(sp::JsonStreamReader&) {}

// ===== 类型版本 1：最初线上运行的旧结构 =====
namespace sp {
struct V1Player : public Base {
#define Xt_V1Player(X__) \
    X__(std::string, name, "") \
    X__(i32, level, 0) \
    X__(f64, hp, 0.0) \
    X__(bool, online, false) \
    X__(std::vector<i32>, kills, {}) \
    X__(std::map<std::string DH i32>, inventory, {}) \
    X__(std::optional<std::string>, nickname, std::nullopt)

    V1Player() = default;
    UseData(V1Player);
};

// ===== 类型版本 2：演进后的新结构 =====
// 变更对照：
//   +title          新增字段（迁移时填默认值）
//   level i32→i64   数值加宽
//   hp → score      改名 + 类型 f64→i32（收窄截断）
//   kills i32→i64   数组元素换算
//   inventory 值 i32→i64   map 值换算
//   -online         删除字段（迁移时丢弃并上报）
//   nickname        保持不变
struct V2Player : public Base {
#define Xt_V2Player(X__) \
    X__(std::string, title, "") \
    X__(std::string, name, "") \
    X__(i64, level, 0) \
    X__(i32, score, 0) \
    X__(std::vector<i64>, kills, {}) \
    X__(std::map<std::string DH i64>, inventory, {}) \
    X__(std::optional<std::string>, nickname, std::nullopt)

    V2Player() = default;
    UseData(V2Player);
};
} // namespace sp

// ---- 工具：真实序列化 / 反序列化 ----
template<typename T>
std::vector<uint8_t> toBytes(T const& obj) {
    std::stringstream ss(std::ios::in | std::ios::out | std::ios::binary);
    O out(ss);
    out << obj;
    auto s = ss.str();
    return { reinterpret_cast<const uint8_t*>(s.data()),
             reinterpret_cast<const uint8_t*>(s.data() + s.size()) };
}
template<typename T>
T fromBytes(std::vector<uint8_t> const& b) {
    std::stringstream ss(std::ios::in | std::ios::out | std::ios::binary);
    ss.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
    ss.seekg(0);
    I in(ss);
    T obj;
    in >> obj;
    return obj;
}

static void printMeta(char const* label, TypeVersionMeta const& m) {
    std::printf("%s structVer=%u 字段(", label, m.structVer);
    for (size_t i = 0; i < m.fields.size(); ++i) {
        std::printf("%s%s", i ? "," : "", m.fields[i].name.c_str());
    }
    std::printf(")\n");
}

int main() {
    INIT_StreamPunk();

    std::printf("========== 数据版本演进示例 ==========\n\n");

    // 1) 正式发布两版元数据（v2 强制要求 v1 作为父版本，改名清单随 v2 归档）
    VersionSchemaRegistry reg;
    auto const& v1 = publishTypeMeta<V1Player>(reg, 1);
    auto const& v2 = publishTypeMeta<V2Player, V1Player>(reg, 2, &v1,
        ChangeList{ .renames = {{"hp", "score"}} });   // 只有改名需要声明，增/删/类型变化自动 diff
    printMeta("[版本1]", v1.meta);
    printMeta("[版本2]", v2.meta);
    std::printf("\n");

    // 展示自动 diff 出的变更清单（已随 v2 元数据归档）
    std::printf("v2 相对 v1 的变更清单:\n");
    for (auto const& c : v2.changes) {
        std::printf("    - %s\n", describeChange(c).c_str());
    }
    std::printf("\n");

    // 2) 模拟一条"旧版本"线上数据
    V1Player oldObj;
    oldObj.name = "近云暖";
    oldObj.level = 7;
    oldObj.hp = 88.5;
    oldObj.online = true;
    oldObj.kills = {1, 2, 3};
    oldObj.inventory = {{"hp_potion", 10}, {"sword", 1}};
    oldObj.nickname = "暖老板";

    std::vector<uint8_t> oldBody = toBytes(oldObj);   // 实际上是磁盘/网络上的字节
    std::printf("旧数据 body 字节数: %zu\n", oldBody.size());

    // 3) 旧→新迁移（改名映射自动从 v2.changes 提取，无需手动 cfg）
    SpValue v = spValueFromBytes(oldBody, v1.meta, reg);
    MigrateResult r = migrate(v, v1, v2, reg);
    std::vector<uint8_t> newBody = bytesFromSpValue(r.value, v2.meta, reg);

    std::printf("被删除的字段: ");
    for (auto& f : r.dropped) std::printf("[%s]", f.c_str());
    std::printf("\n");
    std::printf("自动填默认值的字段: ");
    for (auto& f : r.filledDefault) std::printf("[%s]", f.c_str());
    std::printf("\n");

    // 4) 反序列化为新结构验证
    V2Player p2 = fromBytes<V2Player>(newBody);
    std::printf("\n===== 迁移后（新版本）=====\n");
    std::printf("title    = \"%s\"    (新增字段, 填默认值)\n", p2.title.c_str());
    std::printf("name     = \"%s\"\n", p2.name.c_str());
    std::printf("level    = %lld      (i32→i64 加宽)\n", (long long)p2.level);
    std::printf("score    = %d        (hp→score, f64→i32 截断: 88.5→88)\n", p2.score);
    std::printf("kills    = {");
    for (size_t i = 0; i < p2.kills.size(); ++i) std::printf("%s%lld", i ? "," : "", (long long)p2.kills[i]);
    std::printf("}  (元素 i32→i64)\n");
    std::printf("inventory= {");
    size_t n = 0;
    for (auto& kv : p2.inventory) std::printf("%s\"%s\":%lld", n++ ? "," : "", kv.first.c_str(), (long long)kv.second);
    std::printf("}  (map 值 i32→i64)\n");
    std::printf("nickname = \"%s\"\n", p2.nickname.value_or("<无>").c_str());
    std::printf("\n");

    // 5) 新→旧 降级迁移（回滚 / 老版本客户端兼容）
    SpValue v2val = spValueFromBytes(newBody, v2.meta, reg);
    MigrateResult back = migrate(v2val, v2, v1, reg);
    V1Player p1 = fromBytes<V1Player>(bytesFromSpValue(back.value, v1.meta, reg));
    std::printf("===== 降级回旧版本 =====\n");
    std::printf("name=%s level=%d hp=%.1f online=%s kills={",
        p1.name.c_str(), p1.level, p1.hp, p1.online ? "true" : "false");
    for (size_t i = 0; i < p1.kills.size(); ++i) std::printf("%s%d", i ? "," : "", p1.kills[i]);
    std::printf("}\n");
    std::printf("提示: 回滚时新增字段[title]被丢弃, 被删字段[online]重新填默认值(false)\n\n");

    // 6) 数据头：为迁移后的记录加版本协议头，写盘/上线
    auto record = packRecord(static_cast<uint32_t>(TypeID_t<V2Player>::id), 2, newBody);
    RecordView hdr = unpackRecord(record);
    std::printf("===== 数据头协议 =====\n");
    std::printf("magic=0x%08X formatVer=%u typeID=%u structVer=%u body=%zu字节\n",
        hdr.header.magic, hdr.header.formatVer, hdr.header.typeID, hdr.header.structVer, hdr.body.size());
    std::printf("读端据此可感知版本，并决定走老布局 / 迁移 / 新布局。\n");
    return 0;
}