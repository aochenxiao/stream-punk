// ============================================================
// SPOI Accessor — Rust 类型特化访问器（自动生成）
// 由 sp-gen spoi-rust-accessor 从 C++ 元数据生成
// 替代反射机制，直接通过字段索引访问/设置值
// ============================================================

use std::any::Any;
use std::collections::HashMap;
use super::*;

// ============================================================
// 基本类型 ID（与 C++ E_type 枚举值一致）
// ============================================================

pub const TYPE_ID_U8: u32 = 26;
pub const TYPE_ID_U16: u32 = 27;
pub const TYPE_ID_U32: u32 = 28;
pub const TYPE_ID_U64: u32 = 29;
pub const TYPE_ID_I8: u32 = 30;
pub const TYPE_ID_I16: u32 = 31;
pub const TYPE_ID_I32: u32 = 32;
pub const TYPE_ID_I64: u32 = 33;
pub const TYPE_ID_F32: u32 = 34;
pub const TYPE_ID_F64: u32 = 35;
pub const TYPE_ID_STRING: u32 = 9;
pub const TYPE_ID_BOOL: u32 = 40;

// ============================================================
// SpoiAccessor — 类型特化访问器 trait
// ============================================================

pub trait SpoiAccessor: Send + Sync {
    fn field_count(&self) -> usize;
    fn get_field<'a>(&self, obj: &'a dyn Any, idx: usize) -> Option<&'a dyn Any>;
    fn set_field(&self, obj: &mut dyn Any, idx: usize, val: Box<dyn Any>);
}

// ============================================================
// deserialize_value — 通用值反序列化（基于 type_id 前缀）
// 格式: [type_id(u32 LE) + value_bytes]
// ============================================================

pub fn deserialize_value(data: &[u8]) -> Box<dyn Any> {
    if data.len() < 4 {
        return Box::new(NullValue);
    }
    let type_id = u32::from_le_bytes([data[0], data[1], data[2], data[3]]);
    let value_bytes = &data[4..];
    match type_id {
        TYPE_ID_U8 => {
            Box::new(value_bytes.first().copied().unwrap_or(0))
        }
        TYPE_ID_U16 => {
            Box::new(if value_bytes.len() >= 2 { u16::from_le_bytes([value_bytes[0], value_bytes[1]]) } else { 0u16 })
        }
        TYPE_ID_U32 => {
            Box::new(if value_bytes.len() >= 4 { u32::from_le_bytes([value_bytes[0], value_bytes[1], value_bytes[2], value_bytes[3]]) } else { 0u32 })
        }
        TYPE_ID_U64 => {
            Box::new(if value_bytes.len() >= 8 {
                u64::from_le_bytes([
                    value_bytes[0], value_bytes[1], value_bytes[2], value_bytes[3],
                    value_bytes[4], value_bytes[5], value_bytes[6], value_bytes[7],
                ])
            } else { 0u64 })
        }
        TYPE_ID_I8 => {
            Box::new(value_bytes.first().copied().unwrap_or(0) as i8)
        }
        TYPE_ID_I16 => {
            Box::new(if value_bytes.len() >= 2 { i16::from_le_bytes([value_bytes[0], value_bytes[1]]) } else { 0i16 })
        }
        TYPE_ID_I32 => {
            Box::new(if value_bytes.len() >= 4 { i32::from_le_bytes([value_bytes[0], value_bytes[1], value_bytes[2], value_bytes[3]]) } else { 0i32 })
        }
        TYPE_ID_I64 => {
            Box::new(if value_bytes.len() >= 8 {
                i64::from_le_bytes([
                    value_bytes[0], value_bytes[1], value_bytes[2], value_bytes[3],
                    value_bytes[4], value_bytes[5], value_bytes[6], value_bytes[7],
                ])
            } else { 0i64 })
        }
        TYPE_ID_F32 => {
            Box::new(if value_bytes.len() >= 4 { f32::from_le_bytes([value_bytes[0], value_bytes[1], value_bytes[2], value_bytes[3]]) } else { 0.0f32 })
        }
        TYPE_ID_F64 => {
            Box::new(if value_bytes.len() >= 8 {
                f64::from_le_bytes([
                    value_bytes[0], value_bytes[1], value_bytes[2], value_bytes[3],
                    value_bytes[4], value_bytes[5], value_bytes[6], value_bytes[7],
                ])
            } else { 0.0f64 })
        }
        TYPE_ID_STRING => {
            match String::from_utf8(value_bytes.to_vec()) {
                Ok(s) => Box::new(s),
                Err(_) => Box::new(value_bytes.to_vec()),
            }
        }
        TYPE_ID_BOOL => {
            Box::new(value_bytes.first().copied().unwrap_or(0) != 0)
        }
        _ => Box::new(value_bytes.to_vec()),
    }
}

// ============================================================
// MousePositionAccessor
// ============================================================

pub struct MousePositionAccessor;

impl SpoiAccessor for MousePositionAccessor {
    fn field_count(&self) -> usize {
        2
    }

    fn get_field<'a>(&self, obj: &'a dyn Any, idx: usize) -> Option<&'a dyn Any> {
        let o = obj.downcast_ref::<MousePosition>()?;
        match idx {
            0 => Some(&o.x),
            1 => Some(&o.y),
            _ => None,
        }
    }

    fn set_field(&self, obj: &mut dyn Any, idx: usize, val: Box<dyn Any>) {
        let o = match obj.downcast_mut::<MousePosition>() {
            Some(o) => o,
            None => return,
        };
        match idx {
            0 => {
                if let Ok(v) = val.downcast::<i32>() {
                    o.x = *v;
                }
            }
            1 => {
                if let Ok(v) = val.downcast::<i32>() {
                    o.y = *v;
                }
            }
            _ => {}
        }
    }
}

// ============================================================
// MQTTAccessor
// ============================================================

pub struct MQTTAccessor;

impl SpoiAccessor for MQTTAccessor {
    fn field_count(&self) -> usize {
        3
    }

    fn get_field<'a>(&self, obj: &'a dyn Any, idx: usize) -> Option<&'a dyn Any> {
        let o = obj.downcast_ref::<MQTT>()?;
        match idx {
            0 => Some(&o.host),
            1 => Some(&o.user),
            2 => Some(&o.pwd),
            _ => None,
        }
    }

    fn set_field(&self, obj: &mut dyn Any, idx: usize, val: Box<dyn Any>) {
        let o = match obj.downcast_mut::<MQTT>() {
            Some(o) => o,
            None => return,
        };
        match idx {
            0 => {
                if let Ok(v) = val.downcast::<String>() {
                    o.host = *v;
                }
            }
            1 => {
                if let Ok(v) = val.downcast::<String>() {
                    o.user = *v;
                }
            }
            2 => {
                if let Ok(v) = val.downcast::<String>() {
                    o.pwd = *v;
                }
            }
            _ => {}
        }
    }
}

// ============================================================
// TestAccessor
// ============================================================

pub struct TestAccessor;

impl SpoiAccessor for TestAccessor {
    fn field_count(&self) -> usize {
        7
    }

    fn get_field<'a>(&self, obj: &'a dyn Any, idx: usize) -> Option<&'a dyn Any> {
        let o = obj.downcast_ref::<Test>()?;
        match idx {
            0 => Some(&o.name),
            1 => Some(&o.pwd),
            2 => Some(&o.gateWay),
            3 => Some(&o.mask),
            4 => Some(&o.ip),
            5 => Some(&o.dns1),
            6 => Some(&o.dns2),
            _ => None,
        }
    }

    fn set_field(&self, obj: &mut dyn Any, idx: usize, val: Box<dyn Any>) {
        let o = match obj.downcast_mut::<Test>() {
            Some(o) => o,
            None => return,
        };
        match idx {
            0 => {
                if let Ok(v) = val.downcast::<String>() {
                    o.name = *v;
                }
            }
            1 => {
                if let Ok(v) = val.downcast::<String>() {
                    o.pwd = *v;
                }
            }
            2 => {
                if let Ok(v) = val.downcast::<String>() {
                    o.gateWay = *v;
                }
            }
            3 => {
                if let Ok(v) = val.downcast::<String>() {
                    o.mask = *v;
                }
            }
            4 => {
                if let Ok(v) = val.downcast::<String>() {
                    o.ip = *v;
                }
            }
            5 => {
                if let Ok(v) = val.downcast::<String>() {
                    o.dns1 = *v;
                }
            }
            6 => {
                if let Ok(v) = val.downcast::<String>() {
                    o.dns2 = *v;
                }
            }
            _ => {}
        }
    }
}

// ============================================================
// AllBasicTypesAccessor
// ============================================================

pub struct AllBasicTypesAccessor;

impl SpoiAccessor for AllBasicTypesAccessor {
    fn field_count(&self) -> usize {
        15
    }

    fn get_field<'a>(&self, obj: &'a dyn Any, idx: usize) -> Option<&'a dyn Any> {
        let o = obj.downcast_ref::<AllBasicTypes>()?;
        match idx {
            0 => Some(&o.b),
            1 => Some(&o.i8_v),
            2 => Some(&o.u8_v),
            3 => Some(&o.i16_v),
            4 => Some(&o.u16_v),
            5 => Some(&o.i32_v),
            6 => Some(&o.u32_v),
            7 => Some(&o.i64_v),
            8 => Some(&o.u64_v),
            9 => Some(&o.f),
            10 => Some(&o.d),
            11 => Some(&o.c),
            12 => Some(&o.c8),
            13 => Some(&o.c16),
            14 => Some(&o.c32),
            _ => None,
        }
    }

    fn set_field(&self, obj: &mut dyn Any, idx: usize, val: Box<dyn Any>) {
        let o = match obj.downcast_mut::<AllBasicTypes>() {
            Some(o) => o,
            None => return,
        };
        match idx {
            0 => {
                if let Ok(v) = val.downcast::<bool>() {
                    o.b = *v;
                }
            }
            1 => {
                if let Ok(v) = val.downcast::<i8>() {
                    o.i8_v = *v;
                }
            }
            2 => {
                if let Ok(v) = val.downcast::<u8>() {
                    o.u8_v = *v;
                }
            }
            3 => {
                if let Ok(v) = val.downcast::<i16>() {
                    o.i16_v = *v;
                }
            }
            4 => {
                if let Ok(v) = val.downcast::<u16>() {
                    o.u16_v = *v;
                }
            }
            5 => {
                if let Ok(v) = val.downcast::<i32>() {
                    o.i32_v = *v;
                }
            }
            6 => {
                if let Ok(v) = val.downcast::<u32>() {
                    o.u32_v = *v;
                }
            }
            7 => {
                if let Ok(v) = val.downcast::<i64>() {
                    o.i64_v = *v;
                }
            }
            8 => {
                if let Ok(v) = val.downcast::<u64>() {
                    o.u64_v = *v;
                }
            }
            9 => {
                if let Ok(v) = val.downcast::<f32>() {
                    o.f = *v;
                }
            }
            10 => {
                if let Ok(v) = val.downcast::<f64>() {
                    o.d = *v;
                }
            }
            11 => {
                if let Ok(v) = val.downcast::<Box<dyn Any>>() {
                    o.c = *v;
                }
            }
            12 => {
                if let Ok(v) = val.downcast::<Box<dyn Any>>() {
                    o.c8 = *v;
                }
            }
            13 => {
                if let Ok(v) = val.downcast::<Box<dyn Any>>() {
                    o.c16 = *v;
                }
            }
            14 => {
                if let Ok(v) = val.downcast::<Box<dyn Any>>() {
                    o.c32 = *v;
                }
            }
            _ => {}
        }
    }
}

// ============================================================
// ChildAccessor
// ============================================================

pub struct ChildAccessor;

impl SpoiAccessor for ChildAccessor {
    fn field_count(&self) -> usize {
        1
    }

    fn get_field<'a>(&self, obj: &'a dyn Any, idx: usize) -> Option<&'a dyn Any> {
        let o = obj.downcast_ref::<Child>()?;
        match idx {
            0 => Some(&o.child_field),
            _ => None,
        }
    }

    fn set_field(&self, obj: &mut dyn Any, idx: usize, val: Box<dyn Any>) {
        let o = match obj.downcast_mut::<Child>() {
            Some(o) => o,
            None => return,
        };
        match idx {
            0 => {
                if let Ok(v) = val.downcast::<i32>() {
                    o.child_field = *v;
                }
            }
            _ => {}
        }
    }
}

// ============================================================
// PointerDemoAccessor
// ============================================================

pub struct PointerDemoAccessor;

impl SpoiAccessor for PointerDemoAccessor {
    fn field_count(&self) -> usize {
        4
    }

    fn get_field<'a>(&self, obj: &'a dyn Any, idx: usize) -> Option<&'a dyn Any> {
        let o = obj.downcast_ref::<PointerDemo>()?;
        match idx {
            0 => Some(&o.rawPtr),
            1 => Some(&o.sharedPtr),
            2 => Some(&o.uniquePtr),
            3 => Some(&o.weakSelf),
            _ => None,
        }
    }

    fn set_field(&self, obj: &mut dyn Any, idx: usize, val: Box<dyn Any>) {
        let o = match obj.downcast_mut::<PointerDemo>() {
            Some(o) => o,
            None => return,
        };
        match idx {
            0 => {
                if let Ok(v) = val.downcast::<Box<dyn Any>>() {
                    o.rawPtr = *v;
                }
            }
            1 => {
                if let Ok(v) = val.downcast::<Box<dyn Any>>() {
                    o.sharedPtr = *v;
                }
            }
            2 => {
                if let Ok(v) = val.downcast::<Box<dyn Any>>() {
                    o.uniquePtr = *v;
                }
            }
            3 => {
                if let Ok(v) = val.downcast::<Box<dyn Any>>() {
                    o.weakSelf = *v;
                }
            }
            _ => {}
        }
    }
}

// ============================================================
// ShadowTestDataAccessor
// ============================================================

pub struct ShadowTestDataAccessor;

impl SpoiAccessor for ShadowTestDataAccessor {
    fn field_count(&self) -> usize {
        4
    }

    fn get_field<'a>(&self, obj: &'a dyn Any, idx: usize) -> Option<&'a dyn Any> {
        let o = obj.downcast_ref::<ShadowTestData>()?;
        match idx {
            0 => Some(&o.numbers),
            1 => Some(&o.items),
            2 => Some(&o.optVal),
            3 => Some(&o.pos),
            _ => None,
        }
    }

    fn set_field(&self, obj: &mut dyn Any, idx: usize, val: Box<dyn Any>) {
        let o = match obj.downcast_mut::<ShadowTestData>() {
            Some(o) => o,
            None => return,
        };
        match idx {
            0 => {
                if let Ok(v) = val.downcast::<Vec<i32>>() {
                    o.numbers = *v;
                }
            }
            1 => {
                if let Ok(v) = val.downcast::<HashMap<i32, String>>() {
                    o.items = *v;
                }
            }
            2 => {
                if let Ok(v) = val.downcast::<Option<i32>>() {
                    o.optVal = *v;
                }
            }
            3 => {
                if let Ok(v) = val.downcast::<Box<dyn Any>>() {
                    o.pos = *v;
                }
            }
            _ => {}
        }
    }
}

// ============================================================
// DeviceAccessor
// ============================================================

pub struct DeviceAccessor;

impl SpoiAccessor for DeviceAccessor {
    fn field_count(&self) -> usize {
        3
    }

    fn get_field<'a>(&self, obj: &'a dyn Any, idx: usize) -> Option<&'a dyn Any> {
        let o = obj.downcast_ref::<Device>()?;
        match idx {
            0 => Some(&o.deviceId),
            1 => Some(&o.manufacturer),
            2 => Some(&o.lastSeen),
            _ => None,
        }
    }

    fn set_field(&self, obj: &mut dyn Any, idx: usize, val: Box<dyn Any>) {
        let o = match obj.downcast_mut::<Device>() {
            Some(o) => o,
            None => return,
        };
        match idx {
            0 => {
                if let Ok(v) = val.downcast::<String>() {
                    o.deviceId = *v;
                }
            }
            1 => {
                if let Ok(v) = val.downcast::<String>() {
                    o.manufacturer = *v;
                }
            }
            2 => {
                if let Ok(v) = val.downcast::<Box<dyn Any>>() {
                    o.lastSeen = *v;
                }
            }
            _ => {}
        }
    }
}

// ============================================================
// NetworkDeviceAccessor
// ============================================================

pub struct NetworkDeviceAccessor;

impl SpoiAccessor for NetworkDeviceAccessor {
    fn field_count(&self) -> usize {
        3
    }

    fn get_field<'a>(&self, obj: &'a dyn Any, idx: usize) -> Option<&'a dyn Any> {
        let o = obj.downcast_ref::<NetworkDevice>()?;
        match idx {
            0 => Some(&o.ipAddress),
            1 => Some(&o.macAddress),
            2 => Some(&o.port),
            _ => None,
        }
    }

    fn set_field(&self, obj: &mut dyn Any, idx: usize, val: Box<dyn Any>) {
        let o = match obj.downcast_mut::<NetworkDevice>() {
            Some(o) => o,
            None => return,
        };
        match idx {
            0 => {
                if let Ok(v) = val.downcast::<String>() {
                    o.ipAddress = *v;
                }
            }
            1 => {
                if let Ok(v) = val.downcast::<String>() {
                    o.macAddress = *v;
                }
            }
            2 => {
                if let Ok(v) = val.downcast::<u16>() {
                    o.port = *v;
                }
            }
            _ => {}
        }
    }
}

// ============================================================
// TemplateContainerAccessor
// ============================================================

pub struct TemplateContainerAccessor;

impl SpoiAccessor for TemplateContainerAccessor {
    fn field_count(&self) -> usize {
        10
    }

    fn get_field<'a>(&self, obj: &'a dyn Any, idx: usize) -> Option<&'a dyn Any> {
        let o = obj.downcast_ref::<TemplateContainer>()?;
        match idx {
            0 => Some(&o.s),
            1 => Some(&o.u8s),
            2 => Some(&o.vec),
            3 => Some(&o.deq),
            4 => Some(&o.lst),
            5 => Some(&o.shortForwardList),
            6 => Some(&o.uintSet),
            7 => Some(&o.stringHashSet),
            8 => Some(&o.intStringMap),
            9 => Some(&o.stringFloatHashMap),
            _ => None,
        }
    }

    fn set_field(&self, obj: &mut dyn Any, idx: usize, val: Box<dyn Any>) {
        let o = match obj.downcast_mut::<TemplateContainer>() {
            Some(o) => o,
            None => return,
        };
        match idx {
            0 => {
                if let Ok(v) = val.downcast::<String>() {
                    o.s = *v;
                }
            }
            1 => {
                if let Ok(v) = val.downcast::<String>() {
                    o.u8s = *v;
                }
            }
            2 => {
                if let Ok(v) = val.downcast::<Vec<i32>>() {
                    o.vec = *v;
                }
            }
            3 => {
                if let Ok(v) = val.downcast::<Vec<f64>>() {
                    o.deq = *v;
                }
            }
            4 => {
                if let Ok(v) = val.downcast::<Vec<String>>() {
                    o.lst = *v;
                }
            }
            5 => {
                if let Ok(v) = val.downcast::<Vec<u16>>() {
                    o.shortForwardList = *v;
                }
            }
            6 => {
                if let Ok(v) = val.downcast::<Vec<u32>>() {
                    o.uintSet = *v;
                }
            }
            7 => {
                if let Ok(v) = val.downcast::<Vec<String>>() {
                    o.stringHashSet = *v;
                }
            }
            8 => {
                if let Ok(v) = val.downcast::<HashMap<i32, String>>() {
                    o.intStringMap = *v;
                }
            }
            9 => {
                if let Ok(v) = val.downcast::<HashMap<String, f32>>() {
                    o.stringFloatHashMap = *v;
                }
            }
            _ => {}
        }
    }
}

// ============================================================
// PointerContainerAccessor
// ============================================================

pub struct PointerContainerAccessor;

impl SpoiAccessor for PointerContainerAccessor {
    fn field_count(&self) -> usize {
        3
    }

    fn get_field<'a>(&self, obj: &'a dyn Any, idx: usize) -> Option<&'a dyn Any> {
        let o = obj.downcast_ref::<PointerContainer>()?;
        match idx {
            0 => Some(&o.raw_ptr),
            1 => Some(&o.shared_ptr_int),
            2 => Some(&o.unique_ptr_int),
            _ => None,
        }
    }

    fn set_field(&self, obj: &mut dyn Any, idx: usize, val: Box<dyn Any>) {
        let o = match obj.downcast_mut::<PointerContainer>() {
            Some(o) => o,
            None => return,
        };
        match idx {
            0 => {
                if let Ok(v) = val.downcast::<Box<dyn Any>>() {
                    o.raw_ptr = *v;
                }
            }
            1 => {
                if let Ok(v) = val.downcast::<Box<dyn Any>>() {
                    o.shared_ptr_int = *v;
                }
            }
            2 => {
                if let Ok(v) = val.downcast::<Box<dyn Any>>() {
                    o.unique_ptr_int = *v;
                }
            }
            _ => {}
        }
    }
}

// ============================================================
// ComplexTemplateNestingAccessor
// ============================================================

pub struct ComplexTemplateNestingAccessor;

impl SpoiAccessor for ComplexTemplateNestingAccessor {
    fn field_count(&self) -> usize {
        4
    }

    fn get_field<'a>(&self, obj: &'a dyn Any, idx: usize) -> Option<&'a dyn Any> {
        let o = obj.downcast_ref::<ComplexTemplateNesting>()?;
        match idx {
            0 => Some(&o.nestedVectors),
            1 => Some(&o.arrayVectors),
            2 => Some(&o.mapVectors),
            3 => Some(&o.setVecs),
            _ => None,
        }
    }

    fn set_field(&self, obj: &mut dyn Any, idx: usize, val: Box<dyn Any>) {
        let o = match obj.downcast_mut::<ComplexTemplateNesting>() {
            Some(o) => o,
            None => return,
        };
        match idx {
            0 => {
                if let Ok(v) = val.downcast::<Vec<Box<dyn Any>>>() {
                    o.nestedVectors = *v;
                }
            }
            1 => {
                if let Ok(v) = val.downcast::<Vec<Box<dyn Any>>>() {
                    o.arrayVectors = *v;
                }
            }
            2 => {
                if let Ok(v) = val.downcast::<HashMap<String, Box<dyn Any>>>() {
                    o.mapVectors = *v;
                }
            }
            3 => {
                if let Ok(v) = val.downcast::<Vec<Box<dyn Any>>>() {
                    o.setVecs = *v;
                }
            }
            _ => {}
        }
    }
}

// ============================================================
// TemplateAndPointerAccessor
// ============================================================

pub struct TemplateAndPointerAccessor;

impl SpoiAccessor for TemplateAndPointerAccessor {
    fn field_count(&self) -> usize {
        2
    }

    fn get_field<'a>(&self, obj: &'a dyn Any, idx: usize) -> Option<&'a dyn Any> {
        let o = obj.downcast_ref::<TemplateAndPointer>()?;
        match idx {
            0 => Some(&o.v_raw_ptr),
            1 => Some(&o.m_str_shared_ptr),
            _ => None,
        }
    }

    fn set_field(&self, obj: &mut dyn Any, idx: usize, val: Box<dyn Any>) {
        let o = match obj.downcast_mut::<TemplateAndPointer>() {
            Some(o) => o,
            None => return,
        };
        match idx {
            0 => {
                if let Ok(v) = val.downcast::<Vec<Box<dyn Any>>>() {
                    o.v_raw_ptr = *v;
                }
            }
            1 => {
                if let Ok(v) = val.downcast::<HashMap<String, Box<dyn Any>>>() {
                    o.m_str_shared_ptr = *v;
                }
            }
            _ => {}
        }
    }
}

// ============================================================
// SpoiAccessorRegistry — 静态类型注册表
// 替代运行时 HashMap<String, Vec<String>>
// ============================================================

pub fn create_spoi_accessor_registry() -> HashMap<String, Box<dyn SpoiAccessor>> {
    let mut registry: HashMap<String, Box<dyn SpoiAccessor>> = HashMap::new();
    registry.insert("MousePosition".to_string(), Box::new(MousePositionAccessor));
    registry.insert("MQTT".to_string(), Box::new(MQTTAccessor));
    registry.insert("Test".to_string(), Box::new(TestAccessor));
    registry.insert("AllBasicTypes".to_string(), Box::new(AllBasicTypesAccessor));
    registry.insert("Child".to_string(), Box::new(ChildAccessor));
    registry.insert("PointerDemo".to_string(), Box::new(PointerDemoAccessor));
    registry.insert("ShadowTestData".to_string(), Box::new(ShadowTestDataAccessor));
    registry.insert("Device".to_string(), Box::new(DeviceAccessor));
    registry.insert("NetworkDevice".to_string(), Box::new(NetworkDeviceAccessor));
    registry.insert("TemplateContainer".to_string(), Box::new(TemplateContainerAccessor));
    registry.insert("PointerContainer".to_string(), Box::new(PointerContainerAccessor));
    registry.insert("ComplexTemplateNesting".to_string(), Box::new(ComplexTemplateNestingAccessor));
    registry.insert("TemplateAndPointer".to_string(), Box::new(TemplateAndPointerAccessor));
    registry
}

