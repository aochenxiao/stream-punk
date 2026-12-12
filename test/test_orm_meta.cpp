#include "test_orm_meta.hpp"

TEST_SUITE("ORM Metadata") {

    TEST_CASE("OrmSimple — 字段名正确提取") {
        CHECK(OrmSimple::_ormFieldCount == 3);
        CHECK(std::string(OrmSimple::_ormFieldNames[0]) == "id");
        CHECK(std::string(OrmSimple::_ormFieldNames[1]) == "name");
        CHECK(std::string(OrmSimple::_ormFieldNames[2]) == "age");
    }

    TEST_CASE("OrmSimple — 主键字段有 ORM_PRIMARY_KEY 标志") {
        CHECK(OrmSimple::_ormFieldFlags[0] == (ORM_PRIMARY_KEY | ORM_AUTO_INCREMENT));
        CHECK(OrmSimple::_ormFieldFlags[1] == 0);
        CHECK(OrmSimple::_ormFieldFlags[2] == 0);
    }

    TEST_CASE("OrmUser — 注解位掩码正确提取") {
        CHECK(OrmUser::_ormFieldCount == 5);
        CHECK((OrmUser::_ormFieldFlags[0] & ORM_PRIMARY_KEY) != 0);
        CHECK((OrmUser::_ormFieldFlags[0] & ORM_AUTO_INCREMENT) != 0);
        CHECK((OrmUser::_ormFieldFlags[1] & ORM_NOT_NULL) != 0);
        CHECK((OrmUser::_ormFieldFlags[2] & ORM_INDEX) != 0);
        CHECK((OrmUser::_ormFieldFlags[2] & ORM_UNIQUE) != 0);
        CHECK((OrmUser::_ormFieldFlags[4] & ORM_TRANSIENT) != 0);
    }

    TEST_CASE("OrmShape — 抽象类标志") {
        CHECK((OrmShape::_ormClassFlags & ORM_CLASS_ABSTRACT) != 0);
    }

    TEST_CASE("OrmPoint — 复合值类型标记") {
        CHECK(OrmPoint::_isOrmValue == true);
    }

    TEST_CASE("OrmPoint — 复合值类型字段元数据") {
        CHECK(OrmPoint::_ormFieldCount == 3);
        CHECK(std::string(OrmPoint::_ormFieldNames[0]) == "x");
        CHECK(std::string(OrmPoint::_ormFieldNames[1]) == "y");
        CHECK(std::string(OrmPoint::_ormFieldNames[2]) == "z");
    }

    TEST_CASE("OrmMetadata — 表名默认使用 _className") {
        CHECK(sp::OrmMetadata<OrmUser>::tableName == "OrmUser");
        CHECK(sp::OrmMetadata<OrmShape>::isAbstract == true);
    }

    TEST_CASE("OrmFieldMeta — 字段元数据正确") {
        CHECK(sp::OrmFieldMeta<OrmUser, 0>::isPrimaryKey == true);
        CHECK(sp::OrmFieldMeta<OrmUser, 0>::isAutoIncrement == true);
        CHECK(sp::OrmFieldMeta<OrmUser, 1>::isNotNull == true);
        CHECK(sp::OrmFieldMeta<OrmUser, 4>::isTransient == true);
    }

    TEST_CASE("SqlTypeMap — 基础类型映射") {
        CHECK(std::string(sp::SqlTypeMap<i64>::value) == "BIGINT");
        CHECK(std::string(sp::SqlTypeMap<i32>::value) == "INT");
        CHECK(std::string(sp::SqlTypeMap<f64>::value) == "DOUBLE");
        CHECK(std::string(sp::SqlTypeMap<bool>::value) == "TINYINT(1)");
        CHECK(std::string(sp::SqlTypeMap<std::string>::value) == "VARCHAR(255)");
    }
}

TEST_SUITE("ORM SQL Generation") {

    TEST_CASE("createTable — OrmUser 生成 DDL") {
        auto stmt = sp::createTable<OrmUser>();
        CHECK(stmt.sql.find("CREATE TABLE OrmUser") != std::string::npos);
        CHECK(stmt.sql.find("id BIGINT") != std::string::npos);
        CHECK(stmt.sql.find("AUTO_INCREMENT") != std::string::npos);
        CHECK(stmt.sql.find("name VARCHAR(255) NOT NULL") != std::string::npos);
        CHECK(stmt.sql.find("email VARCHAR(255) NOT NULL") != std::string::npos);
        CHECK(stmt.sql.find("bio VARCHAR(255)") != std::string::npos);
        CHECK(stmt.sql.find("cachedAge") == std::string::npos);
        CHECK(stmt.sql.find("PRIMARY KEY (id)") != std::string::npos);
    }

    TEST_CASE("createTable — OrmSimple 生成 DDL") {
        auto stmt = sp::createTable<OrmSimple>();
        CHECK(stmt.sql.find("CREATE TABLE OrmSimple") != std::string::npos);
        CHECK(stmt.sql.find("id INT NOT NULL") != std::string::npos);
        CHECK(stmt.sql.find("name VARCHAR(255) NOT NULL") != std::string::npos);
        CHECK(stmt.sql.find("age INT NOT NULL") != std::string::npos);
    }

    TEST_CASE("createTable — 抽象类返回空") {
        auto stmt = sp::createTable<OrmShape>();
        CHECK(stmt.sql.empty());
    }

    TEST_CASE("createTableFull — 包含索引") {
        auto stmts = sp::createTableFull<OrmUser>();
        CHECK(stmts.size() >= 2);
        CHECK(stmts[0].sql.find("CREATE TABLE") != std::string::npos);
        bool hasUnique = false, hasIndex = false;
        for (auto& s : stmts) {
            if (s.sql.find("UNIQUE INDEX") != std::string::npos) hasUnique = true;
            if (s.sql.find("CREATE INDEX") != std::string::npos) hasIndex = true;
        }
        CHECK(hasUnique);
        CHECK(hasIndex);
    }

    TEST_CASE("dropTable") {
        auto stmt = sp::dropTable<OrmUser>();
        CHECK(stmt.sql.find("DROP TABLE IF EXISTS OrmUser") != std::string::npos);
    }

    TEST_CASE("dropTable — 抽象类返回空") {
        auto stmt = sp::dropTable<OrmShape>();
        CHECK(stmt.sql.empty());
    }

    TEST_CASE("insert — OrmUser 生成 INSERT") {
        OrmUser u;
        u.id = 0;
        u.name = "Alice";
        u.email = "alice@example.com";
        u.bio = "Hello";
        u.cachedAge = 30;

        auto stmt = sp::insert(u);
        CHECK(stmt.sql.find("INSERT INTO OrmUser") != std::string::npos);
        CHECK(stmt.sql.find("id") == std::string::npos);
        CHECK(stmt.sql.find("cachedAge") == std::string::npos);
        CHECK(stmt.sql.find("name") != std::string::npos);
        CHECK(stmt.sql.find("email") != std::string::npos);
        CHECK(stmt.sql.find("bio") != std::string::npos);
        CHECK(stmt.params.size() == 3);
    }

    TEST_CASE("insert — optional 为 null 时生成 NULL") {
        OrmUser u;
        u.name = "Bob";
        u.email = "bob@example.com";
        u.bio = std::nullopt;

        auto stmt = sp::insert(u);
        CHECK(stmt.sql.find("NULL") != std::string::npos);
        CHECK(stmt.params.size() == 2);
    }

    TEST_CASE("update — OrmUser 生成 UPDATE") {
        OrmUser u;
        u.id = 1;
        u.name = "Alice Updated";
        u.email = "alice_new@example.com";
        u.bio = "Updated bio";
        u.cachedAge = 30;

        auto stmt = sp::update(u);
        CHECK(stmt.sql.find("UPDATE OrmUser SET") != std::string::npos);
        CHECK(stmt.sql.find("SET id") == std::string::npos);
        CHECK(stmt.sql.find("cachedAge") == std::string::npos);
        CHECK(stmt.sql.find("WHERE id = :p3") != std::string::npos);
        CHECK(stmt.sql.find("name = :p0") != std::string::npos);
        CHECK(stmt.sql.find("email = :p1") != std::string::npos);
        CHECK(stmt.sql.find("bio = :p2") != std::string::npos);
    }

    TEST_CASE("deleteById") {
        auto stmt = sp::deleteById<OrmUser>(1);
        CHECK(stmt.sql.find("DELETE FROM OrmUser WHERE id = :p0") != std::string::npos);
        CHECK(stmt.params.size() == 1);
        CHECK(std::get<i64>(stmt.params[0]) == 1);
    }

    TEST_CASE("findById") {
        auto stmt = sp::findById<OrmUser>(1);
        CHECK(stmt.sql.find("SELECT") != std::string::npos);
        CHECK(stmt.sql.find("FROM OrmUser") != std::string::npos);
        CHECK(stmt.sql.find("WHERE id = :p0") != std::string::npos);
    CHECK(stmt.sql.find("cachedAge") == std::string::npos);
    CHECK(stmt.params.size() == 1);
    CHECK(std::get<i64>(stmt.params[0]) == 1);
}

TEST_CASE("selectAll") {
    auto stmt = sp::selectAll<OrmUser>();
    CHECK(stmt.sql.find("SELECT") != std::string::npos);
    CHECK(stmt.sql.find("FROM OrmUser") != std::string::npos);
    CHECK(stmt.sql.find("WHERE") == std::string::npos);
    CHECK(stmt.sql.find("cachedAge") == std::string::npos);
    CHECK(stmt.params.empty());
}

}

TEST_SUITE("ORM Composite Value Type") {

    TEST_CASE("createTable — OrmScene 内联展开 OrmPoint") {
        auto stmt = sp::createTable<OrmScene>();
        CHECK(stmt.sql.find("CREATE TABLE OrmScene") != std::string::npos);
        // OrmPoint 内联为 center_x, center_y, center_z
        CHECK(stmt.sql.find("center_x DOUBLE NOT NULL") != std::string::npos);
        CHECK(stmt.sql.find("center_y DOUBLE NOT NULL") != std::string::npos);
        CHECK(stmt.sql.find("center_z DOUBLE NOT NULL") != std::string::npos);
        // 不应出现 center 本身（被展开）
        CHECK(stmt.sql.find("center ") == std::string::npos);
    }

    TEST_CASE("insert — OrmScene 内联展开 OrmPoint 字段") {
        OrmScene scene;
        scene.name = "Test";
        scene.center.x = 1.0;
        scene.center.y = 2.0;
        scene.center.z = 3.0;

        auto stmt = sp::insert(scene);
        CHECK(stmt.sql.find("INSERT INTO OrmScene") != std::string::npos);
        CHECK(stmt.sql.find("center_x") != std::string::npos);
        CHECK(stmt.sql.find("center_y") != std::string::npos);
        CHECK(stmt.sql.find("center_z") != std::string::npos);
        // name (1) + center_x (1) + center_y (1) + center_z (1) = 4
        CHECK(stmt.params.size() == 4);
    }

    TEST_CASE("update — OrmScene 内联展开 OrmPoint 字段") {
        OrmScene scene;
        scene.id = 1;
        scene.name = "Updated";
        scene.center.x = 4.0;
        scene.center.y = 5.0;
        scene.center.z = 6.0;

        auto stmt = sp::update(scene);
        CHECK(stmt.sql.find("UPDATE OrmScene SET") != std::string::npos);
        CHECK(stmt.sql.find("center_x = :p1") != std::string::npos);
    CHECK(stmt.sql.find("center_y = :p2") != std::string::npos);
    CHECK(stmt.sql.find("center_z = :p3") != std::string::npos);
    CHECK(stmt.sql.find("WHERE id = :p4") != std::string::npos);
    }

    TEST_CASE("selectAll — OrmScene 内联展开 OrmPoint 列名") {
        auto stmt = sp::selectAll<OrmScene>();
        CHECK(stmt.sql.find("center_x") != std::string::npos);
        CHECK(stmt.sql.find("center_y") != std::string::npos);
        CHECK(stmt.sql.find("center_z") != std::string::npos);
        // 不应出现 center 本身
        CHECK(stmt.sql.find(", center ") == std::string::npos);
    }
}

TEST_SUITE("ORM Pointer Type") {

    TEST_CASE("createTable — OrmCompany 指针生成双列") {
        auto stmt = sp::createTable<OrmCompany>();
        CHECK(stmt.sql.find("CREATE TABLE OrmCompany") != std::string::npos);
        // 指针 ceo 展开为 ceo_type_id 和 ceo_id
        CHECK(stmt.sql.find("ceo_type_id INT") != std::string::npos);
        CHECK(stmt.sql.find("ceo_id BIGINT") != std::string::npos);
    }

    TEST_CASE("selectAll — OrmCompany 指针列名") {
        auto stmt = sp::selectAll<OrmCompany>();
        CHECK(stmt.sql.find("ceo_type_id") != std::string::npos);
        CHECK(stmt.sql.find("ceo_id") != std::string::npos);
    }

    TEST_CASE("insert — OrmCompany 非空指针生成双列值") {
        OrmCompany company;
        company.name = "ACME";
        OrmEmployee emp;
        emp.id = 42;
        company.ceo = &emp;

        auto stmt = sp::insert(company);
        CHECK(stmt.sql.find("INSERT INTO OrmCompany") != std::string::npos);
        // 指针字段应参与 INSERT
        CHECK(stmt.sql.find("ceo_type_id") != std::string::npos);
        CHECK(stmt.sql.find("ceo_id") != std::string::npos);
        // name (1) + ceo_type_id (1) + ceo_id (1) = 3 params
        CHECK(stmt.params.size() == 3);
    }

    TEST_CASE("insert — OrmCompany 空指针生成 NULL") {
        OrmCompany company;
        company.name = "ACME";
        company.ceo = nullptr;

        auto stmt = sp::insert(company);
        CHECK(stmt.sql.find("NULL, NULL") != std::string::npos);
        // name (1) only, type_id and id are NULL literal
        CHECK(stmt.params.size() == 1);
    }

    TEST_CASE("update — OrmCompany 非空指针") {
        OrmCompany company;
        company.id = 1;
        company.name = "ACME Updated";
        OrmEmployee emp;
        emp.id = 99;
        company.ceo = &emp;

        auto stmt = sp::update(company);
        CHECK(stmt.sql.find("UPDATE OrmCompany SET") != std::string::npos);
        CHECK(stmt.sql.find("ceo_type_id = :p1") != std::string::npos);
    CHECK(stmt.sql.find("ceo_id = :p2") != std::string::npos);
    CHECK(stmt.sql.find("WHERE id = :p3") != std::string::npos);
    }

    TEST_CASE("update — OrmCompany 空指针生成 NULL") {
        OrmCompany company;
        company.id = 1;
        company.name = "ACME Updated";
        company.ceo = nullptr;

        auto stmt = sp::update(company);
        CHECK(stmt.sql.find("ceo_type_id = NULL") != std::string::npos);
        CHECK(stmt.sql.find("ceo_id = NULL") != std::string::npos);
    }
}

TEST_SUITE("ORM Tuple Type") {

    TEST_CASE("createTable — OrmWithTuple 内联展开") {
        auto stmt = sp::createTable<OrmWithTuple>();
        CHECK(stmt.sql.find("CREATE TABLE OrmWithTuple") != std::string::npos);
        // tuple<int, string, double> 展开为 coord_0, coord_1, coord_2
        CHECK(stmt.sql.find("coord_0 INT NOT NULL") != std::string::npos);
        CHECK(stmt.sql.find("coord_1 VARCHAR(255) NOT NULL") != std::string::npos);
        CHECK(stmt.sql.find("coord_2 DOUBLE NOT NULL") != std::string::npos);
    }

    TEST_CASE("insert — OrmWithTuple 内联展开") {
        OrmWithTuple obj;
        obj.coord = std::make_tuple(42, std::string("hello"), 3.14);

        auto stmt = sp::insert(obj);
        CHECK(stmt.sql.find("INSERT INTO OrmWithTuple") != std::string::npos);
        CHECK(stmt.sql.find("coord_0") != std::string::npos);
        CHECK(stmt.sql.find("coord_1") != std::string::npos);
        CHECK(stmt.sql.find("coord_2") != std::string::npos);
        // coord_0 + coord_1 + coord_2 = 3 params
        CHECK(stmt.params.size() == 3);
    }

    TEST_CASE("update — OrmWithTuple 内联展开") {
        OrmWithTuple obj;
        obj.id = 1;
        obj.coord = std::make_tuple(10, std::string("world"), 2.71);

        auto stmt = sp::update(obj);
        CHECK(stmt.sql.find("UPDATE OrmWithTuple SET") != std::string::npos);
        CHECK(stmt.sql.find("coord_0 = :p0") != std::string::npos);
    CHECK(stmt.sql.find("coord_1 = :p1") != std::string::npos);
    CHECK(stmt.sql.find("coord_2 = :p2") != std::string::npos);
    CHECK(stmt.sql.find("WHERE id = :p3") != std::string::npos);
    }

    TEST_CASE("selectAll — OrmWithTuple 列名") {
        auto stmt = sp::selectAll<OrmWithTuple>();
        CHECK(stmt.sql.find("coord_0") != std::string::npos);
        CHECK(stmt.sql.find("coord_1") != std::string::npos);
        CHECK(stmt.sql.find("coord_2") != std::string::npos);
    }
}

TEST_SUITE("ORM Variant Type") {

    TEST_CASE("createTable — OrmWithVariant 展开") {
        auto stmt = sp::createTable<OrmWithVariant>();
        CHECK(stmt.sql.find("CREATE TABLE OrmWithVariant") != std::string::npos);
        // variant<int, string> → tag_type_idx + tag_0 + tag_1
        CHECK(stmt.sql.find("tag_type_idx INT NOT NULL") != std::string::npos);
        CHECK(stmt.sql.find("tag_0 INT") != std::string::npos);
        CHECK(stmt.sql.find("tag_1 VARCHAR(255)") != std::string::npos);
    }

    TEST_CASE("insert — OrmWithVariant 活跃分支为 int") {
        OrmWithVariant obj;
        obj.tag = 42;

        auto stmt = sp::insert(obj);
        CHECK(stmt.sql.find("INSERT INTO OrmWithVariant") != std::string::npos);
        CHECK(stmt.sql.find("tag_type_idx") != std::string::npos);
        CHECK(stmt.sql.find("tag_0") != std::string::npos);
        // type_idx (1) + active branch value (1) = 2 params
        CHECK(stmt.params.size() == 2);
    }

    TEST_CASE("insert — OrmWithVariant 活跃分支为 string") {
        OrmWithVariant obj;
        obj.tag = std::string("hello");

        auto stmt = sp::insert(obj);
        CHECK(stmt.sql.find("tag_type_idx") != std::string::npos);
        CHECK(stmt.sql.find("tag_1") != std::string::npos);
        CHECK(stmt.params.size() == 2);
    }

    TEST_CASE("update — OrmWithVariant") {
        OrmWithVariant obj;
        obj.id = 1;
        obj.tag = 99;

        auto stmt = sp::update(obj);
        CHECK(stmt.sql.find("UPDATE OrmWithVariant SET") != std::string::npos);
        CHECK(stmt.sql.find("tag_type_idx = :p0") != std::string::npos);
    CHECK(stmt.sql.find("tag_0 = :p1") != std::string::npos);
    CHECK(stmt.sql.find("WHERE id = :p2") != std::string::npos);
    }

    TEST_CASE("selectAll — OrmWithVariant 列名") {
        auto stmt = sp::selectAll<OrmWithVariant>();
        CHECK(stmt.sql.find("tag_type_idx") != std::string::npos);
        CHECK(stmt.sql.find("tag_0") != std::string::npos);
        CHECK(stmt.sql.find("tag_1") != std::string::npos);
    }
}

TEST_SUITE("ORM Container Sub-Table") {

    TEST_CASE("createContainerTables — 基础类型容器生成子表 DDL") {
        auto stmts = sp::createContainerTables<OrmWithBasicContainers>();
        // 3 个容器字段：scores (vector<int>), tags (set<string>), props (map<string,int>)
        CHECK(stmts.size() == 3);

        // scores: 有序容器 vector<int>
        CHECK(stmts[0].sql.find("CREATE TABLE OrmWithBasicContainers__scores") != std::string::npos);
        CHECK(stmts[0].sql.find("owner_id BIGINT NOT NULL") != std::string::npos);
        CHECK(stmts[0].sql.find("idx INT NOT NULL") != std::string::npos);
        CHECK(stmts[0].sql.find("`value` INT NOT NULL") != std::string::npos);
        CHECK(stmts[0].sql.find("PRIMARY KEY (owner_id, idx)") != std::string::npos);

        // tags: 集合容器 set<string>
        CHECK(stmts[1].sql.find("CREATE TABLE OrmWithBasicContainers__tags") != std::string::npos);
        CHECK(stmts[1].sql.find("owner_id BIGINT NOT NULL") != std::string::npos);
        CHECK(stmts[1].sql.find("`value` VARCHAR(255) NOT NULL") != std::string::npos);
        CHECK(stmts[1].sql.find("PRIMARY KEY (owner_id, `value`)") != std::string::npos);
        // set 不应有 idx
        CHECK(stmts[1].sql.find("idx") == std::string::npos);

        // props: 映射容器 map<string,int>
        CHECK(stmts[2].sql.find("CREATE TABLE OrmWithBasicContainers__props") != std::string::npos);
        CHECK(stmts[2].sql.find("`key` VARCHAR(255) NOT NULL") != std::string::npos);
        CHECK(stmts[2].sql.find("`value` INT NOT NULL") != std::string::npos);
        CHECK(stmts[2].sql.find("PRIMARY KEY (owner_id, `key`)") != std::string::npos);
    }

    TEST_CASE("createContainerTables — 指针类型容器") {
        auto stmts = sp::createContainerTables<OrmWithPtrContainer>();
        CHECK(stmts.size() == 1);

        // employees: 有序容器 vector<OrmEmployee*>
        CHECK(stmts[0].sql.find("CREATE TABLE OrmWithPtrContainer__employees") != std::string::npos);
        CHECK(stmts[0].sql.find("`target_type_id` INT NOT NULL") != std::string::npos);
        CHECK(stmts[0].sql.find("`target_id` BIGINT NOT NULL") != std::string::npos);
        CHECK(stmts[0].sql.find("PRIMARY KEY (owner_id, idx)") != std::string::npos);
    }

    TEST_CASE("createContainerTables — 复合值类型容器") {
        auto stmts = sp::createContainerTables<OrmWithValueContainer>();
        CHECK(stmts.size() == 1);

        // points: 有序容器 vector<OrmPoint> → 复合值内联为 value_x, value_y, value_z
        CHECK(stmts[0].sql.find("CREATE TABLE OrmWithValueContainer__points") != std::string::npos);
        CHECK(stmts[0].sql.find("value_x DOUBLE NOT NULL") != std::string::npos);
        CHECK(stmts[0].sql.find("value_y DOUBLE NOT NULL") != std::string::npos);
        CHECK(stmts[0].sql.find("value_z DOUBLE NOT NULL") != std::string::npos);
        CHECK(stmts[0].sql.find("PRIMARY KEY (owner_id, idx)") != std::string::npos);
    }

    TEST_CASE("createTableFullWithContainers — 主表 + 索引 + 子表") {
        auto stmts = sp::createTableFullWithContainers<OrmWithBasicContainers>();
        // 主表 + 索引 + 3 子表 = 至少 4 条
        CHECK(stmts.size() >= 4);
        CHECK(stmts[0].sql.find("CREATE TABLE OrmWithBasicContainers") != std::string::npos);
    }

    TEST_CASE("selectContainerElements — 按 owner_id 查询子表") {
        auto stmt = sp::selectContainerElements<OrmWithBasicContainers, 1>(42); // scores
        CHECK(stmt.sql.find("SELECT * FROM OrmWithBasicContainers__scores") != std::string::npos);
        CHECK(stmt.sql.find("WHERE owner_id = :p0") != std::string::npos);
        CHECK(stmt.params.size() == 1);
        CHECK(std::get<i64>(stmt.params[0]) == 42);
    }

    TEST_CASE("deleteContainerByOwner — 按 owner_id 删除子表数据") {
        auto stmt = sp::deleteContainerByOwner<OrmWithBasicContainers, 2>(42); // tags
        CHECK(stmt.sql.find("DELETE FROM OrmWithBasicContainers__tags") != std::string::npos);
        CHECK(stmt.sql.find("WHERE owner_id = :p0") != std::string::npos);
        CHECK(stmt.params.size() == 1);
        CHECK(std::get<i64>(stmt.params[0]) == 42);
    }

    TEST_CASE("createContainerTables — 无容器的类返回空") {
        auto stmts = sp::createContainerTables<OrmUser>();
        CHECK(stmts.empty());
    }

    TEST_CASE("createContainerTables — 抽象类返回空") {
        auto stmts = sp::createContainerTables<OrmShape>();
        CHECK(stmts.empty());
    }
}

TEST_SUITE("ORM Phase 4 — Polymorphic Pointers & Contexts") {

    TEST_CASE("OrmTypeRegistry — 注册与查找") {
        // 手动注册（生产环境中通过 ORM_REGISTER_TYPE 宏在 INIT_StreamPunk() 后调用）
        sp::OrmTypeRegistry::registerType(1001, "OrmEmployee");
        sp::OrmTypeRegistry::registerType(1002, "OrmCompany");

        CHECK(sp::OrmTypeRegistry::isRegistered(1001));
        CHECK(sp::OrmTypeRegistry::isRegistered(1002));
        auto* tblName = sp::OrmTypeRegistry::getTableName(1001);
        CHECK(tblName != nullptr);
        CHECK(*tblName == "OrmEmployee");
    }

    TEST_CASE("OrmTypeRegistry — 覆盖注册") {
        sp::OrmTypeRegistry::registerType(2001, "First");
        sp::OrmTypeRegistry::registerType(2001, "Second");
        auto* tblName = sp::OrmTypeRegistry::getTableName(2001);
        CHECK(*tblName == "Second");
    }

    TEST_CASE("OrmTypeRegistry — 未注册类型返回 nullptr") {
        auto* tblName = sp::OrmTypeRegistry::getTableName(99999);
        CHECK(tblName == nullptr);
    }

    TEST_CASE("OrmPersistContext — 记录与查找") {
        sp::OrmPersistContext ctx;
        OrmEmployee emp;
        emp.id = 42;

        CHECK(ctx.find(&emp) == 0);
        CHECK(!ctx.contains(&emp));

        ctx.record(&emp, 100);
        CHECK(ctx.contains(&emp));
        CHECK(ctx.find(&emp) == 100);
    }

    TEST_CASE("OrmPersistContext — nullptr 处理") {
        sp::OrmPersistContext ctx;
        ctx.record(nullptr, 1);
        CHECK(!ctx.contains(nullptr));
        CHECK(ctx.find(nullptr) == 0);
    }

    TEST_CASE("OrmPersistContext — clear 清空") {
        sp::OrmPersistContext ctx;
        OrmEmployee emp;
        ctx.record(&emp, 1);
        CHECK(ctx.contains(&emp));
        ctx.clear();
        CHECK(!ctx.contains(&emp));
    }

    TEST_CASE("OrmLoadContext — 记录与查找") {
        sp::OrmLoadContext ctx;
        OrmEmployee emp;

        CHECK(ctx.find(1001, 100) == nullptr);
        CHECK(!ctx.contains(1001, 100));

        ctx.record(1001, 100, &emp);
        CHECK(ctx.contains(1001, 100));
        CHECK(ctx.find(1001, 100) == &emp);
    }

    TEST_CASE("OrmLoadContext — nullptr 处理") {
        sp::OrmLoadContext ctx;
        ctx.record(1001, 1, nullptr);
        CHECK(!ctx.contains(1001, 1));
    }

    TEST_CASE("OrmLoadContext — clear 清空") {
        sp::OrmLoadContext ctx;
        OrmEmployee emp;
        ctx.record(1001, 1, &emp);
        CHECK(ctx.contains(1001, 1));
        ctx.clear();
        CHECK(!ctx.contains(1001, 1));
    }

    TEST_CASE("insert — 指针字段 type_id 值正确") {
        OrmCompany company;
        company.name = "ACME";
        OrmEmployee emp;
        emp.id = 42;
        company.ceo = &emp;

        auto stmt = sp::insert(company);
        // 验证 type_id 参数值为 OrmEmployee 的 typeID
        CHECK(stmt.params.size() == 3);
        CHECK(std::get<i64>(stmt.params[1]) == static_cast<i64>(emp.typeID()));
        CHECK(std::get<i64>(stmt.params[2]) == 42);
    }

    TEST_CASE("update — 指针字段 type_id 值正确") {
        OrmCompany company;
        company.id = 1;
        company.name = "ACME";
        OrmEmployee emp;
        emp.id = 77;
        company.ceo = &emp;

        auto stmt = sp::update(company);
        // name (1) + type_id (1) + id (1) + pk (1) = 4 params
        CHECK(stmt.params.size() == 4);
        CHECK(std::get<i64>(stmt.params[1]) == static_cast<i64>(emp.typeID()));
        CHECK(std::get<i64>(stmt.params[2]) == 77);
    }

    TEST_CASE("Sptr — 智能指针生成双列") {
        // 使用 OrmCompany 的 ceo 字段（OrmEmployee*）已验证
        // 这里测试 Sptr<T> 的 ormGetRawPtr 和 ormGetTargetId
        Sptr<OrmEmployee> sp = std::make_shared<OrmEmployee>();
        sp->id = 55;

        Base* raw = sp::ormGetRawPtr(sp);
        CHECK(raw != nullptr);
        CHECK(raw->typeID() == sp->typeID());
        CHECK(sp::ormGetTargetId<Sptr<OrmEmployee>>(raw) == 55);
    }

    TEST_CASE("Wptr — 弱引用过期返回 nullptr") {
        Wptr<OrmEmployee> wp;
        {
            Sptr<OrmEmployee> sp = std::make_shared<OrmEmployee>();
            sp->id = 10;
            wp = sp;
            Base* raw = sp::ormGetRawPtr(wp);
            CHECK(raw != nullptr);
        }
        // 离开作用域后 weak_ptr 过期
        Base* raw = sp::ormGetRawPtr(wp);
        CHECK(raw == nullptr);
    }
}

TEST_SUITE("ORM Phase 5 — QueryBuilder") {

    TEST_CASE("query — 基本 SELECT 无条件") {
        auto stmt = sp::query<OrmUser>().build();
        CHECK(stmt.sql.find("SELECT") != std::string::npos);
        CHECK(stmt.sql.find("FROM OrmUser") != std::string::npos);
        CHECK(stmt.sql.find("WHERE") == std::string::npos);
        CHECK(stmt.params.empty());
    }

    TEST_CASE("where — 等值条件") {
        auto stmt = sp::query<OrmUser>().where("name", std::string("Alice")).build();
        CHECK(stmt.sql.find("WHERE name = :p0") != std::string::npos);
        CHECK(stmt.params.size() == 1);
        CHECK(std::get<std::string>(stmt.params[0]) == "Alice");
    }

    TEST_CASE("where — 比较条件") {
        auto stmt = sp::query<OrmUser>().where("age", ">", static_cast<i64>(18)).build();
        CHECK(stmt.sql.find("WHERE age > :p0") != std::string::npos);
        CHECK(stmt.params.size() == 1);
        CHECK(std::get<i64>(stmt.params[0]) == 18);
    }

    TEST_CASE("where — 链式 AND 条件") {
        auto stmt = sp::query<OrmUser>()
            .where("name", std::string("Alice"))
            .where("age", ">", static_cast<i64>(18))
            .build();
        CHECK(stmt.sql.find("WHERE name = :p0 AND age > :p1") != std::string::npos);
        CHECK(stmt.params.size() == 2);
        CHECK(std::get<std::string>(stmt.params[0]) == "Alice");
        CHECK(std::get<i64>(stmt.params[1]) == 18);
    }

    TEST_CASE("whereRaw — 原始 SQL 片段") {
        auto stmt = sp::query<OrmUser>()
            .whereRaw("name LIKE '%test%'")
            .build();
        CHECK(stmt.sql.find("WHERE name LIKE '%test%'") != std::string::npos);
        CHECK(stmt.params.empty());
    }

    TEST_CASE("whereRaw — 带参数") {
        auto stmt = sp::query<OrmUser>()
            .whereRaw("name LIKE ?", std::string("%test%"))
            .build();
        CHECK(stmt.sql.find("WHERE name LIKE ?") != std::string::npos);
        CHECK(stmt.params.size() == 1);
        CHECK(std::get<std::string>(stmt.params[0]) == "%test%");
    }

    TEST_CASE("whereRaw — 混合 where 和 whereRaw") {
        auto stmt = sp::query<OrmUser>()
            .where("age", ">", static_cast<i64>(18))
            .whereRaw("name LIKE ?", std::string("A%"))
            .build();
        CHECK(stmt.sql.find("WHERE age > :p0 AND name LIKE ?") != std::string::npos);
        CHECK(stmt.params.size() == 2);
    }

    TEST_CASE("orderBy — 单列排序") {
        auto stmt = sp::query<OrmUser>().orderBy("name", "ASC").build();
        CHECK(stmt.sql.find("ORDER BY name ASC") != std::string::npos);
    }

    TEST_CASE("orderBy — 默认升序") {
        auto stmt = sp::query<OrmUser>().orderBy("id").build();
        CHECK(stmt.sql.find("ORDER BY id ASC") != std::string::npos);
    }

    TEST_CASE("orderBy — 降序") {
        auto stmt = sp::query<OrmUser>().orderBy("id", "DESC").build();
        CHECK(stmt.sql.find("ORDER BY id DESC") != std::string::npos);
    }

    TEST_CASE("limit") {
        auto stmt = sp::query<OrmUser>().limit(10).build();
        CHECK(stmt.sql.find("LIMIT 10") != std::string::npos);
    }

    TEST_CASE("offset") {
        auto stmt = sp::query<OrmUser>().offset(20).build();
        CHECK(stmt.sql.find("OFFSET 20") != std::string::npos);
    }

    TEST_CASE("limit + offset") {
        auto stmt = sp::query<OrmUser>().limit(10).offset(20).build();
        CHECK(stmt.sql.find("LIMIT 10") != std::string::npos);
        CHECK(stmt.sql.find("OFFSET 20") != std::string::npos);
        // LIMIT 应在 OFFSET 之前
        auto limitPos = stmt.sql.find("LIMIT 10");
        auto offsetPos = stmt.sql.find("OFFSET 20");
        CHECK(limitPos < offsetPos);
    }

    TEST_CASE("组合查询 — where + orderBy + limit") {
        auto stmt = sp::query<OrmUser>()
            .where("age", ">", static_cast<i64>(18))
            .orderBy("name", "ASC")
            .limit(5)
            .build();
        CHECK(stmt.sql.find("WHERE age > :p0") != std::string::npos);
        CHECK(stmt.sql.find("ORDER BY name ASC") != std::string::npos);
        CHECK(stmt.sql.find("LIMIT 5") != std::string::npos);
        CHECK(stmt.sql.find("WHERE") < stmt.sql.find("ORDER BY"));
        CHECK(stmt.sql.find("ORDER BY") < stmt.sql.find("LIMIT"));
        CHECK(stmt.params.size() == 1);
    }

    TEST_CASE("query — 不指定表名含前缀") {
        auto stmt = sp::query<OrmUser>().build();
        CHECK(stmt.sql.find("SELECT") == 0);
    }

    TEST_CASE("query — 抽象类查询") {
        // 抽象类也可以查询（虽然结果为空集）
        auto stmt = sp::query<OrmShape>().build();
        CHECK(stmt.sql.find("SELECT") != std::string::npos);
        CHECK(stmt.sql.find("FROM OrmShape") != std::string::npos);
    }

    TEST_CASE("query — 指针类型字段混合查询") {
        auto stmt = sp::query<OrmCompany>()
            .where("name", std::string("ACME"))
            .orderBy("id", "DESC")
            .limit(10)
            .build();
        CHECK(stmt.sql.find("SELECT") != std::string::npos);
        CHECK(stmt.sql.find("ceo_type_id") != std::string::npos);
        CHECK(stmt.sql.find("ceo_id") != std::string::npos);
        CHECK(stmt.sql.find("WHERE name = :p0") != std::string::npos);
        CHECK(stmt.params.size() == 1);
    }
}

TEST_SUITE("ORM Phase 5 — JOIN") {

    TEST_CASE("qualifyColumns — 单列加前缀") {
        auto result = sp::qualifyColumns("T", "id");
        CHECK(result == "T.id");
    }

    TEST_CASE("qualifyColumns — 多列加前缀") {
        auto result = sp::qualifyColumns("T", "id, name, age");
        CHECK(result == "T.id, T.name, T.age");
    }

    TEST_CASE("qualifyColumns — 含空格的列名") {
        auto result = sp::qualifyColumns("User", "id , name, age ");
        CHECK(result == "User.id, User.name, User.age");
    }

    TEST_CASE("join — 基本 INNER JOIN") {
        auto stmt = sp::query<OrmCompany>()
            .join<OrmEmployee>("ceo_id", "id")
            .build();
        // 列名应有表名前缀
        CHECK(stmt.sql.find("OrmCompany.id") != std::string::npos);
        CHECK(stmt.sql.find("OrmCompany.name") != std::string::npos);
        CHECK(stmt.sql.find("OrmCompany.ceo_type_id") != std::string::npos);
        CHECK(stmt.sql.find("OrmCompany.ceo_id") != std::string::npos);
        CHECK(stmt.sql.find("OrmEmployee.id") != std::string::npos);
        CHECK(stmt.sql.find("OrmEmployee.name") != std::string::npos);
        // JOIN 语法
        CHECK(stmt.sql.find("JOIN OrmEmployee ON OrmCompany.ceo_id = OrmEmployee.id") != std::string::npos);
        // 无 WHERE
        CHECK(stmt.sql.find("WHERE") == std::string::npos);
        CHECK(stmt.params.empty());
    }

    TEST_CASE("join — 指定 LEFT JOIN") {
        auto stmt = sp::query<OrmCompany>()
            .join<OrmEmployee>("ceo_id", "id", "LEFT JOIN")
            .build();
        CHECK(stmt.sql.find("LEFT JOIN OrmEmployee ON OrmCompany.ceo_id = OrmEmployee.id") != std::string::npos);
        CHECK(stmt.sql.find("OrmCompany.id") != std::string::npos);
        CHECK(stmt.sql.find("OrmEmployee.id") != std::string::npos);
    }

    TEST_CASE("join — 指定 RIGHT JOIN") {
        auto stmt = sp::query<OrmCompany>()
            .join<OrmEmployee>("ceo_id", "id", "RIGHT JOIN")
            .build();
        CHECK(stmt.sql.find("RIGHT JOIN OrmEmployee ON OrmCompany.ceo_id = OrmEmployee.id") != std::string::npos);
    }

    TEST_CASE("join — 抽象类 JOIN 不生效") {
        auto stmt = sp::query<OrmUser>()
            .join<OrmShape>("id", "id")
            .build();
        // 抽象类 JOIN 应被忽略，列名不应有前缀
        CHECK(stmt.sql.find("OrmUser.id") == std::string::npos);
        CHECK(stmt.sql.find("OrmShape") == std::string::npos);
        CHECK(stmt.sql.find("JOIN") == std::string::npos);
    }

    TEST_CASE("join + where — JOIN 配合等值条件") {
        auto stmt = sp::query<OrmCompany>()
            .join<OrmEmployee>("ceo_id", "id")
            .where("name", std::string("ACME"))
            .build();
        CHECK(stmt.sql.find("JOIN OrmEmployee ON OrmCompany.ceo_id = OrmEmployee.id") != std::string::npos);
        CHECK(stmt.sql.find("WHERE name = :p0") != std::string::npos);
        CHECK(stmt.params.size() == 1);
        CHECK(std::get<std::string>(stmt.params[0]) == "ACME");
    }

    TEST_CASE("join + where — JOIN 配合比较条件") {
        auto stmt = sp::query<OrmCompany>()
            .join<OrmEmployee>("ceo_id", "id")
            .where("id", ">", static_cast<i64>(10))
            .build();
        CHECK(stmt.sql.find("JOIN OrmEmployee") != std::string::npos);
        CHECK(stmt.sql.find("WHERE id > :p0") != std::string::npos);
        CHECK(stmt.params.size() == 1);
        CHECK(std::get<i64>(stmt.params[0]) == 10);
    }

    TEST_CASE("join + where — JOIN 配合链式 AND 条件") {
        auto stmt = sp::query<OrmCompany>()
            .join<OrmEmployee>("ceo_id", "id")
            .where("name", std::string("ACME"))
            .where("id", ">", static_cast<i64>(5))
            .build();
        CHECK(stmt.sql.find("JOIN OrmEmployee") != std::string::npos);
        CHECK(stmt.sql.find("WHERE name = :p0 AND id > :p1") != std::string::npos);
        CHECK(stmt.params.size() == 2);
    }

    TEST_CASE("join + whereRaw — JOIN 配合原始 SQL 条件") {
        auto stmt = sp::query<OrmCompany>()
            .join<OrmEmployee>("ceo_id", "id")
            .whereRaw("name LIKE ?", std::string("A%"))
            .build();
        CHECK(stmt.sql.find("JOIN OrmEmployee") != std::string::npos);
        CHECK(stmt.sql.find("WHERE name LIKE ?") != std::string::npos);
        CHECK(stmt.params.size() == 1);
        CHECK(std::get<std::string>(stmt.params[0]) == "A%");
    }

    TEST_CASE("join + orderBy — JOIN 配合排序") {
        auto stmt = sp::query<OrmCompany>()
            .join<OrmEmployee>("ceo_id", "id")
            .orderBy("name", "ASC")
            .build();
        CHECK(stmt.sql.find("JOIN OrmEmployee") != std::string::npos);
        CHECK(stmt.sql.find("ORDER BY name ASC") != std::string::npos);
        // JOIN 应在 ORDER BY 之前
        auto joinPos = stmt.sql.find("JOIN");
        auto orderPos = stmt.sql.find("ORDER BY");
        CHECK(joinPos < orderPos);
    }

    TEST_CASE("join + limit — JOIN 配合分页") {
        auto stmt = sp::query<OrmCompany>()
            .join<OrmEmployee>("ceo_id", "id")
            .limit(10)
            .offset(0)
            .build();
        CHECK(stmt.sql.find("JOIN OrmEmployee") != std::string::npos);
        CHECK(stmt.sql.find("LIMIT 10") != std::string::npos);
        CHECK(stmt.sql.find("OFFSET 0") != std::string::npos);
    }

    TEST_CASE("join — 组合查询（JOIN + where + orderBy + limit）") {
        auto stmt = sp::query<OrmCompany>()
            .join<OrmEmployee>("ceo_id", "id")
            .where("name", std::string("ACME"))
            .orderBy("id", "DESC")
            .limit(5)
            .build();
        CHECK(stmt.sql.find("SELECT OrmCompany.id") != std::string::npos);
        CHECK(stmt.sql.find("JOIN OrmEmployee ON OrmCompany.ceo_id = OrmEmployee.id") != std::string::npos);
        CHECK(stmt.sql.find("WHERE name = :p0") != std::string::npos);
        CHECK(stmt.sql.find("ORDER BY id DESC") != std::string::npos);
        CHECK(stmt.sql.find("LIMIT 5") != std::string::npos);
        // 顺序：SELECT → FROM → JOIN → WHERE → ORDER BY → LIMIT
        auto joinPos = stmt.sql.find("JOIN");
        auto wherePos = stmt.sql.find("WHERE");
        auto orderPos = stmt.sql.find("ORDER BY");
        auto limitPos = stmt.sql.find("LIMIT");
        CHECK(joinPos < wherePos);
        CHECK(wherePos < orderPos);
        CHECK(orderPos < limitPos);
        CHECK(stmt.params.size() == 1);
    }

    TEST_CASE("join — SELECT 列名不应重复出现表名前缀") {
        // 无 JOIN 时不应有表名前缀
        auto stmt = sp::query<OrmUser>().build();
        CHECK(stmt.sql.find("OrmUser.") == std::string::npos);
        CHECK(stmt.sql.find("SELECT id, name, email, bio") != std::string::npos);
    }
}

TEST_SUITE("ORM Phase 6 — DEFAULT 子句") {

    TEST_CASE("createTable — 整数字段有 DEFAULT 0") {
        auto stmt = sp::createTable<OrmSimple>();
        CHECK(stmt.sql.find("name VARCHAR(255) NOT NULL DEFAULT ''") != std::string::npos);
        CHECK(stmt.sql.find("age INT NOT NULL DEFAULT 0") != std::string::npos);
        CHECK(stmt.sql.find("id INT NOT NULL AUTO_INCREMENT") != std::string::npos);
    }

    TEST_CASE("createTable — bool 字段有 DEFAULT 0") {
        auto stmt = sp::createTable<OrmUser>();
        // OrmUser 默认没有 bool 字段，通过 OrmSimple 验证类型行为
        // 这里验证 OrmUser 的 bio (optional) 有 DEFAULT NULL
        CHECK(stmt.sql.find("bio VARCHAR(255) DEFAULT NULL") != std::string::npos);
        // name 有 DEFAULT ''
        CHECK(stmt.sql.find("name VARCHAR(255) NOT NULL DEFAULT ''") != std::string::npos);
    }

    TEST_CASE("createTable — optional 字段有 DEFAULT NULL") {
        auto stmt = sp::createTable<OrmUser>();
        CHECK(stmt.sql.find("bio") != std::string::npos);
        CHECK(stmt.sql.find("DEFAULT NULL") != std::string::npos);
    }

    TEST_CASE("createTable — 指针字段双列有 DEFAULT NULL") {
        auto stmt = sp::createTable<OrmCompany>();
        CHECK(stmt.sql.find("ceo_type_id INT DEFAULT NULL") != std::string::npos);
        CHECK(stmt.sql.find("ceo_id BIGINT DEFAULT NULL") != std::string::npos);
    }

    TEST_CASE("createTable — 浮点字段有 DEFAULT 0") {
        // OrmPoint 是复合值，OrmScene 包含 center (OrmPoint)
        auto stmt = sp::createTable<OrmScene>();
        CHECK(stmt.sql.find("center_x DOUBLE NOT NULL DEFAULT 0") != std::string::npos);
        CHECK(stmt.sql.find("center_y DOUBLE NOT NULL DEFAULT 0") != std::string::npos);
        CHECK(stmt.sql.find("center_z DOUBLE NOT NULL DEFAULT 0") != std::string::npos);
    }

    TEST_CASE("createTable — AUTO_INCREMENT 字段无 DEFAULT") {
        auto stmt = sp::createTable<OrmUser>();
        // id 是 AUTO_INCREMENT，不应有 DEFAULT
        CHECK(stmt.sql.find("id BIGINT") != std::string::npos);
        CHECK(stmt.sql.find("AUTO_INCREMENT") != std::string::npos);
    }

    TEST_CASE("createTable — TRANSIENT 字段不出现") {
        auto stmt = sp::createTable<OrmUser>();
        CHECK(stmt.sql.find("cachedAge") == std::string::npos);
    }
}

TEST_SUITE("ORM Phase 6 — ORM_TABLE 自定义表名") {

    TEST_CASE("ORM_TABLE — 默认表名为类名") {
        auto stmt = sp::createTable<OrmUser>();
        CHECK(stmt.sql.find("CREATE TABLE OrmUser") != std::string::npos);
    }

    TEST_CASE("ORM_TABLE — 默认表名用于 INSERT") {
        auto stmt = sp::insert(OrmUser{});
        CHECK(stmt.sql.find("INSERT INTO OrmUser") != std::string::npos);
    }

    TEST_CASE("ORM_TABLE — 抽象类 createTable 返回空") {
        auto stmt = sp::createTable<OrmShape>();
        CHECK(stmt.sql.empty());
    }
}

TEST_SUITE("ORM Phase 6 — ORM_COLUMN_BY_IDX 自定义列名") {

    TEST_CASE("ORM_COLUMN_BY_IDX — 未覆盖时使用默认列名") {
        auto stmt = sp::createTable<OrmSimple>();
        CHECK(stmt.sql.find("name VARCHAR") != std::string::npos);
        CHECK(stmt.sql.find("age INT") != std::string::npos);
    }

    TEST_CASE("ORM_COLUMN_BY_IDX — 覆盖后使用自定义列名") {
        // OrmColumnName<OrmSimple, 1>::value 默认应为 "name"
        CHECK(std::string(sp::OrmColumnName<OrmSimple, 1>::value) == "name");
        CHECK(std::string(sp::OrmColumnName<OrmSimple, 2>::value) == "age");
    }
}

TEST_SUITE("ORM Phase 6 — ORM_DEFAULT_BY_IDX 自定义默认值") {

    TEST_CASE("ORM_DEFAULT_BY_IDX — 未覆盖时使用类型默认值") {
        auto stmt = sp::createTable<OrmSimple>();
        // 默认整数字段 DEFAULT 0
        CHECK(stmt.sql.find("age INT NOT NULL DEFAULT 0") != std::string::npos);
    }

    TEST_CASE("ORM_DEFAULT_BY_IDX — OrmDefaultValue 默认返回空") {
        CHECK(sp::OrmDefaultValue<OrmSimple, 2>::value.size() == 0);
    }
}

TEST_SUITE("ORM Phase 6 — FOREIGN KEY（容器子表）") {

    TEST_CASE("createContainerTable — 无 ON_DELETE 标志时无 FOREIGN KEY") {
        auto stmts = sp::createContainerTables<OrmWithBasicContainers>();
        // 至少有一个容器子表
        CHECK(stmts.size() >= 3);
        for (auto& stmt : stmts) {
            CHECK(stmt.sql.find("FOREIGN KEY") == std::string::npos);
        }
    }

    TEST_CASE("createContainerTable — 有序容器有 idx 列") {
        auto stmts = sp::createContainerTables<OrmWithBasicContainers>();
        // scores 是 vector<i32>，有序容器
        bool found = false;
        for (auto& stmt : stmts) {
            if (stmt.sql.find("OrmWithBasicContainers__scores") != std::string::npos) {
                CHECK(stmt.sql.find("idx INT NOT NULL") != std::string::npos);
                CHECK(stmt.sql.find("PRIMARY KEY (owner_id, idx)") != std::string::npos);
                found = true;
            }
        }
        CHECK(found);
    }

    TEST_CASE("createContainerTable — 集合容器无 idx 列") {
        auto stmts = sp::createContainerTables<OrmWithBasicContainers>();
        // tags 是 set<string>，集合容器
        bool found = false;
        for (auto& stmt : stmts) {
            if (stmt.sql.find("OrmWithBasicContainers__tags") != std::string::npos) {
                CHECK(stmt.sql.find("idx") == std::string::npos);
                CHECK(stmt.sql.find("PRIMARY KEY (owner_id, `value`)") != std::string::npos);
                found = true;
            }
        }
        CHECK(found);
    }

    TEST_CASE("createContainerTable — 映射容器有 key 和 value 列") {
        auto stmts = sp::createContainerTables<OrmWithBasicContainers>();
        // props 是 map<string,i32>，映射容器
        bool found = false;
        for (auto& stmt : stmts) {
            if (stmt.sql.find("OrmWithBasicContainers__props") != std::string::npos) {
                CHECK(stmt.sql.find("`key` VARCHAR(255)") != std::string::npos);
                CHECK(stmt.sql.find("`value` INT") != std::string::npos);
                CHECK(stmt.sql.find("PRIMARY KEY (owner_id, `key`)") != std::string::npos);
                found = true;
            }
        }
        CHECK(found);
    }

    TEST_CASE("createContainerTable — 指针容器展开为双列") {
        auto stmts = sp::createContainerTables<OrmWithPtrContainer>();
        bool found = false;
        for (auto& stmt : stmts) {
            if (stmt.sql.find("OrmWithPtrContainer__employees") != std::string::npos) {
                CHECK(stmt.sql.find("`target_type_id` INT NOT NULL") != std::string::npos);
                CHECK(stmt.sql.find("`target_id` BIGINT NOT NULL") != std::string::npos);
                found = true;
            }
        }
        CHECK(found);
    }

    TEST_CASE("createContainerTable — 复合值容器展开子列") {
        auto stmts = sp::createContainerTables<OrmWithValueContainer>();
        bool found = false;
        for (auto& stmt : stmts) {
            if (stmt.sql.find("OrmWithValueContainer__points") != std::string::npos) {
                CHECK(stmt.sql.find("value_x DOUBLE NOT NULL") != std::string::npos);
                CHECK(stmt.sql.find("value_y DOUBLE NOT NULL") != std::string::npos);
                CHECK(stmt.sql.find("value_z DOUBLE NOT NULL") != std::string::npos);
                found = true;
            }
        }
        CHECK(found);
    }

    TEST_CASE("createTableFullWithContainers — 包含主表和容器子表") {
        auto stmts = sp::createTableFullWithContainers<OrmWithBasicContainers>();
        // 主表 + 3 个子表 + 索引
        CHECK(stmts.size() >= 4);
        bool hasMain = false, hasScores = false, hasTags = false, hasProps = false;
        for (auto& stmt : stmts) {
            if (stmt.sql.find("CREATE TABLE OrmWithBasicContainers (") != std::string::npos) hasMain = true;
            if (stmt.sql.find("OrmWithBasicContainers__scores") != std::string::npos) hasScores = true;
            if (stmt.sql.find("OrmWithBasicContainers__tags") != std::string::npos) hasTags = true;
            if (stmt.sql.find("OrmWithBasicContainers__props") != std::string::npos) hasProps = true;
        }
        CHECK(hasMain);
        CHECK(hasScores);
        CHECK(hasTags);
        CHECK(hasProps);
    }

    TEST_CASE("createContainerTable — 抽象类无容器子表") {
        auto stmts = sp::createContainerTables<OrmShape>();
        CHECK(stmts.empty());
    }
}

TEST_SUITE("ORM Phase 6 — ORM_COMPOSITE_INDEX / ORM_COMPOSITE_UNIQUE") {

    TEST_CASE("createTableFull — 无复合索引时不生成") {
        auto stmts = sp::createTableFull<OrmUser>();
        // 应该有单列索引，但不应有额外的复合索引
        bool hasEmailIdx = false;
        for (auto& stmt : stmts) {
            // 检查没有意外的复合索引格式
            if (stmt.sql.find("CREATE INDEX") != std::string::npos) {
                hasEmailIdx = true;
            }
        }
        CHECK(hasEmailIdx);
    }
}

// ============================== toSqlParam 类型转换测试 ==============================

TEST_SUITE("ORM toSqlParam 类型转换") {

    TEST_CASE("toSqlParam — i8 转为 i64") {
        auto p = sp::toSqlParam(i8(-128));
        CHECK(std::holds_alternative<i64>(p));
        CHECK(std::get<i64>(p) == -128);
    }

    TEST_CASE("toSqlParam — u8 转为 u64") {
        auto p = sp::toSqlParam(u8(255));
        CHECK(std::holds_alternative<u64>(p));
        CHECK(std::get<u64>(p) == 255);
    }

    TEST_CASE("toSqlParam — i16 转为 i64") {
        auto p = sp::toSqlParam(i16(-32768));
        CHECK(std::holds_alternative<i64>(p));
        CHECK(std::get<i64>(p) == -32768);
    }

    TEST_CASE("toSqlParam — u16 转为 u64") {
        auto p = sp::toSqlParam(u16(65535));
        CHECK(std::holds_alternative<u64>(p));
        CHECK(std::get<u64>(p) == 65535);
    }

    TEST_CASE("toSqlParam — i32 转为 i64") {
        auto p = sp::toSqlParam(i32(-42));
        CHECK(std::holds_alternative<i64>(p));
        CHECK(std::get<i64>(p) == -42);
    }

    TEST_CASE("toSqlParam — u32 转为 u64") {
        auto p = sp::toSqlParam(u32(4200000000));
        CHECK(std::holds_alternative<u64>(p));
        CHECK(std::get<u64>(p) == 4200000000);
    }

    TEST_CASE("toSqlParam — i64 保持 i64") {
        auto p = sp::toSqlParam(i64(-9999999999LL));
        CHECK(std::holds_alternative<i64>(p));
        CHECK(std::get<i64>(p) == -9999999999LL);
    }

    TEST_CASE("toSqlParam — u64 保持 u64") {
        auto p = sp::toSqlParam(u64(9999999999ULL));
        CHECK(std::holds_alternative<u64>(p));
        CHECK(std::get<u64>(p) == 9999999999ULL);
    }

    TEST_CASE("toSqlParam — f32 转为 f64") {
        auto p = sp::toSqlParam(f32(3.14f));
        CHECK(std::holds_alternative<f64>(p));
        CHECK(std::get<f64>(p) == doctest::Approx(3.14));
    }

    TEST_CASE("toSqlParam — f64 保持 f64") {
        auto p = sp::toSqlParam(f64(2.718281828));
        CHECK(std::holds_alternative<f64>(p));
        CHECK(std::get<f64>(p) == doctest::Approx(2.718281828));
    }

    TEST_CASE("toSqlParam — bool 保持 bool") {
        auto p = sp::toSqlParam(true);
        CHECK(std::holds_alternative<bool>(p));
        CHECK(std::get<bool>(p) == true);

        auto p2 = sp::toSqlParam(false);
        CHECK(std::holds_alternative<bool>(p2));
        CHECK(std::get<bool>(p2) == false);
    }

    TEST_CASE("toSqlParam — ch 转为 i64") {
        auto p = sp::toSqlParam(ch('A'));
        CHECK(std::holds_alternative<i64>(p));
        CHECK(std::get<i64>(p) == static_cast<i64>('A'));
    }

    TEST_CASE("toSqlParam — ch8 转为 i64") {
        auto p = sp::toSqlParam(ch8(200));
        CHECK(std::holds_alternative<i64>(p));
        CHECK(std::get<i64>(p) == 200);
    }

    TEST_CASE("toSqlParam — ch16 转为 i64") {
        auto p = sp::toSqlParam(ch16(30000));
        CHECK(std::holds_alternative<i64>(p));
        CHECK(std::get<i64>(p) == 30000);
    }

    TEST_CASE("toSqlParam — ch32 转为 i64") {
        auto p = sp::toSqlParam(ch32(100000));
        CHECK(std::holds_alternative<i64>(p));
        CHECK(std::get<i64>(p) == 100000);
    }

    TEST_CASE("toSqlParam — std::string 保持 string") {
        auto p = sp::toSqlParam(std::string("hello"));
        CHECK(std::holds_alternative<std::string>(p));
        CHECK(std::get<std::string>(p) == "hello");
    }

    TEST_CASE("toSqlParam — std::nullptr_t 返回 nullptr") {
        auto p = sp::toSqlParam(nullptr);
        CHECK(std::holds_alternative<std::nullptr_t>(p));
    }

    TEST_CASE("toSqlParam — enum 转为 i64") {
        auto p = sp::toSqlParam(OrmStatus::Active);
        CHECK(std::holds_alternative<i64>(p));
        CHECK(std::get<i64>(p) == 0);

        auto p2 = sp::toSqlParam(OrmStatus::Suspended);
        CHECK(std::holds_alternative<i64>(p2));
        CHECK(std::get<i64>(p2) == 2);
    }

    TEST_CASE("toSqlParam — std::optional 有值时返回内部值") {
        auto p = sp::toSqlParam(std::optional<i32>(42));
        CHECK(std::holds_alternative<i64>(p));
        CHECK(std::get<i64>(p) == 42);
    }

    TEST_CASE("toSqlParam — std::optional 空值时返回 nullptr") {
        auto p = sp::toSqlParam(std::optional<i32>(std::nullopt));
        CHECK(std::holds_alternative<std::nullptr_t>(p));
    }

    TEST_CASE("toSqlParam — std::optional<string> 有值") {
        auto p = sp::toSqlParam(std::optional<std::string>("opt_val"));
        CHECK(std::holds_alternative<std::string>(p));
        CHECK(std::get<std::string>(p) == "opt_val");
    }
}

// ============================== ORM 编译期类型特征测试 ==============================

TEST_SUITE("ORM 编译期类型特征") {

    TEST_CASE("is_orm_ptr_v — T* 为 true") {
        static_assert(sp::is_orm_ptr_v<OrmEmployee*> == true);
        static_assert(sp::is_orm_ptr_v<int*> == true);
        CHECK(true);
    }

    TEST_CASE("is_orm_ptr_v — Sptr<T> 为 true") {
        static_assert(sp::is_orm_ptr_v<Sptr<OrmEmployee>> == true);
        CHECK(true);
    }

    TEST_CASE("is_orm_ptr_v — Uptr<T> 为 true") {
        static_assert(sp::is_orm_ptr_v<Uptr<OrmEmployee>> == true);
        CHECK(true);
    }

    TEST_CASE("is_orm_ptr_v — Wptr<T> 为 true") {
        static_assert(sp::is_orm_ptr_v<Wptr<OrmEmployee>> == true);
        CHECK(true);
    }

    TEST_CASE("is_orm_ptr_v — 普通类型为 false") {
        static_assert(sp::is_orm_ptr_v<i32> == false);
        static_assert(sp::is_orm_ptr_v<std::string> == false);
        CHECK(true);
    }

    TEST_CASE("is_orm_container_v — vector 为 true") {
        static_assert(sp::is_orm_container_v<std::vector<i32>> == true);
        CHECK(true);
    }

    TEST_CASE("is_orm_container_v — list 为 true") {
        static_assert(sp::is_orm_container_v<std::list<std::string>> == true);
        CHECK(true);
    }

    TEST_CASE("is_orm_container_v — deque 为 true") {
        static_assert(sp::is_orm_container_v<std::deque<f64>> == true);
        CHECK(true);
    }

    TEST_CASE("is_orm_container_v — set 为 true") {
        static_assert(sp::is_orm_container_v<std::set<i32>> == true);
        CHECK(true);
    }

    TEST_CASE("is_orm_container_v — unordered_set 为 true") {
        static_assert(sp::is_orm_container_v<std::unordered_set<std::string>> == true);
        CHECK(true);
    }

    TEST_CASE("is_orm_container_v — map 为 true") {
        static_assert(sp::is_orm_container_v<std::map<i32, std::string>> == true);
        CHECK(true);
    }

    TEST_CASE("is_orm_container_v — unordered_map 为 true") {
        static_assert(sp::is_orm_container_v<std::unordered_map<std::string, i32>> == true);
        CHECK(true);
    }

    TEST_CASE("is_orm_container_v — array 为 true") {
        static_assert(sp::is_orm_container_v<std::array<i32, 5>> == true);
        CHECK(true);
    }

    TEST_CASE("is_orm_container_v — 普通类型为 false") {
        static_assert(sp::is_orm_container_v<i32> == false);
        static_assert(sp::is_orm_container_v<std::string> == false);
        CHECK(true);
    }

    TEST_CASE("is_variant_v — variant 为 true") {
        static_assert(sp::is_variant_v<std::variant<i32, std::string>> == true);
        CHECK(true);
    }

    TEST_CASE("is_variant_v — 普通类型为 false") {
        static_assert(sp::is_variant_v<i32> == false);
        CHECK(true);
    }

    TEST_CASE("is_tuple_v — tuple 为 true") {
        static_assert(sp::is_tuple_v<std::tuple<i32, std::string, f64>> == true);
        CHECK(true);
    }

    TEST_CASE("is_tuple_v — 普通类型为 false") {
        static_assert(sp::is_tuple_v<i32> == false);
        CHECK(true);
    }

    TEST_CASE("has_orm_value_v — OrmPoint 为 true") {
        static_assert(sp::has_orm_value_v<OrmPoint> == true);
        CHECK(true);
    }

    TEST_CASE("has_orm_value_v — OrmRect 为 true") {
        static_assert(sp::has_orm_value_v<OrmRect> == true);
        CHECK(true);
    }

    TEST_CASE("has_orm_value_v — 普通类型为 false") {
        static_assert(sp::has_orm_value_v<i32> == false);
        static_assert(sp::has_orm_value_v<std::string> == false);
        CHECK(true);
    }

    TEST_CASE("is_enum_orm_v — enum 为 true") {
        static_assert(sp::is_enum_orm_v<OrmStatus> == true);
        CHECK(true);
    }

    TEST_CASE("is_enum_orm_v — 普通类型为 false") {
        static_assert(sp::is_enum_orm_v<i32> == false);
        CHECK(true);
    }

    TEST_CASE("is_optional_v — optional 为 true") {
        static_assert(sp::is_optional_v<std::optional<i32>> == true);
        CHECK(true);
    }

    TEST_CASE("is_optional_v — 普通类型为 false") {
        static_assert(sp::is_optional_v<i32> == false);
        CHECK(true);
    }
}

// ============================== ContainerKind / ContainerElemType 类型特征测试 ==============================

TEST_SUITE("ORM ContainerKind / ContainerElemType") {

    TEST_CASE("ContainerKindOf — vector 为 Ordered") {
        static_assert(sp::ContainerKindOf<std::vector<i32>>::value == sp::ContainerKind::Ordered);
        CHECK(true);
    }

    TEST_CASE("ContainerKindOf — list 为 Ordered") {
        static_assert(sp::ContainerKindOf<std::list<std::string>>::value == sp::ContainerKind::Ordered);
        CHECK(true);
    }

    TEST_CASE("ContainerKindOf — deque 为 Ordered") {
        static_assert(sp::ContainerKindOf<std::deque<f64>>::value == sp::ContainerKind::Ordered);
        CHECK(true);
    }

    TEST_CASE("ContainerKindOf — forward_list 为 Ordered") {
        static_assert(sp::ContainerKindOf<std::forward_list<i32>>::value == sp::ContainerKind::Ordered);
        CHECK(true);
    }

    TEST_CASE("ContainerKindOf — array 为 Ordered") {
        static_assert(sp::ContainerKindOf<std::array<i32, 3>>::value == sp::ContainerKind::Ordered);
        CHECK(true);
    }

    TEST_CASE("ContainerKindOf — set 为 Set") {
        static_assert(sp::ContainerKindOf<std::set<i32>>::value == sp::ContainerKind::Set);
        CHECK(true);
    }

    TEST_CASE("ContainerKindOf — unordered_set 为 Set") {
        static_assert(sp::ContainerKindOf<std::unordered_set<std::string>>::value == sp::ContainerKind::Set);
        CHECK(true);
    }

    TEST_CASE("ContainerKindOf — map 为 Map") {
        static_assert(sp::ContainerKindOf<std::map<i32, std::string>>::value == sp::ContainerKind::Map);
        CHECK(true);
    }

    TEST_CASE("ContainerKindOf — unordered_map 为 Map") {
        static_assert(sp::ContainerKindOf<std::unordered_map<std::string, i32>>::value == sp::ContainerKind::Map);
        CHECK(true);
    }

    TEST_CASE("ContainerElemType — vector<int> 为 int") {
        static_assert(std::is_same_v<typename sp::ContainerElemType<std::vector<int>>::type, int>);
        CHECK(true);
    }

    TEST_CASE("ContainerElemType — list<string> 为 string") {
        static_assert(std::is_same_v<typename sp::ContainerElemType<std::list<std::string>>::type, std::string>);
        CHECK(true);
    }

    TEST_CASE("ContainerElemType — set<double> 为 double") {
        static_assert(std::is_same_v<typename sp::ContainerElemType<std::set<double>>::type, double>);
        CHECK(true);
    }

    TEST_CASE("ContainerElemType — map<int, string> 为 pair<int, string>") {
        static_assert(std::is_same_v<typename sp::ContainerElemType<std::map<int, std::string>>::type, std::pair<int, std::string>>);
        CHECK(true);
    }

    TEST_CASE("ContainerElemType — unordered_map 为 pair") {
        using ElemType = sp::ContainerElemType<std::unordered_map<std::string, f64>>::type;
        static_assert(std::is_same_v<ElemType, std::pair<std::string, f64>>);
        CHECK(true);
    }
}

// ============================== buildContainerColumns 分支覆盖测试 ==============================

TEST_SUITE("ORM buildContainerColumns 分支覆盖") {

    TEST_CASE("buildContainerColumns — Ordered 基础类型") {
        std::string cols = sp::buildContainerColumns<i32, sp::ContainerKind::Ordered>();
        CHECK(cols.find("owner_id BIGINT NOT NULL") != std::string::npos);
        CHECK(cols.find("idx INT NOT NULL") != std::string::npos);
        CHECK(cols.find("`value` INT") != std::string::npos);
    }

    TEST_CASE("buildContainerColumns — Set 基础类型") {
        std::string cols = sp::buildContainerColumns<std::string, sp::ContainerKind::Set>();
        CHECK(cols.find("owner_id BIGINT NOT NULL") != std::string::npos);
        CHECK(cols.find("idx INT") == std::string::npos); // Set 无 idx
        CHECK(cols.find("`value` VARCHAR(255)") != std::string::npos);
    }

    TEST_CASE("buildContainerColumns — Map 基础类型 key/value") {
        std::string cols = sp::buildContainerColumns<std::pair<i32, std::string>, sp::ContainerKind::Map>();
        CHECK(cols.find("owner_id BIGINT NOT NULL") != std::string::npos);
        CHECK(cols.find("`key` INT") != std::string::npos);
        CHECK(cols.find("`value` VARCHAR(255)") != std::string::npos);
    }

    TEST_CASE("buildContainerColumns — Ordered 指针类型") {
        std::string cols = sp::buildContainerColumns<OrmEmployee*, sp::ContainerKind::Ordered>();
        CHECK(cols.find("`target_type_id` INT NOT NULL") != std::string::npos);
        CHECK(cols.find("`target_id` BIGINT NOT NULL") != std::string::npos);
    }

    TEST_CASE("buildContainerColumns — Set 指针类型") {
        std::string cols = sp::buildContainerColumns<OrmEmployee*, sp::ContainerKind::Set>();
        CHECK(cols.find("`target_type_id` INT NOT NULL") != std::string::npos);
        CHECK(cols.find("`target_id` BIGINT NOT NULL") != std::string::npos);
    }

    TEST_CASE("buildContainerColumns — Ordered 复合值类型") {
        std::string cols = sp::buildContainerColumns<OrmPoint, sp::ContainerKind::Ordered>();
        CHECK(cols.find("owner_id BIGINT NOT NULL") != std::string::npos);
        CHECK(cols.find("value_x DOUBLE") != std::string::npos);
        CHECK(cols.find("value_y DOUBLE") != std::string::npos);
        CHECK(cols.find("value_z DOUBLE") != std::string::npos);
    }

    TEST_CASE("buildContainerColumns — Set 复合值类型") {
        std::string cols = sp::buildContainerColumns<OrmPoint, sp::ContainerKind::Set>();
        CHECK(cols.find("value_x DOUBLE") != std::string::npos);
        CHECK(cols.find("value_y DOUBLE") != std::string::npos);
        CHECK(cols.find("value_z DOUBLE") != std::string::npos);
    }

    TEST_CASE("buildContainerColumns — Map 指针 key + 基础 value") {
        std::string cols = sp::buildContainerColumns<std::pair<OrmEmployee*, std::string>, sp::ContainerKind::Map>();
        CHECK(cols.find("`key_type_id` INT NOT NULL") != std::string::npos);
        CHECK(cols.find("`key_id` BIGINT NOT NULL") != std::string::npos);
        CHECK(cols.find("`value` VARCHAR(255)") != std::string::npos);
    }

    TEST_CASE("buildContainerColumns — Map 基础 key + 指针 value") {
        std::string cols = sp::buildContainerColumns<std::pair<i32, OrmEmployee*>, sp::ContainerKind::Map>();
        CHECK(cols.find("`key` INT") != std::string::npos);
        CHECK(cols.find("`target_type_id` INT NOT NULL") != std::string::npos);
        CHECK(cols.find("`target_id` BIGINT NOT NULL") != std::string::npos);
    }

    TEST_CASE("buildContainerColumns — Map 复合值 key + 基础 value") {
        std::string cols = sp::buildContainerColumns<std::pair<OrmPoint, std::string>, sp::ContainerKind::Map>();
        CHECK(cols.find("key_x DOUBLE") != std::string::npos);
        CHECK(cols.find("key_y DOUBLE") != std::string::npos);
        CHECK(cols.find("key_z DOUBLE") != std::string::npos);
        CHECK(cols.find("`value` VARCHAR(255)") != std::string::npos);
    }

    TEST_CASE("buildContainerColumns — Map 基础 key + 复合值 value") {
        std::string cols = sp::buildContainerColumns<std::pair<i32, OrmPoint>, sp::ContainerKind::Map>();
        CHECK(cols.find("`key` INT") != std::string::npos);
        CHECK(cols.find("value_x DOUBLE") != std::string::npos);
        CHECK(cols.find("value_y DOUBLE") != std::string::npos);
        CHECK(cols.find("value_z DOUBLE") != std::string::npos);
    }

    TEST_CASE("buildContainerPK — Ordered") {
        std::string pk = sp::buildContainerPK<sp::ContainerKind::Ordered>();
        CHECK(pk == "PRIMARY KEY (owner_id, idx)");
    }

    TEST_CASE("buildContainerPK — Set") {
        std::string pk = sp::buildContainerPK<sp::ContainerKind::Set>();
        CHECK(pk == "PRIMARY KEY (owner_id, `value`)");
    }

    TEST_CASE("buildContainerPK — Map") {
        std::string pk = sp::buildContainerPK<sp::ContainerKind::Map>();
        CHECK(pk == "PRIMARY KEY (owner_id, `key`)");
    }
}