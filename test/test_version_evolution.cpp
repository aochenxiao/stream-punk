#include <doctest/doctest.h>

#include <span>
#include <bitset>
#include <vector>
#include <string>
#include <map>
#include <optional>
#include <sstream>
#include "stream-punk/StreamPunk.hpp"
#include "stream-punk/StreamPunkVersion.hpp"
#include "test_version_types.hpp"

using namespace sp;
using namespace sp_version;

// ===================== 工具 =====================

template<typename T>
std::vector<uint8_t> serializeBytes(T const& obj) {
    std::stringstream ss(std::ios::in | std::ios::out | std::ios::binary);
    O out(ss);
    out << obj;
    auto s = ss.str();
    return { reinterpret_cast<const uint8_t*>(s.data()),
             reinterpret_cast<const uint8_t*>(s.data() + s.size()) };
}

template<typename T>
T deserializeBytes(std::vector<uint8_t> const& bytes) {
    std::stringstream ss(std::ios::in | std::ios::out | std::ios::binary);
    ss.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    ss.seekg(0);
    I in(ss);
    T obj;
    in >> obj;
    return obj;
}

inline bool operator==(std::vector<uint8_t> const& a, std::vector<uint8_t> const& b) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin());
}

TEST_SUITE("VersionEvolution") {

// ============ t1: 版本元数据捕获 captureTypeMeta ============
TEST_CASE("captureTypeMeta captures field names, order and descriptors") {
    auto m1 = captureTypeMeta<V1Player>(1);
    auto m2 = captureTypeMeta<V2Player>(2);

    CHECK(m1.structVer == 1);
    CHECK(m2.structVer == 2);

    std::vector<std::string> exp1 = {"name", "level", "score", "active", "kills", "stamina", "inventory", "nickname"};
    CHECK(m1.fields.size() == exp1.size());
    for (size_t i = 0; i < exp1.size(); ++i) {
        REQUIRE(m1.fields[i].name == exp1[i]);
    }

    std::vector<std::string> exp2 = {"title", "name", "level", "kills", "rank", "power", "inventory", "nickname"};
    CHECK(m2.fields.size() == exp2.size());
    for (size_t i = 0; i < exp2.size(); ++i) {
        REQUIRE(m2.fields[i].name == exp2[i]);
    }

    // level 在 v1 为 i32，在 v2 为 i64 → desc 不同（token 不同）
    auto level1 = std::find_if(m1.fields.begin(), m1.fields.end(), [](auto& f){ return f.name == "level"; });
    auto level2 = std::find_if(m2.fields.begin(), m2.fields.end(), [](auto& f){ return f.name == "level"; });
    REQUIRE(level1 != m1.fields.end());
    REQUIRE(level2 != m2.fields.end());
    CHECK(level1->desc == std::vector<SpToken>{ static_cast<SpToken>(E_type::i32) });
    CHECK(level2->desc == std::vector<SpToken>{ static_cast<SpToken>(E_type::i64) });

    // 标量字段非自定义
    CHECK(level1->customTypeID == 0);
}

// ============ t2: 字节读写器对真实 output/input 往返一致 ============
TEST_CASE("bytesFromSpValue(spValueFromBytes(x)) reconstructs original bytes") {
    V1Player src;
    src.name = "knight";
    src.level = 7;
    src.score = 3.25;
    src.active = true;
    src.kills = {1, 2, 3};
    src.stamina = 9000000000LL;
    src.inventory = {{"hp", 10}, {"mp", 20}};
    src.nickname = "svv-migr";

    auto body = serializeBytes(src);
    auto meta = captureTypeMeta<V1Player>(1);
    VersionSchemaRegistry reg;

    auto sv = spValueFromBytes(body, meta, reg);
    REQUIRE(sv.isObj());

    // 对象字段都存在
    auto const* obj = sv.obj();
    CHECK(obj->count("name") == 1);
    CHECK(obj->count("kills") == 1);
    CHECK(obj->count("inventory") == 1);
    // 可选字段有值
    CHECK(obj->at("nickname").isString());

    // 写回合应等于原字节
    auto back = bytesFromSpValue(sv, meta, reg);
    CHECK(back == body);

    // 再反序列化应还原原对象
    auto restored = deserializeBytes<V1Player>(back);
    CHECK(restored.name == src.name);
    CHECK(restored.level == src.level);
    CHECK(restored.score == src.score);
    CHECK(restored.active == src.active);
    CHECK(restored.kills == src.kills);
    CHECK(restored.stamina == src.stamina);
    CHECK(restored.inventory == src.inventory);
    CHECK(restored.nickname == src.nickname);
}

TEST_CASE("optional null round-trips through SpValue") {
    V1Player src;
    src.name = "silent";
    src.nickname.reset();   // 可选无值

    auto body = serializeBytes(src);
    auto meta = captureTypeMeta<V1Player>(1);
    VersionSchemaRegistry reg;

    auto sv = spValueFromBytes(body, meta, reg);
    CHECK(sv.obj()->at("nickname").isNull());

    auto back = bytesFromSpValue(sv, meta, reg);
    CHECK(back == body);
    auto restored = deserializeBytes<V1Player>(back);
    CHECK(restored.nickname.has_value() == false);
}

// ============ t3: migrate 双向迁移 ============
TEST_CASE("migrate old→new: add/remove/rename/type-convert/order") {
    V1Player src;
    src.name = "knight";
    src.level = 7;
    src.score = 3.75;         // f64 → i32(rank)：截断为 3
    src.active = true;        // 将被删除
    src.kills = {1, 2, 3};    // vector<i32> → vector<i64>
    src.stamina = 7;          // i64 → u32(power)
    src.inventory = {{"hp", 10}, {"mp", 20}};  // map 值 i32 → i64
    src.nickname = "bob";

    auto oldBody = serializeBytes(src);
    auto srcMeta = captureTypeMeta<V1Player>(1);
    auto dstMeta = captureTypeMeta<V2Player>(2);

    VersionConfig cfg;
    cfg.fieldRenames["score"] = "rank";      // 旧名 → 新名
    cfg.fieldRenames["stamina"] = "power";
    VersionSchemaRegistry reg;

    auto v = spValueFromBytes(oldBody, srcMeta, reg);
    auto r = migrate(v, srcMeta, dstMeta, cfg, reg);

    // 方向规则：dropped 应含 active（源端独占）
    CHECK((std::find(r.dropped.begin(), r.dropped.end(), "active") != r.dropped.end()));
    // filledDefault 应含 title（目标端新增）
    CHECK((std::find(r.filledDefault.begin(), r.filledDefault.end(), "title") != r.filledDefault.end()));

    auto const* out = r.value.obj();
    REQUIRE(out != nullptr);

    // 新增字段填默认值
    CHECK(out->at("title").isString());
    {
        std::string const* ts = std::get_if<std::string>(&out->at("title").data);
        REQUIRE(ts != nullptr);
        CHECK(*ts == "");
    }

    // 同名直通
    {
        std::string const* nm = std::get_if<std::string>(&out->at("name").data);
        REQUIRE(nm != nullptr);
        CHECK(*nm == "knight");
    }

    // 类型加宽：level i32→i64
    {
        int64_t lv = 0;
        REQUIRE(out->at("level").toI64(lv));
        CHECK(lv == 7);
    }

    // 改名+类型：score→rank (f64→i32 截断)
    {
        int64_t rank = 0;
        REQUIRE(out->at("rank").toI64(rank));
        CHECK(rank == 3);
    }

    // 改名+类型：stamina→power (i64→u32)
    {
        int64_t pw = 0;
        REQUIRE(out->at("power").toI64(pw));
        CHECK(pw == 7);
    }

    // 容器元素换算：kills i32→i64
    auto const* kills = out->at("kills").seq();
    CHECK(kills != nullptr);
    if (kills) {
        REQUIRE(kills->size() == 3);
        int64_t k0 = 0, k1 = 0, k2 = 0;
        REQUIRE((*kills)[0].toI64(k0));
        REQUIRE((*kills)[1].toI64(k1));
        REQUIRE((*kills)[2].toI64(k2));
        CHECK(k0 == 1);
        CHECK(k1 == 2);
        CHECK(k2 == 3);
    }

    // 映射值换算：每对 (key, value)，value 由 i32→i64
    auto const* invSeq = out->at("inventory").seq();
    REQUIRE(invSeq != nullptr);
    REQUIRE(invSeq->size() == 2);
    CHECK((*invSeq)[0].isSeq());
    CHECK((*invSeq)[1].isSeq());
    if (invSeq->size() == 2) {
        auto const* pair0 = (*invSeq)[0].seq();
        auto const* pair1 = (*invSeq)[1].seq();
        REQUIRE(pair0 != nullptr);
        REQUIRE(pair1 != nullptr);
        REQUIRE(pair0->size() == 2);
        REQUIRE(pair1->size() == 2);
        int64_t hv0 = 0, hv1 = 0;
        REQUIRE((*pair0)[1].toI64(hv0));
        REQUIRE((*pair1)[1].toI64(hv1));
        CHECK(hv0 == 10);
        CHECK(hv1 == 20);
    }

    // 可选值保持
    {
        std::string const* nick = std::get_if<std::string>(&out->at("nickname").data);
        REQUIRE(nick != nullptr);
        CHECK(*nick == "bob");
    }

    // 新布局字节可被 V2Player 反序列化且值正确
    auto newBody = bytesFromSpValue(r.value, dstMeta, reg);
    auto p2 = deserializeBytes<V2Player>(newBody);
    CHECK(p2.title == "");
    CHECK(p2.name == "knight");
    CHECK(p2.level == 7);
    CHECK(p2.rank == 3);
    CHECK(p2.power == 7);
    CHECK(p2.kills == (std::vector<i64>{1, 2, 3}));
    CHECK(p2.inventory == (std::map<std::string, i64>{{"hp", 10}, {"mp", 20}}));
    CHECK(p2.nickname == std::optional<std::string>("bob"));
}

TEST_CASE("migrate new→old (downgrade): reverse direction rules") {
    V2Player src;
    src.title = "knight2";
    src.name = "knight";
    src.level = 7;
    src.kills = {1, 2, 3};
    src.rank = 3;
    src.power = 7;
    src.inventory = {{"hp", 10}, {"mp", 20}};
    src.nickname = "bob";

    auto newBody = serializeBytes(src);
    auto srcMeta = captureTypeMeta<V2Player>(2);
    auto dstMeta = captureTypeMeta<V1Player>(1);

    VersionConfig cfg;
    cfg.fieldRenames["score"] = "rank";
    cfg.fieldRenames["stamina"] = "power";
    VersionSchemaRegistry reg;

    auto v = spValueFromBytes(newBody, srcMeta, reg);
    auto r = migrate(v, srcMeta, dstMeta, cfg, reg);

    // 反向：title(新端独占)被丢弃；active(旧端新增)填默认 false
    CHECK((std::find(r.dropped.begin(), r.dropped.end(), "title") != r.dropped.end()));
    CHECK((std::find(r.filledDefault.begin(), r.filledDefault.end(), "active") != r.filledDefault.end()));

    auto const* out = r.value.obj();
    REQUIRE(out != nullptr);
    int64_t lv = 0;
    REQUIRE(out->at("level").toI64(lv));
    CHECK(lv == 7);
    // rank(v2)→score(v1)：i32→f64
    double sc = 0.0;
    REQUIRE(out->at("score").toF64(sc));
    CHECK(sc == 3.0);
    // power(v2)→stamina(v1)
    REQUIRE(out->at("stamina").toI64(lv));
    CHECK(lv == 7);
    // active 填默认 false
    CHECK(out->at("active").isBool());
    bool const* act = std::get_if<bool>(&out->at("active").data);
    REQUIRE(act != nullptr);
    CHECK(*act == false);

    auto oldBody = bytesFromSpValue(r.value, dstMeta, reg);
    auto p1 = deserializeBytes<V1Player>(oldBody);
    CHECK(p1.name == "knight");
    CHECK(p1.level == 7);
    CHECK(p1.score == 3.0);
    CHECK(p1.active == false);
    CHECK(p1.stamina == 7);
    CHECK(p1.kills == (std::vector<i32>{1, 2, 3}));
    CHECK(p1.nickname == std::optional<std::string>("bob"));
}

TEST_CASE("previewMigration reports dropped and filled-default fields") {
    auto srcMeta = captureTypeMeta<V1Player>(1);
    auto dstMeta = captureTypeMeta<V2Player>(2);
    VersionConfig cfg;
    cfg.fieldRenames["score"] = "rank";
    cfg.fieldRenames["stamina"] = "power";

    auto prev = previewMigration(srcMeta, dstMeta, cfg);
    CHECK((std::find(prev.dropped.begin(), prev.dropped.end(), "active") != prev.dropped.end()));
    CHECK((std::find(prev.filledDefault.begin(), prev.filledDefault.end(), "title") != prev.filledDefault.end()));
}

// ============ t4: 数据头 pack/unpack ============
TEST_CASE("packRecord/unpackRecord round-trips header and body") {
    std::vector<uint8_t> body = {1, 2, 3, 4, 5};
    auto rec = packRecord(0x12345678, 2, body);

    auto v = unpackRecord(rec);
    CHECK(v.header.magic == VERSION_MAGIC);
    CHECK(v.header.formatVer == StreamPunkVer);
    CHECK(v.header.typeID == 0x12345678);
    CHECK(v.header.structVer == 2);
    CHECK(std::vector<uint8_t>(v.body.begin(), v.body.end()) == body);
}

TEST_CASE("unpackRecord on tabular garbage throws") {
    std::vector<uint8_t> garbage(16, 0);
    bool ok = false;
    try {
        (void)unpackRecord(garbage);
    } catch (sp_version::SpVersionError const&) {
        ok = true;   // 确认抛出的正是 SpVersionError
    } catch (...) {
    }
    CHECK(ok);
}

} // TEST_SUITE("VersionEvolution")

// ============================================================
// 第二阶段：正式化发布（指纹 / 发布锁 / 血缘校验 / 自动 diff）
// ============================================================
TEST_SUITE("VersionPublish") {

// ============ t1: 结构指纹 ============
TEST_CASE("fingerprint is deterministic") {
    auto a = captureTypeMeta<V1Player>(1);
    auto b = captureTypeMeta<V1Player>(1);
    CHECK(computeFingerprint(a) == computeFingerprint(b));
}

TEST_CASE("fingerprint excludes default values") {
    // FpA/FpB 结构相同、默认值不同 → 指纹相同
    CHECK(computeFingerprint(captureTypeMeta<FpA>(1)) == computeFingerprint(captureTypeMeta<FpB>(1)));
}

TEST_CASE("fingerprint differs when structure differs") {
    // V1 vs V2：改名/增删/类型变化 → 指纹不同
    CHECK(computeFingerprint(captureTypeMeta<V1Player>(1)) != computeFingerprint(captureTypeMeta<V2Player>(2)));
    // 删字段（V1PlayerTampered 少 active）→ 指纹不同
    CHECK(computeFingerprint(captureTypeMeta<V1Player>(1)) != computeFingerprint(captureTypeMeta<V1PlayerTampered>(1)));
    // 加字段（V1PlayerExtended 多 extra）→ 指纹不同
    CHECK(computeFingerprint(captureTypeMeta<V1Player>(1)) != computeFingerprint(captureTypeMeta<V1PlayerExtended>(1)));
}

// ============ t2: 发布锁 ============
TEST_CASE("publish lock: same fingerprint re-publish is idempotent") {
    VersionSchemaRegistry reg;
    auto const& v1  = publishTypeMeta<V1Player>(reg, 1);
    auto const& v1b = publishTypeMeta<V1Player>(reg, 1);
    CHECK(v1b.fingerprint == v1.fingerprint);
    CHECK(reg.size() == 1);
}

TEST_CASE("publish lock: different fingerprint on re-publish throws") {
    VersionSchemaRegistry reg;
    publishTypeMeta<V1Player>(reg, 1);
    TypeVersion tv;
    tv.meta = captureTypeMeta<V1Player>(1);
    tv.meta.fields[0].name = "tampered_name";   // 手滑改了已发布定义
    tv.fingerprint = computeFingerprint(tv.meta);
    bool threw = false;
    try {
        reg.publish(std::move(tv));
    } catch (sp_version::SpVersionError const&) {
        threw = true;
    }
    CHECK(threw);
}

// ============ t3: 血缘校验 + 父版本要求 + 分级 ============
TEST_CASE("publish v2 requires an archived parent") {
    VersionSchemaRegistry reg;
    publishTypeMeta<V1Player>(reg, 1);
    // 伪造一个不在归档里的父版本（指纹对不上归档）
    TypeVersion fake;
    fake.meta = captureTypeMeta<V1Player>(1);
    fake.fingerprint = computeFingerprint(fake.meta) ^ 0xDEADBEEF;
    bool threw = false;
    try {
        publishTypeMeta<V2Player>(reg, 2, &fake);
    } catch (sp_version::SpVersionError const&) {
        threw = true;
    }
    CHECK(threw);
}

TEST_CASE("parent tampered breaking → Error blocks publish") {
    VersionSchemaRegistry reg;
    auto const& v1 = publishTypeMeta<V1Player>(reg, 1);
    bool threw = false;
    try {
        // PrevT=V1PlayerTampered 模拟"V1 定义被删了 active"
        publishTypeMeta<V2Player, V1PlayerTampered>(reg, 2, &v1,
            ChangeList{ .renames = {{"score", "rank"}, {"stamina", "power"}} },
            VerificationPolicy::Error);
    } catch (sp_version::SpVersionError const&) {
        threw = true;
    }
    CHECK(threw);
}

TEST_CASE("parent tampered safe → Warning passes") {
    VersionSchemaRegistry reg;
    auto const& v1 = publishTypeMeta<V1Player>(reg, 1);
    // PrevT=V1PlayerExtended 模拟"V1 定义被加了 extra"（安全方向）
    auto const& v2 = publishTypeMeta<V2Player, V1PlayerExtended>(reg, 2, &v1,
        ChangeList{ .renames = {{"score", "rank"}, {"stamina", "power"}} },
        VerificationPolicy::Warning);
    CHECK(v2.fingerprint != 0);
    CHECK(v2.prevFingerprint == v1.fingerprint);
}

TEST_CASE("parent untouched → publish succeeds with lineage") {
    VersionSchemaRegistry reg;
    auto const& v1 = publishTypeMeta<V1Player>(reg, 1);
    auto const& v2 = publishTypeMeta<V2Player, V1Player>(reg, 2, &v1,
        ChangeList{ .renames = {{"score", "rank"}, {"stamina", "power"}} });
    CHECK(v2.prevFingerprint == v1.fingerprint);
    CHECK(reg.size() == 2);
}

// ============ t4: 自动 diff + migrate 从 changes 提取改名 ============
TEST_CASE("publish v2 auto-diffs changes into metadata") {
    VersionSchemaRegistry reg;
    auto const& v1 = publishTypeMeta<V1Player>(reg, 1);
    auto const& v2 = publishTypeMeta<V2Player, V1Player>(reg, 2, &v1,
        ChangeList{ .renames = {{"score", "rank"}, {"stamina", "power"}} });

    bool hasAddedTitle = false, hasRemovedActive = false;
    bool hasRenamedScore = false, hasTypeLevel = false, hasTypeKills = false;
    for (auto const& c : v2.changes) {
        if (c.kind == FieldChange::Kind::Added && c.name == "title") hasAddedTitle = true;
        if (c.kind == FieldChange::Kind::Removed && c.name == "active") hasRemovedActive = true;
        if (c.kind == FieldChange::Kind::Renamed && c.oldName == "score" && c.name == "rank") hasRenamedScore = true;
        if (c.kind == FieldChange::Kind::TypeChanged && c.name == "level") hasTypeLevel = true;
        if (c.kind == FieldChange::Kind::TypeChanged && c.name == "kills") hasTypeKills = true;
    }
    CHECK(hasAddedTitle);
    CHECK(hasRemovedActive);
    CHECK(hasRenamedScore);
    CHECK(hasTypeLevel);
    CHECK(hasTypeKills);
}

TEST_CASE("migrate uses renames from published changes (forward + downgrade)") {
    VersionSchemaRegistry reg;
    auto const& v1 = publishTypeMeta<V1Player>(reg, 1);
    auto const& v2 = publishTypeMeta<V2Player, V1Player>(reg, 2, &v1,
        ChangeList{ .renames = {{"score", "rank"}, {"stamina", "power"}} });

    V1Player src;
    src.name = "knight";
    src.level = 7;
    src.score = 3.75;
    src.active = true;
    src.kills = {1, 2, 3};
    src.stamina = 7;
    src.inventory = {{"hp", 10}};
    src.nickname = "bob";
    auto oldBody = serializeBytes(src);

    // 正向：v1 → v2，无需手动 cfg
    auto v = spValueFromBytes(oldBody, v1.meta, reg);
    auto r = migrate(v, v1, v2, reg);
    auto newBody = bytesFromSpValue(r.value, v2.meta, reg);
    auto p2 = deserializeBytes<V2Player>(newBody);
    CHECK(p2.rank == 3);        // score→rank 自动改名
    CHECK(p2.power == 7);       // stamina→power 自动改名
    CHECK(p2.title == "");      // 新增填默认
    CHECK(p2.name == "knight");
    CHECK(p2.kills == (std::vector<i64>{1, 2, 3}));

    // 降级：v2 → v1，从 v2.changes 反向提取改名
    auto vv = spValueFromBytes(newBody, v2.meta, reg);
    auto rr = migrate(vv, v2, v1, reg);
    auto oldBody2 = bytesFromSpValue(rr.value, v1.meta, reg);
    auto p1 = deserializeBytes<V1Player>(oldBody2);
    CHECK(p1.score == 3.0);     // rank→score 自动反向改名
    CHECK(p1.stamina == 7);     // power→stamina
    CHECK(p1.active == false);  // 被删字段重新填默认
    CHECK(p1.name == "knight");
}

} // TEST_SUITE("VersionPublish")

// ============================================================
// 结构指纹 + Framed 记录
// ============================================================
TEST_SUITE("FramedRecord") {

template<typename T>
std::string serializeFramedBytes(T const& obj) {
    std::stringstream ss(std::ios::in | std::ios::out | std::ios::binary);
    O out(ss);
    writeFramed(out, obj);
    return ss.str();
}

TEST_CASE("结构指纹：同结构稳定，结构变化可区分") {
    CHECK(structureFingerprint<V1Player>() == structureFingerprint<V1Player>());
    CHECK(structureFingerprint<V1Player>() != structureFingerprint<V2Player>());
    CHECK(structureFingerprint<V1Player>() != structureFingerprint<V1PlayerTampered>());
    CHECK(structureFingerprint<V1Player>() != structureFingerprint<V1PlayerExtended>());
    // 默认值不参与指纹：同字段名/类型/顺序的 FpA 与 FpB 指纹一致
    CHECK(structureFingerprint<FpA>() == structureFingerprint<FpB>());
}

TEST_CASE("Framed：同类型写入读取成功") {
    V1Player p;
    p.name = "framed";
    p.level = 12;
    p.score = 3.5;
    p.active = true;

    auto bytes = serializeFramedBytes(p);
    std::stringstream ss(std::ios::in | std::ios::out | std::ios::binary);
    ss.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    ss.seekg(0);

    V1Player q;
    I in(ss);
    readFramed(in, q);
    CHECK(q.name == p.name);
    CHECK(q.level == p.level);
    CHECK(q.score == p.score);
    CHECK(q.active == p.active);
}

TEST_CASE("Framed：结构指纹被篡改时抛异常") {
    V1Player p;
    p.name = "tampered";
    auto bytes = serializeFramedBytes(p);
    REQUIRE(bytes.size() > 18);
    bytes[10] = static_cast<char>(bytes[10] ^ 0xFF);   // 破坏 fingerprint 首字节

    std::stringstream ss(std::ios::in | std::ios::out | std::ios::binary);
    ss.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    ss.seekg(0);

    V1Player q;
    I in(ss);
    CHECK_THROWS_AS(readFramed(in, q), sp::SpDataError);
}

TEST_CASE("Framed：类型 ID 不匹配时抛异常") {
    V1Player p;
    p.name = "wrong-type";
    auto bytes = serializeFramedBytes(p);

    std::stringstream ss(std::ios::in | std::ios::out | std::ios::binary);
    ss.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    ss.seekg(0);

    V2Player q;
    I in(ss);
    CHECK_THROWS_AS(readFramed(in, q), sp::SpDataError);
}

TEST_CASE("兼容性：未加 Framed 头的旧数据仍可直接读取") {
    V1Player p;
    p.name = "legacy";
    p.level = 7;

    std::stringstream ss(std::ios::in | std::ios::out | std::ios::binary);
    {
        O out(ss);
        out << p;
    }

    V1Player q;
    I in(ss);
    in >> q;
    CHECK(q.name == "legacy");
    CHECK(q.level == 7);
}

} // TEST_SUITE("FramedRecord")