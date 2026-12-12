#pragma once
#include "stream-punk/StreamPunk.hpp"
#include "00-demo-types/Data.hpp"
#include "stream-punk/StreamPunkOrmMeta.hpp"
#include "stream-punk/StreamPunkOrmGen.hpp"

namespace sp {

// ===================== ORM 测试数据类型定义 =====================
// 注意：TypeDesc 现在由 X_CustomTypeDesc 自动生成（通过 SFINAE 检测 _desc），
// 不再需要手动特化。后续类型通过指针引用前面的类型也不受影响。

// --- OrmSimple: 简单 ORM 类型 ---
struct OrmSimple : public Base {
    #define Xt_OrmSimple(X__) \
    X__(i32, id, 0, ORM_PRIMARY_KEY | ORM_AUTO_INCREMENT) \
    X__(std::string, name, "") \
    X__(i32, age, 0)

    OrmSimple() = default;
    UseData(OrmSimple);
    UseDataOrm(OrmSimple);
};
REGISTER_JSON_TYPE(OrmSimple);

// --- OrmUser: 带多种 ORM 注解的复杂类型 ---
struct OrmUser : public Base {
    #define Xt_OrmUser(X__) \
    X__(i64, id, 0, ORM_PRIMARY_KEY | ORM_AUTO_INCREMENT) \
    X__(std::string, name, "", ORM_NOT_NULL) \
    X__(std::string, email, "", ORM_INDEX | ORM_UNIQUE | ORM_NOT_NULL) \
    X__(std::optional<std::string>, bio, std::nullopt) \
    X__(i32, cachedAge, 0, ORM_TRANSIENT)

    OrmUser() = default;
    UseData(OrmUser);
    UseDataOrm(OrmUser);
};
REGISTER_JSON_TYPE(OrmUser);

// --- OrmShape: 抽象类 ---
struct OrmShape : public Base {
    #define Xt_OrmShape(X__) \
    X__(std::string, type, "")

    OrmShape() = default;
    UseData(OrmShape);
    UseDataOrm(OrmShape, ORM_CLASS_ABSTRACT);
};
REGISTER_JSON_TYPE(OrmShape);

// --- OrmPoint: 复合值类型（内联展开到父表） ---
struct OrmPoint : public Base {
    #define Xt_OrmPoint(X__) \
    X__(f64, x, 0.0) \
    X__(f64, y, 0.0) \
    X__(f64, z, 0.0)

    OrmPoint() = default;
    UseData(OrmPoint);
    UseOrmValueXt(OrmPoint, Xt_OrmPoint);
};
REGISTER_JSON_TYPE(OrmPoint);

// OrmPoint 被 OrmScene 和 OrmWithValueContainer 引用，立即注册 TypeDesc
template<> struct TypeDesc<OrmPoint> : TypeDescCustom<OrmPoint> {};

// --- OrmScene: 包含复合值类型 ---
struct OrmScene : public Base {
    #define Xt_OrmScene(X__) \
    X__(i64, id, 0, ORM_PRIMARY_KEY | ORM_AUTO_INCREMENT) \
    X__(std::string, name, "") \
    X__(OrmPoint, center, OrmPoint{})

    OrmScene() = default;
    UseData(OrmScene);
    UseDataOrm(OrmScene);
};
REGISTER_JSON_TYPE(OrmScene);

// --- OrmEmployee: 员工类型（被指针引用，必须在 OrmCompany 之前定义） ---
struct OrmEmployee : public Base {
    #define Xt_OrmEmployee(X__) \
    X__(i64, id, 0, ORM_PRIMARY_KEY | ORM_AUTO_INCREMENT) \
    X__(std::string, name, "")

    OrmEmployee() = default;
    UseData(OrmEmployee);
    UseDataOrm(OrmEmployee);
};
REGISTER_JSON_TYPE(OrmEmployee);

// OrmEmployee 被 OrmCompany 和 OrmWithPtrContainer 引用，立即注册 TypeDesc
template<> struct TypeDesc<OrmEmployee> : TypeDescCustom<OrmEmployee> {};

// --- OrmCompany: 包含指针类型 ---
struct OrmCompany : public Base {
    #define Xt_OrmCompany(X__) \
    X__(i64, id, 0, ORM_PRIMARY_KEY | ORM_AUTO_INCREMENT) \
    X__(std::string, name, "") \
    X__(OrmEmployee*, ceo, nullptr)

    OrmCompany() = default;
    UseData(OrmCompany);
    UseDataOrm(OrmCompany);
};
REGISTER_JSON_TYPE(OrmCompany);

// --- OrmWithTuple: 包含 tuple 类型 ---
struct OrmWithTuple : public Base {
    #define Xt_OrmWithTuple(X__) \
    X__(i64, id, 0, ORM_PRIMARY_KEY | ORM_AUTO_INCREMENT) \
    X__(std::tuple<int DH std::string DH double>, coord, {})

    OrmWithTuple() = default;
    UseData(OrmWithTuple);
    UseDataOrm(OrmWithTuple);
};
REGISTER_JSON_TYPE(OrmWithTuple);

// --- OrmWithVariant: 包含 variant 类型 ---
struct OrmWithVariant : public Base {
    #define Xt_OrmWithVariant(X__) \
    X__(i64, id, 0, ORM_PRIMARY_KEY | ORM_AUTO_INCREMENT) \
    X__(std::variant<int DH std::string>, tag, 0)

    OrmWithVariant() = default;
    UseData(OrmWithVariant);
    UseDataOrm(OrmWithVariant);
};
REGISTER_JSON_TYPE(OrmWithVariant);

// --- OrmWithBasicContainers: 包含基础容器类型 ---
struct OrmWithBasicContainers : public Base {
    #define Xt_OrmWithBasicContainers(X__) \
    X__(i64, id, 0, ORM_PRIMARY_KEY | ORM_AUTO_INCREMENT) \
    X__(std::vector<int>, scores, {}) \
    X__(std::set<std::string>, tags, {}) \
    X__(std::map<std::string DH int>, props, {})

    OrmWithBasicContainers() = default;
    UseData(OrmWithBasicContainers);
    UseDataOrm(OrmWithBasicContainers);
};
REGISTER_JSON_TYPE(OrmWithBasicContainers);

// --- OrmWithPtrContainer: 包含指针容器类型 ---
struct OrmWithPtrContainer : public Base {
    #define Xt_OrmWithPtrContainer(X__) \
    X__(i64, id, 0, ORM_PRIMARY_KEY | ORM_AUTO_INCREMENT) \
    X__(std::vector<OrmEmployee*>, employees, {})

    OrmWithPtrContainer() = default;
    UseData(OrmWithPtrContainer);
    UseDataOrm(OrmWithPtrContainer);
};
REGISTER_JSON_TYPE(OrmWithPtrContainer);

// --- OrmWithValueContainer: 包含复合值类型容器 ---
struct OrmWithValueContainer : public Base {
    #define Xt_OrmWithValueContainer(X__) \
    X__(i64, id, 0, ORM_PRIMARY_KEY | ORM_AUTO_INCREMENT) \
    X__(std::vector<OrmPoint>, points, {})

    OrmWithValueContainer() = default;
    UseData(OrmWithValueContainer);
    UseDataOrm(OrmWithValueContainer);
};
REGISTER_JSON_TYPE(OrmWithValueContainer);

// --- OrmStatus: ORM 枚举类型 ---
enum class OrmStatus : i32 {
    Active = 0,
    Inactive = 1,
    Suspended = 2
};

// --- OrmRect: 复合值类型（用于 has_orm_value_v 测试） ---
struct OrmRect : public Base {
    #define Xt_OrmRect(X__) \
    X__(f64, left, 0.0) \
    X__(f64, top, 0.0) \
    X__(f64, width, 0.0) \
    X__(f64, height, 0.0)

    OrmRect() = default;
    UseData(OrmRect);
    UseOrmValueXt(OrmRect, Xt_OrmRect);
};
REGISTER_JSON_TYPE(OrmRect);

} // namespace sp

// ===================== ORM 类型 TypeDesc 注册 =====================
// 由于 customData.hpp 在 ORM 类型定义之前被包含，这里单独注册 ORM 类型
namespace sp {

#define Xt_OrmTypes(X__) \
X__(sp::OrmSimple, OrmSimple) \
X__(sp::OrmUser, OrmUser) \
X__(sp::OrmShape, OrmShape) \
X__(sp::OrmScene, OrmScene) \
X__(sp::OrmCompany, OrmCompany) \
X__(sp::OrmWithTuple, OrmWithTuple) \
X__(sp::OrmWithVariant, OrmWithVariant) \
X__(sp::OrmWithBasicContainers, OrmWithBasicContainers) \
X__(sp::OrmWithPtrContainer, OrmWithPtrContainer) \
X__(sp::OrmWithValueContainer, OrmWithValueContainer) \
X__(sp::OrmRect, OrmRect)

#define X_CustomTypeDesc(type, name) \
template<> struct TypeDesc<name> : TypeDescCustom<name> {};
Xt_OrmTypes(X_CustomTypeDesc)
#undef X_CustomTypeDesc
#undef Xt_OrmTypes

} // namespace sp