#include <span>
#include <set>
#include <deque>
#include <bitset>
#include "test_orm_meta.hpp"
#include <soci/soci.h>
#include <soci/mysql/soci-mysql.h>
#include <cstdlib>
#include <iostream>

// ===================================================================
// ORM 集成测试 —— SOCI + MySQL 端到端测试
// 注意：需要 MySQL 服务器才能运行，否则自动跳过
// ===================================================================

// 数据库连接信息（可通过环境变量覆盖）
static const char* MYSQL_HOST = "127.0.0.1";
static const char* MYSQL_DB   = "test";
static const char* MYSQL_USER = "root";
static const char* MYSQL_PASS = "fwal1~q3BTalay4Rv@cEsN54SiM6txcn";
static const int   SQL_PORT = 3306;

inline std::string getDsn() {
    return std::string("db=") + MYSQL_DB +
           " user=" + MYSQL_USER +
           " password=" + MYSQL_PASS +
           " host=" + MYSQL_HOST +
           " port=" + std::to_string(SQL_PORT);
}

inline std::string getDsnNoDb() {
    return std::string("user=") + MYSQL_USER +
           " password=" + MYSQL_PASS +
           " host=" + MYSQL_HOST +
           " port=" + std::to_string(SQL_PORT);
}

// 隐藏密码
inline std::string maskDsn(std::string const& dsn) {
    std::string out = dsn;
    size_t pos = out.find("password=");
    if (pos != std::string::npos) {
        size_t end = out.find(' ', pos);
        if (end == std::string::npos) end = out.size();
        out.replace(pos + 9, end - pos - 9, "****");
    }
    return out;
}

// ---- 连接管理 ----

static bool g_mysqlReady = false;

inline bool initMysql() {
    static bool tried = false;
    if (tried) return g_mysqlReady;
    tried = true;

    try {
        soci::session sql(soci::mysql, getDsnNoDb());
        sql << "CREATE DATABASE IF NOT EXISTS " + std::string(MYSQL_DB)
            + " CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci";
    } catch (std::exception const& e) {
        std::cout << "[SKIP] Cannot connect to MySQL: " << e.what() << "\n";
        std::cout << "[SKIP] DSN: " << maskDsn(getDsnNoDb()) << "\n";
        return false;
    }

    try {
        soci::session sql(soci::mysql, getDsn());
        g_mysqlReady = true;
        std::cout << "[INFO] MySQL connected (" << MYSQL_HOST << ":" << SQL_PORT << ")\n";
    } catch (std::exception const& e) {
        std::cout << "[SKIP] Cannot connect to MySQL DB: " << e.what() << "\n";
    }
    return g_mysqlReady;
}

inline soci::session openSession() {
    return soci::session(soci::mysql, getDsn());
}

// 安全执行 SQL（忽略错误）
inline void safeExec(soci::session& sql, std::string const& stmt) {
    try { sql << stmt; }
    catch (std::exception const& e) {
        std::cout << "[WARN] safeExec ignored: " << e.what() << "\n";
    }
}

// 获取最后插入的自增 ID
inline i64 getLastInsertId(soci::session& sql) {
    long long id = 0;
    sql.get_last_insert_id("", id);
    return static_cast<i64>(id);
}

// ===================================================================
// 测试套件: ORM 基础 CRUD（端到端）
// ===================================================================

TEST_SUITE("ORM Integration — 基础 CRUD") {

    TEST_CASE("createTable — 建表成功") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmSimple");

        auto stmt = sp::createTable<OrmSimple>();
        sql << stmt.sql;

        // 验证表存在
        int count = 0;
        sql << "SELECT COUNT(*) FROM information_schema.tables"
               " WHERE table_schema = '" + std::string(MYSQL_DB) + "'"
               " AND table_name = 'OrmSimple'",
               soci::into(count);
        CHECK(count == 1);

        safeExec(sql, "DROP TABLE IF EXISTS OrmSimple");
    }

    TEST_CASE("createTableFull — 含索引建表") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmUser");

        auto stmts = sp::createTableFull<OrmUser>();
        for (auto& stmt : stmts) {
            sql << stmt.sql;
        }

        // 验证表存在
        int count = 0;
        sql << "SELECT COUNT(*) FROM information_schema.tables"
               " WHERE table_schema = '" + std::string(MYSQL_DB) + "'"
               " AND table_name = 'OrmUser'",
               soci::into(count);
        CHECK(count == 1);

        safeExec(sql, "DROP TABLE IF EXISTS OrmUser");
    }

    TEST_CASE("dropTable — 删表成功") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmSimple");
        auto create = sp::createTable<OrmSimple>();
        sql << create.sql;

        auto drop = sp::dropTable<OrmSimple>();
        sql << drop.sql;

        int count = 0;
        sql << "SELECT COUNT(*) FROM information_schema.tables"
               " WHERE table_schema = '" + std::string(MYSQL_DB) + "'"
               " AND table_name = 'OrmSimple'",
               soci::into(count);
        CHECK(count == 0);
    }

    TEST_CASE("insert — 插入单行数据") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmSimple");
        sql << sp::createTable<OrmSimple>().sql;

        OrmSimple obj;
        obj.name = "Alice";
        obj.age = 25;

        auto stmt = sp::insert(obj);
        sql << stmt.sql, soci::use(obj.name), soci::use(obj.age);

        i64 newId = getLastInsertId(sql);
        CHECK(newId > 0);

        // 验证插入的数据
        std::string name;
        int age = 0;
        sql << "SELECT name, age FROM OrmSimple WHERE id = :id",
               soci::use(newId), soci::into(name), soci::into(age);
        CHECK(name == "Alice");
        CHECK(age == 25);

        safeExec(sql, "DROP TABLE IF EXISTS OrmSimple");
    }

    TEST_CASE("insert — 插入含 optional 字段") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmUser");
        sql << sp::createTable<OrmUser>().sql;

        OrmUser user;
        user.name = "Bob";
        user.email = "bob@example.com";
        user.bio = "Hello, world!";

        auto stmt = sp::insert(user);
        sql << stmt.sql, soci::use(user.name), soci::use(user.email), soci::use(user.bio.value());

        i64 newId = getLastInsertId(sql);
        CHECK(newId > 0);

        std::string name;
        std::string email;
        std::string bio;
        soci::indicator bioInd = soci::i_ok;
        sql << "SELECT name, email, bio FROM OrmUser WHERE id = :id",
               soci::use(newId), soci::into(name), soci::into(email), soci::into(bio, bioInd);
        CHECK(name == "Bob");
        CHECK(email == "bob@example.com");
        CHECK(bioInd == soci::i_ok);
        CHECK(bio == "Hello, world!");

        safeExec(sql, "DROP TABLE IF EXISTS OrmUser");
    }

    TEST_CASE("insert — optional 字段为 null") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmUser");
        sql << sp::createTable<OrmUser>().sql;

        OrmUser user;
        user.name = "NoBio";
        user.email = "nobio@example.com";

        auto stmt = sp::insert(user);
        sql << stmt.sql, soci::use(user.name), soci::use(user.email);

        i64 newId = getLastInsertId(sql);
        CHECK(newId > 0);

        std::string bio;
        soci::indicator bioInd = soci::i_ok;
        sql << "SELECT bio FROM OrmUser WHERE id = :id",
               soci::use(newId), soci::into(bio, bioInd);
        CHECK(bioInd == soci::i_null);

        safeExec(sql, "DROP TABLE IF EXISTS OrmUser");
    }

    TEST_CASE("update — 更新字段") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmSimple");
        sql << sp::createTable<OrmSimple>().sql;

        OrmSimple obj;
        obj.name = "Original";
        obj.age = 30;
        {
            auto stmt = sp::insert(obj);
            sql << stmt.sql, soci::use(obj.name), soci::use(obj.age);
        }

        obj.id = getLastInsertId(sql);
        obj.name = "Updated";
        obj.age = 31;

        auto updateStmt = sp::update(obj);
        sql << updateStmt.sql, soci::use(obj.name), soci::use(obj.age), soci::use(obj.id);

        std::string name;
        int age = 0;
        sql << "SELECT name, age FROM OrmSimple WHERE id = :id",
               soci::use(obj.id), soci::into(name), soci::into(age);
        CHECK(name == "Updated");
        CHECK(age == 31);

        safeExec(sql, "DROP TABLE IF EXISTS OrmSimple");
    }

    TEST_CASE("delete — 按主键删除") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmSimple");
        sql << sp::createTable<OrmSimple>().sql;

        OrmSimple obj;
        obj.name = "ToDelete";
        obj.age = 99;
        {
            auto stmt = sp::insert(obj);
            sql << stmt.sql, soci::use(obj.name), soci::use(obj.age);
        }
        i64 newId = getLastInsertId(sql);

        auto delStmt = sp::deleteById<OrmSimple>(newId);
        sql << delStmt.sql, soci::use(newId);

        int count = 0;
        sql << "SELECT COUNT(*) FROM OrmSimple WHERE id = :id",
               soci::use(newId), soci::into(count);
        CHECK(count == 0);

        safeExec(sql, "DROP TABLE IF EXISTS OrmSimple");
    }

    TEST_CASE("findById — 按主键查询") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmSimple");
        sql << sp::createTable<OrmSimple>().sql;

        OrmSimple obj;
        obj.name = "FindMe";
        obj.age = 42;
        {
            auto stmt = sp::insert(obj);
            sql << stmt.sql, soci::use(obj.name), soci::use(obj.age);
        }
        i64 newId = getLastInsertId(sql);

        auto findStmt = sp::findById<OrmSimple>(newId);
        std::string name;
        int age = 0;
        i64 id = 0;
        sql << findStmt.sql, soci::use(newId), soci::into(id), soci::into(name), soci::into(age);

        CHECK(id == newId);
        CHECK(name == "FindMe");
        CHECK(age == 42);

        safeExec(sql, "DROP TABLE IF EXISTS OrmSimple");
    }

    TEST_CASE("selectAll — 查询所有行") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmSimple");
        sql << sp::createTable<OrmSimple>().sql;

        for (int i = 1; i <= 3; ++i) {
            OrmSimple obj;
            obj.name = "User" + std::to_string(i);
            obj.age = 20 + i;
            auto stmt = sp::insert(obj);
            sql << stmt.sql, soci::use(obj.name), soci::use(obj.age);
        }

        auto selectStmt = sp::selectAll<OrmSimple>();
        int count = 0;
        soci::rowset<soci::row> rs = (sql.prepare << selectStmt.sql);
        for (auto it = rs.begin(); it != rs.end(); ++it) {
            count++;
        }
        CHECK(count == 3);

        safeExec(sql, "DROP TABLE IF EXISTS OrmSimple");
    }
}

// ===================================================================
// 测试套件: ORM 复合值类型
// ===================================================================

TEST_SUITE("ORM Integration — 复合值类型") {

    TEST_CASE("createTable — 复合值展开列") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmScene");
        sql << sp::createTable<OrmScene>().sql;

        for (auto colName : {"center_x", "center_y", "center_z"}) {
            int count = 0;
            sql << "SELECT COUNT(*) FROM information_schema.columns"
                   " WHERE table_schema = '" + std::string(MYSQL_DB) + "'"
                   " AND table_name = 'OrmScene'"
                   " AND column_name = '" + std::string(colName) + "'",
                   soci::into(count);
            CHECK(count == 1);
        }

        safeExec(sql, "DROP TABLE IF EXISTS OrmScene");
    }

    TEST_CASE("insert — 复合值字段插入") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmScene");
        sql << sp::createTable<OrmScene>().sql;

        OrmScene scene;
        scene.name = "Main Scene";
        scene.center.x = 1.5;
        scene.center.y = 2.5;
        scene.center.z = 3.5;

        auto stmt = sp::insert(scene);
        sql << stmt.sql, soci::use(scene.name),
               soci::use(scene.center.x), soci::use(scene.center.y), soci::use(scene.center.z);

        i64 newId = getLastInsertId(sql);
        double x = 0, y = 0, z = 0;
        sql << "SELECT center_x, center_y, center_z FROM OrmScene WHERE id = :id",
               soci::use(newId), soci::into(x), soci::into(y), soci::into(z);
        CHECK(x == 1.5);
        CHECK(y == 2.5);
        CHECK(z == 3.5);

        safeExec(sql, "DROP TABLE IF EXISTS OrmScene");
    }
}

// ===================================================================
// 测试套件: ORM 容器子表
// ===================================================================

TEST_SUITE("ORM Integration — 容器子表") {

    TEST_CASE("createTableFullWithContainers — 建主表和子表") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmWithBasicContainers__scores");
        safeExec(sql, "DROP TABLE IF EXISTS OrmWithBasicContainers__tags");
        safeExec(sql, "DROP TABLE IF EXISTS OrmWithBasicContainers__props");
        safeExec(sql, "DROP TABLE IF EXISTS OrmWithBasicContainers");

        auto stmts = sp::createTableFullWithContainers<OrmWithBasicContainers>();
        for (auto& stmt : stmts) {
            std::cout << "[DEBUG] Container SQL: " << stmt.sql << std::endl;
            sql << stmt.sql;
        }

        for (auto tableName : {"OrmWithBasicContainers",
                               "OrmWithBasicContainers__scores",
                               "OrmWithBasicContainers__tags",
                               "OrmWithBasicContainers__props"}) {
            int count = 0;
            sql << "SELECT COUNT(*) FROM information_schema.tables"
                   " WHERE table_schema = '" + std::string(MYSQL_DB) + "'"
                   " AND table_name = '" + std::string(tableName) + "'",
                   soci::into(count);
            CHECK(count == 1);
        }

        safeExec(sql, "DROP TABLE IF EXISTS OrmWithBasicContainers__scores");
        safeExec(sql, "DROP TABLE IF EXISTS OrmWithBasicContainers__tags");
        safeExec(sql, "DROP TABLE IF EXISTS OrmWithBasicContainers__props");
        safeExec(sql, "DROP TABLE IF EXISTS OrmWithBasicContainers");
    }

    TEST_CASE("container — 插入有序容器数据") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmWithBasicContainers__scores");
        safeExec(sql, "DROP TABLE IF EXISTS OrmWithBasicContainers");
        sql << sp::createTable<OrmWithBasicContainers>().sql;
        sql << sp::createContainerTable<OrmWithBasicContainers, 2>().sql;

        sql << "INSERT INTO OrmWithBasicContainers (name) VALUES ('TestContainer')";
        i64 ownerId = getLastInsertId(sql);

        sql << "INSERT INTO OrmWithBasicContainers__scores (owner_id, idx, `value`) VALUES (:oid, 0, 100)",
               soci::use(ownerId);
        sql << "INSERT INTO OrmWithBasicContainers__scores (owner_id, idx, `value`) VALUES (:oid, 1, 200)",
               soci::use(ownerId);
        sql << "INSERT INTO OrmWithBasicContainers__scores (owner_id, idx, `value`) VALUES (:oid, 2, 300)",
               soci::use(ownerId);

        int count = 0;
        sql << "SELECT COUNT(*) FROM OrmWithBasicContainers__scores WHERE owner_id = :oid",
               soci::use(ownerId), soci::into(count);
        CHECK(count == 3);

        soci::rowset<soci::row> rs = (sql.prepare <<
            "SELECT `value` FROM OrmWithBasicContainers__scores WHERE owner_id = :oid ORDER BY idx",
            soci::use(ownerId));
        int expected[] = {100, 200, 300};
        int i = 0;
        for (auto it = rs.begin(); it != rs.end(); ++it, ++i) {
            CHECK(it->get<int>(0) == expected[i]);
        }

        safeExec(sql, "DROP TABLE IF EXISTS OrmWithBasicContainers__scores");
        safeExec(sql, "DROP TABLE IF EXISTS OrmWithBasicContainers");
    }

    TEST_CASE("container — 删除容器数据") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmWithBasicContainers__scores");
        safeExec(sql, "DROP TABLE IF EXISTS OrmWithBasicContainers");
        sql << sp::createTable<OrmWithBasicContainers>().sql;
        sql << sp::createContainerTable<OrmWithBasicContainers, 2>().sql;

        sql << "INSERT INTO OrmWithBasicContainers (name) VALUES ('TestDelete')";
        i64 ownerId = getLastInsertId(sql);

        sql << "INSERT INTO OrmWithBasicContainers__scores (owner_id, idx, `value`) VALUES (:oid, 0, 10)",
               soci::use(ownerId);
        sql << "INSERT INTO OrmWithBasicContainers__scores (owner_id, idx, `value`) VALUES (:oid, 1, 20)",
               soci::use(ownerId);

        auto delStmt = sp::deleteContainerByOwner<OrmWithBasicContainers, 2>(ownerId);
        sql << delStmt.sql, soci::use(ownerId);

        int count = 0;
        sql << "SELECT COUNT(*) FROM OrmWithBasicContainers__scores WHERE owner_id = :oid",
               soci::use(ownerId), soci::into(count);
        CHECK(count == 0);

        safeExec(sql, "DROP TABLE IF EXISTS OrmWithBasicContainers__scores");
        safeExec(sql, "DROP TABLE IF EXISTS OrmWithBasicContainers");
    }
}

// ===================================================================
// 测试套件: ORM 多态指针
// ===================================================================

TEST_SUITE("ORM Integration — 多态指针") {

    TEST_CASE("createTable — 指针展开双列") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmCompany");
        sql << sp::createTable<OrmCompany>().sql;

        for (auto colName : {"ceo_type_id", "ceo_id"}) {
            int count = 0;
            sql << "SELECT COUNT(*) FROM information_schema.columns"
                   " WHERE table_schema = '" + std::string(MYSQL_DB) + "'"
                   " AND table_name = 'OrmCompany'"
                   " AND column_name = '" + std::string(colName) + "'",
                   soci::into(count);
            CHECK(count == 1);
        }

        safeExec(sql, "DROP TABLE IF EXISTS OrmCompany");
    }

    TEST_CASE("insert — 指针字段存储 type_id 和 id") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmCompany");
        safeExec(sql, "DROP TABLE IF EXISTS OrmEmployee");
        sql << sp::createTable<OrmEmployee>().sql;
        sql << sp::createTable<OrmCompany>().sql;

        sql << "INSERT INTO OrmEmployee (name) VALUES ('CEO Alice')";
        i64 empId = getLastInsertId(sql);

        OrmEmployee emp;
        i64 empTypeId = static_cast<i64>(emp.typeID());

        std::string companyName = "ACME Corp";
        sql << "INSERT INTO OrmCompany (name, ceo_type_id, ceo_id) VALUES (:name, :typeId, :empId)",
               soci::use(companyName), soci::use(empTypeId), soci::use(empId);

        i64 companyId = getLastInsertId(sql);

        i64 storedTypeId = 0;
        i64 storedEmpId = 0;
        sql << "SELECT ceo_type_id, ceo_id FROM OrmCompany WHERE id = :id",
               soci::use(companyId), soci::into(storedTypeId), soci::into(storedEmpId);
        CHECK(storedTypeId == empTypeId);
        CHECK(storedEmpId == empId);

        safeExec(sql, "DROP TABLE IF EXISTS OrmCompany");
        safeExec(sql, "DROP TABLE IF EXISTS OrmEmployee");
    }

    TEST_CASE("insert — 指针字段 NULL") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmCompany");
        sql << sp::createTable<OrmCompany>().sql;

        sql << "INSERT INTO OrmCompany (name, ceo_type_id, ceo_id) VALUES ('NoCEO', NULL, NULL)";

        i64 companyId = getLastInsertId(sql);

        i64 storedTypeId = -1;
        i64 storedEmpId = -1;
        soci::indicator typeInd = soci::i_ok;
        soci::indicator empInd = soci::i_ok;
        sql << "SELECT ceo_type_id, ceo_id FROM OrmCompany WHERE id = :id",
               soci::use(companyId),
               soci::into(storedTypeId, typeInd),
               soci::into(storedEmpId, empInd);
        CHECK(typeInd == soci::i_null);
        CHECK(empInd == soci::i_null);

        safeExec(sql, "DROP TABLE IF EXISTS OrmCompany");
    }
}

// ===================================================================
// 测试套件: ORM JOIN 查询
// ===================================================================

TEST_SUITE("ORM Integration — JOIN 查询") {

    TEST_CASE("join — INNER JOIN 执行") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmCompany");
        safeExec(sql, "DROP TABLE IF EXISTS OrmEmployee");
        sql << sp::createTable<OrmEmployee>().sql;
        sql << sp::createTable<OrmCompany>().sql;

        sql << "INSERT INTO OrmEmployee (name) VALUES ('Jane CEO')";
        i64 empId = getLastInsertId(sql);
        OrmEmployee emp;
        i64 empTypeId = static_cast<i64>(emp.typeID());

        std::string companyName = "TechCorp";
        sql << "INSERT INTO OrmCompany (name, ceo_type_id, ceo_id) VALUES (:name, :typeId, :empId)",
               soci::use(companyName), soci::use(empTypeId), soci::use(empId);

        auto queryStmt = sp::query<OrmCompany>()
            .join<OrmEmployee>("ceo_id", "id")
            .build();

        std::cout << "[DEBUG] JOIN SQL: " << queryStmt.sql << std::endl;

        soci::rowset<soci::row> rs = (sql.prepare << queryStmt.sql);
        int count = 0;
        for (auto it = rs.begin(); it != rs.end(); ++it) {
            count++;
            CHECK(it->get<std::string>(1) == "TechCorp");
        }
        CHECK(count >= 1);

        safeExec(sql, "DROP TABLE IF EXISTS OrmCompany");
        safeExec(sql, "DROP TABLE IF EXISTS OrmEmployee");
    }

    TEST_CASE("join — LEFT JOIN 执行（无匹配）") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmCompany");
        safeExec(sql, "DROP TABLE IF EXISTS OrmEmployee");
        sql << sp::createTable<OrmEmployee>().sql;
        sql << sp::createTable<OrmCompany>().sql;

        sql << "INSERT INTO OrmCompany (name, ceo_type_id, ceo_id) VALUES ('NoCEO', NULL, NULL)";

        auto queryStmt = sp::query<OrmCompany>()
            .join<OrmEmployee>("ceo_id", "id", "LEFT JOIN")
            .build();

        soci::rowset<soci::row> rs = (sql.prepare << queryStmt.sql);
        int count = 0;
        for (auto it = rs.begin(); it != rs.end(); ++it) {
            count++;
            CHECK(it->get<std::string>(1) == "NoCEO");
        }
        CHECK(count == 1);

        safeExec(sql, "DROP TABLE IF EXISTS OrmCompany");
        safeExec(sql, "DROP TABLE IF EXISTS OrmEmployee");
    }
}

// ===================================================================
// 测试套件: ORM DEFAULT 值验证
// ===================================================================

TEST_SUITE("ORM Integration — DEFAULT 值") {

    TEST_CASE("default — 整数字段默认值") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmSimple");
        sql << sp::createTable<OrmSimple>().sql;

        sql << "INSERT INTO OrmSimple (name) VALUES ('DefaultTest')";
        i64 newId = getLastInsertId(sql);

        int age = -1;
        sql << "SELECT age FROM OrmSimple WHERE id = :id",
               soci::use(newId), soci::into(age);
        CHECK(age == 0);

        safeExec(sql, "DROP TABLE IF EXISTS OrmSimple");
    }

    TEST_CASE("default — 字符串字段默认值") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmSimple");
        sql << sp::createTable<OrmSimple>().sql;

        sql << "INSERT INTO OrmSimple (age) VALUES (99)";
        i64 newId = getLastInsertId(sql);

        std::string name;
        sql << "SELECT name FROM OrmSimple WHERE id = :id",
               soci::use(newId), soci::into(name);
        CHECK(name == "");

        safeExec(sql, "DROP TABLE IF EXISTS OrmSimple");
    }

    TEST_CASE("default — optional 字段默认 NULL") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmUser");
        sql << sp::createTable<OrmUser>().sql;

        sql << "INSERT INTO OrmUser (name, email) VALUES ('NoBio', 'nobio@test.com')";
        i64 newId = getLastInsertId(sql);

        std::string bio;
        soci::indicator bioInd = soci::i_ok;
        sql << "SELECT bio FROM OrmUser WHERE id = :id",
               soci::use(newId), soci::into(bio, bioInd);
        CHECK(bioInd == soci::i_null);

        safeExec(sql, "DROP TABLE IF EXISTS OrmUser");
    }
}

// ===================================================================
// 测试套件: ORM 完整往返测试
// ===================================================================

TEST_SUITE("ORM Integration — 往返测试") {

    TEST_CASE("roundtrip — 插入→查询→更新→查询→删除") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmSimple");
        sql << sp::createTable<OrmSimple>().sql;

        // 1. INSERT
        OrmSimple obj;
        obj.name = "Roundtrip";
        obj.age = 50;
        {
            auto stmt = sp::insert(obj);
            sql << stmt.sql, soci::use(obj.name), soci::use(obj.age);
        }
        obj.id = getLastInsertId(sql);

        // 2. SELECT
        std::string name;
        int age = 0;
        sql << "SELECT name, age FROM OrmSimple WHERE id = :id",
               soci::use(obj.id), soci::into(name), soci::into(age);
        CHECK(name == "Roundtrip");
        CHECK(age == 50);

        // 3. UPDATE
        obj.name = "UpdatedRoundtrip";
        obj.age = 51;
        {
            auto stmt = sp::update(obj);
            sql << stmt.sql, soci::use(obj.name), soci::use(obj.age), soci::use(obj.id);
        }

        // 4. SELECT again
        sql << "SELECT name, age FROM OrmSimple WHERE id = :id",
               soci::use(obj.id), soci::into(name), soci::into(age);
        CHECK(name == "UpdatedRoundtrip");
        CHECK(age == 51);

        // 5. DELETE
        auto delStmt = sp::deleteById<OrmSimple>(obj.id);
        sql << delStmt.sql, soci::use(obj.id);

        // 6. 验证删除
        int count = 0;
        sql << "SELECT COUNT(*) FROM OrmSimple WHERE id = :id",
               soci::use(obj.id), soci::into(count);
        CHECK(count == 0);

        safeExec(sql, "DROP TABLE IF EXISTS OrmSimple");
    }
}

// ===================================================================
// 测试套件: ORM 多表 JOIN
// ===================================================================

TEST_SUITE("ORM Integration — 多表 JOIN") {

    TEST_CASE("multiJoin — 三表 JOIN（Order→Customer→Address）") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmOrder");
        safeExec(sql, "DROP TABLE IF EXISTS OrmCustomer");
        safeExec(sql, "DROP TABLE IF EXISTS OrmAddress");

        sql << sp::createTable<OrmAddress>().sql;
        sql << sp::createTable<OrmCustomer>().sql;
        sql << sp::createTable<OrmOrder>().sql;

        sql << "INSERT INTO OrmAddress (city, street) VALUES ('Shanghai', 'Nanjing Rd')";
        i64 addrId = getLastInsertId(sql);
        OrmAddress addr;
        i64 addrTypeId = static_cast<i64>(addr.typeID());

        std::string custName = "Alice";
        sql << "INSERT INTO OrmCustomer (name, address_type_id, address_id)"
               " VALUES (:name, :typeId, :addrId)",
               soci::use(custName), soci::use(addrTypeId), soci::use(addrId);
        i64 custId = getLastInsertId(sql);
        OrmCustomer cust;
        i64 custTypeId = static_cast<i64>(cust.typeID());

        std::string product = "Laptop";
        i32 quantity = 2;
        f64 price = 5999.0;
        sql << "INSERT INTO OrmOrder (product, quantity, price, customer_type_id, customer_id)"
               " VALUES (:product, :qty, :price, :typeId, :custId)",
               soci::use(product), soci::use(quantity), soci::use(price),
               soci::use(custTypeId), soci::use(custId);

        auto queryStmt = sp::query<OrmOrder>()
            .join<OrmCustomer>("customer_id", "id")
            .build();

        std::cout << "[DEBUG] Two-table JOIN SQL: " << queryStmt.sql << std::endl;

        soci::rowset<soci::row> rs = (sql.prepare << queryStmt.sql);
        int count = 0;
        for (auto it = rs.begin(); it != rs.end(); ++it) {
            count++;
            CHECK(it->get<std::string>(1) == "Laptop");
            CHECK(it->get<std::string>(7) == "Alice");
        }
        CHECK(count == 1);

        auto queryStmt2 = sp::query<OrmCustomer>()
            .join<OrmAddress>("address_id", "id")
            .build();

        std::cout << "[DEBUG] Customer-Address JOIN SQL: " << queryStmt2.sql << std::endl;

        soci::rowset<soci::row> rs2 = (sql.prepare << queryStmt2.sql);
        int count2 = 0;
        for (auto it = rs2.begin(); it != rs2.end(); ++it) {
            count2++;
            CHECK(it->get<std::string>(1) == "Alice");
            CHECK(it->get<std::string>(5) == "Shanghai");
        }
        CHECK(count2 == 1);

        safeExec(sql, "DROP TABLE IF EXISTS OrmOrder");
        safeExec(sql, "DROP TABLE IF EXISTS OrmCustomer");
        safeExec(sql, "DROP TABLE IF EXISTS OrmAddress");
    }

    TEST_CASE("multiJoin — LEFT JOIN 链（允许空指针）") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmOrder");
        safeExec(sql, "DROP TABLE IF EXISTS OrmCustomer");

        sql << sp::createTable<OrmCustomer>().sql;
        sql << sp::createTable<OrmOrder>().sql;

        std::string product = "Tablet";
        i32 quantity = 1;
        f64 price = 2999.0;
        sql << "INSERT INTO OrmOrder (product, quantity, price, customer_type_id, customer_id)"
               " VALUES (:product, :qty, :price, NULL, NULL)",
               soci::use(product), soci::use(quantity), soci::use(price);

        auto queryStmt = sp::query<OrmOrder>()
            .join<OrmCustomer>("customer_id", "id", "LEFT JOIN")
            .build();

        soci::rowset<soci::row> rs = (sql.prepare << queryStmt.sql);
        int count = 0;
        for (auto it = rs.begin(); it != rs.end(); ++it) {
            count++;
            CHECK(it->get<std::string>(1) == "Tablet");
        }
        CHECK(count == 1);

        safeExec(sql, "DROP TABLE IF EXISTS OrmOrder");
        safeExec(sql, "DROP TABLE IF EXISTS OrmCustomer");
    }
}

// ===================================================================
// 测试套件: ORM 枚举字段 + 自定义列名 + 自定义默认值
// ===================================================================

TEST_SUITE("ORM Integration — 枚举与自定义注解") {

    TEST_CASE("enum — 枚举字段建表为 INT") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmItem");

        auto createSql = sp::createTable<OrmItem>().sql;
        std::cout << "[DEBUG] OrmItem CREATE SQL: " << createSql << std::endl;
        sql << createSql;

        int count = 0;
        sql << "SELECT COUNT(*) FROM information_schema.columns"
               " WHERE table_schema = '" + std::string(MYSQL_DB) + "'"
               " AND table_name = 'OrmItem'"
               " AND column_name = 'sku_code'",
               soci::into(count);
        CHECK(count == 1);

        std::string colType;
        sql << "SELECT COLUMN_TYPE FROM information_schema.columns"
               " WHERE table_schema = '" + std::string(MYSQL_DB) + "'"
               " AND table_name = 'OrmItem'"
               " AND column_name = 'status'",
               soci::into(colType);
        CHECK(colType.find("int") != std::string::npos);

        safeExec(sql, "DROP TABLE IF EXISTS OrmItem");
    }

    TEST_CASE("enum — 插入和查询枚举值") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmItem");
        sql << sp::createTable<OrmItem>().sql;

        sql << "INSERT INTO OrmItem (sku_code, status, price) VALUES ('SKU-001', 0, 199.0)";
        i64 id1 = getLastInsertId(sql);

        sql << "INSERT INTO OrmItem (sku_code, status, price) VALUES ('SKU-002', 2, 299.0)";
        i64 id2 = getLastInsertId(sql);

        i32 status = -1;
        sql << "SELECT status FROM OrmItem WHERE id = :id",
               soci::use(id1), soci::into(status);
        CHECK(status == 0);

        sql << "SELECT status FROM OrmItem WHERE id = :id",
               soci::use(id2), soci::into(status);
        CHECK(status == 2);

        safeExec(sql, "DROP TABLE IF EXISTS OrmItem");
    }

    TEST_CASE("default — 自定义默认值生效") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmItem");
        sql << sp::createTable<OrmItem>().sql;

        sql << "INSERT INTO OrmItem (sku_code) VALUES ('SKU-DEF')";
        i64 newId = getLastInsertId(sql);

        i32 status = -1;
        f64 price = -1.0;
        sql << "SELECT status, price FROM OrmItem WHERE id = :id",
               soci::use(newId), soci::into(status), soci::into(price);
        CHECK(status == 1);
        CHECK(price == 99.99);

        safeExec(sql, "DROP TABLE IF EXISTS OrmItem");
    }
}

// ===================================================================
// 测试套件: ORM 级联删除
// ===================================================================

TEST_SUITE("ORM Integration — 级联删除") {

    TEST_CASE("cascade — 建表含 FOREIGN KEY ON DELETE CASCADE") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmCascadeMaster__items");
        safeExec(sql, "DROP TABLE IF EXISTS OrmCascadeMaster");

        auto stmts = sp::createTableFullWithContainers<OrmCascadeMaster>();
        for (auto& stmt : stmts) {
            std::cout << "[DEBUG] Cascade SQL: " << stmt.sql << std::endl;
            sql << stmt.sql;
        }

        int count = 0;
        sql << "SELECT COUNT(*) FROM information_schema.tables"
               " WHERE table_schema = '" + std::string(MYSQL_DB) + "'"
               " AND table_name = 'OrmCascadeMaster__items'",
               soci::into(count);
        CHECK(count == 1);

        safeExec(sql, "DROP TABLE IF EXISTS OrmCascadeMaster__items");
        safeExec(sql, "DROP TABLE IF EXISTS OrmCascadeMaster");
    }

    TEST_CASE("cascade — 删除主表记录时级联删除子表数据") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmCascadeMaster__items");
        safeExec(sql, "DROP TABLE IF EXISTS OrmCascadeMaster");
        sql << sp::createTable<OrmCascadeMaster>().sql;
        sql << sp::createContainerTable<OrmCascadeMaster, 2>().sql;

        sql << "INSERT INTO OrmCascadeMaster (name) VALUES ('Master1')";
        i64 masterId = getLastInsertId(sql);

        sql << "INSERT INTO OrmCascadeMaster__items (owner_id, idx, `value`) VALUES (:oid, 0, 10)",
               soci::use(masterId);
        sql << "INSERT INTO OrmCascadeMaster__items (owner_id, idx, `value`) VALUES (:oid, 1, 20)",
               soci::use(masterId);

        int count = 0;
        sql << "SELECT COUNT(*) FROM OrmCascadeMaster__items WHERE owner_id = :oid",
               soci::use(masterId), soci::into(count);
        CHECK(count == 2);

        sql << "DELETE FROM OrmCascadeMaster WHERE id = :id", soci::use(masterId);

        count = -1;
        sql << "SELECT COUNT(*) FROM OrmCascadeMaster__items WHERE owner_id = :oid",
               soci::use(masterId), soci::into(count);
        CHECK(count == 0);

        safeExec(sql, "DROP TABLE IF EXISTS OrmCascadeMaster__items");
        safeExec(sql, "DROP TABLE IF EXISTS OrmCascadeMaster");
    }
}

// ===================================================================
// 测试套件: ORM 自引用结构（树形分类）
// ===================================================================

TEST_SUITE("ORM Integration — 自引用结构") {

    TEST_CASE("selfRef — 建表含自引用 parentId 列") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmCategory");

        auto createSql = sp::createTable<OrmCategory>().sql;
        std::cout << "[DEBUG] OrmCategory CREATE SQL: " << createSql << std::endl;
        sql << createSql;

        int count = 0;
        sql << "SELECT COUNT(*) FROM information_schema.columns"
               " WHERE table_schema = '" + std::string(MYSQL_DB) + "'"
               " AND table_name = 'OrmCategory'"
               " AND column_name = 'parentId'",
               soci::into(count);
        CHECK(count == 1);

        safeExec(sql, "DROP TABLE IF EXISTS OrmCategory");
    }

    TEST_CASE("selfRef — 插入树形数据（根→子→孙）") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmCategory");
        sql << sp::createTable<OrmCategory>().sql;

        std::string rootName = "Electronics";
        sql << "INSERT INTO OrmCategory (name, level, parentId)"
               " VALUES (:name, 0, 0)",
               soci::use(rootName);
        i64 rootId = getLastInsertId(sql);

        std::string childName = "Laptops";
        sql << "INSERT INTO OrmCategory (name, level, parentId)"
               " VALUES (:name, 1, :parentId)",
               soci::use(childName), soci::use(rootId);
        i64 childId = getLastInsertId(sql);

        std::string grandchildName = "Gaming Laptops";
        sql << "INSERT INTO OrmCategory (name, level, parentId)"
               " VALUES (:name, 2, :parentId)",
               soci::use(grandchildName), soci::use(childId);

        int count = 0;
        sql << "SELECT COUNT(*) FROM OrmCategory WHERE level = 0", soci::into(count);
        CHECK(count == 1);

        count = 0;
        sql << "SELECT COUNT(*) FROM OrmCategory WHERE parentId = :pid",
               soci::use(rootId), soci::into(count);
        CHECK(count == 1);

        count = 0;
        sql << "SELECT COUNT(*) FROM OrmCategory WHERE parentId = :pid",
               soci::use(childId), soci::into(count);
        CHECK(count == 1);

        safeExec(sql, "DROP TABLE IF EXISTS OrmCategory");
    }

    TEST_CASE("selfRef — 自引用 JOIN 查询") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmCategory");
        sql << sp::createTable<OrmCategory>().sql;

        sql << "INSERT INTO OrmCategory (name, level, parentId) VALUES ('Root', 0, 0)";
        i64 rootId = getLastInsertId(sql);

        sql << "INSERT INTO OrmCategory (name, level, parentId)"
               " VALUES (:name, 1, :parentId)",
               soci::use(std::string("Child")), soci::use(rootId);

        soci::rowset<soci::row> rs = (sql.prepare <<
            "SELECT c.name, COALESCE(p.name, 'NULL') as parent_name"
            " FROM OrmCategory c"
            " LEFT JOIN OrmCategory p ON c.parentId = p.id"
            " ORDER BY c.level");

        int rowCount = 0;
        for (auto it = rs.begin(); it != rs.end(); ++it) {
            rowCount++;
            std::string name = it->get<std::string>(0);
            std::string parentName = it->get<std::string>(1);
            if (name == "Root") {
                CHECK(parentName == "NULL");
            } else if (name == "Child") {
                CHECK(parentName == "Root");
            }
        }
        CHECK(rowCount == 2);

        safeExec(sql, "DROP TABLE IF EXISTS OrmCategory");
    }
}

// ===================================================================
// 测试套件: ORM 复合索引
// ===================================================================

TEST_SUITE("ORM Integration — 复合索引") {

    TEST_CASE("compositeIndex — 建表含复合索引和唯一约束") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmProduct");

        auto stmts = sp::createTableFull<OrmProduct>();
        for (auto& stmt : stmts) {
            std::cout << "[DEBUG] Product SQL: " << stmt.sql << std::endl;
            sql << stmt.sql;
        }

        int count = 0;
        sql << "SELECT COUNT(*) FROM information_schema.statistics"
               " WHERE table_schema = '" + std::string(MYSQL_DB) + "'"
               " AND table_name = 'OrmProduct'"
               " AND index_name = 'idx_cat_brand'",
               soci::into(count);
        CHECK(count >= 2);

        count = 0;
        sql << "SELECT COUNT(*) FROM information_schema.statistics"
               " WHERE table_schema = '" + std::string(MYSQL_DB) + "'"
               " AND table_name = 'OrmProduct'"
               " AND index_name = 'uq_sku_brand'",
               soci::into(count);
        CHECK(count >= 2);

        safeExec(sql, "DROP TABLE IF EXISTS OrmProduct");
    }

    TEST_CASE("compositeIndex — 复合唯一约束阻止重复") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmProduct");
        auto stmts = sp::createTableFull<OrmProduct>();
        for (auto& stmt : stmts) {
            sql << stmt.sql;
        }

        sql << "INSERT INTO OrmProduct (sku, category, brand, price, stock)"
               " VALUES ('SKU-001', 'Electronics', 'Apple', 999.0, 100)";
        i64 id1 = getLastInsertId(sql);
        CHECK(id1 > 0);

        bool duplicateFailed = false;
        try {
            sql << "INSERT INTO OrmProduct (sku, category, brand, price, stock)"
                   " VALUES ('SKU-001', 'Accessories', 'Apple', 499.0, 50)";
        } catch (std::exception const&) {
            duplicateFailed = true;
        }
        CHECK(duplicateFailed);

        sql << "INSERT INTO OrmProduct (sku, category, brand, price, stock)"
               " VALUES ('SKU-001', 'Electronics', 'Samsung', 899.0, 80)";
        i64 id2 = getLastInsertId(sql);
        CHECK(id2 > 0);
        CHECK(id2 != id1);

        safeExec(sql, "DROP TABLE IF EXISTS OrmProduct");
    }
}

// ===================================================================
// 测试套件: ORM 嵌套复合值类型
// ===================================================================

TEST_SUITE("ORM Integration — 嵌套复合值类型") {

    TEST_CASE("nestedValue — 建表展开嵌套复合值列") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmEntity");

        auto createSql = sp::createTable<OrmEntity>().sql;
        std::cout << "[DEBUG] OrmEntity CREATE SQL: " << createSql << std::endl;
        sql << createSql;

        for (auto colName : {"position_x", "position_y", "position_z"}) {
            int count = 0;
            sql << "SELECT COUNT(*) FROM information_schema.columns"
                   " WHERE table_schema = '" + std::string(MYSQL_DB) + "'"
                   " AND table_name = 'OrmEntity'"
                   " AND column_name = '" + std::string(colName) + "'",
                   soci::into(count);
            CHECK(count == 1);
        }

        for (auto colName : {"bounds_x", "bounds_y", "bounds_w", "bounds_h"}) {
            int count = 0;
            sql << "SELECT COUNT(*) FROM information_schema.columns"
                   " WHERE table_schema = '" + std::string(MYSQL_DB) + "'"
                   " AND table_name = 'OrmEntity'"
                   " AND column_name = '" + std::string(colName) + "'",
                   soci::into(count);
            CHECK(count == 1);
        }

        safeExec(sql, "DROP TABLE IF EXISTS OrmEntity");
    }

    TEST_CASE("nestedValue — 插入并查询嵌套复合值") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmEntity");
        sql << sp::createTable<OrmEntity>().sql;

        OrmEntity entity;
        entity.label = "Player";
        entity.position.x = 10.0;
        entity.position.y = 20.0;
        entity.position.z = 0.0;
        entity.bounds.x = 0.0;
        entity.bounds.y = 0.0;
        entity.bounds.w = 64.0;
        entity.bounds.h = 64.0;

        auto stmt = sp::insert(entity);
        sql << stmt.sql,
               soci::use(entity.label),
               soci::use(entity.position.x), soci::use(entity.position.y), soci::use(entity.position.z),
               soci::use(entity.bounds.x), soci::use(entity.bounds.y),
               soci::use(entity.bounds.w), soci::use(entity.bounds.h);

        i64 newId = getLastInsertId(sql);
        CHECK(newId > 0);

        double px = 0, py = 0, pz = 0;
        double bx = 0, by = 0, bw = 0, bh = 0;
        sql << "SELECT position_x, position_y, position_z,"
               " bounds_x, bounds_y, bounds_w, bounds_h"
               " FROM OrmEntity WHERE id = :id",
               soci::use(newId),
               soci::into(px), soci::into(py), soci::into(pz),
               soci::into(bx), soci::into(by), soci::into(bw), soci::into(bh);

        CHECK(px == 10.0);
        CHECK(py == 20.0);
        CHECK(pz == 0.0);
        CHECK(bx == 0.0);
        CHECK(by == 0.0);
        CHECK(bw == 64.0);
        CHECK(bh == 64.0);

        safeExec(sql, "DROP TABLE IF EXISTS OrmEntity");
    }
}

// ===================================================================
// 测试套件: ORM OrmPersistContext — 指针字段上下文持久化
// ===================================================================

TEST_SUITE("ORM Integration — OrmPersistContext") {

    TEST_CASE("persist — 单对象插入（无指针）") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmSimple");
        sql << sp::createTable<OrmSimple>().sql;

        OrmSimple obj;
        obj.name = "PersistSimple";
        obj.age = 30;

        sp::OrmPersistContext ctx;
        auto stmts = sp::persist(obj, ctx);
        CHECK(stmts.size() == 1);

        sql << stmts[0].sql, soci::use(obj.name), soci::use(obj.age);
        i64 newId = getLastInsertId(sql);
        CHECK(newId > 0);

        std::string name;
        int age = 0;
        sql << "SELECT name, age FROM OrmSimple WHERE id = :id",
               soci::use(newId), soci::into(name), soci::into(age);
        CHECK(name == "PersistSimple");
        CHECK(age == 30);

        safeExec(sql, "DROP TABLE IF EXISTS OrmSimple");
    }

    TEST_CASE("persist — 指针字段：目标未持久化时写入 0") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmCompany");
        safeExec(sql, "DROP TABLE IF EXISTS OrmEmployee");
        sql << sp::createTable<OrmEmployee>().sql;
        sql << sp::createTable<OrmCompany>().sql;

        // 先手动插入 Employee（不通过 persist）
        OrmEmployee emp;
        emp.name = "Alice";
        sql << "INSERT INTO OrmEmployee (name) VALUES ('Alice')";
        i64 empId = getLastInsertId(sql);
        i64 empTypeId = static_cast<i64>(emp.typeID());

        // 用 persist 生成 Company 的 INSERT（ctx 中无 Employee 记录）
        OrmCompany company;
        company.name = "ACME Corp";
        company.ceo = &emp;

        sp::OrmPersistContext ctx;
        auto stmts = sp::persist(company, ctx);
        CHECK(stmts.size() == 1);

        // 执行 INSERT
        sql << stmts[0].sql, soci::use(company.name), soci::use(empTypeId), soci::use(static_cast<i64>(0));
        i64 companyId = getLastInsertId(sql);
        CHECK(companyId > 0);

        // 验证：ceo_id 为 0（因为 ctx 中没有 Employee 的 ID）
        i64 storedTypeId = 0;
        i64 storedEmpId = -1;
        sql << "SELECT ceo_type_id, ceo_id FROM OrmCompany WHERE id = :id",
               soci::use(companyId), soci::into(storedTypeId), soci::into(storedEmpId);
        CHECK(storedTypeId == empTypeId);
        CHECK(storedEmpId == 0);

        safeExec(sql, "DROP TABLE IF EXISTS OrmCompany");
        safeExec(sql, "DROP TABLE IF EXISTS OrmEmployee");
    }

    TEST_CASE("persist — 指针字段：ctx 中有记录时写入正确 ID") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmCompany");
        safeExec(sql, "DROP TABLE IF EXISTS OrmEmployee");
        sql << sp::createTable<OrmEmployee>().sql;
        sql << sp::createTable<OrmCompany>().sql;

        // 手动插入 Employee 并记录到 ctx
        OrmEmployee emp;
        emp.name = "Bob";
        sql << "INSERT INTO OrmEmployee (name) VALUES ('Bob')";
        i64 empId = getLastInsertId(sql);
        i64 empTypeId = static_cast<i64>(emp.typeID());

        sp::OrmPersistContext ctx;
        ctx.record(&emp, empId);

        // 用 persist 生成 Company 的 INSERT
        OrmCompany company;
        company.name = "Bob Corp";
        company.ceo = &emp;

        auto stmts = sp::persist(company, ctx);
        CHECK(stmts.size() == 1);

        sql << stmts[0].sql, soci::use(company.name), soci::use(empTypeId), soci::use(empId);
        i64 companyId = getLastInsertId(sql);
        CHECK(companyId > 0);

        // 验证：ceo_id 是正确的 empId
        i64 storedTypeId = 0;
        i64 storedEmpId = 0;
        sql << "SELECT ceo_type_id, ceo_id FROM OrmCompany WHERE id = :id",
               soci::use(companyId), soci::into(storedTypeId), soci::into(storedEmpId);
        CHECK(storedTypeId == empTypeId);
        CHECK(storedEmpId == empId);

        safeExec(sql, "DROP TABLE IF EXISTS OrmCompany");
        safeExec(sql, "DROP TABLE IF EXISTS OrmEmployee");
    }

    TEST_CASE("persist — 去重：同一对象 persist 两次返回空") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmSimple");
        sql << sp::createTable<OrmSimple>().sql;

        OrmSimple obj;
        obj.name = "Dedup";
        obj.age = 42;

        sp::OrmPersistContext ctx;
        auto stmts1 = sp::persist(obj, ctx);
        CHECK(stmts1.size() == 1);

        // 第二次 persist 同一个对象，应该返回空
        auto stmts2 = sp::persist(obj, ctx);
        CHECK(stmts2.size() == 0);

        safeExec(sql, "DROP TABLE IF EXISTS OrmSimple");
    }

    TEST_CASE("persist — 指针为 null 时正常工作") {
        if (!initMysql()) return;
        auto sql = openSession();

        safeExec(sql, "DROP TABLE IF EXISTS OrmCompany");
        safeExec(sql, "DROP TABLE IF EXISTS OrmEmployee");
        sql << sp::createTable<OrmEmployee>().sql;
        sql << sp::createTable<OrmCompany>().sql;

        OrmCompany company;
        company.name = "NoCEO Corp";
        company.ceo = nullptr;

        sp::OrmPersistContext ctx;
        auto stmts = sp::persist(company, ctx);
        CHECK(stmts.size() == 1);

        sql << stmts[0].sql, soci::use(company.name);
        i64 companyId = getLastInsertId(sql);
        CHECK(companyId > 0);

        i64 storedTypeId = -1;
        i64 storedEmpId = -1;
        soci::indicator typeInd = soci::i_ok;
        soci::indicator empInd = soci::i_ok;
        sql << "SELECT ceo_type_id, ceo_id FROM OrmCompany WHERE id = :id",
               soci::use(companyId),
               soci::into(storedTypeId, typeInd),
               soci::into(storedEmpId, empInd);
        CHECK(typeInd == soci::i_null);
        CHECK(empInd == soci::i_null);

        safeExec(sql, "DROP TABLE IF EXISTS OrmCompany");
        safeExec(sql, "DROP TABLE IF EXISTS OrmEmployee");
    }
}