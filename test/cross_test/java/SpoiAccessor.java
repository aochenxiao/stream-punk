// ============================================================
// SPOI Accessor — Java 类型特化访问器（自动生成）
// 由 sp-gen spoi-java-accessor 从 C++ 元数据生成
// 替代反射机制，直接通过字段索引访问/设置值
// ============================================================

import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import java.util.*;

// ============================================================
// 基本类型 ID（与 C++ E_type 枚举值一致）
// ============================================================

class TypeId {
    public static final long U8     = 26L;
    public static final long U16    = 27L;
    public static final long U32    = 28L;
    public static final long U64    = 29L;
    public static final long I8     = 30L;
    public static final long I16    = 31L;
    public static final long I32    = 32L;
    public static final long I64    = 33L;
    public static final long F32    = 34L;
    public static final long F64    = 35L;
    public static final long STRING = 9L;
    public static final long BOOL   = 40L;
}

// ============================================================
// SpoiAccessor — 类型特化访问器接口
// ============================================================

interface SpoiAccessor {
    int fieldCount();
    Object getField(Object obj, int idx);
    void setField(Object obj, int idx, Object val);
}

// ============================================================
// DeserializeValue — 通用值反序列化（基于 type_id 前缀）
// 格式: [type_id(u32 LE) + value_bytes]
// ============================================================

class SpoiDeserializer {
    static Object deserializeValue(byte[] data) {
        if (data == null || data.length < 4) return null;
        long typeId = Integer.toUnsignedLong(
            ByteBuffer.wrap(data, 0, 4).order(ByteOrder.LITTLE_ENDIAN).getInt());
        byte[] valueBytes = Arrays.copyOfRange(data, 4, data.length);
        if (typeId == TypeId.U8)   return valueBytes.length > 0 ? (valueBytes[0] & 0xFF) : 0;
        if (typeId == TypeId.U16)  return valueBytes.length >= 2 ? (int)(ByteBuffer.wrap(valueBytes).order(ByteOrder.LITTLE_ENDIAN).getShort() & 0xFFFF) : 0;
        if (typeId == TypeId.U32)  return valueBytes.length >= 4 ? Integer.toUnsignedLong(ByteBuffer.wrap(valueBytes).order(ByteOrder.LITTLE_ENDIAN).getInt()) : 0L;
        if (typeId == TypeId.U64)  return valueBytes.length >= 8 ? ByteBuffer.wrap(valueBytes).order(ByteOrder.LITTLE_ENDIAN).getLong() : 0L;
        if (typeId == TypeId.I8)   return valueBytes.length > 0 ? valueBytes[0] : (byte)0;
        if (typeId == TypeId.I16)  return valueBytes.length >= 2 ? ByteBuffer.wrap(valueBytes).order(ByteOrder.LITTLE_ENDIAN).getShort() : (short)0;
        if (typeId == TypeId.I32)  return valueBytes.length >= 4 ? ByteBuffer.wrap(valueBytes).order(ByteOrder.LITTLE_ENDIAN).getInt() : 0;
        if (typeId == TypeId.I64)  return valueBytes.length >= 8 ? ByteBuffer.wrap(valueBytes).order(ByteOrder.LITTLE_ENDIAN).getLong() : 0L;
        if (typeId == TypeId.F32)  return valueBytes.length >= 4 ? ByteBuffer.wrap(valueBytes).order(ByteOrder.LITTLE_ENDIAN).getFloat() : 0.0f;
        if (typeId == TypeId.F64)  return valueBytes.length >= 8 ? ByteBuffer.wrap(valueBytes).order(ByteOrder.LITTLE_ENDIAN).getDouble() : 0.0;
        if (typeId == TypeId.STRING) return new String(valueBytes, StandardCharsets.UTF_8);
        if (typeId == TypeId.BOOL) return valueBytes.length > 0 ? (valueBytes[0] != 0) : false;
        return valueBytes;
    }
}

// ============================================================
// MousePositionAccessor
// ============================================================

class MousePositionAccessor implements SpoiAccessor {

    public int fieldCount() { return 2; }

    public Object getField(Object obj, int idx) {
        MousePosition o = (MousePosition) obj;
        switch (idx) {
            case 0: return Integer.valueOf(o.x);
            case 1: return Integer.valueOf(o.y);
            default: throw new IllegalArgumentException("invalid field index for MousePosition: " + idx);
        }
    }

    public void setField(Object obj, int idx, Object val) {
        MousePosition o = (MousePosition) obj;
        switch (idx) {
            case 0: o.x = val instanceof Number ? ((Number)val).intValue() : 0; break;
            case 1: o.y = val instanceof Number ? ((Number)val).intValue() : 0; break;
            default: throw new IllegalArgumentException("invalid field index for MousePosition: " + idx);
        }
    }
}

// ============================================================
// MQTTAccessor
// ============================================================

class MQTTAccessor implements SpoiAccessor {

    public int fieldCount() { return 3; }

    public Object getField(Object obj, int idx) {
        MQTT o = (MQTT) obj;
        switch (idx) {
            case 0: return o.host;
            case 1: return o.user;
            case 2: return o.pwd;
            default: throw new IllegalArgumentException("invalid field index for MQTT: " + idx);
        }
    }

    public void setField(Object obj, int idx, Object val) {
        MQTT o = (MQTT) obj;
        switch (idx) {
            case 0: o.host = val != null ? val.toString() : ""; break;
            case 1: o.user = val != null ? val.toString() : ""; break;
            case 2: o.pwd = val != null ? val.toString() : ""; break;
            default: throw new IllegalArgumentException("invalid field index for MQTT: " + idx);
        }
    }
}

// ============================================================
// TestAccessor
// ============================================================

class TestAccessor implements SpoiAccessor {

    public int fieldCount() { return 7; }

    public Object getField(Object obj, int idx) {
        Test o = (Test) obj;
        switch (idx) {
            case 0: return o.name;
            case 1: return o.pwd;
            case 2: return o.gateWay;
            case 3: return o.mask;
            case 4: return o.ip;
            case 5: return o.dns1;
            case 6: return o.dns2;
            default: throw new IllegalArgumentException("invalid field index for Test: " + idx);
        }
    }

    public void setField(Object obj, int idx, Object val) {
        Test o = (Test) obj;
        switch (idx) {
            case 0: o.name = val != null ? val.toString() : ""; break;
            case 1: o.pwd = val != null ? val.toString() : ""; break;
            case 2: o.gateWay = val != null ? val.toString() : ""; break;
            case 3: o.mask = val != null ? val.toString() : ""; break;
            case 4: o.ip = val != null ? val.toString() : ""; break;
            case 5: o.dns1 = val != null ? val.toString() : ""; break;
            case 6: o.dns2 = val != null ? val.toString() : ""; break;
            default: throw new IllegalArgumentException("invalid field index for Test: " + idx);
        }
    }
}

// ============================================================
// AllBasicTypesAccessor
// ============================================================

class AllBasicTypesAccessor implements SpoiAccessor {

    public int fieldCount() { return 15; }

    public Object getField(Object obj, int idx) {
        AllBasicTypes o = (AllBasicTypes) obj;
        switch (idx) {
            case 0: return Boolean.valueOf(o.b);
            case 1: return Byte.valueOf(o.i8_v);
            case 2: return Integer.valueOf(o.u8_v);
            case 3: return Short.valueOf(o.i16_v);
            case 4: return Integer.valueOf(o.u16_v);
            case 5: return Integer.valueOf(o.i32_v);
            case 6: return Long.valueOf(o.u32_v);
            case 7: return Long.valueOf(o.i64_v);
            case 8: return Long.valueOf(o.u64_v);
            case 9: return Float.valueOf(o.f);
            case 10: return Double.valueOf(o.d);
            case 11: return o.c;
            case 12: return o.c8;
            case 13: return o.c16;
            case 14: return o.c32;
            default: throw new IllegalArgumentException("invalid field index for AllBasicTypes: " + idx);
        }
    }

    public void setField(Object obj, int idx, Object val) {
        AllBasicTypes o = (AllBasicTypes) obj;
        switch (idx) {
            case 0: o.b = val instanceof Boolean ? ((Boolean)val).booleanValue() : false; break;
            case 1: o.i8_v = val instanceof Number ? ((Number)val).byteValue() : 0; break;
            case 2: o.u8_v = (int)(val instanceof Number ? ((Number)val).intValue() & 0xFF : 0); break;
            case 3: o.i16_v = val instanceof Number ? ((Number)val).shortValue() : 0; break;
            case 4: o.u16_v = (int)(val instanceof Number ? ((Number)val).intValue() & 0xFFFF : 0); break;
            case 5: o.i32_v = val instanceof Number ? ((Number)val).intValue() : 0; break;
            case 6: o.u32_v = val instanceof Number ? ((Number)val).longValue() & 0xFFFFFFFFL : 0L; break;
            case 7: o.i64_v = val instanceof Number ? ((Number)val).longValue() : 0L; break;
            case 8: o.u64_v = val instanceof Number ? ((Number)val).longValue() : 0L; break;
            case 9: o.f = val instanceof Number ? ((Number)val).floatValue() : 0.0f; break;
            case 10: o.d = val instanceof Number ? ((Number)val).doubleValue() : 0.0; break;
            case 11: o.c = val; break;
            case 12: o.c8 = val; break;
            case 13: o.c16 = val; break;
            case 14: o.c32 = val; break;
            default: throw new IllegalArgumentException("invalid field index for AllBasicTypes: " + idx);
        }
    }
}

// ============================================================
// ChildAccessor
// ============================================================

class ChildAccessor implements SpoiAccessor {

    public int fieldCount() { return 1; }

    public Object getField(Object obj, int idx) {
        Child o = (Child) obj;
        switch (idx) {
            case 0: return Integer.valueOf(o.child_field);
            default: throw new IllegalArgumentException("invalid field index for Child: " + idx);
        }
    }

    public void setField(Object obj, int idx, Object val) {
        Child o = (Child) obj;
        switch (idx) {
            case 0: o.child_field = val instanceof Number ? ((Number)val).intValue() : 0; break;
            default: throw new IllegalArgumentException("invalid field index for Child: " + idx);
        }
    }
}

// ============================================================
// PointerDemoAccessor
// ============================================================

class PointerDemoAccessor implements SpoiAccessor {

    public int fieldCount() { return 4; }

    public Object getField(Object obj, int idx) {
        PointerDemo o = (PointerDemo) obj;
        switch (idx) {
            case 0: return o.rawPtr;
            case 1: return o.sharedPtr;
            case 2: return o.uniquePtr;
            case 3: return o.weakSelf;
            default: throw new IllegalArgumentException("invalid field index for PointerDemo: " + idx);
        }
    }

    public void setField(Object obj, int idx, Object val) {
        PointerDemo o = (PointerDemo) obj;
        switch (idx) {
            case 0: o.rawPtr = val; break;
            case 1: o.sharedPtr = val; break;
            case 2: o.uniquePtr = val; break;
            case 3: o.weakSelf = val; break;
            default: throw new IllegalArgumentException("invalid field index for PointerDemo: " + idx);
        }
    }
}

// ============================================================
// ShadowTestDataAccessor
// ============================================================

class ShadowTestDataAccessor implements SpoiAccessor {

    public int fieldCount() { return 4; }

    public Object getField(Object obj, int idx) {
        ShadowTestData o = (ShadowTestData) obj;
        switch (idx) {
            case 0: return o.numbers;
            case 1: return o.items;
            case 2: return o.optVal;
            case 3: return o.pos;
            default: throw new IllegalArgumentException("invalid field index for ShadowTestData: " + idx);
        }
    }

    public void setField(Object obj, int idx, Object val) {
        ShadowTestData o = (ShadowTestData) obj;
        switch (idx) {
            case 0: o.numbers = val; break;
            case 1: o.items = val; break;
            case 2: o.optVal = val; break;
            case 3: o.pos = val; break;
            default: throw new IllegalArgumentException("invalid field index for ShadowTestData: " + idx);
        }
    }
}

// ============================================================
// DeviceAccessor
// ============================================================

class DeviceAccessor implements SpoiAccessor {

    public int fieldCount() { return 3; }

    public Object getField(Object obj, int idx) {
        Device o = (Device) obj;
        switch (idx) {
            case 0: return o.deviceId;
            case 1: return o.manufacturer;
            case 2: return o.lastSeen;
            default: throw new IllegalArgumentException("invalid field index for Device: " + idx);
        }
    }

    public void setField(Object obj, int idx, Object val) {
        Device o = (Device) obj;
        switch (idx) {
            case 0: o.deviceId = val != null ? val.toString() : ""; break;
            case 1: o.manufacturer = val != null ? val.toString() : ""; break;
            case 2: o.lastSeen = val; break;
            default: throw new IllegalArgumentException("invalid field index for Device: " + idx);
        }
    }
}

// ============================================================
// NetworkDeviceAccessor
// ============================================================

class NetworkDeviceAccessor implements SpoiAccessor {

    public int fieldCount() { return 3; }

    public Object getField(Object obj, int idx) {
        NetworkDevice o = (NetworkDevice) obj;
        switch (idx) {
            case 0: return o.ipAddress;
            case 1: return o.macAddress;
            case 2: return Integer.valueOf(o.port);
            default: throw new IllegalArgumentException("invalid field index for NetworkDevice: " + idx);
        }
    }

    public void setField(Object obj, int idx, Object val) {
        NetworkDevice o = (NetworkDevice) obj;
        switch (idx) {
            case 0: o.ipAddress = val != null ? val.toString() : ""; break;
            case 1: o.macAddress = val != null ? val.toString() : ""; break;
            case 2: o.port = (int)(val instanceof Number ? ((Number)val).intValue() & 0xFFFF : 0); break;
            default: throw new IllegalArgumentException("invalid field index for NetworkDevice: " + idx);
        }
    }
}

// ============================================================
// TemplateContainerAccessor
// ============================================================

class TemplateContainerAccessor implements SpoiAccessor {

    public int fieldCount() { return 10; }

    public Object getField(Object obj, int idx) {
        TemplateContainer o = (TemplateContainer) obj;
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
            default: throw new IllegalArgumentException("invalid field index for TemplateContainer: " + idx);
        }
    }

    public void setField(Object obj, int idx, Object val) {
        TemplateContainer o = (TemplateContainer) obj;
        switch (idx) {
            case 0: o.s = val != null ? val.toString() : ""; break;
            case 1: o.u8s = val != null ? val.toString() : ""; break;
            case 2: o.vec = val; break;
            case 3: o.deq = val; break;
            case 4: o.lst = val; break;
            case 5: o.shortForwardList = val; break;
            case 6: o.uintSet = val; break;
            case 7: o.stringHashSet = val; break;
            case 8: o.intStringMap = val; break;
            case 9: o.stringFloatHashMap = val; break;
            default: throw new IllegalArgumentException("invalid field index for TemplateContainer: " + idx);
        }
    }
}

// ============================================================
// PointerContainerAccessor
// ============================================================

class PointerContainerAccessor implements SpoiAccessor {

    public int fieldCount() { return 3; }

    public Object getField(Object obj, int idx) {
        PointerContainer o = (PointerContainer) obj;
        switch (idx) {
            case 0: return o.raw_ptr;
            case 1: return o.shared_ptr_int;
            case 2: return o.unique_ptr_int;
            default: throw new IllegalArgumentException("invalid field index for PointerContainer: " + idx);
        }
    }

    public void setField(Object obj, int idx, Object val) {
        PointerContainer o = (PointerContainer) obj;
        switch (idx) {
            case 0: o.raw_ptr = val; break;
            case 1: o.shared_ptr_int = val; break;
            case 2: o.unique_ptr_int = val; break;
            default: throw new IllegalArgumentException("invalid field index for PointerContainer: " + idx);
        }
    }
}

// ============================================================
// ComplexTemplateNestingAccessor
// ============================================================

class ComplexTemplateNestingAccessor implements SpoiAccessor {

    public int fieldCount() { return 4; }

    public Object getField(Object obj, int idx) {
        ComplexTemplateNesting o = (ComplexTemplateNesting) obj;
        switch (idx) {
            case 0: return o.nestedVectors;
            case 1: return o.arrayVectors;
            case 2: return o.mapVectors;
            case 3: return o.setVecs;
            default: throw new IllegalArgumentException("invalid field index for ComplexTemplateNesting: " + idx);
        }
    }

    public void setField(Object obj, int idx, Object val) {
        ComplexTemplateNesting o = (ComplexTemplateNesting) obj;
        switch (idx) {
            case 0: o.nestedVectors = val; break;
            case 1: o.arrayVectors = val; break;
            case 2: o.mapVectors = val; break;
            case 3: o.setVecs = val; break;
            default: throw new IllegalArgumentException("invalid field index for ComplexTemplateNesting: " + idx);
        }
    }
}

// ============================================================
// TemplateAndPointerAccessor
// ============================================================

class TemplateAndPointerAccessor implements SpoiAccessor {

    public int fieldCount() { return 2; }

    public Object getField(Object obj, int idx) {
        TemplateAndPointer o = (TemplateAndPointer) obj;
        switch (idx) {
            case 0: return o.v_raw_ptr;
            case 1: return o.m_str_shared_ptr;
            default: throw new IllegalArgumentException("invalid field index for TemplateAndPointer: " + idx);
        }
    }

    public void setField(Object obj, int idx, Object val) {
        TemplateAndPointer o = (TemplateAndPointer) obj;
        switch (idx) {
            case 0: o.v_raw_ptr = val; break;
            case 1: o.m_str_shared_ptr = val; break;
            default: throw new IllegalArgumentException("invalid field index for TemplateAndPointer: " + idx);
        }
    }
}

// ============================================================
// SpoiAccessorRegistry — 静态类型注册表
// 替代运行时 Map<String, List<String>>（反射版本）
// ============================================================

class SpoiAccessorRegistry {
    static final Map<String, SpoiAccessor> registry = new HashMap<>();
    static {
        registry.put("MousePosition", new MousePositionAccessor());
        registry.put("MQTT", new MQTTAccessor());
        registry.put("Test", new TestAccessor());
        registry.put("AllBasicTypes", new AllBasicTypesAccessor());
        registry.put("Child", new ChildAccessor());
        registry.put("PointerDemo", new PointerDemoAccessor());
        registry.put("ShadowTestData", new ShadowTestDataAccessor());
        registry.put("Device", new DeviceAccessor());
        registry.put("NetworkDevice", new NetworkDeviceAccessor());
        registry.put("TemplateContainer", new TemplateContainerAccessor());
        registry.put("PointerContainer", new PointerContainerAccessor());
        registry.put("ComplexTemplateNesting", new ComplexTemplateNestingAccessor());
        registry.put("TemplateAndPointer", new TemplateAndPointerAccessor());
    }
    static SpoiAccessor get(String typeName) { return registry.get(typeName); }
}
