# ============================================================
# SPOI Accessor — Python 类型特化访问器（自动生成）
# 由 sp-gen spoi-python-accessor 从 C++ 元数据生成
# 替代反射机制（getattr/setattr），直接通过字段索引访问/设置值
# ============================================================

import struct
from typing import Any, Dict

# ============================================================
# 基本类型 ID（与 C++ E_type 枚举值一致）
# ============================================================

class TypeId:
    U8: int     = 26
    U16: int    = 27
    U32: int    = 28
    U64: int    = 29
    I8: int     = 30
    I16: int    = 31
    I32: int    = 32
    I64: int    = 33
    F32: int    = 34
    F64: int    = 35
    STRING: int = 9
    BOOL: int   = 40
    CUSTOM: int = 0

# ============================================================
# SpoiAccessor — 类型特化访问器基类
# ============================================================

class SpoiAccessor:
    """类型特化访问器基类，子类通过 if/elif 跳转表实现 O(1) 字段访问"""

    def field_count(self) -> int:
        """返回字段数量"""
        raise NotImplementedError

    def get_field(self, obj: Any, idx: int) -> Any:
        """通过索引读取字段值"""
        raise NotImplementedError

    def set_field(self, obj: Any, idx: int, val: Any) -> None:
        """通过索引设置字段值"""
        raise NotImplementedError

# ============================================================
# DeserializeValue — 通用值反序列化（基于 type_id 前缀）
# 格式: [type_id(u32 LE) + value_bytes]
# ============================================================

def deserialize_value(data: bytes) -> Any:
    """从 type_id 前缀格式的二进制数据反序列化值"""
    if len(data) < 4:
        return None
    type_id = struct.unpack('<I', data[:4])[0]
    value_bytes = data[4:]
    if type_id == TypeId.U8:
        if len(value_bytes) >= 1:
            return value_bytes[0]
        return 0
    if type_id == TypeId.U16:
        if len(value_bytes) >= 2:
            return struct.unpack('<H', value_bytes)[0]
        return 0
    if type_id == TypeId.U32:
        if len(value_bytes) >= 4:
            return struct.unpack('<I', value_bytes)[0]
        return 0
    if type_id == TypeId.U64:
        if len(value_bytes) >= 8:
            return struct.unpack('<Q', value_bytes)[0]
        return 0
    if type_id == TypeId.I8:
        if len(value_bytes) >= 1:
            return struct.unpack('<b', value_bytes)[0]
        return 0
    if type_id == TypeId.I16:
        if len(value_bytes) >= 2:
            return struct.unpack('<h', value_bytes)[0]
        return 0
    if type_id == TypeId.I32:
        if len(value_bytes) >= 4:
            return struct.unpack('<i', value_bytes)[0]
        return 0
    if type_id == TypeId.I64:
        if len(value_bytes) >= 8:
            return struct.unpack('<q', value_bytes)[0]
        return 0
    if type_id == TypeId.F32:
        if len(value_bytes) >= 4:
            return struct.unpack('<f', value_bytes)[0]
        return 0.0
    if type_id == TypeId.F64:
        if len(value_bytes) >= 8:
            return struct.unpack('<d', value_bytes)[0]
        return 0.0
    if type_id == TypeId.STRING:
        return value_bytes.decode('utf-8', errors='replace')
    if type_id == TypeId.BOOL:
        if len(value_bytes) >= 1:
            return value_bytes[0] != 0
        return False
    return value_bytes

# ============================================================
# MousePositionAccessor
# ============================================================

class MousePositionAccessor(SpoiAccessor):
    """MousePosition 类型特化访问器"""

    def field_count(self) -> int:
        return 2

    def get_field(self, obj: Any, idx: int) -> Any:
        if idx == 0:
            return obj.x
        elif idx == 1:
            return obj.y
        else:
            raise ValueError(f"invalid field index for MousePosition: {idx}")

    def set_field(self, obj: Any, idx: int, val: Any) -> None:
        if idx == 0:
            obj.x = val
        elif idx == 1:
            obj.y = val
        else:
            raise ValueError(f"invalid field index for MousePosition: {idx}")

# ============================================================
# MQTTAccessor
# ============================================================

class MQTTAccessor(SpoiAccessor):
    """MQTT 类型特化访问器"""

    def field_count(self) -> int:
        return 3

    def get_field(self, obj: Any, idx: int) -> Any:
        if idx == 0:
            return obj.host
        elif idx == 1:
            return obj.user
        elif idx == 2:
            return obj.pwd
        else:
            raise ValueError(f"invalid field index for MQTT: {idx}")

    def set_field(self, obj: Any, idx: int, val: Any) -> None:
        if idx == 0:
            obj.host = val
        elif idx == 1:
            obj.user = val
        elif idx == 2:
            obj.pwd = val
        else:
            raise ValueError(f"invalid field index for MQTT: {idx}")

# ============================================================
# TestAccessor
# ============================================================

class TestAccessor(SpoiAccessor):
    """Test 类型特化访问器"""

    def field_count(self) -> int:
        return 7

    def get_field(self, obj: Any, idx: int) -> Any:
        if idx == 0:
            return obj.name
        elif idx == 1:
            return obj.pwd
        elif idx == 2:
            return obj.gateWay
        elif idx == 3:
            return obj.mask
        elif idx == 4:
            return obj.ip
        elif idx == 5:
            return obj.dns1
        elif idx == 6:
            return obj.dns2
        else:
            raise ValueError(f"invalid field index for Test: {idx}")

    def set_field(self, obj: Any, idx: int, val: Any) -> None:
        if idx == 0:
            obj.name = val
        elif idx == 1:
            obj.pwd = val
        elif idx == 2:
            obj.gateWay = val
        elif idx == 3:
            obj.mask = val
        elif idx == 4:
            obj.ip = val
        elif idx == 5:
            obj.dns1 = val
        elif idx == 6:
            obj.dns2 = val
        else:
            raise ValueError(f"invalid field index for Test: {idx}")

# ============================================================
# AllBasicTypesAccessor
# ============================================================

class AllBasicTypesAccessor(SpoiAccessor):
    """AllBasicTypes 类型特化访问器"""

    def field_count(self) -> int:
        return 15

    def get_field(self, obj: Any, idx: int) -> Any:
        if idx == 0:
            return obj.b
        elif idx == 1:
            return obj.i8_v
        elif idx == 2:
            return obj.u8_v
        elif idx == 3:
            return obj.i16_v
        elif idx == 4:
            return obj.u16_v
        elif idx == 5:
            return obj.i32_v
        elif idx == 6:
            return obj.u32_v
        elif idx == 7:
            return obj.i64_v
        elif idx == 8:
            return obj.u64_v
        elif idx == 9:
            return obj.f
        elif idx == 10:
            return obj.d
        elif idx == 11:
            return obj.c
        elif idx == 12:
            return obj.c8
        elif idx == 13:
            return obj.c16
        elif idx == 14:
            return obj.c32
        else:
            raise ValueError(f"invalid field index for AllBasicTypes: {idx}")

    def set_field(self, obj: Any, idx: int, val: Any) -> None:
        if idx == 0:
            obj.b = val
        elif idx == 1:
            obj.i8_v = val
        elif idx == 2:
            obj.u8_v = val
        elif idx == 3:
            obj.i16_v = val
        elif idx == 4:
            obj.u16_v = val
        elif idx == 5:
            obj.i32_v = val
        elif idx == 6:
            obj.u32_v = val
        elif idx == 7:
            obj.i64_v = val
        elif idx == 8:
            obj.u64_v = val
        elif idx == 9:
            obj.f = val
        elif idx == 10:
            obj.d = val
        elif idx == 11:
            obj.c = val
        elif idx == 12:
            obj.c8 = val
        elif idx == 13:
            obj.c16 = val
        elif idx == 14:
            obj.c32 = val
        else:
            raise ValueError(f"invalid field index for AllBasicTypes: {idx}")

# ============================================================
# ChildAccessor
# ============================================================

class ChildAccessor(SpoiAccessor):
    """Child 类型特化访问器"""

    def field_count(self) -> int:
        return 1

    def get_field(self, obj: Any, idx: int) -> Any:
        if idx == 0:
            return obj.child_field
        else:
            raise ValueError(f"invalid field index for Child: {idx}")

    def set_field(self, obj: Any, idx: int, val: Any) -> None:
        if idx == 0:
            obj.child_field = val
        else:
            raise ValueError(f"invalid field index for Child: {idx}")

# ============================================================
# PointerDemoAccessor
# ============================================================

class PointerDemoAccessor(SpoiAccessor):
    """PointerDemo 类型特化访问器"""

    def field_count(self) -> int:
        return 4

    def get_field(self, obj: Any, idx: int) -> Any:
        if idx == 0:
            return obj.rawPtr
        elif idx == 1:
            return obj.sharedPtr
        elif idx == 2:
            return obj.uniquePtr
        elif idx == 3:
            return obj.weakSelf
        else:
            raise ValueError(f"invalid field index for PointerDemo: {idx}")

    def set_field(self, obj: Any, idx: int, val: Any) -> None:
        if idx == 0:
            obj.rawPtr = val
        elif idx == 1:
            obj.sharedPtr = val
        elif idx == 2:
            obj.uniquePtr = val
        elif idx == 3:
            obj.weakSelf = val
        else:
            raise ValueError(f"invalid field index for PointerDemo: {idx}")

# ============================================================
# ShadowTestDataAccessor
# ============================================================

class ShadowTestDataAccessor(SpoiAccessor):
    """ShadowTestData 类型特化访问器"""

    def field_count(self) -> int:
        return 4

    def get_field(self, obj: Any, idx: int) -> Any:
        if idx == 0:
            return obj.numbers
        elif idx == 1:
            return obj.items
        elif idx == 2:
            return obj.optVal
        elif idx == 3:
            return obj.pos
        else:
            raise ValueError(f"invalid field index for ShadowTestData: {idx}")

    def set_field(self, obj: Any, idx: int, val: Any) -> None:
        if idx == 0:
            obj.numbers = val
        elif idx == 1:
            obj.items = val
        elif idx == 2:
            obj.optVal = val
        elif idx == 3:
            obj.pos = val
        else:
            raise ValueError(f"invalid field index for ShadowTestData: {idx}")

# ============================================================
# DeviceAccessor
# ============================================================

class DeviceAccessor(SpoiAccessor):
    """Device 类型特化访问器"""

    def field_count(self) -> int:
        return 3

    def get_field(self, obj: Any, idx: int) -> Any:
        if idx == 0:
            return obj.deviceId
        elif idx == 1:
            return obj.manufacturer
        elif idx == 2:
            return obj.lastSeen
        else:
            raise ValueError(f"invalid field index for Device: {idx}")

    def set_field(self, obj: Any, idx: int, val: Any) -> None:
        if idx == 0:
            obj.deviceId = val
        elif idx == 1:
            obj.manufacturer = val
        elif idx == 2:
            obj.lastSeen = val
        else:
            raise ValueError(f"invalid field index for Device: {idx}")

# ============================================================
# NetworkDeviceAccessor
# ============================================================

class NetworkDeviceAccessor(SpoiAccessor):
    """NetworkDevice 类型特化访问器"""

    def field_count(self) -> int:
        return 3

    def get_field(self, obj: Any, idx: int) -> Any:
        if idx == 0:
            return obj.ipAddress
        elif idx == 1:
            return obj.macAddress
        elif idx == 2:
            return obj.port
        else:
            raise ValueError(f"invalid field index for NetworkDevice: {idx}")

    def set_field(self, obj: Any, idx: int, val: Any) -> None:
        if idx == 0:
            obj.ipAddress = val
        elif idx == 1:
            obj.macAddress = val
        elif idx == 2:
            obj.port = val
        else:
            raise ValueError(f"invalid field index for NetworkDevice: {idx}")

# ============================================================
# TemplateContainerAccessor
# ============================================================

class TemplateContainerAccessor(SpoiAccessor):
    """TemplateContainer 类型特化访问器"""

    def field_count(self) -> int:
        return 10

    def get_field(self, obj: Any, idx: int) -> Any:
        if idx == 0:
            return obj.s
        elif idx == 1:
            return obj.u8s
        elif idx == 2:
            return obj.vec
        elif idx == 3:
            return obj.deq
        elif idx == 4:
            return obj.lst
        elif idx == 5:
            return obj.shortForwardList
        elif idx == 6:
            return obj.uintSet
        elif idx == 7:
            return obj.stringHashSet
        elif idx == 8:
            return obj.intStringMap
        elif idx == 9:
            return obj.stringFloatHashMap
        else:
            raise ValueError(f"invalid field index for TemplateContainer: {idx}")

    def set_field(self, obj: Any, idx: int, val: Any) -> None:
        if idx == 0:
            obj.s = val
        elif idx == 1:
            obj.u8s = val
        elif idx == 2:
            obj.vec = val
        elif idx == 3:
            obj.deq = val
        elif idx == 4:
            obj.lst = val
        elif idx == 5:
            obj.shortForwardList = val
        elif idx == 6:
            obj.uintSet = val
        elif idx == 7:
            obj.stringHashSet = val
        elif idx == 8:
            obj.intStringMap = val
        elif idx == 9:
            obj.stringFloatHashMap = val
        else:
            raise ValueError(f"invalid field index for TemplateContainer: {idx}")

# ============================================================
# PointerContainerAccessor
# ============================================================

class PointerContainerAccessor(SpoiAccessor):
    """PointerContainer 类型特化访问器"""

    def field_count(self) -> int:
        return 3

    def get_field(self, obj: Any, idx: int) -> Any:
        if idx == 0:
            return obj.raw_ptr
        elif idx == 1:
            return obj.shared_ptr_int
        elif idx == 2:
            return obj.unique_ptr_int
        else:
            raise ValueError(f"invalid field index for PointerContainer: {idx}")

    def set_field(self, obj: Any, idx: int, val: Any) -> None:
        if idx == 0:
            obj.raw_ptr = val
        elif idx == 1:
            obj.shared_ptr_int = val
        elif idx == 2:
            obj.unique_ptr_int = val
        else:
            raise ValueError(f"invalid field index for PointerContainer: {idx}")

# ============================================================
# ComplexTemplateNestingAccessor
# ============================================================

class ComplexTemplateNestingAccessor(SpoiAccessor):
    """ComplexTemplateNesting 类型特化访问器"""

    def field_count(self) -> int:
        return 4

    def get_field(self, obj: Any, idx: int) -> Any:
        if idx == 0:
            return obj.nestedVectors
        elif idx == 1:
            return obj.arrayVectors
        elif idx == 2:
            return obj.mapVectors
        elif idx == 3:
            return obj.setVecs
        else:
            raise ValueError(f"invalid field index for ComplexTemplateNesting: {idx}")

    def set_field(self, obj: Any, idx: int, val: Any) -> None:
        if idx == 0:
            obj.nestedVectors = val
        elif idx == 1:
            obj.arrayVectors = val
        elif idx == 2:
            obj.mapVectors = val
        elif idx == 3:
            obj.setVecs = val
        else:
            raise ValueError(f"invalid field index for ComplexTemplateNesting: {idx}")

# ============================================================
# TemplateAndPointerAccessor
# ============================================================

class TemplateAndPointerAccessor(SpoiAccessor):
    """TemplateAndPointer 类型特化访问器"""

    def field_count(self) -> int:
        return 2

    def get_field(self, obj: Any, idx: int) -> Any:
        if idx == 0:
            return obj.v_raw_ptr
        elif idx == 1:
            return obj.m_str_shared_ptr
        else:
            raise ValueError(f"invalid field index for TemplateAndPointer: {idx}")

    def set_field(self, obj: Any, idx: int, val: Any) -> None:
        if idx == 0:
            obj.v_raw_ptr = val
        elif idx == 1:
            obj.m_str_shared_ptr = val
        else:
            raise ValueError(f"invalid field index for TemplateAndPointer: {idx}")

# ============================================================
# SpoiAccessorRegistry — 静态类型注册表
# 替代运行时 Dict[str, List[str]]（反射版本）
# ============================================================

SpoiAccessorRegistry: Dict[str, SpoiAccessor] = {
    "MousePosition": MousePositionAccessor(),
    "MQTT": MQTTAccessor(),
    "Test": TestAccessor(),
    "AllBasicTypes": AllBasicTypesAccessor(),
    "Child": ChildAccessor(),
    "PointerDemo": PointerDemoAccessor(),
    "ShadowTestData": ShadowTestDataAccessor(),
    "Device": DeviceAccessor(),
    "NetworkDevice": NetworkDeviceAccessor(),
    "TemplateContainer": TemplateContainerAccessor(),
    "PointerContainer": PointerContainerAccessor(),
    "ComplexTemplateNesting": ComplexTemplateNestingAccessor(),
    "TemplateAndPointer": TemplateAndPointerAccessor(),
}
