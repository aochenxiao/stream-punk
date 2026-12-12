// ============================================================
// SPOI 刁钻边缘测试 — Rust（完全独立编写）
// 不参考任何已有测试，从零开始设计
// 设计原则：测试在理论上是正确的，如果失败则说明 sp-gen 有 bug
// ============================================================

use std::any::Any;
use std::collections::HashMap;

// =============================== 空值标记 ===============================

#[derive(Debug, Clone)]
pub struct NullValue;

// =============================== 类型定义 ===============================

#[derive(Debug, Clone)]
pub struct MousePosition { pub x: i32, pub y: i32 }

#[derive(Debug, Clone)]
pub struct MQTT { pub host: String, pub user: String, pub pwd: String }

#[derive(Debug, Clone)]
pub struct Test {
    pub name: String, pub pwd: String, pub gateWay: String,
    pub mask: String, pub ip: String, pub dns1: String, pub dns2: String,
}

#[derive(Debug)]
pub struct AllBasicTypes {
    pub b: bool, pub i8_v: i8, pub u8_v: u8, pub i16_v: i16, pub u16_v: u16,
    pub i32_v: i32, pub u32_v: u32, pub i64_v: i64, pub u64_v: u64,
    pub f: f32, pub d: f64,
    pub c: Box<dyn Any>, pub c8: Box<dyn Any>, pub c16: Box<dyn Any>, pub c32: Box<dyn Any>,
}

#[derive(Debug)]
pub struct Child { pub child_field: i32 }

#[derive(Debug)]
pub struct PointerDemo {
    pub rawPtr: Box<dyn Any>, pub sharedPtr: Box<dyn Any>,
    pub uniquePtr: Box<dyn Any>, pub weakSelf: Box<dyn Any>,
}

#[derive(Debug)]
pub struct ShadowTestData {
    pub numbers: Vec<i32>, pub items: HashMap<i32, String>,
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
    pub intStringMap: HashMap<i32, String>, pub stringFloatHashMap: HashMap<String, f32>,
}

#[derive(Debug)]
pub struct PointerContainer {
    pub raw_ptr: Box<dyn Any>, pub shared_ptr_int: Box<dyn Any>, pub unique_ptr_int: Box<dyn Any>,
}

#[derive(Debug)]
pub struct ComplexTemplateNesting {
    pub nestedVectors: Vec<Box<dyn Any>>, pub arrayVectors: Vec<Box<dyn Any>>,
    pub mapVectors: HashMap<String, Box<dyn Any>>, pub setVecs: Vec<Box<dyn Any>>,
}

#[derive(Debug)]
pub struct TemplateAndPointer {
    pub v_raw_ptr: Vec<Box<dyn Any>>, pub m_str_shared_ptr: HashMap<String, Box<dyn Any>>,
}

// =============================== 引入生成的访问器 ===============================

#[path = "spoi_accessor.rs"]
mod spoi_accessor;
use spoi_accessor::*;

// =============================== 辅助函数 ===============================

fn make_typed_value(type_id: u32, value_bytes: &[u8]) -> Vec<u8> {
    let mut data = type_id.to_le_bytes().to_vec();
    data.extend_from_slice(value_bytes);
    data
}

// =============================== 第0章：类型一致性调试 ===============================

#[test]
fn debug_accessor_get_field() {
    let acc = ComplexTemplateNestingAccessor;
    let obj = ComplexTemplateNesting {
        nestedVectors: vec![], arrayVectors: vec![],
        mapVectors: HashMap::new(), setVecs: vec![],
    };
    let or: &dyn Any = &obj;
    let result = acc.get_field(or, 0);
    assert!(result.is_some(), "get_field(0) returned None");

    let acc2 = TemplateAndPointerAccessor;
    let obj2 = TemplateAndPointer { v_raw_ptr: vec![], m_str_shared_ptr: HashMap::new() };
    let or2: &dyn Any = &obj2;
    let result2 = acc2.get_field(or2, 0);
    assert!(result2.is_some(), "TemplateAndPointer get_field(0) returned None");
}

// =============================== 第1章：Registry 完整性刁钻验证 ===============================
// 验证所有 13 个类型都在注册表中，且 field_count 正确

#[test]
fn edge_registry_exact_13_types() {
    let reg = create_spoi_accessor_registry();
    assert_eq!(reg.len(), 13, "注册表应恰好包含 13 个类型");
}

#[test]
fn edge_registry_all_types_present() {
    let reg = create_spoi_accessor_registry();
    let expected = [
        "MousePosition", "MQTT", "Test", "AllBasicTypes", "Child",
        "PointerDemo", "ShadowTestData", "Device", "NetworkDevice",
        "TemplateContainer", "PointerContainer", "ComplexTemplateNesting", "TemplateAndPointer",
    ];
    for name in &expected {
        assert!(reg.contains_key(*name), "注册表缺少类型: {}", name);
    }
}

#[test]
fn edge_registry_all_field_counts() {
    let reg = create_spoi_accessor_registry();
    let expected: Vec<(&str, usize)> = vec![
        ("MousePosition", 2), ("MQTT", 3), ("Test", 7),
        ("AllBasicTypes", 15), ("Child", 1), ("PointerDemo", 4),
        ("ShadowTestData", 4), ("Device", 3), ("NetworkDevice", 3),
        ("TemplateContainer", 10), ("PointerContainer", 3),
        ("ComplexTemplateNesting", 4), ("TemplateAndPointer", 2),
    ];
    for (name, count) in &expected {
        let acc = reg.get(*name).unwrap_or_else(|| panic!("类型 {} 不在注册表中", name));
        assert_eq!(acc.field_count(), *count, "类型 {} 的 field_count 应为 {}", name, count);
    }
}

// =============================== 第2章：deserialize_value 刁钻边界 ===============================

#[test]
fn edge_deserialize_all_basic_types() {
    // 一次性验证所有基本类型的反序列化
    let cases: Vec<(u32, Vec<u8>, Box<dyn Fn(Box<dyn Any>)>)> = vec![
        (TYPE_ID_U8, vec![42], Box::new(|v| assert_eq!(*v.downcast_ref::<u8>().unwrap(), 42))),
        (TYPE_ID_U16, 100u16.to_le_bytes().to_vec(), Box::new(|v| assert_eq!(*v.downcast_ref::<u16>().unwrap(), 100))),
        (TYPE_ID_U32, 99999u32.to_le_bytes().to_vec(), Box::new(|v| assert_eq!(*v.downcast_ref::<u32>().unwrap(), 99999))),
        (TYPE_ID_U64, u64::MAX.to_le_bytes().to_vec(), Box::new(|v| assert_eq!(*v.downcast_ref::<u64>().unwrap(), u64::MAX))),
        (TYPE_ID_I8, vec![255u8], Box::new(|v| assert_eq!(*v.downcast_ref::<i8>().unwrap(), -1))),
        (TYPE_ID_I16, (-1i16).to_le_bytes().to_vec(), Box::new(|v| assert_eq!(*v.downcast_ref::<i16>().unwrap(), -1))),
        (TYPE_ID_I32, 0i32.to_le_bytes().to_vec(), Box::new(|v| assert_eq!(*v.downcast_ref::<i32>().unwrap(), 0))),
        (TYPE_ID_I64, (-1i64).to_le_bytes().to_vec(), Box::new(|v| assert_eq!(*v.downcast_ref::<i64>().unwrap(), -1))),
        (TYPE_ID_F32, 0.0f32.to_le_bytes().to_vec(), Box::new(|v| assert_eq!(v.downcast_ref::<f32>().unwrap().to_bits(), 0.0f32.to_bits()))),
        (TYPE_ID_F64, f64::INFINITY.to_le_bytes().to_vec(), Box::new(|v| assert!(v.downcast_ref::<f64>().unwrap().is_infinite()))),
        (TYPE_ID_STRING, b"hello".to_vec(), Box::new(|v| assert_eq!(v.downcast_ref::<String>().unwrap(), "hello"))),
        (TYPE_ID_BOOL, vec![1], Box::new(|v| assert_eq!(*v.downcast_ref::<bool>().unwrap(), true))),
    ];
    for (type_id, bytes, check) in cases {
        let data = make_typed_value(type_id, &bytes);
        let val = deserialize_value(&data);
        check(val);
    }
}

#[test]
fn edge_deserialize_short_bytes_all_types() {
    // 所有定长类型在字节不足时应返回默认值
    let types: Vec<(u32, &str)> = vec![
        (TYPE_ID_U16, "u16"), (TYPE_ID_U32, "u32"), (TYPE_ID_U64, "u64"),
        (TYPE_ID_I16, "i16"), (TYPE_ID_I32, "i32"), (TYPE_ID_I64, "i64"),
        (TYPE_ID_F32, "f32"), (TYPE_ID_F64, "f64"),
    ];
    for (type_id, _name) in &types {
        let data = make_typed_value(*type_id, &[0x01]); // 只有 1 字节
        let _val = deserialize_value(&data); // 不应 panic
    }
}

#[test]
fn edge_deserialize_utf8_boundary() {
    // 测试 UTF-8 边界：无效的 UTF-8 序列应返回原始字节
    let invalid_utf8 = vec![0xFF, 0xFE, 0xFD];
    let data = make_typed_value(TYPE_ID_STRING, &invalid_utf8);
    let val = deserialize_value(&data);
    // 无效 UTF-8 应返回 Vec<u8> 而非 panic
    assert!(val.downcast_ref::<Vec<u8>>().is_some() || val.downcast_ref::<String>().is_some());
}

// =============================== 第3章：TemplateContainer 刁钻测试（暴露 sp-gen map key bug） ===============================
// 理论正确：std::unordered_map<std::string, float> → HashMap<String, f32>

#[test]
fn edge_template_container_all_fields_roundtrip() {
    let acc = TemplateContainerAccessor;
    let mut obj = TemplateContainer {
        s: String::new(), u8s: String::new(),
        vec: vec![], deq: vec![], lst: vec![],
        shortForwardList: vec![], uintSet: vec![], stringHashSet: vec![],
        intStringMap: HashMap::new(), stringFloatHashMap: HashMap::new(),
    };

    // 设置所有字段
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 0, Box::new("str_val".to_string()));
        acc.set_field(om, 1, Box::new("u8str_val".to_string()));
        acc.set_field(om, 2, Box::new(vec![10, 20, 30]));
        acc.set_field(om, 3, Box::new(vec![1.1, 2.2]));
        acc.set_field(om, 4, Box::new(vec!["a".to_string(), "b".to_string()]));
        acc.set_field(om, 5, Box::new(vec![100u16, 200u16]));
        acc.set_field(om, 6, Box::new(vec![1000u32, 2000u32]));
        acc.set_field(om, 7, Box::new(vec!["x".to_string(), "y".to_string()]));

        let mut map1 = HashMap::new();
        map1.insert(1, "one".to_string());
        map1.insert(2, "two".to_string());
        acc.set_field(om, 8, Box::new(map1));

        let mut map2: HashMap<String, f32> = HashMap::new();
        map2.insert("pi".to_string(), 3.14f32);
        map2.insert("e".to_string(), 2.718f32);
        acc.set_field(om, 9, Box::new(map2));
    }

    // 验证所有字段
    let or: &dyn Any = &obj;
    assert_eq!(acc.get_field(or, 0).unwrap().downcast_ref::<String>().unwrap(), "str_val");
    assert_eq!(acc.get_field(or, 1).unwrap().downcast_ref::<String>().unwrap(), "u8str_val");
    assert_eq!(acc.get_field(or, 2).unwrap().downcast_ref::<Vec<i32>>().unwrap(), &vec![10, 20, 30]);
    assert_eq!(acc.get_field(or, 3).unwrap().downcast_ref::<Vec<f64>>().unwrap().len(), 2);
    assert_eq!(acc.get_field(or, 4).unwrap().downcast_ref::<Vec<String>>().unwrap().len(), 2);
    assert_eq!(acc.get_field(or, 5).unwrap().downcast_ref::<Vec<u16>>().unwrap(), &vec![100u16, 200u16]);
    assert_eq!(acc.get_field(or, 6).unwrap().downcast_ref::<Vec<u32>>().unwrap(), &vec![1000u32, 2000u32]);

    let m1 = acc.get_field(or, 8).unwrap();
    let map1 = m1.downcast_ref::<HashMap<i32, String>>().unwrap();
    assert_eq!(map1.get(&1).unwrap(), "one");

    // 关键测试：如果 sp-gen 生成 HashMap<String, Box<dyn Any>>，此行 panic
    let m2 = acc.get_field(or, 9).unwrap();
    let map2 = m2.downcast_ref::<HashMap<String, f32>>().unwrap();
    assert!((map2.get("pi").unwrap() - 3.14f32).abs() < 1e-6);
    assert!((map2.get("e").unwrap() - 2.718f32).abs() < 1e-6);
}

#[test]
fn edge_template_container_empty_map_roundtrip() {
    let acc = TemplateContainerAccessor;
    let mut obj = TemplateContainer {
        s: String::new(), u8s: String::new(),
        vec: vec![], deq: vec![], lst: vec![],
        shortForwardList: vec![], uintSet: vec![], stringHashSet: vec![],
        intStringMap: HashMap::new(), stringFloatHashMap: HashMap::new(),
    };

    // 设置空 HashMap
    let empty_map: HashMap<String, f32> = HashMap::new();
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 9, Box::new(empty_map));
    }

    let or: &dyn Any = &obj;
    let m2 = acc.get_field(or, 9).unwrap();
    let map2 = m2.downcast_ref::<HashMap<String, f32>>().unwrap();
    assert!(map2.is_empty());
}

#[test]
fn edge_template_container_large_map() {
    let acc = TemplateContainerAccessor;
    let mut obj = TemplateContainer {
        s: String::new(), u8s: String::new(),
        vec: vec![], deq: vec![], lst: vec![],
        shortForwardList: vec![], uintSet: vec![], stringHashSet: vec![],
        intStringMap: HashMap::new(), stringFloatHashMap: HashMap::new(),
    };

    let mut large_map: HashMap<String, f32> = HashMap::new();
    for i in 0..100 {
        large_map.insert(format!("key_{}", i), i as f32 * 1.5);
    }
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 9, Box::new(large_map.clone()));
    }

    let or: &dyn Any = &obj;
    let m2 = acc.get_field(or, 9).unwrap();
    let map2 = m2.downcast_ref::<HashMap<String, f32>>().unwrap();
    assert_eq!(map2.len(), 100);
    assert!((map2.get("key_42").unwrap() - 63.0f32).abs() < 1e-6);
}

// =============================== 第4章：PointerContainer 刁钻测试（暴露 sp-gen 指针类型 bug） ===============================
// 理论正确：所有指针类型应映射为 Box<dyn Any>

#[test]
fn edge_pointer_container_all_fields_roundtrip() {
    let acc = PointerContainerAccessor;
    let mut obj = PointerContainer {
        raw_ptr: Box::new(0u8),
        shared_ptr_int: Box::new(0u8),
        unique_ptr_int: Box::new(0u8),
    };

    {
        let om: &mut dyn Any = &mut obj;
        let v0: Box<dyn Any> = Box::new(Box::new(42i32) as Box<dyn Any>);
        let v1: Box<dyn Any> = Box::new(Box::new(-99i32) as Box<dyn Any>);
        let v2: Box<dyn Any> = Box::new(Box::new(777i32) as Box<dyn Any>);
        acc.set_field(om, 0, v0);
        acc.set_field(om, 1, v1);
        acc.set_field(om, 2, v2);
    }

    let or: &dyn Any = &obj;
    for (idx, _expected) in [0i32, 1, 2].iter().enumerate() {
        let result = acc.get_field(or, idx).unwrap();
        let inner = result.downcast_ref::<Box<dyn Any>>().unwrap();
        match idx {
            0 => assert_eq!(inner.downcast_ref::<i32>().unwrap(), &42i32),
            1 => assert_eq!(inner.downcast_ref::<i32>().unwrap(), &-99i32),
            2 => assert_eq!(inner.downcast_ref::<i32>().unwrap(), &777i32),
            _ => unreachable!(),
        }
    }
}

#[test]
fn edge_pointer_container_different_inner_types() {
    // 指针容器内可以放不同类型的值
    let acc = PointerContainerAccessor;
    let mut obj = PointerContainer {
        raw_ptr: Box::new(0u8),
        shared_ptr_int: Box::new(0u8),
        unique_ptr_int: Box::new(0u8),
    };

    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 0, Box::new(Box::new("string_val".to_string()) as Box<dyn Any>));
        acc.set_field(om, 1, Box::new(Box::new(3.14f64) as Box<dyn Any>));
        acc.set_field(om, 2, Box::new(Box::new(true) as Box<dyn Any>));
    }

    let or: &dyn Any = &obj;
    let r0 = acc.get_field(or, 0).unwrap();
    assert_eq!(r0.downcast_ref::<Box<dyn Any>>().unwrap().downcast_ref::<String>().unwrap(), "string_val");

    let r1 = acc.get_field(or, 1).unwrap();
    assert!((r1.downcast_ref::<Box<dyn Any>>().unwrap().downcast_ref::<f64>().unwrap() - 3.14f64).abs() < 1e-10);

    let r2 = acc.get_field(or, 2).unwrap();
    assert_eq!(r2.downcast_ref::<Box<dyn Any>>().unwrap().downcast_ref::<bool>().unwrap(), &true);
}

// =============================== 第5章：ComplexTemplateNesting 刁钻测试 ===============================

#[test]
fn edge_complex_nesting_nested_vectors() {
    let acc = ComplexTemplateNestingAccessor;
    let mut obj = ComplexTemplateNesting {
        nestedVectors: vec![], arrayVectors: vec![],
        mapVectors: HashMap::new(), setVecs: vec![],
    };

    // nestedVectors: vector<vector<vector<u64>>> → Vec<Box<dyn Any>>
    // 外层 Vec，每个元素是 Box<dyn Any> 包裹 Vec<Vec<u64>>
    let inner: Vec<Vec<u64>> = vec![vec![1, 2, 3], vec![4, 5]];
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
    assert_eq!(vecs.len(), 2);
    assert_eq!(vecs[0], vec![1u64, 2, 3]);
    assert_eq!(vecs[1], vec![4u64, 5]);
}

#[test]
fn edge_complex_nesting_map_vectors() {
    // mapVectors: map<string, vector<u32>> → HashMap<String, Box<dyn Any>>
    // 外层 HashMap，每个 value 是 Box<dyn Any> 包裹 Vec<u32>
    let acc = ComplexTemplateNestingAccessor;
    let mut obj = ComplexTemplateNesting {
        nestedVectors: vec![], arrayVectors: vec![],
        mapVectors: HashMap::new(), setVecs: vec![],
    };

    let mut inner: HashMap<String, Vec<u32>> = HashMap::new();
    inner.insert("odds".to_string(), vec![1, 3, 5]);
    inner.insert("evens".to_string(), vec![2, 4, 6]);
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
    assert_eq!(m.get("odds").unwrap().downcast_ref::<Vec<u32>>().unwrap(), &vec![1u32, 3, 5]);
    assert_eq!(m.get("evens").unwrap().downcast_ref::<Vec<u32>>().unwrap(), &vec![2u32, 4, 6]);
}

#[test]
fn edge_complex_nesting_empty_nested() {
    let acc = ComplexTemplateNestingAccessor;
    let mut obj = ComplexTemplateNesting {
        nestedVectors: vec![], arrayVectors: vec![],
        mapVectors: HashMap::new(), setVecs: vec![],
    };

    // 空嵌套容器
    let empty: Vec<Box<dyn Any>> = vec![];
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 0, Box::new(empty));
    }

    let or: &dyn Any = &obj;
    let r = acc.get_field(or, 0).unwrap();
    let v = r.downcast_ref::<Vec<Box<dyn Any>>>().unwrap();
    assert!(v.is_empty());
}

// =============================== 第6章：TemplateAndPointer 刁钻测试 ===============================

#[test]
fn edge_template_and_pointer_vec_raw_ptr() {
    let acc = TemplateAndPointerAccessor;
    let mut obj = TemplateAndPointer {
        v_raw_ptr: vec![],
        m_str_shared_ptr: HashMap::new(),
    };

    // v_raw_ptr: vector<int*> → Vec<Box<dyn Any>>，每个元素是 Box<dyn Any> 包裹实际值
    let inner: Vec<Box<dyn Any>> = vec![
        Box::new(10i32),
        Box::new(20i32),
        Box::new(30i32),
    ];
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 0, Box::new(inner));
    }

    let or: &dyn Any = &obj;
    let r = acc.get_field(or, 0).unwrap();
    let v = r.downcast_ref::<Vec<Box<dyn Any>>>().unwrap();
    assert_eq!(v.len(), 3);
    assert_eq!(v[0].downcast_ref::<i32>().unwrap(), &10i32);
    assert_eq!(v[1].downcast_ref::<i32>().unwrap(), &20i32);
    assert_eq!(v[2].downcast_ref::<i32>().unwrap(), &30i32);
}

#[test]
fn edge_template_and_pointer_map_str_shared_ptr() {
    let acc = TemplateAndPointerAccessor;
    let mut obj = TemplateAndPointer {
        v_raw_ptr: vec![],
        m_str_shared_ptr: HashMap::new(),
    };

    // m_str_shared_ptr: map<string, Sptr<int>> → HashMap<String, Box<dyn Any>>
    let mut inner: HashMap<String, Box<dyn Any>> = HashMap::new();
    inner.insert("a".to_string(), Box::new(100i32));
    inner.insert("b".to_string(), Box::new(200i32));
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 1, Box::new(inner));
    }

    let or: &dyn Any = &obj;
    let r = acc.get_field(or, 1).unwrap();
    let m = r.downcast_ref::<HashMap<String, Box<dyn Any>>>().unwrap();
    assert_eq!(m.get("a").unwrap().downcast_ref::<i32>().unwrap(), &100i32);
    assert_eq!(m.get("b").unwrap().downcast_ref::<i32>().unwrap(), &200i32);
}

#[test]
fn edge_template_and_pointer_empty() {
    let acc = TemplateAndPointerAccessor;
    let mut obj = TemplateAndPointer {
        v_raw_ptr: vec![],
        m_str_shared_ptr: HashMap::new(),
    };

    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 0, Box::new(Vec::<Box<dyn Any>>::new()));
        acc.set_field(om, 1, Box::new(HashMap::<String, Box<dyn Any>>::new()));
    }

    let or: &dyn Any = &obj;
    assert!(acc.get_field(or, 0).unwrap().downcast_ref::<Vec<Box<dyn Any>>>().unwrap().is_empty());
    assert!(acc.get_field(or, 1).unwrap().downcast_ref::<HashMap<String, Box<dyn Any>>>().unwrap().is_empty());
}

// =============================== 第7章：跨类型安全刁钻测试 ===============================
// 验证所有 accessor 对不匹配类型的行为正确

#[test]
fn edge_all_accessors_safe_on_wrong_type() {
    // 用一个 MousePosition 对象测试所有 accessor
    let obj = MousePosition { x: 42, y: 84 };
    let reg = create_spoi_accessor_registry();

    for (name, acc) in reg.iter() {
        if name == "MousePosition" { continue; }
        let or: &dyn Any = &obj;
        assert!(acc.get_field(or, 0).is_none(),
            "accessor '{}' 对 MousePosition 应返回 None", name);
    }
}

#[test]
fn edge_all_accessors_set_safe_on_wrong_type() {
    let mut obj = MousePosition { x: 42, y: 84 };
    let reg = create_spoi_accessor_registry();

    for (name, acc) in reg.iter() {
        if name == "MousePosition" { continue; }
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 0, Box::new(999i32));
        // 不应修改 MousePosition
        assert_eq!(obj.x, 42, "accessor '{}' 修改了 MousePosition.x", name);
        assert_eq!(obj.y, 84, "accessor '{}' 修改了 MousePosition.y", name);
    }
}

// =============================== 第8章：快速突变周期测试 ===============================
// 验证快速 set/get 循环不会导致数据损坏

#[test]
fn edge_rapid_mutation_cycle_template_container() {
    let acc = TemplateContainerAccessor;
    let mut obj = TemplateContainer {
        s: String::new(), u8s: String::new(),
        vec: vec![], deq: vec![], lst: vec![],
        shortForwardList: vec![], uintSet: vec![], stringHashSet: vec![],
        intStringMap: HashMap::new(), stringFloatHashMap: HashMap::new(),
    };

    for i in 0..50 {
        let mut map: HashMap<String, f32> = HashMap::new();
        map.insert("val".to_string(), i as f32);
        {
            let om: &mut dyn Any = &mut obj;
            acc.set_field(om, 9, Box::new(map));
        }
        let or: &dyn Any = &obj;
        let m = acc.get_field(or, 9).unwrap();
        let got = m.downcast_ref::<HashMap<String, f32>>().unwrap();
        assert!((got.get("val").unwrap() - i as f32).abs() < 1e-6,
            "第 {} 轮: 期望 {}, 实际 {}", i, i as f32, got.get("val").unwrap());
    }
}

#[test]
fn edge_rapid_mutation_cycle_pointer_container() {
    let acc = PointerContainerAccessor;
    let mut obj = PointerContainer {
        raw_ptr: Box::new(0u8),
        shared_ptr_int: Box::new(0u8),
        unique_ptr_int: Box::new(0u8),
    };

    for i in 0..50 {
        {
            let om: &mut dyn Any = &mut obj;
            let val: Box<dyn Any> = Box::new(Box::new(i) as Box<dyn Any>);
            acc.set_field(om, 0, val);
        }
        let or: &dyn Any = &obj;
        let r = acc.get_field(or, 0).unwrap();
        let got = r.downcast_ref::<Box<dyn Any>>().unwrap().downcast_ref::<i32>().unwrap();
        assert_eq!(*got, i, "第 {} 轮: 期望 {}, 实际 {}", i, i, got);
    }
}

// =============================== 第9章：get_field 越界安全测试 ===============================

#[test]
fn edge_all_accessors_out_of_bounds() {
    let reg = create_spoi_accessor_registry();
    let obj = MousePosition { x: 1, y: 2 };
    let or: &dyn Any = &obj;

    // 对于 MousePositionAccessor，索引 2+ 应返回 None
    let mp_acc = reg.get("MousePosition").unwrap();
    assert!(mp_acc.get_field(or, 2).is_none());
    assert!(mp_acc.get_field(or, 100).is_none());
    assert!(mp_acc.get_field(or, usize::MAX).is_none());

    // 对其他 accessor 也能安全处理越界
    for (name, acc) in reg.iter() {
        let test_obj: &dyn Any = match name.as_str() {
            "MousePosition" => &MousePosition { x: 0, y: 0 },
            "MQTT" => &MQTT { host: "".into(), user: "".into(), pwd: "".into() },
            "Test" => &Test { name: "".into(), pwd: "".into(), gateWay: "".into(), mask: "".into(), ip: "".into(), dns1: "".into(), dns2: "".into() },
            _ => continue, // 仅测试简单类型
        };
        let fc = acc.field_count();
        assert!(acc.get_field(test_obj, fc).is_none(), "{} 索引 {} 应越界", name, fc);
        assert!(acc.get_field(test_obj, fc + 100).is_none(), "{} 索引 {} 应越界", name, fc + 100);
    }
}

// =============================== 第10章：set_field 错误类型安全测试 ===============================

#[test]
fn edge_set_field_wrong_type_no_corruption() {
    // 对 TemplateContainer 的 stringFloatHashMap 设置错误类型不应 panic 也不应修改
    let acc = TemplateContainerAccessor;
    let mut obj = TemplateContainer {
        s: String::new(), u8s: String::new(),
        vec: vec![], deq: vec![], lst: vec![],
        shortForwardList: vec![], uintSet: vec![], stringHashSet: vec![],
        intStringMap: HashMap::new(), stringFloatHashMap: HashMap::new(),
    };

    // 先设置正确值
    let mut correct_map: HashMap<String, f32> = HashMap::new();
    correct_map.insert("key".to_string(), 1.0f32);
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 9, Box::new(correct_map));
    }

    // 尝试用错误类型覆盖
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 9, Box::new(42i32));                // 错误：i32
        acc.set_field(om, 9, Box::new("wrong".to_string()));   // 错误：String
        acc.set_field(om, 9, Box::new(vec![1, 2, 3]));         // 错误：Vec<i32>
        acc.set_field(om, 9, Box::new(true));                  // 错误：bool
    }

    // 原始值不应被修改
    let or: &dyn Any = &obj;
    let m = acc.get_field(or, 9).unwrap();
    let map = m.downcast_ref::<HashMap<String, f32>>().unwrap();
    assert_eq!(map.len(), 1);
    assert!((map.get("key").unwrap() - 1.0f32).abs() < 1e-6);
}

// =============================== 第11章：ShadowTestData 完整测试 ===============================

#[test]
fn edge_shadow_test_data_all_fields() {
    let acc = ShadowTestDataAccessor;
    let mut obj = ShadowTestData {
        numbers: vec![],
        items: HashMap::new(),
        optVal: None,
        pos: Box::new(MousePosition { x: 0, y: 0 }),
    };

    // 设置所有字段
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 0, Box::new(vec![1, 2, 3, 4, 5]));
        let mut items = HashMap::new();
        items.insert(1, "one".to_string());
        items.insert(2, "two".to_string());
        acc.set_field(om, 1, Box::new(items));
        acc.set_field(om, 2, Box::new(Some(42i32)));
        acc.set_field(om, 3, Box::new(Box::new(MousePosition { x: 100, y: 200 }) as Box<dyn Any>));
    }

    let or: &dyn Any = &obj;
    assert_eq!(acc.get_field(or, 0).unwrap().downcast_ref::<Vec<i32>>().unwrap(), &vec![1, 2, 3, 4, 5]);
    let items = acc.get_field(or, 1).unwrap();
    let m = items.downcast_ref::<HashMap<i32, String>>().unwrap();
    assert_eq!(m.get(&1).unwrap(), "one");
    assert_eq!(acc.get_field(or, 2).unwrap().downcast_ref::<Option<i32>>().unwrap(), &Some(42));
    let pos = acc.get_field(or, 3).unwrap();
    let inner = pos.downcast_ref::<Box<dyn Any>>().unwrap();
    let mp = inner.downcast_ref::<MousePosition>().unwrap();
    assert_eq!(mp.x, 100);
    assert_eq!(mp.y, 200);
}

#[test]
fn edge_shadow_test_data_optval_none_to_some_to_none() {
    let acc = ShadowTestDataAccessor;
    let mut obj = ShadowTestData {
        numbers: vec![],
        items: HashMap::new(),
        optVal: None,
        pos: Box::new(MousePosition { x: 0, y: 0 }),
    };

    // None → Some
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 2, Box::new(Some(99i32)));
    }
    let or: &dyn Any = &obj;
    assert_eq!(acc.get_field(or, 2).unwrap().downcast_ref::<Option<i32>>().unwrap(), &Some(99));

    // Some → None
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 2, Box::new(None::<i32>));
    }
    let or: &dyn Any = &obj;
    assert_eq!(acc.get_field(or, 2).unwrap().downcast_ref::<Option<i32>>().unwrap(), &None);

    // None → Some(0)
    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 2, Box::new(Some(0i32)));
    }
    let or: &dyn Any = &obj;
    assert_eq!(acc.get_field(or, 2).unwrap().downcast_ref::<Option<i32>>().unwrap(), &Some(0));
}

// =============================== 第12章：Device 和 NetworkDevice 测试 ===============================

#[test]
fn edge_device_all_fields() {
    let acc = DeviceAccessor;
    let mut obj = Device {
        deviceId: String::new(),
        manufacturer: String::new(),
        lastSeen: Box::new(0u8),
    };

    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 0, Box::new("DEV-001".to_string()));
        acc.set_field(om, 1, Box::new("Acme".to_string()));
        acc.set_field(om, 2, Box::new(Box::new(12345u64) as Box<dyn Any>));
    }

    let or: &dyn Any = &obj;
    assert_eq!(acc.get_field(or, 0).unwrap().downcast_ref::<String>().unwrap(), "DEV-001");
    assert_eq!(acc.get_field(or, 1).unwrap().downcast_ref::<String>().unwrap(), "Acme");
    let ts = acc.get_field(or, 2).unwrap();
    assert_eq!(ts.downcast_ref::<Box<dyn Any>>().unwrap().downcast_ref::<u64>().unwrap(), &12345u64);
}

#[test]
fn edge_network_device_all_fields() {
    let acc = NetworkDeviceAccessor;
    let mut obj = NetworkDevice {
        ipAddress: String::new(),
        macAddress: String::new(),
        port: 0,
    };

    {
        let om: &mut dyn Any = &mut obj;
        acc.set_field(om, 0, Box::new("10.0.0.1".to_string()));
        acc.set_field(om, 1, Box::new("00:11:22:33:44:55".to_string()));
        acc.set_field(om, 2, Box::new(443u16));
    }

    let or: &dyn Any = &obj;
    assert_eq!(acc.get_field(or, 0).unwrap().downcast_ref::<String>().unwrap(), "10.0.0.1");
    assert_eq!(acc.get_field(or, 1).unwrap().downcast_ref::<String>().unwrap(), "00:11:22:33:44:55");
    assert_eq!(*acc.get_field(or, 2).unwrap().downcast_ref::<u16>().unwrap(), 443u16);
}

// =============================== 第13章：Registry 驱动综合测试 ===============================

#[test]
fn edge_registry_driven_all_types_roundtrip() {
    let reg = create_spoi_accessor_registry();

    // MousePosition
    {
        let acc = reg.get("MousePosition").unwrap();
        let mut obj = MousePosition { x: 0, y: 0 };
        { let om: &mut dyn Any = &mut obj; acc.set_field(om, 0, Box::new(10i32)); }
        let or: &dyn Any = &obj;
        assert_eq!(*acc.get_field(or, 0).unwrap().downcast_ref::<i32>().unwrap(), 10);
    }

    // MQTT
    {
        let acc = reg.get("MQTT").unwrap();
        let mut obj = MQTT { host: "".into(), user: "".into(), pwd: "".into() };
        { let om: &mut dyn Any = &mut obj; acc.set_field(om, 0, Box::new("broker".to_string())); }
        let or: &dyn Any = &obj;
        assert_eq!(acc.get_field(or, 0).unwrap().downcast_ref::<String>().unwrap(), "broker");
    }

    // Test
    {
        let acc = reg.get("Test").unwrap();
        let mut obj = Test { name: "".into(), pwd: "".into(), gateWay: "".into(), mask: "".into(), ip: "".into(), dns1: "".into(), dns2: "".into() };
        { let om: &mut dyn Any = &mut obj; acc.set_field(om, 0, Box::new("test".to_string())); }
        let or: &dyn Any = &obj;
        assert_eq!(acc.get_field(or, 0).unwrap().downcast_ref::<String>().unwrap(), "test");
    }

    // AllBasicTypes
    {
        let acc = reg.get("AllBasicTypes").unwrap();
        let mut obj = AllBasicTypes { b: false, i8_v: 0, u8_v: 0, i16_v: 0, u16_v: 0, i32_v: 0, u32_v: 0, i64_v: 0, u64_v: 0, f: 0.0, d: 0.0, c: Box::new(0u8), c8: Box::new(0u8), c16: Box::new(0u16), c32: Box::new(0u32) };
        { let om: &mut dyn Any = &mut obj; acc.set_field(om, 5, Box::new(42i32)); }
        let or: &dyn Any = &obj;
        assert_eq!(*acc.get_field(or, 5).unwrap().downcast_ref::<i32>().unwrap(), 42);
    }

    // Child
    {
        let acc = reg.get("Child").unwrap();
        let mut obj = Child { child_field: 0 };
        { let om: &mut dyn Any = &mut obj; acc.set_field(om, 0, Box::new(777i32)); }
        let or: &dyn Any = &obj;
        assert_eq!(*acc.get_field(or, 0).unwrap().downcast_ref::<i32>().unwrap(), 777);
    }

    // PointerDemo
    {
        let acc = reg.get("PointerDemo").unwrap();
        let mut obj = PointerDemo { rawPtr: Box::new(0u8), sharedPtr: Box::new(0u8), uniquePtr: Box::new(0u8), weakSelf: Box::new(0u8) };
        { let om: &mut dyn Any = &mut obj; acc.set_field(om, 0, Box::new(Box::new(42i32) as Box<dyn Any>)); }
        let or: &dyn Any = &obj;
        let r = acc.get_field(or, 0).unwrap();
        assert_eq!(r.downcast_ref::<Box<dyn Any>>().unwrap().downcast_ref::<i32>().unwrap(), &42i32);
    }

    // ShadowTestData
    {
        let acc = reg.get("ShadowTestData").unwrap();
        let mut obj = ShadowTestData { numbers: vec![], items: HashMap::new(), optVal: None, pos: Box::new(MousePosition { x: 0, y: 0 }) };
        { let om: &mut dyn Any = &mut obj; acc.set_field(om, 0, Box::new(vec![7, 8, 9])); }
        let or: &dyn Any = &obj;
        assert_eq!(acc.get_field(or, 0).unwrap().downcast_ref::<Vec<i32>>().unwrap(), &vec![7, 8, 9]);
    }

    // Device
    {
        let acc = reg.get("Device").unwrap();
        let mut obj = Device { deviceId: "".into(), manufacturer: "".into(), lastSeen: Box::new(0u8) };
        { let om: &mut dyn Any = &mut obj; acc.set_field(om, 0, Box::new("D1".to_string())); }
        let or: &dyn Any = &obj;
        assert_eq!(acc.get_field(or, 0).unwrap().downcast_ref::<String>().unwrap(), "D1");
    }

    // NetworkDevice
    {
        let acc = reg.get("NetworkDevice").unwrap();
        let mut obj = NetworkDevice { ipAddress: "".into(), macAddress: "".into(), port: 0 };
        { let om: &mut dyn Any = &mut obj; acc.set_field(om, 2, Box::new(8080u16)); }
        let or: &dyn Any = &obj;
        assert_eq!(*acc.get_field(or, 2).unwrap().downcast_ref::<u16>().unwrap(), 8080u16);
    }

    // TemplateContainer - 关键：验证 map<string, f32> 类型正确
    {
        let acc = reg.get("TemplateContainer").unwrap();
        let mut obj = TemplateContainer { s: "".into(), u8s: "".into(), vec: vec![], deq: vec![], lst: vec![], shortForwardList: vec![], uintSet: vec![], stringHashSet: vec![], intStringMap: HashMap::new(), stringFloatHashMap: HashMap::new() };
        let mut map: HashMap<String, f32> = HashMap::new();
        map.insert("x".to_string(), 1.0f32);
        { let om: &mut dyn Any = &mut obj; acc.set_field(om, 9, Box::new(map)); }
        let or: &dyn Any = &obj;
        let m = acc.get_field(or, 9).unwrap().downcast_ref::<HashMap<String, f32>>().unwrap();
        assert!((m.get("x").unwrap() - 1.0f32).abs() < 1e-6);
    }

    // PointerContainer - 关键：验证指针类型是 Box<dyn Any>
    {
        let acc = reg.get("PointerContainer").unwrap();
        let mut obj = PointerContainer { raw_ptr: Box::new(0u8), shared_ptr_int: Box::new(0u8), unique_ptr_int: Box::new(0u8) };
        { let om: &mut dyn Any = &mut obj; acc.set_field(om, 0, Box::new(Box::new(42i32) as Box<dyn Any>)); }
        let or: &dyn Any = &obj;
        let r = acc.get_field(or, 0).unwrap();
        assert_eq!(r.downcast_ref::<Box<dyn Any>>().unwrap().downcast_ref::<i32>().unwrap(), &42i32);
    }

    // ComplexTemplateNesting
    {
        let acc = reg.get("ComplexTemplateNesting").unwrap();
        let mut obj = ComplexTemplateNesting { nestedVectors: vec![], arrayVectors: vec![], mapVectors: HashMap::new(), setVecs: vec![] };
        let inner: Vec<Vec<u64>> = vec![vec![1]];
        let wrapped: Vec<Box<dyn Any>> = vec![Box::new(inner)];
        { let om: &mut dyn Any = &mut obj; acc.set_field(om, 0, Box::new(wrapped)); }
        let or: &dyn Any = &obj;
        let r = acc.get_field(or, 0).unwrap();
        let v = r.downcast_ref::<Vec<Box<dyn Any>>>().unwrap();
        assert_eq!(v[0].downcast_ref::<Vec<Vec<u64>>>().unwrap().len(), 1);
    }

    // TemplateAndPointer
    {
        let acc = reg.get("TemplateAndPointer").unwrap();
        let mut obj = TemplateAndPointer { v_raw_ptr: vec![], m_str_shared_ptr: HashMap::new() };
        let inner: Vec<Box<dyn Any>> = vec![Box::new(42i32)];
        { let om: &mut dyn Any = &mut obj; acc.set_field(om, 0, Box::new(inner)); }
        let or: &dyn Any = &obj;
        let v = acc.get_field(or, 0).unwrap().downcast_ref::<Vec<Box<dyn Any>>>().unwrap();
        assert_eq!(v[0].downcast_ref::<i32>().unwrap(), &42i32);
    }
}