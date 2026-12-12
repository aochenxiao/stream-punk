// ============================================================
// SPOI 交叉测试 — Rust
// 测试从 Data.hpp 类型定义生成的访问器代码
// 覆盖: TypeId 常量、deserialize_value、访问器 get/set、注册表
// ============================================================

use std::any::Any;

// =============================== 空值标记 ===============================

#[derive(Debug, Clone)]
pub struct NullValue;

// =============================== 类型定义 ===============================
// 对应 C++ Data.hpp 中的类型，字段名和类型与元数据一致

#[derive(Debug, Clone)]
pub struct MousePosition {
    pub x: i32,
    pub y: i32,
}

#[derive(Debug, Clone)]
pub struct MQTT {
    pub host: String,
    pub user: String,
    pub pwd: String,
}

#[derive(Debug, Clone)]
pub struct Test {
    pub name: String,
    pub pwd: String,
    pub gateWay: String,
    pub mask: String,
    pub ip: String,
    pub dns1: String,
    pub dns2: String,
}

#[derive(Debug)]
pub struct AllBasicTypes {
    pub b: bool,       // C++ 字段名是 b（类型 bl）
    pub i8_v: i8,
    pub u8_v: u8,
    pub i16_v: i16,
    pub u16_v: u16,
    pub i32_v: i32,
    pub u32_v: u32,
    pub i64_v: i64,
    pub u64_v: u64,
    pub f: f32,
    pub d: f64,
    pub c: Box<dyn Any>,
    pub c8: Box<dyn Any>,
    pub c16: Box<dyn Any>,
    pub c32: Box<dyn Any>,
}

#[derive(Debug)]
pub struct Child {
    pub child_field: i32,  // Child 只有自己的字段，继承字段在 AllBasicTypes 中
}

// 以下类型由 accessor 引用，但基础测试不直接测试它们
#[derive(Debug)]
pub struct PointerDemo {
    pub rawPtr: Box<dyn Any>, pub sharedPtr: Box<dyn Any>,
    pub uniquePtr: Box<dyn Any>, pub weakSelf: Box<dyn Any>,
}

#[derive(Debug)]
pub struct ShadowTestData {
    pub numbers: Vec<i32>, pub items: std::collections::HashMap<i32, String>,
    pub optVal: Option<i32>, pub pos: Box<dyn Any>,
}

#[derive(Debug)]
pub struct Device {
    pub deviceId: String, pub manufacturer: String, pub lastSeen: Box<dyn Any>,
}

#[derive(Debug, Clone)]
pub struct NetworkDevice {
    pub ipAddress: String, pub macAddress: String, pub port: u16,
}

#[derive(Debug)]
pub struct TemplateContainer {
    pub s: String, pub u8s: String,
    pub vec: Vec<i32>, pub deq: Vec<f64>, pub lst: Vec<String>,
    pub shortForwardList: Vec<u16>, pub uintSet: Vec<u32>, pub stringHashSet: Vec<String>,
    pub intStringMap: std::collections::HashMap<i32, String>,
    pub stringFloatHashMap: std::collections::HashMap<String, f32>,
}

#[derive(Debug)]
pub struct PointerContainer {
    pub raw_ptr: Box<dyn Any>, pub shared_ptr_int: Box<dyn Any>, pub unique_ptr_int: Box<dyn Any>,
}

#[derive(Debug)]
pub struct ComplexTemplateNesting {
    pub nestedVectors: Vec<Box<dyn Any>>, pub arrayVectors: Vec<Box<dyn Any>>,
    pub mapVectors: std::collections::HashMap<String, Box<dyn Any>>, pub setVecs: Vec<Box<dyn Any>>,
}

#[derive(Debug)]
pub struct TemplateAndPointer {
    pub v_raw_ptr: Vec<Box<dyn Any>>,
    pub m_str_shared_ptr: std::collections::HashMap<String, Box<dyn Any>>,
}

// =============================== 引入生成的访问器模块 ===============================

#[path = "spoi_accessor.rs"]
mod spoi_accessor;
use spoi_accessor::*;

// =============================== 辅助函数 ===============================

/// 构造 type_id(u32 LE) + value_bytes 的字节数组
fn make_typed_value(type_id: u32, value_bytes: &[u8]) -> Vec<u8> {
    let mut data = type_id.to_le_bytes().to_vec();
    data.extend_from_slice(value_bytes);
    data
}

// =============================== 1. TypeId 常量测试 ===============================

#[test]
fn test_type_id_constants() {
    assert_eq!(TYPE_ID_U8, 26);
    assert_eq!(TYPE_ID_U16, 27);
    assert_eq!(TYPE_ID_U32, 28);
    assert_eq!(TYPE_ID_U64, 29);
    assert_eq!(TYPE_ID_I8, 30);
    assert_eq!(TYPE_ID_I16, 31);
    assert_eq!(TYPE_ID_I32, 32);
    assert_eq!(TYPE_ID_I64, 33);
    assert_eq!(TYPE_ID_F32, 34);
    assert_eq!(TYPE_ID_F64, 35);
    assert_eq!(TYPE_ID_STRING, 9);
    assert_eq!(TYPE_ID_BOOL, 40);
}

// =============================== 2. deserialize_value 测试 ===============================

#[test]
fn test_deserialize_u8() {
    let data = make_typed_value(TYPE_ID_U8, &[42]);
    let val = deserialize_value(&data);
    assert_eq!(*val.downcast_ref::<u8>().unwrap(), 42u8);
}

#[test]
fn test_deserialize_u8_empty() {
    let data = make_typed_value(TYPE_ID_U8, &[]);
    let val = deserialize_value(&data);
    assert_eq!(*val.downcast_ref::<u8>().unwrap(), 0u8);
}

#[test]
fn test_deserialize_i32() {
    let data = make_typed_value(TYPE_ID_I32, &100i32.to_le_bytes());
    let val = deserialize_value(&data);
    assert_eq!(*val.downcast_ref::<i32>().unwrap(), 100i32);
}

#[test]
fn test_deserialize_i32_neg() {
    let data = make_typed_value(TYPE_ID_I32, &(-1i32).to_le_bytes());
    let val = deserialize_value(&data);
    assert_eq!(*val.downcast_ref::<i32>().unwrap(), -1i32);
}

#[test]
fn test_deserialize_f64() {
    let data = make_typed_value(TYPE_ID_F64, &3.14f64.to_le_bytes());
    let val = deserialize_value(&data);
    assert!((*val.downcast_ref::<f64>().unwrap() - 3.14f64).abs() < 1e-10);
}

#[test]
fn test_deserialize_string() {
    let s = "hello";
    let data = make_typed_value(TYPE_ID_STRING, s.as_bytes());
    let val = deserialize_value(&data);
    assert_eq!(val.downcast_ref::<String>().unwrap(), "hello");
}

#[test]
fn test_deserialize_string_empty() {
    let data = make_typed_value(TYPE_ID_STRING, &[]);
    let val = deserialize_value(&data);
    assert_eq!(val.downcast_ref::<String>().unwrap(), "");
}

#[test]
fn test_deserialize_bool_true() {
    let data = make_typed_value(TYPE_ID_BOOL, &[1]);
    let val = deserialize_value(&data);
    assert_eq!(*val.downcast_ref::<bool>().unwrap(), true);
}

#[test]
fn test_deserialize_bool_false() {
    let data = make_typed_value(TYPE_ID_BOOL, &[0]);
    let val = deserialize_value(&data);
    assert_eq!(*val.downcast_ref::<bool>().unwrap(), false);
}

#[test]
fn test_deserialize_short_data() {
    let data = vec![0x01, 0x02, 0x03]; // 不足 4 字节
    let val = deserialize_value(&data);
    assert!(val.downcast_ref::<NullValue>().is_some());
}

#[test]
fn test_deserialize_unknown_type_id() {
    let data = make_typed_value(9999, &[1, 2, 3]);
    let val = deserialize_value(&data);
    assert!(val.downcast_ref::<Vec<u8>>().is_some());
}

// =============================== 3. MousePosition 访问器测试 ===============================

#[test]
fn test_mouse_position_field_count() {
    let acc = MousePositionAccessor;
    assert_eq!(acc.field_count(), 2);
}

#[test]
fn test_mouse_position_get_field() {
    let acc = MousePositionAccessor;
    let obj = MousePosition { x: 10, y: 20 };
    let obj_any: &dyn Any = &obj;

    assert_eq!(*acc.get_field(obj_any, 0).unwrap().downcast_ref::<i32>().unwrap(), 10);
    assert_eq!(*acc.get_field(obj_any, 1).unwrap().downcast_ref::<i32>().unwrap(), 20);
    assert!(acc.get_field(obj_any, 2).is_none()); // 越界
}

#[test]
fn test_mouse_position_set_field() {
    let acc = MousePositionAccessor;
    let mut obj = MousePosition { x: 0, y: 0 };
    let obj_any: &mut dyn Any = &mut obj;

    acc.set_field(obj_any, 0, Box::new(100i32));
    acc.set_field(obj_any, 1, Box::new(200i32));

    assert_eq!(obj.x, 100);
    assert_eq!(obj.y, 200);
}

#[test]
fn test_mouse_position_set_field_wrong_type() {
    let acc = MousePositionAccessor;
    let mut obj = MousePosition { x: 10, y: 20 };
    let obj_any: &mut dyn Any = &mut obj;

    // 设置错误类型不应改变值
    acc.set_field(obj_any, 0, Box::new("wrong".to_string()));
    assert_eq!(obj.x, 10); // 未改变
}

#[test]
fn test_mouse_position_set_field_out_of_bounds() {
    let acc = MousePositionAccessor;
    let mut obj = MousePosition { x: 10, y: 20 };
    let obj_any: &mut dyn Any = &mut obj;

    acc.set_field(obj_any, 99, Box::new(999i32));
    assert_eq!(obj.x, 10);
    assert_eq!(obj.y, 20);
}

// =============================== 4. MQTT 访问器测试 ===============================

#[test]
fn test_mqtt_field_count() {
    let acc = MQTTAccessor;
    assert_eq!(acc.field_count(), 3);
}

#[test]
fn test_mqtt_get_field() {
    let acc = MQTTAccessor;
    let obj = MQTT {
        host: "localhost".to_string(),
        user: "admin".to_string(),
        pwd: "secret".to_string(),
    };
    let obj_any: &dyn Any = &obj;

    assert_eq!(acc.get_field(obj_any, 0).unwrap().downcast_ref::<String>().unwrap(), "localhost");
    assert_eq!(acc.get_field(obj_any, 1).unwrap().downcast_ref::<String>().unwrap(), "admin");
    assert_eq!(acc.get_field(obj_any, 2).unwrap().downcast_ref::<String>().unwrap(), "secret");
    assert!(acc.get_field(obj_any, 3).is_none());
}

#[test]
fn test_mqtt_set_field() {
    let acc = MQTTAccessor;
    let mut obj = MQTT {
        host: String::new(),
        user: String::new(),
        pwd: String::new(),
    };
    let obj_any: &mut dyn Any = &mut obj;

    acc.set_field(obj_any, 0, Box::new("mqtt.example.com".to_string()));
    acc.set_field(obj_any, 1, Box::new("user1".to_string()));
    acc.set_field(obj_any, 2, Box::new("pass123".to_string()));

    assert_eq!(obj.host, "mqtt.example.com");
    assert_eq!(obj.user, "user1");
    assert_eq!(obj.pwd, "pass123");
}

// =============================== 5. Test 访问器测试 ===============================

#[test]
fn test_test_field_count() {
    let acc = TestAccessor;
    assert_eq!(acc.field_count(), 7);
}

#[test]
fn test_test_get_field() {
    let acc = TestAccessor;
    let obj = Test {
        name: "net1".to_string(),
        pwd: "pwd1".to_string(),
        gateWay: "192.168.1.1".to_string(),
        mask: "255.255.255.0".to_string(),
        ip: "192.168.1.100".to_string(),
        dns1: "8.8.8.8".to_string(),
        dns2: "8.8.4.4".to_string(),
    };
    let obj_any: &dyn Any = &obj;

    assert_eq!(acc.get_field(obj_any, 0).unwrap().downcast_ref::<String>().unwrap(), "net1");
    assert_eq!(acc.get_field(obj_any, 4).unwrap().downcast_ref::<String>().unwrap(), "192.168.1.100");
    assert_eq!(acc.get_field(obj_any, 6).unwrap().downcast_ref::<String>().unwrap(), "8.8.4.4");
}

#[test]
fn test_test_set_field() {
    let acc = TestAccessor;
    let mut obj = Test {
        name: String::new(), pwd: String::new(), gateWay: String::new(),
        mask: String::new(), ip: String::new(), dns1: String::new(), dns2: String::new(),
    };
    let obj_any: &mut dyn Any = &mut obj;

    acc.set_field(obj_any, 0, Box::new("test-net".to_string()));
    acc.set_field(obj_any, 3, Box::new("255.0.0.0".to_string()));
    acc.set_field(obj_any, 6, Box::new("1.1.1.1".to_string()));

    assert_eq!(obj.name, "test-net");
    assert_eq!(obj.mask, "255.0.0.0");
    assert_eq!(obj.dns2, "1.1.1.1");
}

// =============================== 6. AllBasicTypes 访问器测试 ===============================

#[test]
fn test_all_basic_types_field_count() {
    let acc = AllBasicTypesAccessor;
    assert_eq!(acc.field_count(), 15);
}

#[test]
fn test_all_basic_types_get_field() {
    let acc = AllBasicTypesAccessor;
    let obj = AllBasicTypes {
        b: true, i8_v: -1, u8_v: 255,
        i16_v: -32768, u16_v: 65535,
        i32_v: -2147483648, u32_v: 4294967295,
        i64_v: -9223372036854775808, u64_v: 18446744073709551615,
        f: 1.5f32, d: 2.718281828f64,
        c: Box::new(65u8),    // 'A'
        c8: Box::new(66u8),   // 'B'
        c16: Box::new(0x4e2du16), // 中
        c32: Box::new(0x1f600u32), // 😀
    };
    let obj_any: &dyn Any = &obj;

    assert_eq!(*acc.get_field(obj_any, 0).unwrap().downcast_ref::<bool>().unwrap(), true);
    assert_eq!(*acc.get_field(obj_any, 1).unwrap().downcast_ref::<i8>().unwrap(), -1i8);
    assert_eq!(*acc.get_field(obj_any, 2).unwrap().downcast_ref::<u8>().unwrap(), 255u8);
    assert_eq!(*acc.get_field(obj_any, 3).unwrap().downcast_ref::<i16>().unwrap(), -32768i16);
    assert_eq!(*acc.get_field(obj_any, 4).unwrap().downcast_ref::<u16>().unwrap(), 65535u16);
    assert_eq!(*acc.get_field(obj_any, 5).unwrap().downcast_ref::<i32>().unwrap(), -2147483648i32);
    assert_eq!(*acc.get_field(obj_any, 6).unwrap().downcast_ref::<u32>().unwrap(), 4294967295u32);
    assert_eq!(*acc.get_field(obj_any, 7).unwrap().downcast_ref::<i64>().unwrap(), -9223372036854775808i64);
    assert_eq!(*acc.get_field(obj_any, 8).unwrap().downcast_ref::<u64>().unwrap(), 18446744073709551615u64);
    assert!((*acc.get_field(obj_any, 9).unwrap().downcast_ref::<f32>().unwrap() - 1.5f32).abs() < 1e-6);
    assert!((*acc.get_field(obj_any, 10).unwrap().downcast_ref::<f64>().unwrap() - 2.718281828f64).abs() < 1e-10);
}

#[test]
fn test_all_basic_types_set_field() {
    let acc = AllBasicTypesAccessor;
    let mut obj = AllBasicTypes {
        b: false, i8_v: 0, u8_v: 0,
        i16_v: 0, u16_v: 0,
        i32_v: 0, u32_v: 0,
        i64_v: 0, u64_v: 0,
        f: 0.0, d: 0.0,
        c: Box::new(0u8), c8: Box::new(0u8),
        c16: Box::new(0u16), c32: Box::new(0u32),
    };
    let obj_any: &mut dyn Any = &mut obj;

    acc.set_field(obj_any, 0, Box::new(true));
    acc.set_field(obj_any, 1, Box::new(-128i8));
    acc.set_field(obj_any, 2, Box::new(128u8));
    acc.set_field(obj_any, 5, Box::new(42i32));
    acc.set_field(obj_any, 9, Box::new(3.14f32));
    acc.set_field(obj_any, 10, Box::new(2.71f64));
    acc.set_field(obj_any, 11, Box::new(Box::new(88u8) as Box<dyn Any>));
    acc.set_field(obj_any, 14, Box::new(Box::new(0x263au32) as Box<dyn Any>));

    assert_eq!(obj.b, true);
    assert_eq!(obj.i8_v, -128i8);
    assert_eq!(obj.u8_v, 128u8);
    assert_eq!(obj.i32_v, 42);
    assert!((obj.f - 3.14f32).abs() < 1e-6);
    assert!((obj.d - 2.71f64).abs() < 1e-10);
    // 验证 ch 字段
    assert_eq!(*obj.c.downcast_ref::<u8>().unwrap(), 88u8);
    assert_eq!(*obj.c32.downcast_ref::<u32>().unwrap(), 0x263au32);
}

// =============================== 7. Child 访问器测试 ===============================

#[test]
fn test_child_field_count() {
    let acc = ChildAccessor;
    assert_eq!(acc.field_count(), 1);
}

#[test]
fn test_child_get_field() {
    let acc = ChildAccessor;
    let obj = Child { child_field: 999 };
    let obj_any: &dyn Any = &obj;

    assert_eq!(*acc.get_field(obj_any, 0).unwrap().downcast_ref::<i32>().unwrap(), 999);
    assert!(acc.get_field(obj_any, 1).is_none());
}

#[test]
fn test_child_set_field() {
    let acc = ChildAccessor;
    let mut obj = Child { child_field: 0 };
    let obj_any: &mut dyn Any = &mut obj;

    acc.set_field(obj_any, 0, Box::new(777i32));
    assert_eq!(obj.child_field, 777);
}

// =============================== 8. SpoiAccessorRegistry 测试 ===============================

#[test]
fn test_registry_contains_all_types() {
    let registry = create_spoi_accessor_registry();
    assert!(registry.contains_key("MousePosition"));
    assert!(registry.contains_key("MQTT"));
    assert!(registry.contains_key("Test"));
    assert!(registry.contains_key("AllBasicTypes"));
    assert!(registry.contains_key("Child"));
    assert_eq!(registry.len(), 13);
}

#[test]
fn test_registry_get_via_name() {
    let registry = create_spoi_accessor_registry();
    let acc = registry.get("MousePosition").unwrap();
    assert_eq!(acc.field_count(), 2);

    let acc = registry.get("Test").unwrap();
    assert_eq!(acc.field_count(), 7);

    let acc = registry.get("AllBasicTypes").unwrap();
    assert_eq!(acc.field_count(), 15);

    let acc = registry.get("Child").unwrap();
    assert_eq!(acc.field_count(), 1);
}

#[test]
fn test_registry_unknown_type() {
    let registry = create_spoi_accessor_registry();
    assert!(registry.get("NonExistentType").is_none());
}

#[test]
fn test_registry_driven_get_set() {
    let registry = create_spoi_accessor_registry();

    let acc = registry.get("MousePosition").unwrap();
    let mut obj = MousePosition { x: 0, y: 0 };
    let obj_any: &mut dyn Any = &mut obj;

    acc.set_field(obj_any, 0, Box::new(42i32));
    acc.set_field(obj_any, 1, Box::new(84i32));

    let obj_ref: &dyn Any = &obj;
    assert_eq!(*acc.get_field(obj_ref, 0).unwrap().downcast_ref::<i32>().unwrap(), 42);
    assert_eq!(*acc.get_field(obj_ref, 1).unwrap().downcast_ref::<i32>().unwrap(), 84);
}

#[test]
fn test_registry_driven_mqtt() {
    let registry = create_spoi_accessor_registry();

    let acc = registry.get("MQTT").unwrap();
    let mut obj = MQTT { host: String::new(), user: String::new(), pwd: String::new() };
    let obj_any: &mut dyn Any = &mut obj;

    acc.set_field(obj_any, 0, Box::new("broker.local".to_string()));
    acc.set_field(obj_any, 1, Box::new("dev".to_string()));

    let obj_ref: &dyn Any = &obj;
    assert_eq!(acc.get_field(obj_ref, 0).unwrap().downcast_ref::<String>().unwrap(), "broker.local");
    assert_eq!(acc.get_field(obj_ref, 1).unwrap().downcast_ref::<String>().unwrap(), "dev");
}

// =============================== 9. 边界条件测试 ===============================

#[test]
fn test_deserialize_i64_max() {
    let data = make_typed_value(TYPE_ID_I64, &i64::MAX.to_le_bytes());
    let val = deserialize_value(&data);
    assert_eq!(*val.downcast_ref::<i64>().unwrap(), i64::MAX);
}

#[test]
fn test_deserialize_i64_min() {
    let data = make_typed_value(TYPE_ID_I64, &i64::MIN.to_le_bytes());
    let val = deserialize_value(&data);
    assert_eq!(*val.downcast_ref::<i64>().unwrap(), i64::MIN);
}

#[test]
fn test_deserialize_u64_max() {
    let data = make_typed_value(TYPE_ID_U64, &u64::MAX.to_le_bytes());
    let val = deserialize_value(&data);
    assert_eq!(*val.downcast_ref::<u64>().unwrap(), u64::MAX);
}

#[test]
fn test_deserialize_f32_nan() {
    let data = make_typed_value(TYPE_ID_F32, &f32::NAN.to_le_bytes());
    let val = deserialize_value(&data);
    assert!(val.downcast_ref::<f32>().unwrap().is_nan());
}

#[test]
fn test_deserialize_f64_inf() {
    let data = make_typed_value(TYPE_ID_F64, &f64::INFINITY.to_le_bytes());
    let val = deserialize_value(&data);
    assert!(val.downcast_ref::<f64>().unwrap().is_infinite());
}

#[test]
fn test_deserialize_utf8_chinese() {
    let s = "你好世界";
    let data = make_typed_value(TYPE_ID_STRING, s.as_bytes());
    let val = deserialize_value(&data);
    assert_eq!(val.downcast_ref::<String>().unwrap(), "你好世界");
}

#[test]
fn test_deserialize_i32_short_value_bytes() {
    let data = make_typed_value(TYPE_ID_I32, &[0x01]);
    let val = deserialize_value(&data);
    assert_eq!(*val.downcast_ref::<i32>().unwrap(), 0i32);
}

#[test]
fn test_get_field_wrong_type_downcast() {
    let acc = MousePositionAccessor;
    let obj = MQTT { host: "h".to_string(), user: "u".to_string(), pwd: "p".to_string() };
    let obj_any: &dyn Any = &obj;

    // 对 MQTT 对象使用 MousePositionAccessor 应返回 None
    assert!(acc.get_field(obj_any, 0).is_none());
}

#[test]
fn test_set_field_wrong_type_downcast() {
    let acc = MousePositionAccessor;
    let mut obj = MQTT { host: "h".to_string(), user: "u".to_string(), pwd: "p".to_string() };
    let obj_any: &mut dyn Any = &mut obj;

    // 对 MQTT 对象使用 MousePositionAccessor set 不应 panic
    acc.set_field(obj_any, 0, Box::new(999i32));
    // MQTT 对象不应被修改
    assert_eq!(obj.host, "h");
}