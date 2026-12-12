// ============================================================
// SPOI 刁钻交叉测试 — Rust（独立重写版）
// 从 Data.hpp 真实类型定义的元数据出发，测试生成的访问器代码
// 设计原则：测试在理论上是正确的，如果失败则说明 sp-gen 有 bug
// 不参考任何已有测试，完全独立编写
// ============================================================

use std::any::Any;
use std::collections::HashMap;

// =============================== 空值标记 ===============================

#[derive(Debug, Clone)]
pub struct NullValue;

// =============================== 类型定义（与 C++ Data.hpp 字段名一致） ===============================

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
    pub b: bool,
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
    pub c: Box<dyn Any>,    // ch
    pub c8: Box<dyn Any>,   // ch8
    pub c16: Box<dyn Any>,  // ch16
    pub c32: Box<dyn Any>,  // ch32
}

#[derive(Debug)]
pub struct Child {
    pub child_field: i32,
}

#[derive(Debug)]
pub struct PointerDemo {
    pub rawPtr: Box<dyn Any>,
    pub sharedPtr: Box<dyn Any>,
    pub uniquePtr: Box<dyn Any>,
    pub weakSelf: Box<dyn Any>,
}

#[derive(Debug)]
pub struct ShadowTestData {
    pub numbers: Vec<i32>,
    pub items: HashMap<i32, String>,
    pub optVal: Option<i32>,
    pub pos: Box<dyn Any>,
}

#[derive(Debug)]
pub struct Device {
    pub deviceId: String,
    pub manufacturer: String,
    pub lastSeen: Box<dyn Any>,
}

#[derive(Debug, Clone)]
pub struct NetworkDevice {
    pub ipAddress: String,
    pub macAddress: String,
    pub port: u16,
}

// ──────────── 新增类型 ────────────

/// 对应 C++: TemplateContainer（全部 STL 容器）
#[derive(Debug)]
pub struct TemplateContainer {
    pub s: String,                              // C++: std::string
    pub u8s: String,                            // C++: std::u8string
    pub vec: Vec<i32>,                          // C++: std::vector<int>
    pub deq: Vec<f64>,                          // C++: std::deque<double>
    pub lst: Vec<String>,                       // C++: std::list<std::string>
    pub shortForwardList: Vec<u16>,             // C++: std::forward_list<u16>
    pub uintSet: Vec<u32>,                      // C++: std::set<unsigned>
    pub stringHashSet: Vec<String>,             // C++: std::unordered_set<std::string>
    pub intStringMap: HashMap<i32, String>,     // C++: std::map<int, std::string>
    // 理论正确：std::unordered_map<std::string, float> → HashMap<String, f32>
    pub stringFloatHashMap: HashMap<String, f32>,
}

/// 对应 C++: PointerContainer（指针容器）
/// 理论正确：所有指针类型（int*、Sptr<int>、Uptr<int>）→ Box<dyn Any>
#[derive(Debug)]
pub struct PointerContainer {
    pub raw_ptr: Box<dyn Any>,         // C++: int*
    pub shared_ptr_int: Box<dyn Any>,  // C++: Sptr<int>
    pub unique_ptr_int: Box<dyn Any>,  // C++: Uptr<int>
}

/// 对应 C++: ComplexTemplateNesting（嵌套容器）
#[derive(Debug)]
pub struct ComplexTemplateNesting {
    pub nestedVectors: Vec<Box<dyn Any>>,             // C++: vector<vector<vector<u64>>>
    pub arrayVectors: Vec<Box<dyn Any>>,              // C++: vector<vector<f32>>
    pub mapVectors: HashMap<String, Box<dyn Any>>,    // C++: map<string, vector<u32>>
    pub setVecs: Vec<Box<dyn Any>>,                   // C++: set<vector<i64>>
}

/// 对应 C++: TemplateAndPointer（模板+指针组合）
#[derive(Debug)]
pub struct TemplateAndPointer {
    pub v_raw_ptr: Vec<Box<dyn Any>>,               // C++: vector<int*>
    pub m_str_shared_ptr: HashMap<String, Box<dyn Any>>,  // C++: map<string, Sptr<int>>
}

// =============================== 引入生成的访问器模块 ===============================

#[path = "spoi_accessor.rs"]
mod spoi_accessor;
use spoi_accessor::*;

// =============================== 辅助函数 ===============================

fn make_typed_value(type_id: u32, value_bytes: &[u8]) -> Vec<u8> {
    let mut data = type_id.to_le_bytes().to_vec();
    data.extend_from_slice(value_bytes);
    data
}

// =============================== 第1部分：TypeId 常量完整验证 ===============================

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

// =============================== 第2部分：deserialize_value 刁钻边界测试 ===============================

#[test]
fn test_deserialize_zero_length() {
    let val = deserialize_value(&[]);
    assert!(val.downcast_ref::<NullValue>().is_some());
}

#[test]
fn test_deserialize_exactly_4_bytes() {
    let data = TYPE_ID_U8.to_le_bytes().to_vec();
    let val = deserialize_value(&data);
    assert_eq!(*val.downcast_ref::<u8>().unwrap(), 0u8);
}

#[test]
fn test_deserialize_u8_max() {
    let data = make_typed_value(TYPE_ID_U8, &[255]);
    assert_eq!(*deserialize_value(&data).downcast_ref::<u8>().unwrap(), 255u8);
}

#[test]
fn test_deserialize_i8_min() {
    let data = make_typed_value(TYPE_ID_I8, &[(-128i8) as u8]);
    assert_eq!(*deserialize_value(&data).downcast_ref::<i8>().unwrap(), -128i8);
}

#[test]
fn test_deserialize_u16_max() {
    let data = make_typed_value(TYPE_ID_U16, &65535u16.to_le_bytes());
    assert_eq!(*deserialize_value(&data).downcast_ref::<u16>().unwrap(), 65535u16);
}

#[test]
fn test_deserialize_i16_min() {
    let data = make_typed_value(TYPE_ID_I16, &(-32768i16).to_le_bytes());
    assert_eq!(*deserialize_value(&data).downcast_ref::<i16>().unwrap(), -32768i16);
}

#[test]
fn test_deserialize_i32_max() {
    let data = make_typed_value(TYPE_ID_I32, &i32::MAX.to_le_bytes());
    assert_eq!(*deserialize_value(&data).downcast_ref::<i32>().unwrap(), i32::MAX);
}

#[test]
fn test_deserialize_i32_min() {
    let data = make_typed_value(TYPE_ID_I32, &i32::MIN.to_le_bytes());
    assert_eq!(*deserialize_value(&data).downcast_ref::<i32>().unwrap(), i32::MIN);
}

#[test]
fn test_deserialize_u32_max() {
    let data = make_typed_value(TYPE_ID_U32, &u32::MAX.to_le_bytes());
    assert_eq!(*deserialize_value(&data).downcast_ref::<u32>().unwrap(), u32::MAX);
}

#[test]
fn test_deserialize_i64_max() {
    let data = make_typed_value(TYPE_ID_I64, &i64::MAX.to_le_bytes());
    assert_eq!(*deserialize_value(&data).downcast_ref::<i64>().unwrap(), i64::MAX);
}

#[test]
fn test_deserialize_i64_min() {
    let data = make_typed_value(TYPE_ID_I64, &i64::MIN.to_le_bytes());
    assert_eq!(*deserialize_value(&data).downcast_ref::<i64>().unwrap(), i64::MIN);
}

#[test]
fn test_deserialize_u64_max() {
    let data = make_typed_value(TYPE_ID_U64, &u64::MAX.to_le_bytes());
    assert_eq!(*deserialize_value(&data).downcast_ref::<u64>().unwrap(), u64::MAX);
}

#[test]
fn test_deserialize_f32_neg_zero() {
    let data = make_typed_value(TYPE_ID_F32, &(-0.0f32).to_le_bytes());
    assert_eq!(deserialize_value(&data).downcast_ref::<f32>().unwrap().to_bits(), (-0.0f32).to_bits());
}

#[test]
fn test_deserialize_f32_nan() {
    let data = make_typed_value(TYPE_ID_F32, &f32::NAN.to_le_bytes());
    assert!(deserialize_value(&data).downcast_ref::<f32>().unwrap().is_nan());
}

#[test]
fn test_deserialize_f64_inf() {
    let data = make_typed_value(TYPE_ID_F64, &f64::INFINITY.to_le_bytes());
    assert!(deserialize_value(&data).downcast_ref::<f64>().unwrap().is_infinite());
}

#[test]
fn test_deserialize_f64_neg_inf() {
    let data = make_typed_value(TYPE_ID_F64, &f64::NEG_INFINITY.to_le_bytes());
    let val = deserialize_value(&data);
    let v = val.downcast_ref::<f64>().unwrap();
    assert!(v.is_infinite() && *v < 0.0);
}

#[test]
fn test_deserialize_string_utf8_chinese() {
    let s = "你好世界";
    let data = make_typed_value(TYPE_ID_STRING, s.as_bytes());
    assert_eq!(deserialize_value(&data).downcast_ref::<String>().unwrap(), "你好世界");
}

#[test]
fn test_deserialize_string_utf8_emoji() {
    let s = "🦀 Rust 🚀";
    let data = make_typed_value(TYPE_ID_STRING, s.as_bytes());
    assert_eq!(deserialize_value(&data).downcast_ref::<String>().unwrap(), "🦀 Rust 🚀");
}

#[test]
fn test_deserialize_string_embedded_null() {
    let s = "before\0after";
    let data = make_typed_value(TYPE_ID_STRING, s.as_bytes());
    let result = deserialize_value(&data);
    let got = result.downcast_ref::<String>().unwrap();
    assert_eq!(got.len(), s.len());
}

#[test]
fn test_deserialize_bool_nonzero_byte() {
    let data = make_typed_value(TYPE_ID_BOOL, &[42]);
    assert_eq!(*deserialize_value(&data).downcast_ref::<bool>().unwrap(), true);
}

#[test]
fn test_deserialize_short_data() {
    let data = vec![0x01, 0x02, 0x03];
    assert!(deserialize_value(&data).downcast_ref::<NullValue>().is_some());
}

#[test]
fn test_deserialize_unknown_type_id() {
    let data = make_typed_value(9999, &[1, 2, 3]);
    assert!(deserialize_value(&data).downcast_ref::<Vec<u8>>().is_some());
}

#[test]
fn test_deserialize_i32_short_bytes() {
    let data = make_typed_value(TYPE_ID_I32, &[0x01]); // 只有 1 字节
    assert_eq!(*deserialize_value(&data).downcast_ref::<i32>().unwrap(), 0i32);
}

#[test]
fn test_deserialize_f64_short_bytes() {
    let data = make_typed_value(TYPE_ID_F64, &[1, 2, 3]); // 只有 3 字节
    assert!((*deserialize_value(&data).downcast_ref::<f64>().unwrap() - 0.0).abs() < 1e-10);
}

// =============================== 第3部分：MousePosition 刁钻测试 ===============================

#[test]
fn test_mouse_position_field_count() {
    assert_eq!(MousePositionAccessor.field_count(), 2);
}

#[test]
fn test_mouse_position_get_set_roundtrip() {
    let acc = MousePositionAccessor;
    let mut obj = MousePosition { x: 0, y: 0 };
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 0, Box::new(100i32));
        acc.set_field(om, 1, Box::new(200i32));
    }
    let or: &dyn Any = &obj;
    assert_eq!(*acc.get_field(or, 0).unwrap().downcast_ref::<i32>().unwrap(), 100);
    assert_eq!(*acc.get_field(or, 1).unwrap().downcast_ref::<i32>().unwrap(), 200);
}

#[test]
fn test_mouse_position_get_out_of_bounds() {
    let acc = MousePositionAccessor;
    let obj = MousePosition { x: 10, y: 20 };
    let or: &dyn Any = &obj;
    assert!(acc.get_field(or, 2).is_none());
    assert!(acc.get_field(or, 999).is_none());
    assert!(acc.get_field(or, usize::MAX).is_none());
}

#[test]
fn test_mouse_position_set_wrong_type_no_panic() {
    let acc = MousePositionAccessor;
    let mut obj = MousePosition { x: 10, y: 20 };
    let om: &mut dyn Any = &mut obj;
    acc.set_field(om, 0, Box::new("wrong".to_string()));
    acc.set_field(om, 0, Box::new(3.14f64));
    acc.set_field(om, 0, Box::new(true));
    assert_eq!(obj.x, 10);
}

#[test]
fn test_mouse_position_rapid_cycle() {
    let acc = MousePositionAccessor;
    let mut obj = MousePosition { x: 0, y: 0 };
    for i in 0..100 {
        {
            let om: &mut dyn Any = &mut obj;
            acc.set_field(om, 0, Box::new(i));
            acc.set_field(om, 1, Box::new(i * 2));
        }
        let or: &dyn Any = &obj;
        assert_eq!(*acc.get_field(or, 0).unwrap().downcast_ref::<i32>().unwrap(), i);
        assert_eq!(*acc.get_field(or, 1).unwrap().downcast_ref::<i32>().unwrap(), i * 2);
    }
}

// =============================== 第4部分：MQTT 刁钻测试 ===============================

#[test]
fn test_mqtt_field_count() {
    assert_eq!(MQTTAccessor.field_count(), 3);
}

#[test]
fn test_mqtt_empty_strings() {
    let acc = MQTTAccessor;
    let mut obj = MQTT { host: "x".into(), user: "x".into(), pwd: "x".into() };
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 0, Box::new("".to_string()));
        acc.set_field(om, 1, Box::new("".to_string()));
        acc.set_field(om, 2, Box::new("".to_string()));
    }
    let or: &dyn Any = &obj;
    assert_eq!(acc.get_field(or, 0).unwrap().downcast_ref::<String>().unwrap(), "");
    assert_eq!(acc.get_field(or, 1).unwrap().downcast_ref::<String>().unwrap(), "");
    assert_eq!(acc.get_field(or, 2).unwrap().downcast_ref::<String>().unwrap(), "");
}

#[test]
fn test_mqtt_special_chars() {
    let acc = MQTTAccessor;
    let mut obj = MQTT { host: String::new(), user: String::new(), pwd: String::new() };
    let special = "line1\nline2\r\n\t\"quoted\"\\backslash\u{0000}null";
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 0, Box::new(special.to_string()));
    }
    let or: &dyn Any = &obj;
    assert_eq!(acc.get_field(or, 0).unwrap().downcast_ref::<String>().unwrap(), special);
}

#[test]
fn test_mqtt_cross_type_get() {
    let acc = MQTTAccessor;
    let obj = MousePosition { x: 10, y: 20 };
    let or: &dyn Any = &obj;
    assert!(acc.get_field(or, 0).is_none());
}

#[test]
fn test_mqtt_cross_type_set() {
    let acc = MQTTAccessor;
    let mut obj = MousePosition { x: 10, y: 20 };
    let om: &mut dyn Any = &mut obj;
    acc.set_field(om, 0, Box::new("hacked".to_string()));
    assert_eq!(obj.x, 10);
    assert_eq!(obj.y, 20);
}

// =============================== 第5部分：Test 刁钻测试（7 个 string 字段） ===============================

#[test]
fn test_test_field_count() {
    assert_eq!(TestAccessor.field_count(), 7);
}

#[test]
fn test_test_get_set_all() {
    let acc = TestAccessor;
    let mut obj = Test {
        name: String::new(), pwd: String::new(), gateWay: String::new(),
        mask: String::new(), ip: String::new(), dns1: String::new(), dns2: String::new(),
    };
    let values = ["name_val", "pwd_val", "gw_val", "mask_val", "ip_val", "dns1_val", "dns2_val"];
    {
        let om: &mut dyn Any = &mut obj;
        for (i, v) in values.iter().enumerate() {
            acc.set_field(om, i, Box::new(v.to_string()));
        }
    }
    let or: &dyn Any = &obj;
    for (i, v) in values.iter().enumerate() {
        assert_eq!(acc.get_field(or, i).unwrap().downcast_ref::<String>().unwrap(), *v);
    }
}

#[test]
fn test_test_out_of_bounds() {
    let acc = TestAccessor;
    let obj = Test {
        name: "n".into(), pwd: "p".into(), gateWay: "g".into(),
        mask: "m".into(), ip: "i".into(), dns1: "d1".into(), dns2: "d2".into(),
    };
    let or: &dyn Any = &obj;
    assert!(acc.get_field(or, 7).is_none());
    assert!(acc.get_field(or, 100).is_none());
}

// =============================== 第6部分：字段名碰撞测试 ===============================

#[test]
fn test_field_name_collision_pwd() {
    // Test.pwd（索引 1）vs MQTT.pwd（索引 2），确保各自独立
    let test_acc = TestAccessor;
    let mqtt_acc = MQTTAccessor;

    let mut test_obj = Test {
        name: String::new(), pwd: "test_pwd".into(), gateWay: String::new(),
        mask: String::new(), ip: String::new(), dns1: String::new(), dns2: String::new(),
    };
    let mqtt_obj = MQTT { host: "h".into(), user: "u".into(), pwd: "mqtt_pwd".into() };

    let tr: &dyn Any = &test_obj;
    let mr: &dyn Any = &mqtt_obj;
    assert_eq!(test_acc.get_field(tr, 1).unwrap().downcast_ref::<String>().unwrap(), "test_pwd");
    assert_eq!(mqtt_acc.get_field(mr, 2).unwrap().downcast_ref::<String>().unwrap(), "mqtt_pwd");

    // 修改 Test.pwd 不影响 MQTT.pwd
    let tm: &mut dyn Any = &mut test_obj;
    test_acc.set_field(tm, 1, Box::new("new_test_pwd".to_string()));
    assert_eq!(test_obj.pwd, "new_test_pwd");
    assert_eq!(mqtt_obj.pwd, "mqtt_pwd");
}

// =============================== 第7部分：AllBasicTypes 刁钻测试 ===============================

#[test]
fn test_all_basic_types_field_count() {
    assert_eq!(AllBasicTypesAccessor.field_count(), 15);
}

#[test]
fn test_all_basic_types_set_get_all() {
    let acc = AllBasicTypesAccessor;
    let mut obj = AllBasicTypes {
        b: false, i8_v: 0, u8_v: 0, i16_v: 0, u16_v: 0,
        i32_v: 0, u32_v: 0, i64_v: 0, u64_v: 0,
        f: 0.0, d: 0.0,
        c: Box::new(0u8), c8: Box::new(0u8), c16: Box::new(0u16), c32: Box::new(0u32),
    };
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 0, Box::new(true));
        acc.set_field(om, 1, Box::new(-100i8));
        acc.set_field(om, 2, Box::new(200u8));
        acc.set_field(om, 3, Box::new(-30000i16));
        acc.set_field(om, 4, Box::new(60000u16));
        acc.set_field(om, 5, Box::new(-2000000000i32));
        acc.set_field(om, 6, Box::new(4000000000u32));
        acc.set_field(om, 7, Box::new(-9000000000000000000i64));
        acc.set_field(om, 8, Box::new(18000000000000000000u64));
        acc.set_field(om, 9, Box::new(3.14f32));
        acc.set_field(om, 10, Box::new(2.718281828f64));
    }
    assert_eq!(obj.b, true);
    assert_eq!(obj.i8_v, -100);
    assert_eq!(obj.u8_v, 200);
    assert_eq!(obj.i16_v, -30000);
    assert_eq!(obj.u16_v, 60000);
    assert_eq!(obj.i32_v, -2000000000);
    assert_eq!(obj.u32_v, 4000000000u32);
    assert_eq!(obj.i64_v, -9000000000000000000);
    assert_eq!(obj.u64_v, 18000000000000000000);
    assert!((obj.f - 3.14f32).abs() < 1e-6);
    assert!((obj.d - 2.718281828f64).abs() < 1e-10);
}

#[test]
fn test_all_basic_types_ch_fields() {
    // 理论正确：ch/ch8/ch16/ch32 通过 Box<dyn Any> 设置和获取
    let acc = AllBasicTypesAccessor;
    let mut obj = AllBasicTypes {
        b: false, i8_v: 0, u8_v: 0, i16_v: 0, u16_v: 0,
        i32_v: 0, u32_v: 0, i64_v: 0, u64_v: 0,
        f: 0.0, d: 0.0,
        c: Box::new(0u8), c8: Box::new(0u8), c16: Box::new(0u16), c32: Box::new(0u32),
    };
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 11, Box::new(Box::new(88u8) as Box<dyn Any>));
        acc.set_field(om, 12, Box::new(Box::new(99u8) as Box<dyn Any>));
        acc.set_field(om, 13, Box::new(Box::new(0x2603u16) as Box<dyn Any>));
        acc.set_field(om, 14, Box::new(Box::new(0x1f44du32) as Box<dyn Any>));
    }
    let or: &dyn Any = &obj;
    let c_box = acc.get_field(or, 11).unwrap();
    assert_eq!(c_box.downcast_ref::<Box<dyn Any>>().unwrap().downcast_ref::<u8>().unwrap(), &88u8);
}

#[test]
fn test_all_basic_types_out_of_bounds() {
    let acc = AllBasicTypesAccessor;
    let obj = AllBasicTypes {
        b: false, i8_v: 0, u8_v: 0, i16_v: 0, u16_v: 0,
        i32_v: 0, u32_v: 0, i64_v: 0, u64_v: 0,
        f: 0.0, d: 0.0,
        c: Box::new(0u8), c8: Box::new(0u8), c16: Box::new(0u16), c32: Box::new(0u32),
    };
    let or: &dyn Any = &obj;
    assert!(acc.get_field(or, 15).is_none());
    assert!(acc.get_field(or, 100).is_none());
}

// =============================== 第8部分：Child 测试 ===============================

#[test]
fn test_child_field_count() {
    assert_eq!(ChildAccessor.field_count(), 1);
}

#[test]
fn test_child_get_set() {
    let acc = ChildAccessor;
    let mut obj = Child { child_field: 0 };
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 0, Box::new(777i32));
    }
    let or: &dyn Any = &obj;
    assert_eq!(*acc.get_field(or, 0).unwrap().downcast_ref::<i32>().unwrap(), 777);
}

#[test]
fn test_child_out_of_bounds() {
    let acc = ChildAccessor;
    let obj = Child { child_field: 100 };
    let or: &dyn Any = &obj;
    assert!(acc.get_field(or, 1).is_none());
    assert!(acc.get_field(or, 999).is_none());
}

// =============================== 第9部分：PointerDemo 测试 ===============================

#[test]
fn test_pointer_demo_field_count() {
    assert_eq!(PointerDemoAccessor.field_count(), 4);
}

#[test]
fn test_pointer_demo_set_get_roundtrip() {
    let acc = PointerDemoAccessor;
    let mut obj = PointerDemo {
        rawPtr: Box::new(0u8), sharedPtr: Box::new(0u8),
        uniquePtr: Box::new(0u8), weakSelf: Box::new(0u8),
    };
    {
        let om: &mut dyn Any = &mut obj;
        let val: Box<dyn Any> = Box::new(Box::new(123i32) as Box<dyn Any>);
        acc.set_field(om, 0, val);
    }
    let or: &dyn Any = &obj;
    let result = acc.get_field(or, 0).unwrap();
    let inner = result.downcast_ref::<Box<dyn Any>>().unwrap();
    assert_eq!(inner.downcast_ref::<i32>().unwrap(), &123i32);
}

#[test]
fn test_pointer_demo_out_of_bounds() {
    let acc = PointerDemoAccessor;
    let obj = PointerDemo {
        rawPtr: Box::new(0u8), sharedPtr: Box::new(0u8),
        uniquePtr: Box::new(0u8), weakSelf: Box::new(0u8),
    };
    let or: &dyn Any = &obj;
    assert!(acc.get_field(or, 4).is_none());
    assert!(acc.get_field(or, 100).is_none());
}

// =============================== 第10部分：ShadowTestData 刁钻测试 ===============================

#[test]
fn test_shadow_test_data_field_count() {
    assert_eq!(ShadowTestDataAccessor.field_count(), 4);
}

#[test]
fn test_shadow_test_data_numbers_vec() {
    let acc = ShadowTestDataAccessor;
    let mut obj = ShadowTestData {
        numbers: vec![],
        items: HashMap::new(),
        optVal: None,
        pos: Box::new(MousePosition { x: 0, y: 0 }),
    };
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 0, Box::new(vec![1, 2, 3, 4, 5]));
    }
    let or: &dyn Any = &obj;
    let got = acc.get_field(or, 0).unwrap();
    assert_eq!(got.downcast_ref::<Vec<i32>>().unwrap(), &vec![1, 2, 3, 4, 5]);
}

#[test]
fn test_shadow_test_data_numbers_empty() {
    let acc = ShadowTestDataAccessor;
    let mut obj = ShadowTestData {
        numbers: vec![1, 2, 3],
        items: HashMap::new(),
        optVal: None,
        pos: Box::new(MousePosition { x: 0, y: 0 }),
    };
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 0, Box::new(Vec::<i32>::new()));
    }
    let or: &dyn Any = &obj;
    let got = acc.get_field(or, 0).unwrap();
    assert!(got.downcast_ref::<Vec<i32>>().unwrap().is_empty());
}

#[test]
fn test_shadow_test_data_optval_some() {
    let acc = ShadowTestDataAccessor;
    let mut obj = ShadowTestData {
        numbers: vec![],
        items: HashMap::new(),
        optVal: None,
        pos: Box::new(MousePosition { x: 0, y: 0 }),
    };
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 2, Box::new(Some(42i32)));
    }
    let or: &dyn Any = &obj;
    let got = acc.get_field(or, 2).unwrap();
    assert_eq!(got.downcast_ref::<Option<i32>>().unwrap(), &Some(42));
}

#[test]
fn test_shadow_test_data_optval_none() {
    let acc = ShadowTestDataAccessor;
    let mut obj = ShadowTestData {
        numbers: vec![],
        items: HashMap::new(),
        optVal: Some(100),
        pos: Box::new(MousePosition { x: 0, y: 0 }),
    };
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 2, Box::new(None::<i32>));
    }
    let or: &dyn Any = &obj;
    let got = acc.get_field(or, 2).unwrap();
    assert_eq!(got.downcast_ref::<Option<i32>>().unwrap(), &None);
}

#[test]
fn test_shadow_test_data_items_hashmap() {
    let acc = ShadowTestDataAccessor;
    let mut obj = ShadowTestData {
        numbers: vec![],
        items: HashMap::new(),
        optVal: None,
        pos: Box::new(MousePosition { x: 0, y: 0 }),
    };
    let mut map = HashMap::new();
    map.insert(1, "one".to_string());
    map.insert(2, "two".to_string());
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 1, Box::new(map.clone()));
    }
    let or: &dyn Any = &obj;
    let got = acc.get_field(or, 1).unwrap();
    let m = got.downcast_ref::<HashMap<i32, String>>().unwrap();
    assert_eq!(m.get(&1).unwrap(), "one");
    assert_eq!(m.get(&2).unwrap(), "two");
}

#[test]
fn test_shadow_test_data_pos_custom_struct() {
    let acc = ShadowTestDataAccessor;
    let mut obj = ShadowTestData {
        numbers: vec![],
        items: HashMap::new(),
        optVal: None,
        pos: Box::new(MousePosition { x: 0, y: 0 }),
    };
    {
        let om: &mut dyn Any = &mut obj;
        let pos_val: Box<dyn Any> = Box::new(Box::new(MousePosition { x: 100, y: 200 }) as Box<dyn Any>);
        acc.set_field(om, 3, pos_val);
    }
    let or: &dyn Any = &obj;
    let result = acc.get_field(or, 3).unwrap();
    let inner = result.downcast_ref::<Box<dyn Any>>().unwrap();
    let pos = inner.downcast_ref::<MousePosition>().unwrap();
    assert_eq!(pos.x, 100);
    assert_eq!(pos.y, 200);
}

// =============================== 第11部分：Device 测试 ===============================

#[test]
fn test_device_field_count() {
    assert_eq!(DeviceAccessor.field_count(), 3);
}

#[test]
fn test_device_get_set_strings() {
    let acc = DeviceAccessor;
    let mut obj = Device { deviceId: String::new(), manufacturer: String::new(), lastSeen: Box::new(0u8) };
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 0, Box::new("DEV-001".to_string()));
        acc.set_field(om, 1, Box::new("Acme Corp".to_string()));
    }
    let or: &dyn Any = &obj;
    assert_eq!(acc.get_field(or, 0).unwrap().downcast_ref::<String>().unwrap(), "DEV-001");
    assert_eq!(acc.get_field(or, 1).unwrap().downcast_ref::<String>().unwrap(), "Acme Corp");
}

#[test]
fn test_device_last_seen_box() {
    let acc = DeviceAccessor;
    let mut obj = Device { deviceId: String::new(), manufacturer: String::new(), lastSeen: Box::new(0u8) };
    {
        let om: &mut dyn Any = &mut obj;
        let ts_val: Box<dyn Any> = Box::new(Box::new(99999u64) as Box<dyn Any>);
        acc.set_field(om, 2, ts_val);
    }
    let or: &dyn Any = &obj;
    let result = acc.get_field(or, 2).unwrap();
    let inner = result.downcast_ref::<Box<dyn Any>>().unwrap();
    assert_eq!(inner.downcast_ref::<u64>().unwrap(), &99999u64);
}

// =============================== 第12部分：NetworkDevice 测试 ===============================

#[test]
fn test_network_device_field_count() {
    assert_eq!(NetworkDeviceAccessor.field_count(), 3);
}

#[test]
fn test_network_device_get_set() {
    let acc = NetworkDeviceAccessor;
    let mut obj = NetworkDevice { ipAddress: String::new(), macAddress: String::new(), port: 0 };
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 0, Box::new("192.168.1.1".to_string()));
        acc.set_field(om, 1, Box::new("AA:BB:CC:DD:EE:FF".to_string()));
        acc.set_field(om, 2, Box::new(8080u16));
    }
    let or: &dyn Any = &obj;
    assert_eq!(acc.get_field(or, 0).unwrap().downcast_ref::<String>().unwrap(), "192.168.1.1");
    assert_eq!(acc.get_field(or, 1).unwrap().downcast_ref::<String>().unwrap(), "AA:BB:CC:DD:EE:FF");
    assert_eq!(*acc.get_field(or, 2).unwrap().downcast_ref::<u16>().unwrap(), 8080u16);
}

#[test]
fn test_network_device_port_boundary() {
    let acc = NetworkDeviceAccessor;
    let mut obj = NetworkDevice { ipAddress: String::new(), macAddress: String::new(), port: 0 };
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 2, Box::new(65535u16));
    }
    let or: &dyn Any = &obj;
    assert_eq!(*acc.get_field(or, 2).unwrap().downcast_ref::<u16>().unwrap(), 65535u16);
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 2, Box::new(0u16));
    }
    let or: &dyn Any = &obj;
    assert_eq!(*acc.get_field(or, 2).unwrap().downcast_ref::<u16>().unwrap(), 0u16);
}

// =============================== 第13部分：TemplateContainer 刁钻测试（暴露 sp-gen bug） ===============================
// 理论正确：所有容器类型应正确映射到 Rust 对应类型

#[test]
fn test_template_container_field_count() {
    assert_eq!(TemplateContainerAccessor.field_count(), 10);
}

#[test]
fn test_template_container_strings() {
    let acc = TemplateContainerAccessor;
    let mut obj = TemplateContainer {
        s: String::new(), u8s: String::new(),
        vec: vec![], deq: vec![], lst: vec![],
        shortForwardList: vec![], uintSet: vec![], stringHashSet: vec![],
        intStringMap: HashMap::new(), stringFloatHashMap: HashMap::new(),
    };
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 0, Box::new("hello".to_string()));
        acc.set_field(om, 1, Box::new("utf8".to_string()));
    }
    let or: &dyn Any = &obj;
    assert_eq!(acc.get_field(or, 0).unwrap().downcast_ref::<String>().unwrap(), "hello");
    assert_eq!(acc.get_field(or, 1).unwrap().downcast_ref::<String>().unwrap(), "utf8");
}

#[test]
fn test_template_container_vec() {
    let acc = TemplateContainerAccessor;
    let mut obj = TemplateContainer {
        s: String::new(), u8s: String::new(),
        vec: vec![], deq: vec![], lst: vec![],
        shortForwardList: vec![], uintSet: vec![], stringHashSet: vec![],
        intStringMap: HashMap::new(), stringFloatHashMap: HashMap::new(),
    };
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 2, Box::new(vec![1, 2, 3]));
    }
    let or: &dyn Any = &obj;
    let got = acc.get_field(or, 2).unwrap();
    assert_eq!(got.downcast_ref::<Vec<i32>>().unwrap(), &vec![1, 2, 3]);
}

#[test]
fn test_template_container_deque() {
    let acc = TemplateContainerAccessor;
    let mut obj = TemplateContainer {
        s: String::new(), u8s: String::new(),
        vec: vec![], deq: vec![], lst: vec![],
        shortForwardList: vec![], uintSet: vec![], stringHashSet: vec![],
        intStringMap: HashMap::new(), stringFloatHashMap: HashMap::new(),
    };
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 3, Box::new(vec![1.1, 2.2, 3.3]));
    }
    let or: &dyn Any = &obj;
    let got = acc.get_field(or, 3).unwrap();
    let v = got.downcast_ref::<Vec<f64>>().unwrap();
    assert!((v[0] - 1.1).abs() < 1e-10);
    assert!((v[1] - 2.2).abs() < 1e-10);
    assert!((v[2] - 3.3).abs() < 1e-10);
}

#[test]
fn test_template_container_list() {
    let acc = TemplateContainerAccessor;
    let mut obj = TemplateContainer {
        s: String::new(), u8s: String::new(),
        vec: vec![], deq: vec![], lst: vec![],
        shortForwardList: vec![], uintSet: vec![], stringHashSet: vec![],
        intStringMap: HashMap::new(), stringFloatHashMap: HashMap::new(),
    };
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 4, Box::new(vec!["a".to_string(), "b".to_string()]));
    }
    let or: &dyn Any = &obj;
    let got = acc.get_field(or, 4).unwrap();
    assert_eq!(got.downcast_ref::<Vec<String>>().unwrap(), &vec!["a".to_string(), "b".to_string()]);
}

#[test]
fn test_template_container_forward_list() {
    let acc = TemplateContainerAccessor;
    let mut obj = TemplateContainer {
        s: String::new(), u8s: String::new(),
        vec: vec![], deq: vec![], lst: vec![],
        shortForwardList: vec![], uintSet: vec![], stringHashSet: vec![],
        intStringMap: HashMap::new(), stringFloatHashMap: HashMap::new(),
    };
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 5, Box::new(vec![100u16, 200u16]));
    }
    let or: &dyn Any = &obj;
    let got = acc.get_field(or, 5).unwrap();
    assert_eq!(got.downcast_ref::<Vec<u16>>().unwrap(), &vec![100u16, 200u16]);
}

#[test]
fn test_template_container_set() {
    let acc = TemplateContainerAccessor;
    let mut obj = TemplateContainer {
        s: String::new(), u8s: String::new(),
        vec: vec![], deq: vec![], lst: vec![],
        shortForwardList: vec![], uintSet: vec![], stringHashSet: vec![],
        intStringMap: HashMap::new(), stringFloatHashMap: HashMap::new(),
    };
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 6, Box::new(vec![10u32, 20u32, 30u32]));
    }
    let or: &dyn Any = &obj;
    let got = acc.get_field(or, 6).unwrap();
    assert_eq!(got.downcast_ref::<Vec<u32>>().unwrap(), &vec![10u32, 20u32, 30u32]);
}

#[test]
fn test_template_container_unordered_set() {
    let acc = TemplateContainerAccessor;
    let mut obj = TemplateContainer {
        s: String::new(), u8s: String::new(),
        vec: vec![], deq: vec![], lst: vec![],
        shortForwardList: vec![], uintSet: vec![], stringHashSet: vec![],
        intStringMap: HashMap::new(), stringFloatHashMap: HashMap::new(),
    };
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 7, Box::new(vec!["x".to_string(), "y".to_string()]));
    }
    let or: &dyn Any = &obj;
    let got = acc.get_field(or, 7).unwrap();
    let v = got.downcast_ref::<Vec<String>>().unwrap();
    assert_eq!(v.len(), 2);
    assert!(v.contains(&"x".to_string()));
    assert!(v.contains(&"y".to_string()));
}

#[test]
fn test_template_container_map() {
    let acc = TemplateContainerAccessor;
    let mut obj = TemplateContainer {
        s: String::new(), u8s: String::new(),
        vec: vec![], deq: vec![], lst: vec![],
        shortForwardList: vec![], uintSet: vec![], stringHashSet: vec![],
        intStringMap: HashMap::new(), stringFloatHashMap: HashMap::new(),
    };
    let mut map = HashMap::new();
    map.insert(1, "one".to_string());
    map.insert(2, "two".to_string());
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 8, Box::new(map.clone()));
    }
    let or: &dyn Any = &obj;
    let got = acc.get_field(or, 8).unwrap();
    let m = got.downcast_ref::<HashMap<i32, String>>().unwrap();
    assert_eq!(m.get(&1).unwrap(), "one");
    assert_eq!(m.get(&2).unwrap(), "two");
}

#[test]
fn test_template_container_unordered_map_float() {
    // 理论正确：std::unordered_map<std::string, float> → HashMap<String, f32>
    // 如果 sp-gen 生成 HashMap<String, Box<dyn Any>>，则此测试失败，需修复 sp-gen
    let acc = TemplateContainerAccessor;
    let mut obj = TemplateContainer {
        s: String::new(), u8s: String::new(),
        vec: vec![], deq: vec![], lst: vec![],
        shortForwardList: vec![], uintSet: vec![], stringHashSet: vec![],
        intStringMap: HashMap::new(), stringFloatHashMap: HashMap::new(),
    };
    let mut map = HashMap::new();
    map.insert("pi".to_string(), 3.14f32);
    map.insert("e".to_string(), 2.718f32);
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 9, Box::new(map.clone()));
    }
    let or: &dyn Any = &obj;
    let got = acc.get_field(or, 9).unwrap();
    // 如果 sp-gen 生成 HashMap<String, Box<dyn Any>>，这两行会 panic
    let m = got.downcast_ref::<HashMap<String, f32>>().unwrap();
    assert!((m.get("pi").unwrap() - 3.14f32).abs() < 1e-6);
    assert!((m.get("e").unwrap() - 2.718f32).abs() < 1e-6);
}

#[test]
fn test_template_container_empty_containers() {
    let acc = TemplateContainerAccessor;
    let mut obj = TemplateContainer {
        s: String::new(), u8s: String::new(),
        vec: vec![1, 2, 3], deq: vec![1.0], lst: vec!["x".into()],
        shortForwardList: vec![1u16], uintSet: vec![1u32], stringHashSet: vec!["x".into()],
        intStringMap: HashMap::new(), stringFloatHashMap: HashMap::new(),
    };
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 2, Box::new(Vec::<i32>::new()));
        acc.set_field(om, 3, Box::new(Vec::<f64>::new()));
        acc.set_field(om, 4, Box::new(Vec::<String>::new()));
    }
    let or: &dyn Any = &obj;
    assert!(acc.get_field(or, 2).unwrap().downcast_ref::<Vec<i32>>().unwrap().is_empty());
    assert!(acc.get_field(or, 3).unwrap().downcast_ref::<Vec<f64>>().unwrap().is_empty());
    assert!(acc.get_field(or, 4).unwrap().downcast_ref::<Vec<String>>().unwrap().is_empty());
}

// =============================== 第14部分：PointerContainer 刁钻测试（暴露 sp-gen bug） ===============================
// 理论正确：所有指针类型应映射为 Box<dyn Any>

#[test]
fn test_pointer_container_field_count() {
    assert_eq!(PointerContainerAccessor.field_count(), 3);
}

#[test]
fn test_pointer_container_raw_ptr() {
    // 理论正确：int* → Box<dyn Any>，内部值通过 Box<dyn Any> 包装
    let acc = PointerContainerAccessor;
    let mut obj = PointerContainer {
        raw_ptr: Box::new(0u8),
        shared_ptr_int: Box::new(0u8),
        unique_ptr_int: Box::new(0u8),
    };
    {
        let om: &mut dyn Any = &mut obj;
        let val: Box<dyn Any> = Box::new(Box::new(42i32) as Box<dyn Any>);
        acc.set_field(om, 0, val);
    }
    let or: &dyn Any = &obj;
    let result = acc.get_field(or, 0).unwrap();
    let inner = result.downcast_ref::<Box<dyn Any>>().unwrap();
    assert_eq!(inner.downcast_ref::<i32>().unwrap(), &42i32);
}

#[test]
fn test_pointer_container_shared_ptr() {
    let acc = PointerContainerAccessor;
    let mut obj = PointerContainer {
        raw_ptr: Box::new(0u8),
        shared_ptr_int: Box::new(0u8),
        unique_ptr_int: Box::new(0u8),
    };
    {
        let om: &mut dyn Any = &mut obj;
        let val: Box<dyn Any> = Box::new(Box::new(-999i32) as Box<dyn Any>);
        acc.set_field(om, 1, val);
    }
    let or: &dyn Any = &obj;
    let result = acc.get_field(or, 1).unwrap();
    let inner = result.downcast_ref::<Box<dyn Any>>().unwrap();
    assert_eq!(inner.downcast_ref::<i32>().unwrap(), &-999i32);
}

#[test]
fn test_pointer_container_unique_ptr() {
    let acc = PointerContainerAccessor;
    let mut obj = PointerContainer {
        raw_ptr: Box::new(0u8),
        shared_ptr_int: Box::new(0u8),
        unique_ptr_int: Box::new(0u8),
    };
    {
        let om: &mut dyn Any = &mut obj;
        let val: Box<dyn Any> = Box::new(Box::new(777i32) as Box<dyn Any>);
        acc.set_field(om, 2, val);
    }
    let or: &dyn Any = &obj;
    let result = acc.get_field(or, 2).unwrap();
    let inner = result.downcast_ref::<Box<dyn Any>>().unwrap();
    assert_eq!(inner.downcast_ref::<i32>().unwrap(), &777i32);
}

#[test]
fn test_pointer_container_out_of_bounds() {
    let acc = PointerContainerAccessor;
    let obj = PointerContainer {
        raw_ptr: Box::new(0u8), shared_ptr_int: Box::new(0u8), unique_ptr_int: Box::new(0u8),
    };
    let or: &dyn Any = &obj;
    assert!(acc.get_field(or, 3).is_none());
    assert!(acc.get_field(or, 999).is_none());
}

// =============================== 第15部分：ComplexTemplateNesting 刁钻测试 ===============================

#[test]
fn test_complex_template_nesting_field_count() {
    assert_eq!(ComplexTemplateNestingAccessor.field_count(), 4);
}

#[test]
fn test_complex_template_nesting_nested_vectors() {
    // 嵌套容器：vector<vector<vector<u64>>> → Vec<Box<dyn Any>>
    // 每个外层元素是 Box<dyn Any> 包裹 Vec<Vec<u64>>
    let acc = ComplexTemplateNestingAccessor;
    let mut obj = ComplexTemplateNesting {
        nestedVectors: vec![],
        arrayVectors: vec![],
        mapVectors: HashMap::new(),
        setVecs: vec![],
    };
    let inner: Vec<Vec<u64>> = vec![vec![1, 2], vec![3, 4]];
    let wrapped: Vec<Box<dyn Any>> = vec![Box::new(inner.clone())];
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 0, Box::new(wrapped));
    }
    let or: &dyn Any = &obj;
    let r = acc.get_field(or, 0).unwrap();
    let v = r.downcast_ref::<Vec<Box<dyn Any>>>().unwrap();
    assert_eq!(v.len(), 1);
    let vecs = v[0].downcast_ref::<Vec<Vec<u64>>>().unwrap();
    assert_eq!(vecs, &vec![vec![1u64, 2], vec![3, 4]]);
}

#[test]
fn test_complex_template_nesting_array_vectors() {
    let acc = ComplexTemplateNestingAccessor;
    let mut obj = ComplexTemplateNesting {
        nestedVectors: vec![],
        arrayVectors: vec![],
        mapVectors: HashMap::new(),
        setVecs: vec![],
    };
    let inner: Vec<Vec<f32>> = vec![vec![1.0, 2.0], vec![3.0]];
    let wrapped: Vec<Box<dyn Any>> = vec![Box::new(inner.clone())];
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 1, Box::new(wrapped));
    }
    let or: &dyn Any = &obj;
    let r = acc.get_field(or, 1).unwrap();
    let v = r.downcast_ref::<Vec<Box<dyn Any>>>().unwrap();
    let inner_vec = v[0].downcast_ref::<Vec<Vec<f32>>>().unwrap();
    assert_eq!(inner_vec.len(), 2);
}

#[test]
fn test_complex_template_nesting_map_vectors() {
    let acc = ComplexTemplateNestingAccessor;
    let mut obj = ComplexTemplateNesting {
        nestedVectors: vec![],
        arrayVectors: vec![],
        mapVectors: HashMap::new(),
        setVecs: vec![],
    };
    let mut inner: HashMap<String, Vec<u32>> = HashMap::new();
    inner.insert("a".into(), vec![1, 2]);
    inner.insert("b".into(), vec![3]);
    let mut wrapped: HashMap<String, Box<dyn Any>> = HashMap::new();
    for (k, v) in inner.iter() {
        wrapped.insert(k.clone(), Box::new(v.clone()));
    }
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 2, Box::new(wrapped));
    }
    let or: &dyn Any = &obj;
    let r = acc.get_field(or, 2).unwrap();
    let m = r.downcast_ref::<HashMap<String, Box<dyn Any>>>().unwrap();
    assert_eq!(m.get("a").unwrap().downcast_ref::<Vec<u32>>().unwrap(), &vec![1u32, 2]);
    assert_eq!(m.get("b").unwrap().downcast_ref::<Vec<u32>>().unwrap(), &vec![3u32]);
}

#[test]
fn test_complex_template_nesting_set_vectors() {
    let acc = ComplexTemplateNestingAccessor;
    let mut obj = ComplexTemplateNesting {
        nestedVectors: vec![],
        arrayVectors: vec![],
        mapVectors: HashMap::new(),
        setVecs: vec![],
    };
    let inner: Vec<Vec<i64>> = vec![vec![10, 20], vec![30]];
    let wrapped: Vec<Box<dyn Any>> = vec![Box::new(inner.clone())];
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 3, Box::new(wrapped));
    }
    let or: &dyn Any = &obj;
    let r = acc.get_field(or, 3).unwrap();
    let v = r.downcast_ref::<Vec<Box<dyn Any>>>().unwrap();
    let inner_vec = v[0].downcast_ref::<Vec<Vec<i64>>>().unwrap();
    assert_eq!(inner_vec.len(), 2);
}

#[test]
fn test_complex_template_nesting_out_of_bounds() {
    let acc = ComplexTemplateNestingAccessor;
    let obj = ComplexTemplateNesting {
        nestedVectors: vec![], arrayVectors: vec![],
        mapVectors: HashMap::new(), setVecs: vec![],
    };
    let or: &dyn Any = &obj;
    assert!(acc.get_field(or, 4).is_none());
    assert!(acc.get_field(or, 999).is_none());
}

// =============================== 第16部分：TemplateAndPointer 刁钻测试 ===============================

#[test]
fn test_template_and_pointer_field_count() {
    assert_eq!(TemplateAndPointerAccessor.field_count(), 2);
}

#[test]
fn test_template_and_pointer_vec_raw_ptr() {
    let acc = TemplateAndPointerAccessor;
    let mut obj = TemplateAndPointer {
        v_raw_ptr: vec![],
        m_str_shared_ptr: HashMap::new(),
    };
    let inner: Vec<Box<dyn Any>> = vec![
        Box::new(10i32),
        Box::new(20i32),
    ];
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 0, Box::new(inner));
    }
    let or: &dyn Any = &obj;
    let result = acc.get_field(or, 0).unwrap();
    let v = result.downcast_ref::<Vec<Box<dyn Any>>>().unwrap();
    assert_eq!(v.len(), 2);
    assert_eq!(v[0].downcast_ref::<i32>().unwrap(), &10i32);
    assert_eq!(v[1].downcast_ref::<i32>().unwrap(), &20i32);
}

#[test]
fn test_template_and_pointer_map_str_shared_ptr() {
    let acc = TemplateAndPointerAccessor;
    let mut obj = TemplateAndPointer {
        v_raw_ptr: vec![],
        m_str_shared_ptr: HashMap::new(),
    };
    let mut inner: HashMap<String, Box<dyn Any>> = HashMap::new();
    inner.insert("key1".into(), Box::new(100i32));
    inner.insert("key2".into(), Box::new(200i32));
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 1, Box::new(inner));
    }
    let or: &dyn Any = &obj;
    let result = acc.get_field(or, 1).unwrap();
    let m = result.downcast_ref::<HashMap<String, Box<dyn Any>>>().unwrap();
    assert_eq!(m.get("key1").unwrap().downcast_ref::<i32>().unwrap(), &100i32);
    assert_eq!(m.get("key2").unwrap().downcast_ref::<i32>().unwrap(), &200i32);
}

// =============================== 第17部分：Registry 完整测试（13 个类型） ===============================

#[test]
fn test_registry_contains_all_13_types() {
    let registry = create_spoi_accessor_registry();
    assert_eq!(registry.len(), 13);
    assert!(registry.contains_key("MousePosition"));
    assert!(registry.contains_key("MQTT"));
    assert!(registry.contains_key("Test"));
    assert!(registry.contains_key("AllBasicTypes"));
    assert!(registry.contains_key("Child"));
    assert!(registry.contains_key("PointerDemo"));
    assert!(registry.contains_key("ShadowTestData"));
    assert!(registry.contains_key("Device"));
    assert!(registry.contains_key("NetworkDevice"));
    assert!(registry.contains_key("TemplateContainer"));
    assert!(registry.contains_key("PointerContainer"));
    assert!(registry.contains_key("ComplexTemplateNesting"));
    assert!(registry.contains_key("TemplateAndPointer"));
}

#[test]
fn test_registry_all_field_counts() {
    let registry = create_spoi_accessor_registry();
    assert_eq!(registry.get("MousePosition").unwrap().field_count(), 2);
    assert_eq!(registry.get("MQTT").unwrap().field_count(), 3);
    assert_eq!(registry.get("Test").unwrap().field_count(), 7);
    assert_eq!(registry.get("AllBasicTypes").unwrap().field_count(), 15);
    assert_eq!(registry.get("Child").unwrap().field_count(), 1);
    assert_eq!(registry.get("PointerDemo").unwrap().field_count(), 4);
    assert_eq!(registry.get("ShadowTestData").unwrap().field_count(), 4);
    assert_eq!(registry.get("Device").unwrap().field_count(), 3);
    assert_eq!(registry.get("NetworkDevice").unwrap().field_count(), 3);
    assert_eq!(registry.get("TemplateContainer").unwrap().field_count(), 10);
    assert_eq!(registry.get("PointerContainer").unwrap().field_count(), 3);
    assert_eq!(registry.get("ComplexTemplateNesting").unwrap().field_count(), 4);
    assert_eq!(registry.get("TemplateAndPointer").unwrap().field_count(), 2);
}

#[test]
fn test_registry_unknown_type() {
    let registry = create_spoi_accessor_registry();
    assert!(registry.get("NonExistent").is_none());
    assert!(registry.get("").is_none());
    assert!(registry.get("unknown_type_xyz").is_none());
}

#[test]
fn test_registry_driven_template_container() {
    let registry = create_spoi_accessor_registry();
    let acc = registry.get("TemplateContainer").unwrap();
    let mut obj = TemplateContainer {
        s: String::new(), u8s: String::new(),
        vec: vec![], deq: vec![], lst: vec![],
        shortForwardList: vec![], uintSet: vec![], stringHashSet: vec![],
        intStringMap: HashMap::new(), stringFloatHashMap: HashMap::new(),
    };
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 0, Box::new("reg-str".to_string()));
        acc.set_field(om, 2, Box::new(vec![42, 84]));
    }
    let or: &dyn Any = &obj;
    assert_eq!(acc.get_field(or, 0).unwrap().downcast_ref::<String>().unwrap(), "reg-str");
    assert_eq!(acc.get_field(or, 2).unwrap().downcast_ref::<Vec<i32>>().unwrap(), &vec![42, 84]);
}

// =============================== 第18部分：跨类型安全测试（所有 accessor 对不匹配类型不 panic） ===============================

#[test]
fn test_cross_type_wrong_accessor_get() {
    // 对 Device 对象使用 MousePositionAccessor 应返回 None
    let acc = MousePositionAccessor;
    let obj = Device { deviceId: "d".into(), manufacturer: "m".into(), lastSeen: Box::new(0u8) };
    let or: &dyn Any = &obj;
    assert!(acc.get_field(or, 0).is_none());
}

#[test]
fn test_cross_type_wrong_accessor_set() {
    // 对 NetworkDevice 对象使用 DeviceAccessor 不应 panic 也不应修改
    let acc = DeviceAccessor;
    let mut obj = NetworkDevice { ipAddress: "1.2.3.4".into(), macAddress: "aa:bb".into(), port: 80 };
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 0, Box::new("hacked".to_string()));
    }
    assert_eq!(obj.ipAddress, "1.2.3.4");
}

#[test]
fn test_cross_type_all_non_matching_accessors_safe() {
    // 对 MousePosition 对象，除了 MousePositionAccessor 之外的所有 accessor 都应返回 None
    let obj = MousePosition { x: 1, y: 2 };

    let accessors: Vec<(String, Box<dyn SpoiAccessor>)> = {
        let reg = create_spoi_accessor_registry();
        reg.into_iter().collect()
    };

    for (name, acc) in accessors.iter() {
        if name == "MousePosition" {
            continue; // 跳过匹配的 accessor
        }
        let or: &dyn Any = &obj;
        assert!(acc.get_field(or, 0).is_none(),
            "accessor '{}' should return None for wrong type MousePosition", name);
    }
}

#[test]
fn test_cross_type_all_accessors_set_safe() {
    // 对所有 accessor，对不匹配的对象 set_field 不应 panic
    let mut obj = MousePosition { x: 1, y: 2 };

    let accessors: Vec<(String, Box<dyn SpoiAccessor>)> = {
        let reg = create_spoi_accessor_registry();
        reg.into_iter().collect()
    };

    for (name, acc) in accessors.iter() {
        if name == "MousePosition" {
            continue;
        }
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 0, Box::new(42i32));
        // MousePosition 不应被修改
        assert_eq!(obj.x, 1, "accessor '{}' modified MousePosition", name);
        assert_eq!(obj.y, 2, "accessor '{}' modified MousePosition", name);
    }
}