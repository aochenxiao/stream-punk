/**
 * SPOI 交叉测试 — Java
 * 测试从 Data.hpp 类型定义生成的访问器代码
 * 覆盖: TypeId 常量、DeserializeValue、访问器 get/set、注册表
 * 刁钻测试: 边界值、异常处理、类型错误、空数据、短数据、容器/指针类型
 *
 * 编译: javac -encoding UTF-8 SpoiAccessor.java TestCrossSpoi.java
 * 运行: java -ea TestCrossSpoi
 */

import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import java.util.*;

// =============================== 数据类（对应 C++ Data.hpp 中的类型） ===============================

class MousePosition {
    public int x;
    public int y;
    MousePosition() { this.x = 0; this.y = 0; }
    MousePosition(int x, int y) { this.x = x; this.y = y; }
}

class MQTT {
    public String host;
    public String user;
    public String pwd;
    MQTT() { this.host = ""; this.user = ""; this.pwd = ""; }
    MQTT(String host, String user, String pwd) {
        this.host = host; this.user = user; this.pwd = pwd;
    }
}

class Test {
    public String name;
    public String pwd;
    public String gateWay;
    public String mask;
    public String ip;
    public String dns1;
    public String dns2;
    Test() {
        this.name = ""; this.pwd = ""; this.gateWay = "";
        this.mask = ""; this.ip = ""; this.dns1 = ""; this.dns2 = "";
    }
}

class AllBasicTypes {
    public boolean b;
    public byte    i8_v;
    public int     u8_v;
    public short   i16_v;
    public int     u16_v;
    public int     i32_v;
    public long    u32_v;
    public long    i64_v;
    public long    u64_v;
    public float   f;
    public double  d;
    public Object  c;
    public Object  c8;
    public Object  c16;
    public Object  c32;
    AllBasicTypes() {
        this.b = false; this.i8_v = 0; this.u8_v = 0;
        this.i16_v = 0; this.u16_v = 0; this.i32_v = 0;
        this.u32_v = 0L; this.i64_v = 0L; this.u64_v = 0L;
        this.f = 0.0f; this.d = 0.0;
        this.c = null; this.c8 = null; this.c16 = null; this.c32 = null;
    }
}

class Child {
    public int child_field;
    Child() { this.child_field = 0; }
    Child(int child_field) { this.child_field = child_field; }
}

class PointerDemo {
    public Object rawPtr;
    public Object sharedPtr;
    public Object uniquePtr;
    public Object weakSelf;
    PointerDemo() {
        this.rawPtr = null; this.sharedPtr = null;
        this.uniquePtr = null; this.weakSelf = null;
    }
}

class ShadowTestData {
    public Object numbers;   // vector<i32>
    public Object items;     // map<i32, string>
    public Object optVal;    // optional<i32>
    public Object pos;       // MousePosition
    ShadowTestData() {
        this.numbers = null; this.items = null;
        this.optVal = null; this.pos = null;
    }
}

class Device {
    public String deviceId;
    public String manufacturer;
    public Object lastSeen;  // time_point
    Device() { this.deviceId = ""; this.manufacturer = ""; this.lastSeen = null; }
    Device(String deviceId, String manufacturer, Object lastSeen) {
        this.deviceId = deviceId; this.manufacturer = manufacturer; this.lastSeen = lastSeen;
    }
}

class NetworkDevice {
    public String ipAddress;
    public String macAddress;
    public int    port;
    NetworkDevice() { this.ipAddress = ""; this.macAddress = ""; this.port = 0; }
    NetworkDevice(String ip, String mac, int port) {
        this.ipAddress = ip; this.macAddress = mac; this.port = port;
    }
}

class TemplateContainer {
    public String s;
    public String u8s;
    public Object vec;              // vector<int>
    public Object deq;              // deque<double>
    public Object lst;              // list<string>
    public Object shortForwardList; // forward_list<u16>
    public Object uintSet;          // set<unsigned>
    public Object stringHashSet;    // unordered_set<string>
    public Object intStringMap;     // map<int, string>
    public Object stringFloatHashMap; // unordered_map<string, float>
    TemplateContainer() {
        this.s = ""; this.u8s = "";
        this.vec = null; this.deq = null; this.lst = null;
        this.shortForwardList = null; this.uintSet = null;
        this.stringHashSet = null; this.intStringMap = null;
        this.stringFloatHashMap = null;
    }
}

class PointerContainer {
    public Object raw_ptr;        // int*
    public Object shared_ptr_int; // Sptr<int>
    public Object unique_ptr_int; // Uptr<int>
    PointerContainer() {
        this.raw_ptr = null; this.shared_ptr_int = null; this.unique_ptr_int = null;
    }
}

class ComplexTemplateNesting {
    public Object nestedVectors; // vector<vector<vector<u64>>>
    public Object arrayVectors;  // vector<vector<f32>>
    public Object mapVectors;    // map<string, vector<u32>>
    public Object setVecs;       // set<vector<i64>>
    ComplexTemplateNesting() {
        this.nestedVectors = null; this.arrayVectors = null;
        this.mapVectors = null; this.setVecs = null;
    }
}

class TemplateAndPointer {
    public Object v_raw_ptr;        // vector<int*>
    public Object m_str_shared_ptr; // map<string, Sptr<int>>
    TemplateAndPointer() {
        this.v_raw_ptr = null; this.m_str_shared_ptr = null;
    }
}

// =============================== 测试入口 ===============================

class TestCrossSpoi {
    static int passed = 0;
    static int failed = 0;

    static void test(String name, Runnable fn) {
        try {
            fn.run();
            passed++;
            System.out.println("  \u2713 " + name);
        } catch (Throwable e) {
            failed++;
            System.out.println("  \u2717 " + name);
            System.out.println("    " + e.getClass().getSimpleName() + ": " + e.getMessage());
        }
    }

    // ============== 断言辅助 ==============

    static void eq(Object actual, Object expected, String msg) {
        if (!Objects.equals(actual, expected)) {
            throw new AssertionError(msg != null ? msg : "expected " + expected + ", got " + actual);
        }
    }
    static void eq(Object actual, Object expected) { eq(actual, expected, null); }

    // 浮点数比较（带容差）
    static void eq(float actual, float expected, float tolerance) {
        if (Math.abs(actual - expected) > tolerance) {
            throw new AssertionError("expected " + expected + " ± " + tolerance + ", got " + actual);
        }
    }
    static void eq(double actual, double expected, double tolerance) {
        if (Math.abs(actual - expected) > tolerance) {
            throw new AssertionError("expected " + expected + " ± " + tolerance + ", got " + actual);
        }
    }

    static void assertTrue(boolean v, String msg) {
        if (!v) throw new AssertionError(msg != null ? msg : "expected true");
    }
    static void assertTrue(boolean v) { assertTrue(v, null); }

    static void assertFalse(boolean v, String msg) {
        if (v) throw new AssertionError(msg != null ? msg : "expected false");
    }
    static void assertFalse(boolean v) { assertFalse(v, null); }

    static void assertNull(Object v, String msg) {
        if (v != null) throw new AssertionError(msg != null ? msg : "expected null, got " + v);
    }
    static void assertNull(Object v) { assertNull(v, null); }

    static void assertNotNull(Object v, String msg) {
        if (v == null) throw new AssertionError(msg != null ? msg : "expected non-null");
    }
    static void assertNotNull(Object v) { assertNotNull(v, null); }

    static void assertThrows(Runnable fn, String msg) {
        try {
            fn.run();
            throw new AssertionError(msg != null ? msg : "expected exception, but none thrown");
        } catch (AssertionError e) {
            throw e;
        } catch (Throwable e) {
            // expected
        }
    }

    // ============== 值编码辅助 ==============

    /** 构造 [type_id(u32 LE) + value_bytes] 格式的字节数组 */
    static byte[] encodeTypedValue(long typeId, byte[] valueBytes) {
        ByteBuffer buf = ByteBuffer.allocate(4 + valueBytes.length);
        buf.order(ByteOrder.LITTLE_ENDIAN);
        buf.putInt((int) typeId);
        buf.put(valueBytes);
        return buf.array();
    }

    // =============================== 1. TypeId 常量测试 ===============================

    static void testTypeIdConstants() {
        System.out.println("\nTypeId 常量");

        test("U8 = 26",     () -> eq(TypeId.U8, 26L));
        test("U16 = 27",    () -> eq(TypeId.U16, 27L));
        test("U32 = 28",    () -> eq(TypeId.U32, 28L));
        test("U64 = 29",    () -> eq(TypeId.U64, 29L));
        test("I8 = 30",     () -> eq(TypeId.I8, 30L));
        test("I16 = 31",    () -> eq(TypeId.I16, 31L));
        test("I32 = 32",    () -> eq(TypeId.I32, 32L));
        test("I64 = 33",    () -> eq(TypeId.I64, 33L));
        test("F32 = 34",    () -> eq(TypeId.F32, 34L));
        test("F64 = 35",    () -> eq(TypeId.F64, 35L));
        test("STRING = 9",  () -> eq(TypeId.STRING, 9L));
        test("BOOL = 40",   () -> eq(TypeId.BOOL, 40L));
    }

    // =============================== 2. DeserializeValue 基础测试 ===============================

    static void testDeserializeBasic() {
        System.out.println("\nDeserializeValue 基础");

        test("U8 普通值", () -> {
            byte[] data = encodeTypedValue(TypeId.U8, new byte[]{(byte) 200});
            eq(SpoiDeserializer.deserializeValue(data), 200);
        });

        test("U8 最大值", () -> {
            byte[] data = encodeTypedValue(TypeId.U8, new byte[]{(byte) 0xFF});
            eq(SpoiDeserializer.deserializeValue(data), 255);
        });

        test("U16 普通值", () -> {
            byte[] val = ByteBuffer.allocate(2).order(ByteOrder.LITTLE_ENDIAN).putShort((short) 1000).array();
            byte[] data = encodeTypedValue(TypeId.U16, val);
            eq(SpoiDeserializer.deserializeValue(data), 1000);
        });

        test("U16 最大值", () -> {
            byte[] val = ByteBuffer.allocate(2).order(ByteOrder.LITTLE_ENDIAN).putShort((short) 0xFFFF).array();
            byte[] data = encodeTypedValue(TypeId.U16, val);
            eq(SpoiDeserializer.deserializeValue(data), 65535);
        });

        test("U32 普通值", () -> {
            byte[] val = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(100000).array();
            byte[] data = encodeTypedValue(TypeId.U32, val);
            eq(SpoiDeserializer.deserializeValue(data), 100000L);
        });

        test("U32 大值（溢出）", () -> {
            byte[] val = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(-1).array();
            byte[] data = encodeTypedValue(TypeId.U32, val);
            eq(SpoiDeserializer.deserializeValue(data), 4294967295L);
        });

        test("U64 普通值", () -> {
            byte[] val = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN).putLong(9999999999L).array();
            byte[] data = encodeTypedValue(TypeId.U64, val);
            eq(SpoiDeserializer.deserializeValue(data), 9999999999L);
        });

        test("U64 最大值", () -> {
            byte[] val = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN).putLong(-1L).array();
            byte[] data = encodeTypedValue(TypeId.U64, val);
            eq(SpoiDeserializer.deserializeValue(data), -1L); // Java long 无符号等同
        });

        test("I8 正数", () -> {
            byte[] data = encodeTypedValue(TypeId.I8, new byte[]{(byte) 100});
            eq(SpoiDeserializer.deserializeValue(data), (byte) 100);
        });

        test("I8 负数", () -> {
            byte[] data = encodeTypedValue(TypeId.I8, new byte[]{(byte) -50});
            eq(SpoiDeserializer.deserializeValue(data), (byte) -50);
        });

        test("I16 负数", () -> {
            byte[] val = ByteBuffer.allocate(2).order(ByteOrder.LITTLE_ENDIAN).putShort((short) -30000).array();
            byte[] data = encodeTypedValue(TypeId.I16, val);
            eq(SpoiDeserializer.deserializeValue(data), (short) -30000);
        });

        test("I32 负数", () -> {
            byte[] val = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(-1000000).array();
            byte[] data = encodeTypedValue(TypeId.I32, val);
            eq(SpoiDeserializer.deserializeValue(data), -1000000);
        });

        test("I64 负数", () -> {
            byte[] val = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN).putLong(-9999999999L).array();
            byte[] data = encodeTypedValue(TypeId.I64, val);
            eq(SpoiDeserializer.deserializeValue(data), -9999999999L);
        });

        test("F32 普通值", () -> {
            byte[] val = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putFloat(3.14f).array();
            byte[] data = encodeTypedValue(TypeId.F32, val);
            Object result = SpoiDeserializer.deserializeValue(data);
            assertTrue(result instanceof Float);
            eq((Float) result, 3.14f, 0.0001f);
        });

        test("F64 普通值", () -> {
            byte[] val = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN).putDouble(2.718281828).array();
            byte[] data = encodeTypedValue(TypeId.F64, val);
            Object result = SpoiDeserializer.deserializeValue(data);
            assertTrue(result instanceof Double);
            eq((Double) result, 2.718281828, 0.000000001);
        });

        test("String 普通", () -> {
            byte[] val = "hello world".getBytes(StandardCharsets.UTF_8);
            byte[] data = encodeTypedValue(TypeId.STRING, val);
            eq(SpoiDeserializer.deserializeValue(data), "hello world");
        });

        test("String 空", () -> {
            byte[] data = encodeTypedValue(TypeId.STRING, new byte[0]);
            eq(SpoiDeserializer.deserializeValue(data), "");
        });

        test("Bool true", () -> {
            byte[] data = encodeTypedValue(TypeId.BOOL, new byte[]{1});
            eq(SpoiDeserializer.deserializeValue(data), true);
        });

        test("Bool false", () -> {
            byte[] data = encodeTypedValue(TypeId.BOOL, new byte[]{0});
            eq(SpoiDeserializer.deserializeValue(data), false);
        });
    }

    // =============================== 3. DeserializeValue 刁钻测试 ===============================

    static void testDeserializeTricky() {
        System.out.println("\nDeserializeValue 刁钻");

        test("null 数据", () -> {
            assertNull(SpoiDeserializer.deserializeValue(null));
        });

        test("空数组", () -> {
            assertNull(SpoiDeserializer.deserializeValue(new byte[0]));
        });

        test("短数据（< 4字节）", () -> {
            assertNull(SpoiDeserializer.deserializeValue(new byte[]{1, 2, 3}));
        });

        test("未知 type_id", () -> {
            byte[] data = encodeTypedValue(9999, new byte[]{1, 2, 3});
            Object result = SpoiDeserializer.deserializeValue(data);
            assertTrue(result instanceof byte[]);
            eq(((byte[]) result).length, 3);
            eq((int) ((byte[]) result)[0], 1);
        });

        test("type_id=0", () -> {
            byte[] data = encodeTypedValue(0, new byte[]{(byte) 0xAA, (byte) 0xBB});
            Object result = SpoiDeserializer.deserializeValue(data);
            assertTrue(result instanceof byte[]);
            eq(((byte[]) result).length, 2);
        });

        test("I32 最大值", () -> {
            byte[] val = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(Integer.MAX_VALUE).array();
            byte[] data = encodeTypedValue(TypeId.I32, val);
            eq(SpoiDeserializer.deserializeValue(data), Integer.MAX_VALUE);
        });

        test("I32 最小值", () -> {
            byte[] val = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(Integer.MIN_VALUE).array();
            byte[] data = encodeTypedValue(TypeId.I32, val);
            eq(SpoiDeserializer.deserializeValue(data), Integer.MIN_VALUE);
        });

        test("I64 最大值", () -> {
            byte[] val = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN).putLong(Long.MAX_VALUE).array();
            byte[] data = encodeTypedValue(TypeId.I64, val);
            eq(SpoiDeserializer.deserializeValue(data), Long.MAX_VALUE);
        });

        test("I64 最小值", () -> {
            byte[] val = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN).putLong(Long.MIN_VALUE).array();
            byte[] data = encodeTypedValue(TypeId.I64, val);
            eq(SpoiDeserializer.deserializeValue(data), Long.MIN_VALUE);
        });

        test("F32 NaN", () -> {
            byte[] val = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putFloat(Float.NaN).array();
            byte[] data = encodeTypedValue(TypeId.F32, val);
            Object result = SpoiDeserializer.deserializeValue(data);
            assertTrue(result instanceof Float);
            assertTrue(Float.isNaN((Float) result));
        });

        test("F32 +Inf", () -> {
            byte[] val = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putFloat(Float.POSITIVE_INFINITY).array();
            byte[] data = encodeTypedValue(TypeId.F32, val);
            Object result = SpoiDeserializer.deserializeValue(data);
            assertTrue(result instanceof Float);
            assertTrue(Float.isInfinite((Float) result) && ((Float) result) > 0);
        });

        test("F32 -Inf", () -> {
            byte[] val = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putFloat(Float.NEGATIVE_INFINITY).array();
            byte[] data = encodeTypedValue(TypeId.F32, val);
            Object result = SpoiDeserializer.deserializeValue(data);
            assertTrue(result instanceof Float);
            assertTrue(Float.isInfinite((Float) result) && ((Float) result) < 0);
        });

        test("F64 NaN", () -> {
            byte[] val = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN).putDouble(Double.NaN).array();
            byte[] data = encodeTypedValue(TypeId.F64, val);
            Object result = SpoiDeserializer.deserializeValue(data);
            assertTrue(result instanceof Double);
            assertTrue(Double.isNaN((Double) result));
        });

        test("F64 +Inf", () -> {
            byte[] val = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN).putDouble(Double.POSITIVE_INFINITY).array();
            byte[] data = encodeTypedValue(TypeId.F64, val);
            Object result = SpoiDeserializer.deserializeValue(data);
            assertTrue(result instanceof Double);
            assertTrue(Double.isInfinite((Double) result) && ((Double) result) > 0);
        });

        test("F64 -Inf", () -> {
            byte[] val = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN).putDouble(Double.NEGATIVE_INFINITY).array();
            byte[] data = encodeTypedValue(TypeId.F64, val);
            Object result = SpoiDeserializer.deserializeValue(data);
            assertTrue(result instanceof Double);
            assertTrue(Double.isInfinite((Double) result) && ((Double) result) < 0);
        });

        test("F32 负零", () -> {
            byte[] val = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(0x80000000).array();
            byte[] data = encodeTypedValue(TypeId.F32, val);
            Object result = SpoiDeserializer.deserializeValue(data);
            assertTrue(result instanceof Float);
            eq(Float.floatToRawIntBits((Float) result), 0x80000000);
        });

        test("F64 负零", () -> {
            byte[] val = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN).putLong(0x8000000000000000L).array();
            byte[] data = encodeTypedValue(TypeId.F64, val);
            Object result = SpoiDeserializer.deserializeValue(data);
            assertTrue(result instanceof Double);
            eq(Double.doubleToRawLongBits((Double) result), 0x8000000000000000L);
        });

        test("String UTF-8 中文", () -> {
            byte[] val = "你好世界".getBytes(StandardCharsets.UTF_8);
            byte[] data = encodeTypedValue(TypeId.STRING, val);
            eq(SpoiDeserializer.deserializeValue(data), "你好世界");
        });

        test("String UTF-8 Emoji", () -> {
            String s = "Hello 🎉 World 🌍";
            byte[] val = s.getBytes(StandardCharsets.UTF_8);
            byte[] data = encodeTypedValue(TypeId.STRING, val);
            eq(SpoiDeserializer.deserializeValue(data), s);
        });

        test("String 含空字节", () -> {
            byte[] val = new byte[]{'a', 0, 'b'};
            byte[] data = encodeTypedValue(TypeId.STRING, val);
            String result = (String) SpoiDeserializer.deserializeValue(data);
            eq(result.length(), 3);
            eq((int) result.charAt(0), (int) 'a');
            eq((int) result.charAt(1), 0);
            eq((int) result.charAt(2), (int) 'b');
        });

        test("String 特殊字符", () -> {
            String s = "\r\n\t\\\"'<>&";
            byte[] val = s.getBytes(StandardCharsets.UTF_8);
            byte[] data = encodeTypedValue(TypeId.STRING, val);
            eq(SpoiDeserializer.deserializeValue(data), s);
        });

        test("Bool 非0非1值", () -> {
            byte[] data = encodeTypedValue(TypeId.BOOL, new byte[]{(byte) 255});
            eq(SpoiDeserializer.deserializeValue(data), true);
            data = encodeTypedValue(TypeId.BOOL, new byte[]{2});
            eq(SpoiDeserializer.deserializeValue(data), true);
        });

        test("U8 valueBytes 为空 → 零值", () -> {
            byte[] data = encodeTypedValue(TypeId.U8, new byte[]{});
            // 空 valueBytes 会导致 ArrayIndexOutOfBoundsException，这是 sp-gen 需要修复的
            // 理论上应该返回 0
            try {
                Object result = SpoiDeserializer.deserializeValue(data);
                eq(result, 0);
            } catch (ArrayIndexOutOfBoundsException e) {
                throw new AssertionError("U8 empty valueBytes should return 0, not crash: " + e.getMessage());
            }
        });

        test("U16 valueBytes 不足 → 零值", () -> {
            byte[] data = encodeTypedValue(TypeId.U16, new byte[]{0x01});
            try {
                Object result = SpoiDeserializer.deserializeValue(data);
                eq(result, 0);
            } catch (Exception e) {
                throw new AssertionError("U16 short valueBytes should return 0, not crash: " + e.getMessage());
            }
        });

        test("I32 valueBytes 不足 → 零值", () -> {
            byte[] data = encodeTypedValue(TypeId.I32, new byte[]{0x01});
            try {
                Object result = SpoiDeserializer.deserializeValue(data);
                eq(result, 0);
            } catch (Exception e) {
                throw new AssertionError("I32 short valueBytes should return 0, not crash: " + e.getMessage());
            }
        });

        test("F64 valueBytes 不足 → 零值", () -> {
            byte[] data = encodeTypedValue(TypeId.F64, new byte[]{1, 2, 3, 4});
            try {
                Object result = SpoiDeserializer.deserializeValue(data);
                eq(result, 0.0);
            } catch (Exception e) {
                throw new AssertionError("F64 short valueBytes should return 0.0, not crash: " + e.getMessage());
            }
        });

        test("Bool valueBytes 为空 → 零值", () -> {
            byte[] data = encodeTypedValue(TypeId.BOOL, new byte[]{});
            try {
                Object result = SpoiDeserializer.deserializeValue(data);
                eq(result, false);
            } catch (ArrayIndexOutOfBoundsException e) {
                throw new AssertionError("Bool empty valueBytes should return false, not crash: " + e.getMessage());
            }
        });

        test("大量 Deserialize 循环", () -> {
            for (int i = 0; i < 1000; i++) {
                byte[] val = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(i).array();
                byte[] data = encodeTypedValue(TypeId.I32, val);
                eq(SpoiDeserializer.deserializeValue(data), i);
            }
        });

        test("长字符串", () -> {
            StringBuilder sb = new StringBuilder();
            for (int i = 0; i < 10000; i++) sb.append((char) ('A' + (i % 26)));
            byte[] val = sb.toString().getBytes(StandardCharsets.UTF_8);
            byte[] data = encodeTypedValue(TypeId.STRING, val);
            String result = (String) SpoiDeserializer.deserializeValue(data);
            eq(result.length(), 10000);
        });
    }

    // =============================== 4. MousePosition 访问器测试 ===============================

    static void testMousePosition() {
        System.out.println("\nMousePosition 访问器");
        SpoiAccessor acc = new MousePositionAccessor();

        test("fieldCount = 2", () -> eq(acc.fieldCount(), 2));

        test("getField x", () -> {
            MousePosition obj = new MousePosition(10, 20);
            eq(acc.getField(obj, 0), 10);
        });

        test("getField y", () -> {
            MousePosition obj = new MousePosition(10, 20);
            eq(acc.getField(obj, 1), 20);
        });

        test("setField x", () -> {
            MousePosition obj = new MousePosition();
            acc.setField(obj, 0, 100);
            eq(obj.x, 100);
        });

        test("setField y", () -> {
            MousePosition obj = new MousePosition();
            acc.setField(obj, 1, 200);
            eq(obj.y, 200);
        });

        // 刁钻
        test("getField 越界索引", () -> {
            assertThrows(() -> acc.getField(new MousePosition(), 99),
                "expected exception for out-of-bounds getField");
        });

        test("setField 越界索引", () -> {
            assertThrows(() -> acc.setField(new MousePosition(), 99, 0),
                "expected exception for out-of-bounds setField");
        });

        test("getField 负索引", () -> {
            assertThrows(() -> acc.getField(new MousePosition(), -1),
                "expected exception for negative index");
        });

        test("setField 错误类型 → 应优雅降级", () -> {
            MousePosition obj = new MousePosition(5, 10);
            acc.setField(obj, 0, "not a number");
            eq(obj.x, 0); // 应降级为 0
        });

        test("setField null 值 → 应降级", () -> {
            MousePosition obj = new MousePosition(5, 10);
            acc.setField(obj, 0, null);
            eq(obj.x, 0);
        });

        test("getField 错误对象类型 → ClassCastException", () -> {
            assertThrows(() -> acc.getField(new MQTT("h", "u", "p"), 0),
                "expected ClassCastException for wrong object type");
        });

        test("setField 错误对象类型 → ClassCastException", () -> {
            assertThrows(() -> acc.setField(new MQTT("h", "u", "p"), 0, 999),
                "expected ClassCastException for wrong object type");
        });

        test("getField null 对象 → NullPointerException", () -> {
            assertThrows(() -> acc.getField(null, 0),
                "expected NullPointerException for null object");
        });

        test("setField null 对象 → NullPointerException", () -> {
            assertThrows(() -> acc.setField(null, 0, 999),
                "expected NullPointerException for null object");
        });

        test("重复 get/set 100次", () -> {
            MousePosition obj = new MousePosition();
            for (int i = 0; i < 100; i++) {
                acc.setField(obj, 0, i);
                acc.setField(obj, 1, i * 2);
                eq(acc.getField(obj, 0), i);
                eq(acc.getField(obj, 1), i * 2);
            }
        });

        test("同一个 accessor 操作多个对象", () -> {
            MousePosition obj1 = new MousePosition(1, 2);
            MousePosition obj2 = new MousePosition(10, 20);
            MousePosition obj3 = new MousePosition(100, 200);

            eq(acc.getField(obj1, 0), 1);
            eq(acc.getField(obj2, 0), 10);
            eq(acc.getField(obj3, 0), 100);

            acc.setField(obj1, 0, 999);
            eq(acc.getField(obj1, 0), 999);
            eq(acc.getField(obj2, 0), 10);  // 不受影响
            eq(acc.getField(obj3, 0), 100); // 不受影响
        });

        test("I32 边界值", () -> {
            MousePosition obj = new MousePosition();
            acc.setField(obj, 0, Integer.MAX_VALUE);
            acc.setField(obj, 1, Integer.MIN_VALUE);
            eq(obj.x, Integer.MAX_VALUE);
            eq(obj.y, Integer.MIN_VALUE);
            eq(acc.getField(obj, 0), Integer.MAX_VALUE);
            eq(acc.getField(obj, 1), Integer.MIN_VALUE);
        });
    }

    // =============================== 5. MQTT 访问器测试 ===============================

    static void testMQTT() {
        System.out.println("\nMQTT 访问器");
        SpoiAccessor acc = new MQTTAccessor();

        test("fieldCount = 3", () -> eq(acc.fieldCount(), 3));

        test("getField host/user/pwd", () -> {
            MQTT obj = new MQTT("localhost", "admin", "secret");
            eq(acc.getField(obj, 0), "localhost");
            eq(acc.getField(obj, 1), "admin");
            eq(acc.getField(obj, 2), "secret");
        });

        test("setField 全部字段", () -> {
            MQTT obj = new MQTT();
            acc.setField(obj, 0, "mqtt.example.com");
            acc.setField(obj, 1, "user1");
            acc.setField(obj, 2, "pass123");
            eq(obj.host, "mqtt.example.com");
            eq(obj.user, "user1");
            eq(obj.pwd, "pass123");
        });

        // 刁钻
        test("setField 空字符串", () -> {
            MQTT obj = new MQTT("test", "test", "test");
            acc.setField(obj, 0, "");
            acc.setField(obj, 1, "");
            acc.setField(obj, 2, "");
            eq(obj.host, "");
            eq(obj.user, "");
            eq(obj.pwd, "");
        });

        test("setField null → 空字符串", () -> {
            MQTT obj = new MQTT("test", "test", "test");
            acc.setField(obj, 0, null);
            eq(obj.host, "");
        });

        test("setField UTF-8 中文", () -> {
            MQTT obj = new MQTT();
            acc.setField(obj, 0, "中文主机");
            acc.setField(obj, 1, "用户🎉");
            eq(obj.host, "中文主机");
            eq(obj.user, "用户🎉");
        });

        test("setField 乱序", () -> {
            MQTT obj = new MQTT();
            acc.setField(obj, 2, "pw");
            acc.setField(obj, 0, "host");
            acc.setField(obj, 1, "usr");
            eq(obj.host, "host");
            eq(obj.user, "usr");
            eq(obj.pwd, "pw");
        });

        test("getField 越界", () -> {
            assertThrows(() -> acc.getField(new MQTT(), 3),
                "expected exception for out-of-bounds");
        });
    }

    // =============================== 6. Test 访问器测试 ===============================

    static void testTestType() {
        System.out.println("\nTest 访问器");
        SpoiAccessor acc = new TestAccessor();

        test("fieldCount = 7", () -> eq(acc.fieldCount(), 7));

        test("getField 全部字段", () -> {
            Test obj = new Test();
            obj.name = "net1"; obj.pwd = "pwd1"; obj.gateWay = "192.168.1.1";
            obj.mask = "255.255.255.0"; obj.ip = "192.168.1.100";
            obj.dns1 = "8.8.8.8"; obj.dns2 = "8.8.4.4";
            eq(acc.getField(obj, 0), "net1");
            eq(acc.getField(obj, 4), "192.168.1.100");
            eq(acc.getField(obj, 6), "8.8.4.4");
        });

        test("setField 全部字段", () -> {
            Test obj = new Test();
            acc.setField(obj, 0, "test-net");
            acc.setField(obj, 3, "255.0.0.0");
            acc.setField(obj, 6, "1.1.1.1");
            eq(obj.name, "test-net");
            eq(obj.mask, "255.0.0.0");
            eq(obj.dns2, "1.1.1.1");
        });

        // 刁钻
        test("全部字段 round-trip", () -> {
            Test obj = new Test();
            String[] fields = {"n1", "p1", "g1", "m1", "i1", "D1", "D2"};
            for (int i = 0; i < fields.length; i++) {
                acc.setField(obj, i, fields[i]);
            }
            for (int i = 0; i < fields.length; i++) {
                eq(acc.getField(obj, i), fields[i]);
            }
        });

        test("乱序设置", () -> {
            Test obj = new Test();
            acc.setField(obj, 5, "Dns1_val");
            acc.setField(obj, 0, "name_val");
            acc.setField(obj, 6, "Dns2_val");
            acc.setField(obj, 2, "gw_val");
            eq(obj.name, "name_val");
            eq(obj.gateWay, "gw_val");
            eq(obj.dns1, "Dns1_val");
            eq(obj.dns2, "Dns2_val");
        });
    }

    // =============================== 7. AllBasicTypes 访问器测试 ===============================

    static void testAllBasicTypes() {
        System.out.println("\nAllBasicTypes 访问器");
        SpoiAccessor acc = new AllBasicTypesAccessor();

        test("fieldCount = 15", () -> eq(acc.fieldCount(), 15));

        test("getField 全部基本类型", () -> {
            AllBasicTypes obj = new AllBasicTypes();
            obj.b = true; obj.i8_v = -1; obj.u8_v = 255;
            obj.i16_v = -32768; obj.u16_v = 65535;
            obj.i32_v = -2147483648; obj.u32_v = 4294967295L;
            obj.i64_v = -9223372036854775808L; obj.u64_v = -1L; // max u64
            obj.f = 1.5f; obj.d = 2.718281828;
            obj.c = (int) 65; obj.c8 = (int) 66;
            obj.c16 = (int) 0x4e2d; obj.c32 = (long) 0x1f600L;

            eq(acc.getField(obj, 0), true);
            eq(acc.getField(obj, 1), (byte) -1);
            eq(acc.getField(obj, 2), 255);
            eq(acc.getField(obj, 5), -2147483648);
            eq(acc.getField(obj, 6), 4294967295L);
            eq(acc.getField(obj, 7), -9223372036854775808L);
            eq(acc.getField(obj, 8), -1L); // u64 max
            eq(acc.getField(obj, 9), 1.5f);
            eq(acc.getField(obj, 10), 2.718281828);
        });

        test("setField 基本类型", () -> {
            AllBasicTypes obj = new AllBasicTypes();
            acc.setField(obj, 0, true);
            acc.setField(obj, 1, (byte) -128);
            acc.setField(obj, 2, 128);
            acc.setField(obj, 5, 42);
            acc.setField(obj, 9, 3.14f);
            acc.setField(obj, 10, 2.71);
            eq(obj.b, true);
            eq(obj.i8_v, (byte) -128);
            eq(obj.u8_v, 128);
            eq(obj.i32_v, 42);
            eq(obj.f, 3.14f, 0.0001f);
            eq(obj.d, 2.71, 0.000000001);
        });

        // 刁钻
        test("零值测试", () -> {
            AllBasicTypes obj = new AllBasicTypes();
            eq(acc.getField(obj, 0), false);
            eq(acc.getField(obj, 1), (byte) 0);
            eq(acc.getField(obj, 5), 0);
            eq(acc.getField(obj, 7), 0L);
            eq(acc.getField(obj, 9), 0.0f);
            eq(acc.getField(obj, 10), 0.0);
        });

        test("f32 设置 f64 值", () -> {
            AllBasicTypes obj = new AllBasicTypes();
            acc.setField(obj, 9, 3.1415926535); // double
            eq(obj.f, (float) 3.1415926535, 0.0001f);
        });

        test("f64 设置 f32 值", () -> {
            AllBasicTypes obj = new AllBasicTypes();
            acc.setField(obj, 10, 2.71828f); // float
            eq(obj.d, (double) 2.71828f, 0.000001);
        });

        test("f32 NaN", () -> {
            AllBasicTypes obj = new AllBasicTypes();
            acc.setField(obj, 9, Float.NaN);
            assertTrue(Float.isNaN(obj.f));
        });

        test("f64 Inf", () -> {
            AllBasicTypes obj = new AllBasicTypes();
            acc.setField(obj, 10, Double.POSITIVE_INFINITY);
            assertTrue(Double.isInfinite(obj.d) && obj.d > 0);
        });

        test("f32 设置错误类型", () -> {
            AllBasicTypes obj = new AllBasicTypes();
            acc.setField(obj, 9, "not a float");
            eq(obj.f, 0.0f); // 应降级为 0
        });

        test("ch 类型 setField 接受 Integer", () -> {
            AllBasicTypes obj = new AllBasicTypes();
            acc.setField(obj, 11, 65); // ch 字段
            eq(obj.c, 65);
        });

        test("ch 类型 getField", () -> {
            AllBasicTypes obj = new AllBasicTypes();
            obj.c = 65;
            eq(acc.getField(obj, 11), 65);
        });
    }

    // =============================== 8. Child 访问器测试 ===============================

    static void testChild() {
        System.out.println("\nChild 访问器");
        SpoiAccessor acc = new ChildAccessor();

        test("fieldCount = 1", () -> eq(acc.fieldCount(), 1));

        test("getField", () -> {
            Child obj = new Child(999);
            eq(acc.getField(obj, 0), 999);
        });

        test("setField", () -> {
            Child obj = new Child();
            acc.setField(obj, 0, 777);
            eq(obj.child_field, 777);
        });

        // 刁钻
        test("getField 越界", () -> {
            assertThrows(() -> acc.getField(new Child(), 1),
                "expected exception for out-of-bounds");
        });

        test("getField 负索引", () -> {
            assertThrows(() -> acc.getField(new Child(), -1),
                "expected exception for negative index");
        });
    }

    // =============================== 9. Device 访问器测试 ===============================

    static void testDevice() {
        System.out.println("\nDevice 访问器");
        SpoiAccessor acc = new DeviceAccessor();

        test("fieldCount = 3", () -> eq(acc.fieldCount(), 3));

        test("getField", () -> {
            Device obj = new Device("dev-001", "ACME Corp", null);
            eq(acc.getField(obj, 0), "dev-001");
            eq(acc.getField(obj, 1), "ACME Corp");
        });

        test("setField", () -> {
            Device obj = new Device();
            acc.setField(obj, 0, "dev-002");
            acc.setField(obj, 1, "NewCorp");
            eq(obj.deviceId, "dev-002");
            eq(obj.manufacturer, "NewCorp");
        });

        // 刁钻
        test("setField lastSeen（非基本类型）", () -> {
            Device obj = new Device();
            Object ts = "2024-01-01T00:00:00Z";
            acc.setField(obj, 2, ts);
            eq(obj.lastSeen, ts);
        });
    }

    // =============================== 10. NetworkDevice 访问器测试 ===============================

    static void testNetworkDevice() {
        System.out.println("\nNetworkDevice 访问器");
        SpoiAccessor acc = new NetworkDeviceAccessor();

        test("fieldCount = 3", () -> eq(acc.fieldCount(), 3));

        test("getField", () -> {
            NetworkDevice obj = new NetworkDevice("192.168.1.1", "AA:BB:CC:DD:EE:FF", 8080);
            eq(acc.getField(obj, 0), "192.168.1.1");
            eq(acc.getField(obj, 1), "AA:BB:CC:DD:EE:FF");
            eq(acc.getField(obj, 2), 8080);
        });

        test("setField", () -> {
            NetworkDevice obj = new NetworkDevice();
            acc.setField(obj, 0, "10.0.0.1");
            acc.setField(obj, 1, "00:11:22:33:44:55");
            acc.setField(obj, 2, 443);
            eq(obj.ipAddress, "10.0.0.1");
            eq(obj.macAddress, "00:11:22:33:44:55");
            eq(obj.port, 443);
        });

        // 刁钻
        test("u16 边界值", () -> {
            NetworkDevice obj = new NetworkDevice();
            acc.setField(obj, 2, 0);
            eq(obj.port, 0);
            acc.setField(obj, 2, 65535);
            eq(obj.port, 65535);
        });
    }

    // =============================== 11. PointerDemo 访问器测试（刁钻） ===============================

    static void testPointerDemo() {
        System.out.println("\nPointerDemo 访问器");
        SpoiAccessor acc = new PointerDemoAccessor();

        test("fieldCount = 4", () -> eq(acc.fieldCount(), 4));

        test("getField rawPtr", () -> {
            PointerDemo obj = new PointerDemo();
            obj.rawPtr = "raw_value";
            eq(acc.getField(obj, 0), "raw_value");
        });

        test("setField rawPtr", () -> {
            PointerDemo obj = new PointerDemo();
            acc.setField(obj, 0, "raw_ptr_value");
            eq(obj.rawPtr, "raw_ptr_value");
        });

        test("setField sharedPtr", () -> {
            PointerDemo obj = new PointerDemo();
            acc.setField(obj, 1, 42);
            eq(obj.sharedPtr, 42);
        });

        test("setField uniquePtr", () -> {
            PointerDemo obj = new PointerDemo();
            acc.setField(obj, 2, "unique_value");
            eq(obj.uniquePtr, "unique_value");
        });

        test("setField weakSelf", () -> {
            PointerDemo obj = new PointerDemo();
            acc.setField(obj, 3, 3.14);
            eq(obj.weakSelf, 3.14);
        });

        // 刁钻：指针字段 set/get round-trip
        test("指针字段全部 round-trip", () -> {
            PointerDemo obj = new PointerDemo();
            Object[] vals = {"raw", 100, "uniq", 2.718};
            for (int i = 0; i < 4; i++) {
                acc.setField(obj, i, vals[i]);
            }
            for (int i = 0; i < 4; i++) {
                eq(acc.getField(obj, i), vals[i]);
            }
        });
    }

    // =============================== 12. ShadowTestData 访问器测试（刁钻：容器/optional/嵌套） ===============================

    static void testShadowTestData() {
        System.out.println("\nShadowTestData 访问器");
        SpoiAccessor acc = new ShadowTestDataAccessor();

        test("fieldCount = 4", () -> eq(acc.fieldCount(), 4));

        test("getField items（map）", () -> {
            ShadowTestData obj = new ShadowTestData();
            Map<Integer, String> items = new HashMap<>();
            items.put(1, "one");
            obj.items = items;
            eq(acc.getField(obj, 1), items);
        });

        test("setField items（map）", () -> {
            ShadowTestData obj = new ShadowTestData();
            Map<Integer, String> items = new HashMap<>();
            items.put(1, "one");
            acc.setField(obj, 1, items);
            eq(obj.items, items);
        });

        test("getField pos（嵌套结构体）", () -> {
            ShadowTestData obj = new ShadowTestData();
            MousePosition pos = new MousePosition(5, 10);
            obj.pos = pos;
            eq(acc.getField(obj, 3), pos);
        });

        test("setField pos（嵌套结构体）", () -> {
            ShadowTestData obj = new ShadowTestData();
            MousePosition pos = new MousePosition(5, 10);
            acc.setField(obj, 3, pos);
            eq(obj.pos, pos);
        });

        // 刁钻：容器类型字段 set/get
        // numbers 是 vector<i32>，理论上应接受 List<Integer> 或 ArrayList
        test("setField numbers（vector<i32>）", () -> {
            ShadowTestData obj = new ShadowTestData();
            List<Integer> nums = new ArrayList<>(Arrays.asList(10, 20, 30));
            acc.setField(obj, 0, nums);
            // 验证值正确写入
            @SuppressWarnings("unchecked")
            List<Integer> retrieved = (List<Integer>) obj.numbers;
            assertNotNull(retrieved);
            eq(retrieved.size(), 3);
            eq(retrieved.get(0), 10);
            eq(retrieved.get(1), 20);
            eq(retrieved.get(2), 30);
            // 通过 GetField 验证 round-trip
            @SuppressWarnings("unchecked")
            List<Integer> fromGet = (List<Integer>) acc.getField(obj, 0);
            eq(fromGet.size(), 3);
            eq(fromGet.get(0), 10);
        });

        // 刁钻：optional<i32> 类型
        test("setField optVal（optional<i32>）", () -> {
            ShadowTestData obj = new ShadowTestData();
            acc.setField(obj, 2, 42);
            eq(obj.optVal, 42);
            eq(acc.getField(obj, 2), 42);
        });
    }

    // =============================== 13. TemplateContainer 访问器测试（刁钻：全部 STL 容器） ===============================

    static void testTemplateContainer() {
        System.out.println("\nTemplateContainer 访问器");
        SpoiAccessor acc = new TemplateContainerAccessor();

        test("fieldCount = 10", () -> eq(acc.fieldCount(), 10));

        test("getField s/u8s", () -> {
            TemplateContainer obj = new TemplateContainer();
            obj.s = "hello";
            obj.u8s = "world";
            eq(acc.getField(obj, 0), "hello");
            eq(acc.getField(obj, 1), "world");
        });

        test("setField s/u8s", () -> {
            TemplateContainer obj = new TemplateContainer();
            acc.setField(obj, 0, "updated");
            acc.setField(obj, 1, "changed");
            eq(obj.s, "updated");
            eq(obj.u8s, "changed");
        });

        // 刁钻：容器类型字段
        test("setField vec（vector<int>）", () -> {
            TemplateContainer obj = new TemplateContainer();
            List<Integer> vec = new ArrayList<>(Arrays.asList(1, 2, 3));
            acc.setField(obj, 2, vec);
            @SuppressWarnings("unchecked")
            List<Integer> retrieved = (List<Integer>) obj.vec;
            assertNotNull(retrieved);
            eq(retrieved.size(), 3);
            eq(retrieved.get(0), 1);
            eq(retrieved.get(1), 2);
            eq(retrieved.get(2), 3);
            // round-trip via getField
            @SuppressWarnings("unchecked")
            List<Integer> fromGet = (List<Integer>) acc.getField(obj, 2);
            eq(fromGet.size(), 3);
        });

        test("setField deq（deque<double>）", () -> {
            TemplateContainer obj = new TemplateContainer();
            List<Double> deq = new ArrayList<>(Arrays.asList(1.1, 2.2, 3.3));
            acc.setField(obj, 3, deq);
            @SuppressWarnings("unchecked")
            List<Double> retrieved = (List<Double>) obj.deq;
            assertNotNull(retrieved);
            eq(retrieved.size(), 3);
            eq(retrieved.get(0), 1.1, 0.0001);
        });

        test("setField lst（list<string>）", () -> {
            TemplateContainer obj = new TemplateContainer();
            List<String> lst = new ArrayList<>(Arrays.asList("a", "b", "c"));
            acc.setField(obj, 4, lst);
            @SuppressWarnings("unchecked")
            List<String> retrieved = (List<String>) obj.lst;
            assertNotNull(retrieved);
            eq(retrieved.size(), 3);
            eq(retrieved.get(0), "a");
        });

        test("setField stringHashSet（unordered_set<string>）", () -> {
            TemplateContainer obj = new TemplateContainer();
            Set<String> set = new HashSet<>(Arrays.asList("x", "y", "z"));
            acc.setField(obj, 7, set);
            @SuppressWarnings("unchecked")
            Set<String> retrieved = (Set<String>) obj.stringHashSet;
            assertNotNull(retrieved);
            eq(retrieved.size(), 3);
        });

        test("setField intStringMap（map<int, string>）", () -> {
            TemplateContainer obj = new TemplateContainer();
            Map<Integer, String> map = new HashMap<>();
            map.put(1, "one");
            map.put(2, "two");
            acc.setField(obj, 8, map);
            @SuppressWarnings("unchecked")
            Map<Integer, String> retrieved = (Map<Integer, String>) obj.intStringMap;
            assertNotNull(retrieved);
            eq(retrieved.size(), 2);
            eq(retrieved.get(1), "one");
        });
    }

    // =============================== 14. PointerContainer 访问器测试（刁钻：指针类型） ===============================

    static void testPointerContainer() {
        System.out.println("\nPointerContainer 访问器");
        SpoiAccessor acc = new PointerContainerAccessor();

        test("fieldCount = 3", () -> eq(acc.fieldCount(), 3));

        // 刁钻：int* 类型
        test("setField raw_ptr（int*）", () -> {
            PointerContainer obj = new PointerContainer();
            acc.setField(obj, 0, 42);
            eq(obj.raw_ptr, 42);
            eq(acc.getField(obj, 0), 42);
        });

        // 刁钻：Sptr<int> 类型
        test("setField shared_ptr_int（Sptr<int>）", () -> {
            PointerContainer obj = new PointerContainer();
            acc.setField(obj, 1, 100);
            eq(obj.shared_ptr_int, 100);
            eq(acc.getField(obj, 1), 100);
        });

        // 刁钻：Uptr<int> 类型
        test("setField unique_ptr_int（Uptr<int>）", () -> {
            PointerContainer obj = new PointerContainer();
            acc.setField(obj, 2, 200);
            eq(obj.unique_ptr_int, 200);
            eq(acc.getField(obj, 2), 200);
        });
    }

    // =============================== 15. ComplexTemplateNesting 访问器测试（刁钻：嵌套容器） ===============================

    static void testComplexTemplateNesting() {
        System.out.println("\nComplexTemplateNesting 访问器");
        SpoiAccessor acc = new ComplexTemplateNestingAccessor();

        test("fieldCount = 4", () -> eq(acc.fieldCount(), 4));

        // 刁钻：vector<vector<vector<u64>>>
        test("setField nestedVectors（嵌套向量）", () -> {
            ComplexTemplateNesting obj = new ComplexTemplateNesting();
            List<List<List<Long>>> nested = new ArrayList<>();
            List<List<Long>> outer1 = new ArrayList<>();
            outer1.add(new ArrayList<>(Arrays.asList(1L, 2L)));
            outer1.add(new ArrayList<>(Arrays.asList(3L)));
            List<List<Long>> outer2 = new ArrayList<>();
            outer2.add(new ArrayList<>(Arrays.asList(4L, 5L, 6L)));
            nested.add(outer1);
            nested.add(outer2);
            acc.setField(obj, 0, nested);
            @SuppressWarnings("unchecked")
            List<List<List<Long>>> retrieved = (List<List<List<Long>>>) obj.nestedVectors;
            assertNotNull(retrieved);
            eq(retrieved.size(), 2);
            eq((long) retrieved.get(0).get(0).get(0), 1L);
            eq((long) retrieved.get(1).get(0).get(2), 6L);
        });

        // 刁钻：vector<vector<f32>>
        test("setField arrayVectors（vector<vector<f32>>）", () -> {
            ComplexTemplateNesting obj = new ComplexTemplateNesting();
            List<List<Float>> arr = new ArrayList<>();
            arr.add(new ArrayList<>(Arrays.asList(1.0f, 2.0f)));
            arr.add(new ArrayList<>(Arrays.asList(3.0f, 4.0f)));
            acc.setField(obj, 1, arr);
            @SuppressWarnings("unchecked")
            List<List<Float>> retrieved = (List<List<Float>>) obj.arrayVectors;
            assertNotNull(retrieved);
            eq(retrieved.size(), 2);
        });

        // 刁钻：map<string, vector<u32>>
        test("setField mapVectors（map<string, vector<u32>>）", () -> {
            ComplexTemplateNesting obj = new ComplexTemplateNesting();
            Map<String, List<Long>> map = new HashMap<>();
            map.put("key1", new ArrayList<>(Arrays.asList(1L, 2L)));
            map.put("key2", new ArrayList<>(Arrays.asList(3L, 4L)));
            acc.setField(obj, 2, map);
            @SuppressWarnings("unchecked")
            Map<String, List<Long>> retrieved = (Map<String, List<Long>>) obj.mapVectors;
            assertNotNull(retrieved);
            eq(retrieved.size(), 2);
            eq((long) retrieved.get("key1").get(0), 1L);
        });

        // 刁钻：set<vector<i64>>
        test("setField setVecs（set<vector<i64>>）", () -> {
            ComplexTemplateNesting obj = new ComplexTemplateNesting();
            Set<List<Long>> set = new HashSet<>();
            set.add(new ArrayList<>(Arrays.asList(1L, 2L)));
            set.add(new ArrayList<>(Arrays.asList(3L, 4L)));
            acc.setField(obj, 3, set);
            @SuppressWarnings("unchecked")
            Set<List<Long>> retrieved = (Set<List<Long>>) obj.setVecs;
            assertNotNull(retrieved);
            eq(retrieved.size(), 2);
        });
    }

    // =============================== 16. TemplateAndPointer 访问器测试（刁钻：模板+指针） ===============================

    static void testTemplateAndPointer() {
        System.out.println("\nTemplateAndPointer 访问器");
        SpoiAccessor acc = new TemplateAndPointerAccessor();

        test("fieldCount = 2", () -> eq(acc.fieldCount(), 2));

        // 刁钻：vector<int*>
        test("setField v_raw_ptr（vector<int*>）", () -> {
            TemplateAndPointer obj = new TemplateAndPointer();
            List<Integer> v = new ArrayList<>(Arrays.asList(1, 2, 3));
            acc.setField(obj, 0, v);
            @SuppressWarnings("unchecked")
            List<Integer> retrieved = (List<Integer>) obj.v_raw_ptr;
            assertNotNull(retrieved);
            eq(retrieved.size(), 3);
            eq(retrieved.get(0), 1);
            // round-trip
            @SuppressWarnings("unchecked")
            List<Integer> fromGet = (List<Integer>) acc.getField(obj, 0);
            eq(fromGet.size(), 3);
        });

        // 刁钻：map<string, Sptr<int>>
        test("setField m_str_shared_ptr（map<string, Sptr<int>>）", () -> {
            TemplateAndPointer obj = new TemplateAndPointer();
            Map<String, Integer> m = new HashMap<>();
            m.put("a", 1);
            m.put("b", 2);
            acc.setField(obj, 1, m);
            @SuppressWarnings("unchecked")
            Map<String, Integer> retrieved = (Map<String, Integer>) obj.m_str_shared_ptr;
            assertNotNull(retrieved);
            eq(retrieved.size(), 2);
            eq(retrieved.get("a"), 1);
        });
    }

    // =============================== 17. SpoiAccessorRegistry 测试 ===============================

    static void testRegistry() {
        System.out.println("\nSpoiAccessorRegistry");

        String[] expectedTypes = {
            "MousePosition", "MQTT", "Test", "AllBasicTypes", "Child",
            "PointerDemo", "ShadowTestData", "Device", "NetworkDevice",
            "TemplateContainer", "PointerContainer", "ComplexTemplateNesting", "TemplateAndPointer"
        };

        test("registry 包含全部 13 个类型", () -> {
            eq(SpoiAccessorRegistry.registry.size(), 13);
            for (String name : expectedTypes) {
                assertNotNull(SpoiAccessorRegistry.get(name),
                    "Registry missing: " + name);
            }
        });

        test("registry 按名获取 MousePosition", () -> {
            SpoiAccessor acc = SpoiAccessorRegistry.get("MousePosition");
            assertNotNull(acc);
            eq(acc.fieldCount(), 2);
        });

        test("registry 按名获取 Test", () -> {
            SpoiAccessor acc = SpoiAccessorRegistry.get("Test");
            assertNotNull(acc);
            eq(acc.fieldCount(), 7);
        });

        test("registry 按名获取 AllBasicTypes", () -> {
            SpoiAccessor acc = SpoiAccessorRegistry.get("AllBasicTypes");
            assertNotNull(acc);
            eq(acc.fieldCount(), 15);
        });

        test("registry 未知类型返回 null", () -> {
            assertNull(SpoiAccessorRegistry.get("NonExistentType"));
        });

        test("registry 空字符串返回 null", () -> {
            assertNull(SpoiAccessorRegistry.get(""));
        });

        test("registry 驱动 get/set", () -> {
            SpoiAccessor acc = SpoiAccessorRegistry.get("MousePosition");
            MousePosition obj = new MousePosition();
            acc.setField(obj, 0, 42);
            acc.setField(obj, 1, 84);
            eq(obj.x, 42);
            eq(obj.y, 84);
            eq(acc.getField(obj, 0), 42);
            eq(acc.getField(obj, 1), 84);
        });

        test("registry 驱动 MQTT", () -> {
            SpoiAccessor acc = SpoiAccessorRegistry.get("MQTT");
            MQTT obj = new MQTT();
            acc.setField(obj, 0, "broker.local");
            acc.setField(obj, 1, "dev");
            eq(obj.host, "broker.local");
            eq(obj.user, "dev");
        });

        test("registry 所有类型 FieldCount > 0", () -> {
            for (Map.Entry<String, SpoiAccessor> entry : SpoiAccessorRegistry.registry.entrySet()) {
                assertTrue(entry.getValue().fieldCount() > 0,
                    entry.getKey() + ".fieldCount() = " + entry.getValue().fieldCount());
            }
        });
    }

    // =============================== 18. 跨类型/边界刁钻测试 ===============================

    static void testCrossTypeTricky() {
        System.out.println("\n跨类型刁钻测试");

        test("Deserialize type mismatch（i32→f64 断言失败）", () -> {
            byte[] val = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(100).array();
            byte[] data = encodeTypedValue(TypeId.I32, val);
            Object result = SpoiDeserializer.deserializeValue(data);
            assertFalse(result instanceof Double);
            assertTrue(result instanceof Integer);
            eq((Integer) result, 100);
        });

        test("Deserialize 后类型安全", () -> {
            // i32 不应该被当成 String
            byte[] val = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(42).array();
            byte[] data = encodeTypedValue(TypeId.I32, val);
            Object result = SpoiDeserializer.deserializeValue(data);
            assertFalse(result instanceof String);
        });

        test("u32 不应该是 Integer", () -> {
            byte[] val = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(100).array();
            byte[] data = encodeTypedValue(TypeId.U32, val);
            Object result = SpoiDeserializer.deserializeValue(data);
            assertTrue(result instanceof Long); // u32 → Long（无符号）
        });

        test("String 不应该是 byte[]", () -> {
            byte[] val = "test".getBytes(StandardCharsets.UTF_8);
            byte[] data = encodeTypedValue(TypeId.STRING, val);
            Object result = SpoiDeserializer.deserializeValue(data);
            assertTrue(result instanceof String);
        });

        // 刁钻：i8 最大值 127
        test("I8 最大值", () -> {
            byte[] data = encodeTypedValue(TypeId.I8, new byte[]{(byte) 127});
            eq(SpoiDeserializer.deserializeValue(data), (byte) 127);
        });

        // 刁钻：i8 最小值 -128
        test("I8 最小值", () -> {
            byte[] data = encodeTypedValue(TypeId.I8, new byte[]{(byte) 0x80});
            eq(SpoiDeserializer.deserializeValue(data), (byte) -128);
        });

        // 刁钻：i16 最大值
        test("I16 最大值", () -> {
            byte[] val = ByteBuffer.allocate(2).order(ByteOrder.LITTLE_ENDIAN).putShort((short) 32767).array();
            byte[] data = encodeTypedValue(TypeId.I16, val);
            eq(SpoiDeserializer.deserializeValue(data), (short) 32767);
        });

        // 刁钻：i16 最小值
        test("I16 最小值", () -> {
            byte[] val = ByteBuffer.allocate(2).order(ByteOrder.LITTLE_ENDIAN).putShort((short) 0x8000).array();
            byte[] data = encodeTypedValue(TypeId.I16, val);
            eq(SpoiDeserializer.deserializeValue(data), (short) -32768);
        });

        // 刁钻：F32 最大值
        test("F32 最大值", () -> {
            byte[] val = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putFloat(Float.MAX_VALUE).array();
            byte[] data = encodeTypedValue(TypeId.F32, val);
            eq(SpoiDeserializer.deserializeValue(data), Float.MAX_VALUE);
        });

        // 刁钻：F32 最小正数
        test("F32 最小正数", () -> {
            byte[] val = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putFloat(Float.MIN_VALUE).array();
            byte[] data = encodeTypedValue(TypeId.F32, val);
            eq(SpoiDeserializer.deserializeValue(data), Float.MIN_VALUE);
        });

        // 刁钻：F64 最大值
        test("F64 最大值", () -> {
            byte[] val = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN).putDouble(Double.MAX_VALUE).array();
            byte[] data = encodeTypedValue(TypeId.F64, val);
            eq(SpoiDeserializer.deserializeValue(data), Double.MAX_VALUE);
        });

        // 刁钻：F64 最小正数
        test("F64 最小正数", () -> {
            byte[] val = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN).putDouble(Double.MIN_VALUE).array();
            byte[] data = encodeTypedValue(TypeId.F64, val);
            eq(SpoiDeserializer.deserializeValue(data), Double.MIN_VALUE);
        });
    }

    // =============================== 主入口 ===============================

    public static void main(String[] args) {
        System.out.println("========================================");
        System.out.println("SPOI Java 交叉测试（Data.hpp 类型）");
        System.out.println("========================================");

        testTypeIdConstants();
        testDeserializeBasic();
        testDeserializeTricky();
        testMousePosition();
        testMQTT();
        testTestType();
        testAllBasicTypes();
        testChild();
        testDevice();
        testNetworkDevice();
        testPointerDemo();
        testShadowTestData();
        testTemplateContainer();
        testPointerContainer();
        testComplexTemplateNesting();
        testTemplateAndPointer();
        testRegistry();
        testCrossTypeTricky();

        System.out.println("\n========================================");
        System.out.println("通过: " + passed + ", 失败: " + failed);
        System.out.println("========================================");
        if (failed > 0) {
            System.exit(1);
        }
    }
}