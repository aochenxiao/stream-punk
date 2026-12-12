"use strict";
// ============================================================
// SPOI Accessor — TypeScript 类型特化访问器（自动生成）
// 由 sp-gen spoi-ts-accessor 从 C++ 元数据生成
// 替代反射机制，直接通过字段索引访问/设置值
// ============================================================
Object.defineProperty(exports, "__esModule", { value: true });
exports.SpoiAccessorRegistry = exports.TypeId = void 0;
exports.deserializeValue = deserializeValue;
// ============================================================
// 基本类型 ID（与 C++ E_type 枚举值一致）
// ============================================================
exports.TypeId = {
    U8: 26,
    U16: 27,
    U32: 28,
    U64: 29,
    I8: 30,
    I16: 31,
    I32: 32,
    I64: 33,
    F32: 34,
    F64: 35,
    CH: 36,
    CH8: 37,
    CH16: 38,
    CH32: 39,
    STRING: 9,
    BOOL: 40,
    CUSTOM: 0,
};
// ============================================================
// deserializeValue — 通用值反序列化（基于 type_id 前缀）
// 格式: [type_id(u32 LE) + value_bytes]
// ============================================================
function deserializeValue(data) {
    if (!data || data.length < 4)
        return null;
    const view = new DataView(data.buffer, data.byteOffset, data.length);
    const typeId = view.getUint32(0, true);
    const valueBytes = data.slice(4);
    if (typeId === exports.TypeId.U8)
        return valueBytes.length < 1 ? 0 : valueBytes[0];
    if (typeId === exports.TypeId.U16)
        return valueBytes.length < 2 ? 0 : view.getUint16(4, true);
    if (typeId === exports.TypeId.U32)
        return valueBytes.length < 4 ? 0 : view.getUint32(4, true);
    if (typeId === exports.TypeId.U64)
        return valueBytes.length < 8 ? 0n : view.getBigUint64(4, true);
    if (typeId === exports.TypeId.I8)
        return valueBytes.length < 1 ? 0 : view.getInt8(4);
    if (typeId === exports.TypeId.I16)
        return valueBytes.length < 2 ? 0 : view.getInt16(4, true);
    if (typeId === exports.TypeId.I32)
        return valueBytes.length < 4 ? 0 : view.getInt32(4, true);
    if (typeId === exports.TypeId.I64)
        return valueBytes.length < 8 ? 0n : view.getBigInt64(4, true);
    if (typeId === exports.TypeId.F32)
        return valueBytes.length < 4 ? 0.0 : view.getFloat32(4, true);
    if (typeId === exports.TypeId.F64)
        return valueBytes.length < 8 ? 0.0 : view.getFloat64(4, true);
    if (typeId === exports.TypeId.STRING)
        return new TextDecoder('utf-8').decode(valueBytes);
    if (typeId === exports.TypeId.BOOL)
        return valueBytes.length < 1 ? false : valueBytes[0] !== 0;
    if (typeId === exports.TypeId.CH)
        return valueBytes.length < 1 ? 0 : valueBytes[0];
    if (typeId === exports.TypeId.CH8)
        return valueBytes.length < 1 ? 0 : valueBytes[0];
    if (typeId === exports.TypeId.CH16)
        return valueBytes.length < 2 ? 0 : view.getUint16(4, true);
    if (typeId === exports.TypeId.CH32)
        return valueBytes.length < 4 ? 0 : view.getUint32(4, true);
    return valueBytes;
}
// ============================================================
// MousePositionAccessor
// ============================================================
class MousePositionAccessor {
    fieldCount() {
        return 2;
    }
    getField(obj, idx) {
        const o = obj;
        switch (idx) {
            case 0: return o.x;
            case 1: return o.y;
            default: throw new Error(`invalid field index for MousePosition: ${idx}`);
        }
    }
    setField(obj, idx, val) {
        const o = obj;
        switch (idx) {
            case 0:
                if (typeof val !== 'number')
                    throw new Error(`type mismatch for MousePosition.x: expected number, got ${typeof val}`);
                o.x = val;
                break;
            case 1:
                if (typeof val !== 'number')
                    throw new Error(`type mismatch for MousePosition.y: expected number, got ${typeof val}`);
                o.y = val;
                break;
            default: throw new Error(`invalid field index for MousePosition: ${idx}`);
        }
    }
}
// ============================================================
// MQTTAccessor
// ============================================================
class MQTTAccessor {
    fieldCount() {
        return 3;
    }
    getField(obj, idx) {
        const o = obj;
        switch (idx) {
            case 0: return o.host;
            case 1: return o.user;
            case 2: return o.pwd;
            default: throw new Error(`invalid field index for MQTT: ${idx}`);
        }
    }
    setField(obj, idx, val) {
        const o = obj;
        switch (idx) {
            case 0:
                if (typeof val !== 'string')
                    throw new Error(`type mismatch for MQTT.host: expected string, got ${typeof val}`);
                o.host = val;
                break;
            case 1:
                if (typeof val !== 'string')
                    throw new Error(`type mismatch for MQTT.user: expected string, got ${typeof val}`);
                o.user = val;
                break;
            case 2:
                if (typeof val !== 'string')
                    throw new Error(`type mismatch for MQTT.pwd: expected string, got ${typeof val}`);
                o.pwd = val;
                break;
            default: throw new Error(`invalid field index for MQTT: ${idx}`);
        }
    }
}
// ============================================================
// TestAccessor
// ============================================================
class TestAccessor {
    fieldCount() {
        return 7;
    }
    getField(obj, idx) {
        const o = obj;
        switch (idx) {
            case 0: return o.name;
            case 1: return o.pwd;
            case 2: return o.gateWay;
            case 3: return o.mask;
            case 4: return o.ip;
            case 5: return o.dns1;
            case 6: return o.dns2;
            default: throw new Error(`invalid field index for Test: ${idx}`);
        }
    }
    setField(obj, idx, val) {
        const o = obj;
        switch (idx) {
            case 0:
                if (typeof val !== 'string')
                    throw new Error(`type mismatch for Test.name: expected string, got ${typeof val}`);
                o.name = val;
                break;
            case 1:
                if (typeof val !== 'string')
                    throw new Error(`type mismatch for Test.pwd: expected string, got ${typeof val}`);
                o.pwd = val;
                break;
            case 2:
                if (typeof val !== 'string')
                    throw new Error(`type mismatch for Test.gateWay: expected string, got ${typeof val}`);
                o.gateWay = val;
                break;
            case 3:
                if (typeof val !== 'string')
                    throw new Error(`type mismatch for Test.mask: expected string, got ${typeof val}`);
                o.mask = val;
                break;
            case 4:
                if (typeof val !== 'string')
                    throw new Error(`type mismatch for Test.ip: expected string, got ${typeof val}`);
                o.ip = val;
                break;
            case 5:
                if (typeof val !== 'string')
                    throw new Error(`type mismatch for Test.dns1: expected string, got ${typeof val}`);
                o.dns1 = val;
                break;
            case 6:
                if (typeof val !== 'string')
                    throw new Error(`type mismatch for Test.dns2: expected string, got ${typeof val}`);
                o.dns2 = val;
                break;
            default: throw new Error(`invalid field index for Test: ${idx}`);
        }
    }
}
// ============================================================
// AllBasicTypesAccessor
// ============================================================
class AllBasicTypesAccessor {
    fieldCount() {
        return 15;
    }
    getField(obj, idx) {
        const o = obj;
        switch (idx) {
            case 0: return o.b;
            case 1: return o.i8_v;
            case 2: return o.u8_v;
            case 3: return o.i16_v;
            case 4: return o.u16_v;
            case 5: return o.i32_v;
            case 6: return o.u32_v;
            case 7: return o.i64_v;
            case 8: return o.u64_v;
            case 9: return o.f;
            case 10: return o.d;
            case 11: return o.c;
            case 12: return o.c8;
            case 13: return o.c16;
            case 14: return o.c32;
            default: throw new Error(`invalid field index for AllBasicTypes: ${idx}`);
        }
    }
    setField(obj, idx, val) {
        const o = obj;
        switch (idx) {
            case 0:
                if (typeof val !== 'boolean')
                    throw new Error(`type mismatch for AllBasicTypes.b: expected boolean, got ${typeof val}`);
                o.b = val;
                break;
            case 1:
                if (typeof val !== 'number')
                    throw new Error(`type mismatch for AllBasicTypes.i8_v: expected number, got ${typeof val}`);
                o.i8_v = val;
                break;
            case 2:
                if (typeof val !== 'number')
                    throw new Error(`type mismatch for AllBasicTypes.u8_v: expected number, got ${typeof val}`);
                o.u8_v = val;
                break;
            case 3:
                if (typeof val !== 'number')
                    throw new Error(`type mismatch for AllBasicTypes.i16_v: expected number, got ${typeof val}`);
                o.i16_v = val;
                break;
            case 4:
                if (typeof val !== 'number')
                    throw new Error(`type mismatch for AllBasicTypes.u16_v: expected number, got ${typeof val}`);
                o.u16_v = val;
                break;
            case 5:
                if (typeof val !== 'number')
                    throw new Error(`type mismatch for AllBasicTypes.i32_v: expected number, got ${typeof val}`);
                o.i32_v = val;
                break;
            case 6:
                if (typeof val !== 'number')
                    throw new Error(`type mismatch for AllBasicTypes.u32_v: expected number, got ${typeof val}`);
                o.u32_v = val;
                break;
            case 7:
                if (typeof val !== 'bigint')
                    throw new Error(`type mismatch for AllBasicTypes.i64_v: expected bigint, got ${typeof val}`);
                o.i64_v = val;
                break;
            case 8:
                if (typeof val !== 'bigint')
                    throw new Error(`type mismatch for AllBasicTypes.u64_v: expected bigint, got ${typeof val}`);
                o.u64_v = val;
                break;
            case 9:
                if (typeof val !== 'number')
                    throw new Error(`type mismatch for AllBasicTypes.f: expected number, got ${typeof val}`);
                o.f = val;
                break;
            case 10:
                if (typeof val !== 'number')
                    throw new Error(`type mismatch for AllBasicTypes.d: expected number, got ${typeof val}`);
                o.d = val;
                break;
            case 11:
                if (typeof val !== 'number')
                    throw new Error(`type mismatch for AllBasicTypes.c: expected number, got ${typeof val}`);
                o.c = val;
                break;
            case 12:
                if (typeof val !== 'number')
                    throw new Error(`type mismatch for AllBasicTypes.c8: expected number, got ${typeof val}`);
                o.c8 = val;
                break;
            case 13:
                if (typeof val !== 'number')
                    throw new Error(`type mismatch for AllBasicTypes.c16: expected number, got ${typeof val}`);
                o.c16 = val;
                break;
            case 14:
                if (typeof val !== 'number')
                    throw new Error(`type mismatch for AllBasicTypes.c32: expected number, got ${typeof val}`);
                o.c32 = val;
                break;
            default: throw new Error(`invalid field index for AllBasicTypes: ${idx}`);
        }
    }
}
// ============================================================
// ChildAccessor
// ============================================================
class ChildAccessor {
    fieldCount() {
        return 1;
    }
    getField(obj, idx) {
        const o = obj;
        switch (idx) {
            case 0: return o.child_field;
            default: throw new Error(`invalid field index for Child: ${idx}`);
        }
    }
    setField(obj, idx, val) {
        const o = obj;
        switch (idx) {
            case 0:
                if (typeof val !== 'number')
                    throw new Error(`type mismatch for Child.child_field: expected number, got ${typeof val}`);
                o.child_field = val;
                break;
            default: throw new Error(`invalid field index for Child: ${idx}`);
        }
    }
}
// ============================================================
// PointerDemoAccessor
// ============================================================
class PointerDemoAccessor {
    fieldCount() {
        return 4;
    }
    getField(obj, idx) {
        const o = obj;
        switch (idx) {
            case 0: return o.rawPtr;
            case 1: return o.sharedPtr;
            case 2: return o.uniquePtr;
            case 3: return o.weakSelf;
            default: throw new Error(`invalid field index for PointerDemo: ${idx}`);
        }
    }
    setField(obj, idx, val) {
        const o = obj;
        switch (idx) {
            case 0:
                o.rawPtr = val;
                break;
            case 1:
                o.sharedPtr = val;
                break;
            case 2:
                o.uniquePtr = val;
                break;
            case 3:
                o.weakSelf = val;
                break;
            default: throw new Error(`invalid field index for PointerDemo: ${idx}`);
        }
    }
}
// ============================================================
// ShadowTestDataAccessor
// ============================================================
class ShadowTestDataAccessor {
    fieldCount() {
        return 4;
    }
    getField(obj, idx) {
        const o = obj;
        switch (idx) {
            case 0: return o.numbers;
            case 1: return o.items;
            case 2: return o.optVal;
            case 3: return o.pos;
            default: throw new Error(`invalid field index for ShadowTestData: ${idx}`);
        }
    }
    setField(obj, idx, val) {
        const o = obj;
        switch (idx) {
            case 0:
                o.numbers = val;
                break;
            case 1:
                o.items = val;
                break;
            case 2:
                o.optVal = val;
                break;
            case 3:
                o.pos = val;
                break;
            default: throw new Error(`invalid field index for ShadowTestData: ${idx}`);
        }
    }
}
// ============================================================
// DeviceAccessor
// ============================================================
class DeviceAccessor {
    fieldCount() {
        return 3;
    }
    getField(obj, idx) {
        const o = obj;
        switch (idx) {
            case 0: return o.deviceId;
            case 1: return o.manufacturer;
            case 2: return o.lastSeen;
            default: throw new Error(`invalid field index for Device: ${idx}`);
        }
    }
    setField(obj, idx, val) {
        const o = obj;
        switch (idx) {
            case 0:
                if (typeof val !== 'string')
                    throw new Error(`type mismatch for Device.deviceId: expected string, got ${typeof val}`);
                o.deviceId = val;
                break;
            case 1:
                if (typeof val !== 'string')
                    throw new Error(`type mismatch for Device.manufacturer: expected string, got ${typeof val}`);
                o.manufacturer = val;
                break;
            case 2:
                o.lastSeen = val;
                break;
            default: throw new Error(`invalid field index for Device: ${idx}`);
        }
    }
}
// ============================================================
// NetworkDeviceAccessor
// ============================================================
class NetworkDeviceAccessor {
    fieldCount() {
        return 3;
    }
    getField(obj, idx) {
        const o = obj;
        switch (idx) {
            case 0: return o.ipAddress;
            case 1: return o.macAddress;
            case 2: return o.port;
            default: throw new Error(`invalid field index for NetworkDevice: ${idx}`);
        }
    }
    setField(obj, idx, val) {
        const o = obj;
        switch (idx) {
            case 0:
                if (typeof val !== 'string')
                    throw new Error(`type mismatch for NetworkDevice.ipAddress: expected string, got ${typeof val}`);
                o.ipAddress = val;
                break;
            case 1:
                if (typeof val !== 'string')
                    throw new Error(`type mismatch for NetworkDevice.macAddress: expected string, got ${typeof val}`);
                o.macAddress = val;
                break;
            case 2:
                if (typeof val !== 'number')
                    throw new Error(`type mismatch for NetworkDevice.port: expected number, got ${typeof val}`);
                o.port = val;
                break;
            default: throw new Error(`invalid field index for NetworkDevice: ${idx}`);
        }
    }
}
// ============================================================
// TemplateContainerAccessor
// ============================================================
class TemplateContainerAccessor {
    fieldCount() {
        return 10;
    }
    getField(obj, idx) {
        const o = obj;
        switch (idx) {
            case 0: return o.s;
            case 1: return o.u8s;
            case 2: return o.vec;
            case 3: return o.deq;
            case 4: return o.lst;
            case 5: return o.shortForwardList;
            case 6: return o.uintSet;
            case 7: return o.stringHashSet;
            case 8: return o.intStringMap;
            case 9: return o.stringFloatHashMap;
            default: throw new Error(`invalid field index for TemplateContainer: ${idx}`);
        }
    }
    setField(obj, idx, val) {
        const o = obj;
        switch (idx) {
            case 0:
                if (typeof val !== 'string')
                    throw new Error(`type mismatch for TemplateContainer.s: expected string, got ${typeof val}`);
                o.s = val;
                break;
            case 1:
                if (typeof val !== 'string')
                    throw new Error(`type mismatch for TemplateContainer.u8s: expected string, got ${typeof val}`);
                o.u8s = val;
                break;
            case 2:
                o.vec = val;
                break;
            case 3:
                o.deq = val;
                break;
            case 4:
                o.lst = val;
                break;
            case 5:
                o.shortForwardList = val;
                break;
            case 6:
                o.uintSet = val;
                break;
            case 7:
                o.stringHashSet = val;
                break;
            case 8:
                o.intStringMap = val;
                break;
            case 9:
                o.stringFloatHashMap = val;
                break;
            default: throw new Error(`invalid field index for TemplateContainer: ${idx}`);
        }
    }
}
// ============================================================
// PointerContainerAccessor
// ============================================================
class PointerContainerAccessor {
    fieldCount() {
        return 3;
    }
    getField(obj, idx) {
        const o = obj;
        switch (idx) {
            case 0: return o.raw_ptr;
            case 1: return o.shared_ptr_int;
            case 2: return o.unique_ptr_int;
            default: throw new Error(`invalid field index for PointerContainer: ${idx}`);
        }
    }
    setField(obj, idx, val) {
        const o = obj;
        switch (idx) {
            case 0:
                o.raw_ptr = val;
                break;
            case 1:
                o.shared_ptr_int = val;
                break;
            case 2:
                o.unique_ptr_int = val;
                break;
            default: throw new Error(`invalid field index for PointerContainer: ${idx}`);
        }
    }
}
// ============================================================
// ComplexTemplateNestingAccessor
// ============================================================
class ComplexTemplateNestingAccessor {
    fieldCount() {
        return 4;
    }
    getField(obj, idx) {
        const o = obj;
        switch (idx) {
            case 0: return o.nestedVectors;
            case 1: return o.arrayVectors;
            case 2: return o.mapVectors;
            case 3: return o.setVecs;
            default: throw new Error(`invalid field index for ComplexTemplateNesting: ${idx}`);
        }
    }
    setField(obj, idx, val) {
        const o = obj;
        switch (idx) {
            case 0:
                o.nestedVectors = val;
                break;
            case 1:
                o.arrayVectors = val;
                break;
            case 2:
                o.mapVectors = val;
                break;
            case 3:
                o.setVecs = val;
                break;
            default: throw new Error(`invalid field index for ComplexTemplateNesting: ${idx}`);
        }
    }
}
// ============================================================
// TemplateAndPointerAccessor
// ============================================================
class TemplateAndPointerAccessor {
    fieldCount() {
        return 2;
    }
    getField(obj, idx) {
        const o = obj;
        switch (idx) {
            case 0: return o.v_raw_ptr;
            case 1: return o.m_str_shared_ptr;
            default: throw new Error(`invalid field index for TemplateAndPointer: ${idx}`);
        }
    }
    setField(obj, idx, val) {
        const o = obj;
        switch (idx) {
            case 0:
                o.v_raw_ptr = val;
                break;
            case 1:
                o.m_str_shared_ptr = val;
                break;
            default: throw new Error(`invalid field index for TemplateAndPointer: ${idx}`);
        }
    }
}
// ============================================================
// SpoiAccessorRegistry — 静态类型注册表
// 替代运行时 Record<string, string[]>（反射版本）
// ============================================================
exports.SpoiAccessorRegistry = new Map([
    ["MousePosition", new MousePositionAccessor()],
    ["MQTT", new MQTTAccessor()],
    ["Test", new TestAccessor()],
    ["AllBasicTypes", new AllBasicTypesAccessor()],
    ["Child", new ChildAccessor()],
    ["PointerDemo", new PointerDemoAccessor()],
    ["ShadowTestData", new ShadowTestDataAccessor()],
    ["Device", new DeviceAccessor()],
    ["NetworkDevice", new NetworkDeviceAccessor()],
    ["TemplateContainer", new TemplateContainerAccessor()],
    ["PointerContainer", new PointerContainerAccessor()],
    ["ComplexTemplateNesting", new ComplexTemplateNestingAccessor()],
    ["TemplateAndPointer", new TemplateAndPointerAccessor()],
]);
