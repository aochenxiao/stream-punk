# ============================================================
# SPOI 交叉测试 — Python
# 测试从 Data.hpp 类型定义生成的访问器代码
# 覆盖: TypeId 常量、deserialize_value、访问器 get/set/field_count、注册表
# 刁钻测试: 边界值、NaN/Inf、UTF-8、越界、错误类型、空数据、短数据
# ============================================================

import sys
import os
import struct
import math
import unittest

# 确保可以导入同目录下的 spoi_accessor
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from spoi_accessor import (
    TypeId, deserialize_value,
    SpoiAccessor,
    MousePositionAccessor, MQTTAccessor, TestAccessor,
    AllBasicTypesAccessor, ChildAccessor,
    PointerDemoAccessor, ShadowTestDataAccessor,
    DeviceAccessor, NetworkDeviceAccessor,
    TemplateContainerAccessor, PointerContainerAccessor,
    ComplexTemplateNestingAccessor, TemplateAndPointerAccessor,
    SpoiAccessorRegistry,
)


# ================================================================
# 测试数据类（对应 C++ Data.hpp 中的类型定义）
# ================================================================

class MousePosition:
    def __init__(self, x=0, y=0):
        self.x = x
        self.y = y


class MQTT:
    def __init__(self, host="", user="", pwd=""):
        self.host = host
        self.user = user
        self.pwd = pwd


class Test:
    def __init__(self):
        self.name = ""
        self.pwd = ""
        self.gateWay = ""
        self.mask = ""
        self.ip = ""
        self.dns1 = ""
        self.dns2 = ""


class AllBasicTypes:
    def __init__(self):
        self.b = False
        self.i8_v = 0
        self.u8_v = 0
        self.i16_v = 0
        self.u16_v = 0
        self.i32_v = 0
        self.u32_v = 0
        self.i64_v = 0
        self.u64_v = 0
        self.f = 0.0
        self.d = 0.0
        self.c = 0
        self.c8 = 0
        self.c16 = 0
        self.c32 = 0


class Child:
    def __init__(self, child_field=100):
        self.child_field = child_field


class PointerDemo:
    def __init__(self):
        self.rawPtr = None
        self.sharedPtr = None
        self.uniquePtr = None
        self.weakSelf = None


class ShadowTestData:
    def __init__(self):
        self.numbers = None
        self.items = None
        self.optVal = None
        self.pos = None


class Device:
    def __init__(self):
        self.deviceId = "unknown"
        self.manufacturer = ""
        self.lastSeen = None


class NetworkDevice:
    def __init__(self):
        self.ipAddress = "0.0.0.0"
        self.macAddress = "00:00:00:00:00:00"
        self.port = 0


class TemplateContainer:
    def __init__(self):
        self.s = ""
        self.u8s = ""
        self.vec = None
        self.deq = None
        self.lst = None
        self.shortForwardList = None
        self.uintSet = None
        self.stringHashSet = None
        self.intStringMap = None
        self.stringFloatHashMap = None


class PointerContainer:
    def __init__(self):
        self.raw_ptr = None
        self.shared_ptr_int = None
        self.unique_ptr_int = None

class ComplexTemplateNesting:
    def __init__(self):
        self.nestedVectors = None
        self.arrayVectors = None
        self.mapVectors = None
        self.setVecs = None


class TemplateAndPointer:
    def __init__(self):
        self.v_raw_ptr = None
        self.m_str_shared_ptr = None


# ================================================================
# 辅助函数
# ================================================================

def make_typed_value(type_id, value_bytes):
    """构造 [type_id(u32 LE) + value_bytes] 格式的字节数据"""
    return struct.pack('<I', type_id) + value_bytes


# ================================================================
# 1. TypeId 常量测试
# ================================================================

class TestTypeIdConstants(unittest.TestCase):
    def test_all_type_ids(self):
        self.assertEqual(TypeId.U8, 26)
        self.assertEqual(TypeId.U16, 27)
        self.assertEqual(TypeId.U32, 28)
        self.assertEqual(TypeId.U64, 29)
        self.assertEqual(TypeId.I8, 30)
        self.assertEqual(TypeId.I16, 31)
        self.assertEqual(TypeId.I32, 32)
        self.assertEqual(TypeId.I64, 33)
        self.assertEqual(TypeId.F32, 34)
        self.assertEqual(TypeId.F64, 35)
        self.assertEqual(TypeId.STRING, 9)
        self.assertEqual(TypeId.BOOL, 40)
        self.assertEqual(TypeId.CUSTOM, 0)


# ================================================================
# 2. deserialize_value 基础测试
# ================================================================

class TestDeserializeValue(unittest.TestCase):
    def test_u8(self):
        data = make_typed_value(TypeId.U8, bytes([42]))
        self.assertEqual(deserialize_value(data), 42)

    def test_u16(self):
        data = make_typed_value(TypeId.U16, struct.pack('<H', 65535))
        self.assertEqual(deserialize_value(data), 65535)

    def test_u32(self):
        data = make_typed_value(TypeId.U32, struct.pack('<I', 4000000000))
        self.assertEqual(deserialize_value(data), 4000000000)

    def test_u64(self):
        data = make_typed_value(TypeId.U64, struct.pack('<Q', 12345678901234567890))
        self.assertEqual(deserialize_value(data), 12345678901234567890)

    def test_i8(self):
        data = make_typed_value(TypeId.I8, struct.pack('<b', -128))
        self.assertEqual(deserialize_value(data), -128)

    def test_i8_negative(self):
        data = make_typed_value(TypeId.I8, bytes([255]))  # -1 as unsigned
        self.assertEqual(deserialize_value(data), -1)

    def test_i16(self):
        data = make_typed_value(TypeId.I16, struct.pack('<h', -32768))
        self.assertEqual(deserialize_value(data), -32768)

    def test_i32(self):
        data = make_typed_value(TypeId.I32, struct.pack('<i', -2147483648))
        self.assertEqual(deserialize_value(data), -2147483648)

    def test_i32_positive(self):
        data = make_typed_value(TypeId.I32, struct.pack('<i', 100))
        self.assertEqual(deserialize_value(data), 100)

    def test_i64(self):
        data = make_typed_value(TypeId.I64, struct.pack('<q', 12345678901))
        self.assertEqual(deserialize_value(data), 12345678901)

    def test_i64_negative(self):
        data = make_typed_value(TypeId.I64, struct.pack('<q', -12345678901))
        self.assertEqual(deserialize_value(data), -12345678901)

    def test_f32(self):
        data = make_typed_value(TypeId.F32, struct.pack('<f', 3.14))
        result = deserialize_value(data)
        self.assertAlmostEqual(result, 3.14, places=5)

    def test_f64(self):
        data = make_typed_value(TypeId.F64, struct.pack('<d', 2.718281828))
        result = deserialize_value(data)
        self.assertAlmostEqual(result, 2.718281828, places=10)

    def test_string(self):
        data = make_typed_value(TypeId.STRING, b"hello")
        self.assertEqual(deserialize_value(data), "hello")

    def test_string_empty(self):
        data = make_typed_value(TypeId.STRING, b"")
        self.assertEqual(deserialize_value(data), "")

    def test_bool_true(self):
        data = make_typed_value(TypeId.BOOL, bytes([1]))
        self.assertEqual(deserialize_value(data), True)

    def test_bool_false(self):
        data = make_typed_value(TypeId.BOOL, bytes([0]))
        self.assertEqual(deserialize_value(data), False)


# ================================================================
# 3. deserialize_value 刁钻测试
# ================================================================

class TestDeserializeValueTricky(unittest.TestCase):
    def test_short_data(self):
        """数据不足4字节（连type_id都不完整）"""
        data = bytes([0x01, 0x02, 0x03])
        self.assertIsNone(deserialize_value(data))

    def test_empty_data(self):
        """空数据（0字节）"""
        self.assertIsNone(deserialize_value(b""))

    def test_unknown_type_id(self):
        """未知 type_id 应返回原始 value_bytes"""
        data = make_typed_value(9999, bytes([1, 2, 3]))
        result = deserialize_value(data)
        self.assertEqual(result, bytes([1, 2, 3]))

    def test_zero_type_id(self):
        """type_id=0 是未知类型"""
        data = make_typed_value(0, bytes([0xAA, 0xBB]))
        result = deserialize_value(data)
        self.assertEqual(result, bytes([0xAA, 0xBB]))

    def test_i64_max(self):
        buf = struct.pack('<q', 9223372036854775807)
        data = make_typed_value(TypeId.I64, buf)
        self.assertEqual(deserialize_value(data), 9223372036854775807)

    def test_i64_min(self):
        buf = struct.pack('<q', -9223372036854775808)
        data = make_typed_value(TypeId.I64, buf)
        self.assertEqual(deserialize_value(data), -9223372036854775808)

    def test_u64_max(self):
        buf = struct.pack('<Q', 18446744073709551615)
        data = make_typed_value(TypeId.U64, buf)
        self.assertEqual(deserialize_value(data), 18446744073709551615)

    def test_u8_max(self):
        data = make_typed_value(TypeId.U8, bytes([255]))
        self.assertEqual(deserialize_value(data), 255)

    def test_u8_zero(self):
        data = make_typed_value(TypeId.U8, bytes([0]))
        self.assertEqual(deserialize_value(data), 0)

    def test_i8_min(self):
        data = make_typed_value(TypeId.I8, bytes([128]))  # -128
        self.assertEqual(deserialize_value(data), -128)

    def test_i8_max(self):
        data = make_typed_value(TypeId.I8, bytes([127]))
        self.assertEqual(deserialize_value(data), 127)

    def test_u32_max(self):
        data = make_typed_value(TypeId.U32, struct.pack('<I', 4294967295))
        self.assertEqual(deserialize_value(data), 4294967295)

    def test_u16_max(self):
        data = make_typed_value(TypeId.U16, struct.pack('<H', 65535))
        self.assertEqual(deserialize_value(data), 65535)

    def test_u16_zero(self):
        data = make_typed_value(TypeId.U16, struct.pack('<H', 0))
        self.assertEqual(deserialize_value(data), 0)

    def test_f32_nan(self):
        buf = struct.pack('<f', float('nan'))
        data = make_typed_value(TypeId.F32, buf)
        result = deserialize_value(data)
        self.assertTrue(math.isnan(result))

    def test_f64_nan(self):
        buf = struct.pack('<d', float('nan'))
        data = make_typed_value(TypeId.F64, buf)
        result = deserialize_value(data)
        self.assertTrue(math.isnan(result))

    def test_f32_inf(self):
        buf = struct.pack('<f', float('inf'))
        data = make_typed_value(TypeId.F32, buf)
        result = deserialize_value(data)
        self.assertTrue(math.isinf(result) and result > 0)

    def test_f32_neg_inf(self):
        buf = struct.pack('<f', float('-inf'))
        data = make_typed_value(TypeId.F32, buf)
        result = deserialize_value(data)
        self.assertTrue(math.isinf(result) and result < 0)

    def test_f64_inf(self):
        buf = struct.pack('<d', float('inf'))
        data = make_typed_value(TypeId.F64, buf)
        result = deserialize_value(data)
        self.assertTrue(math.isinf(result) and result > 0)

    def test_f64_neg_inf(self):
        buf = struct.pack('<d', float('-inf'))
        data = make_typed_value(TypeId.F64, buf)
        result = deserialize_value(data)
        self.assertTrue(math.isinf(result) and result < 0)

    def test_f32_neg_zero(self):
        """负零 (-0.0) — IEEE 754 中 -0.0 == 0.0，但符号位保留"""
        buf = struct.pack('<f', -0.0)
        data = make_typed_value(TypeId.F32, buf)
        result = deserialize_value(data)
        self.assertEqual(result, 0.0)  # IEEE 754: -0.0 == 0.0
        self.assertEqual(math.copysign(1.0, result), -1.0)  # 符号位为负

    def test_f64_neg_zero(self):
        """负零 (-0.0) — IEEE 754 中 -0.0 == 0.0，但符号位保留"""
        buf = struct.pack('<d', -0.0)
        data = make_typed_value(TypeId.F64, buf)
        result = deserialize_value(data)
        self.assertEqual(result, 0.0)  # IEEE 754: -0.0 == 0.0
        self.assertEqual(math.copysign(1.0, result), -1.0)  # 符号位为负

    def test_f32_max(self):
        buf = struct.pack('<f', 3.4028234663852886e+38)
        data = make_typed_value(TypeId.F32, buf)
        result = deserialize_value(data)
        # float32 最大值
        self.assertAlmostEqual(result, 3.4028234663852886e+38, places=32)

    def test_f64_max(self):
        buf = struct.pack('<d', 1.7976931348623157e+308)
        data = make_typed_value(TypeId.F64, buf)
        result = deserialize_value(data)
        self.assertAlmostEqual(result, 1.7976931348623157e+308, places=290)

    def test_f32_min_positive(self):
        """f32 最小正数"""
        buf = struct.pack('<f', 1.1754943508222875e-38)
        data = make_typed_value(TypeId.F32, buf)
        result = deserialize_value(data)
        self.assertAlmostEqual(result, 1.1754943508222875e-38, places=40)

    def test_f64_min_positive(self):
        """f64 最小正数"""
        buf = struct.pack('<d', 2.2250738585072014e-308)
        data = make_typed_value(TypeId.F64, buf)
        result = deserialize_value(data)
        self.assertAlmostEqual(result, 2.2250738585072014e-308, places=310)

    def test_utf8_chinese(self):
        s = "你好世界"
        data = make_typed_value(TypeId.STRING, s.encode('utf-8'))
        self.assertEqual(deserialize_value(data), "你好世界")

    def test_utf8_emoji(self):
        s = "Hello 🎉 World 🌍"
        data = make_typed_value(TypeId.STRING, s.encode('utf-8'))
        self.assertEqual(deserialize_value(data), s)

    def test_string_null_byte(self):
        """字符串中包含空字节"""
        s = b'a\x00b'
        data = make_typed_value(TypeId.STRING, s)
        result = deserialize_value(data)
        self.assertEqual(result, 'a\x00b')

    def test_string_special_chars(self):
        """字符串包含特殊字符"""
        specials = [
            "\x00\x01\x02",
            "\r\n\t",
            "\\\"'",
            "<>&\"'",
            "\x00hello\x00world\x00",
        ]
        for s in specials:
            data = make_typed_value(TypeId.STRING, s.encode('utf-8'))
            self.assertEqual(deserialize_value(data), s)

    def test_bool_non_standard(self):
        """bool 非0即true"""
        data = make_typed_value(TypeId.BOOL, bytes([255]))
        self.assertEqual(deserialize_value(data), True)
        data = make_typed_value(TypeId.BOOL, bytes([2]))
        self.assertEqual(deserialize_value(data), True)

    def test_u8_empty_value_bytes(self):
        """u8 deserialize 时 valueBytes 为空，应返回零值"""
        data = make_typed_value(TypeId.U8, b"")
        result = deserialize_value(data)
        self.assertEqual(result, 0)

    def test_bool_empty_value_bytes(self):
        """bool deserialize 时 valueBytes 为空，应返回零值"""
        data = make_typed_value(TypeId.BOOL, b"")
        result = deserialize_value(data)
        self.assertEqual(result, False)

    def test_u16_short_value_bytes(self):
        """u16 deserialize 时 valueBytes 只有1字节，应返回零值"""
        data = make_typed_value(TypeId.U16, bytes([0x01]))
        result = deserialize_value(data)
        self.assertEqual(result, 0)

    def test_i32_short_value_bytes(self):
        """i32 deserialize 时 valueBytes 不足，应返回零值"""
        data = make_typed_value(TypeId.I32, bytes([0x01]))
        result = deserialize_value(data)
        self.assertEqual(result, 0)

    def test_f64_short_value_bytes(self):
        """f64 deserialize 时 valueBytes 不足，应返回零值"""
        data = make_typed_value(TypeId.F64, bytes([1, 2, 3, 4]))
        result = deserialize_value(data)
        self.assertEqual(result, 0.0)

    def test_large_string(self):
        """非常大的字符串"""
        large_str = ''.join(chr(ord('A') + (i % 26)) for i in range(10000))
        data = make_typed_value(TypeId.STRING, large_str.encode('utf-8'))
        result = deserialize_value(data)
        self.assertEqual(len(result), 10000)
        self.assertEqual(result, large_str)

    def test_type_mismatch(self):
        """i32 的 type_id 反序列化后不应是 float"""
        data = make_typed_value(TypeId.I32, struct.pack('<i', 100))
        result = deserialize_value(data)
        self.assertIsInstance(result, int)
        self.assertNotIsInstance(result, float)
        self.assertEqual(result, 100)

    def test_invalid_utf8_ff(self):
        """无效 UTF-8: 0xFF 不是合法的起始字节，应安全处理"""
        data = make_typed_value(TypeId.STRING, b'\xff')
        result = deserialize_value(data)
        self.assertIsInstance(result, str)

    def test_invalid_utf8_80(self):
        """无效 UTF-8: 0x80 是 continuation byte 而非起始字节"""
        data = make_typed_value(TypeId.STRING, b'\x80')
        result = deserialize_value(data)
        self.assertIsInstance(result, str)

    def test_invalid_utf8_fe(self):
        """无效 UTF-8: 0xFE 不是合法的 UTF-8 字节"""
        data = make_typed_value(TypeId.STRING, b'\xfe')
        result = deserialize_value(data)
        self.assertIsInstance(result, str)

    def test_invalid_utf8_surrogate_half(self):
        """无效 UTF-8: surrogate half (U+D800) 在 UTF-8 中非法"""
        data = make_typed_value(TypeId.STRING, b'\xed\xa0\x80')
        result = deserialize_value(data)
        self.assertIsInstance(result, str)

    def test_invalid_utf8_overlong(self):
        """无效 UTF-8: overlong encoding of NUL"""
        data = make_typed_value(TypeId.STRING, b'\xc0\x80')
        result = deserialize_value(data)
        self.assertIsInstance(result, str)

    def test_invalid_utf8_incomplete(self):
        """无效 UTF-8: 不完整的 2 字节序列"""
        data = make_typed_value(TypeId.STRING, b'\xc3\x28')
        result = deserialize_value(data)
        self.assertIsInstance(result, str)

    def test_mixed_valid_invalid_utf8(self):
        """混合有效/无效 UTF-8: 'abc' + 0xFF + 'def'"""
        data = make_typed_value(TypeId.STRING, b'abc\xff\xfedef')
        result = deserialize_value(data)
        self.assertIsInstance(result, str)
        self.assertTrue(result.startswith('abc'))
        self.assertTrue(result.endswith('def'))


# ================================================================
# 4. MousePosition 访问器测试
# ================================================================

class TestMousePositionAccessor(unittest.TestCase):
    def setUp(self):
        self.acc = MousePositionAccessor()

    def test_field_count(self):
        self.assertEqual(self.acc.field_count(), 2)

    def test_get_field(self):
        obj = MousePosition(x=10, y=20)
        self.assertEqual(self.acc.get_field(obj, 0), 10)
        self.assertEqual(self.acc.get_field(obj, 1), 20)

    def test_set_field(self):
        obj = MousePosition()
        self.acc.set_field(obj, 0, 100)
        self.acc.set_field(obj, 1, 200)
        self.assertEqual(obj.x, 100)
        self.assertEqual(obj.y, 200)

    def test_get_field_out_of_bounds(self):
        obj = MousePosition()
        with self.assertRaises(ValueError):
            self.acc.get_field(obj, 99)

    def test_set_field_out_of_bounds(self):
        obj = MousePosition()
        with self.assertRaises(ValueError):
            self.acc.set_field(obj, 99, 999)

    def test_get_field_negative_index(self):
        obj = MousePosition()
        with self.assertRaises(ValueError):
            self.acc.get_field(obj, -1)

    def test_set_field_negative_index(self):
        obj = MousePosition()
        with self.assertRaises(ValueError):
            self.acc.set_field(obj, -1, 999)

    def test_i32_max_min(self):
        obj = MousePosition()
        self.acc.set_field(obj, 0, 2147483647)
        self.acc.set_field(obj, 1, -2147483648)
        self.assertEqual(obj.x, 2147483647)
        self.assertEqual(obj.y, -2147483648)
        self.assertEqual(self.acc.get_field(obj, 0), 2147483647)
        self.assertEqual(self.acc.get_field(obj, 1), -2147483648)

    def test_repeated_get_set(self):
        obj = MousePosition()
        for i in range(100):
            self.acc.set_field(obj, 0, i)
            self.acc.set_field(obj, 1, i * 2)
            self.assertEqual(self.acc.get_field(obj, 0), i)
            self.assertEqual(self.acc.get_field(obj, 1), i * 2)

    def test_multiple_objects(self):
        obj1 = MousePosition(x=1, y=2)
        obj2 = MousePosition(x=10, y=20)
        obj3 = MousePosition(x=100, y=200)

        self.assertEqual(self.acc.get_field(obj1, 0), 1)
        self.assertEqual(self.acc.get_field(obj2, 0), 10)
        self.assertEqual(self.acc.get_field(obj3, 0), 100)

        self.acc.set_field(obj1, 0, 999)
        self.assertEqual(self.acc.get_field(obj1, 0), 999)
        self.assertEqual(self.acc.get_field(obj2, 0), 10)  # 不受影响
        self.assertEqual(self.acc.get_field(obj3, 0), 100)  # 不受影响


# ================================================================
# 5. MQTT 访问器测试
# ================================================================

class TestMQTTAccessor(unittest.TestCase):
    def setUp(self):
        self.acc = MQTTAccessor()

    def test_field_count(self):
        self.assertEqual(self.acc.field_count(), 3)

    def test_get_field(self):
        obj = MQTT(host="localhost", user="admin", pwd="secret")
        self.assertEqual(self.acc.get_field(obj, 0), "localhost")
        self.assertEqual(self.acc.get_field(obj, 1), "admin")
        self.assertEqual(self.acc.get_field(obj, 2), "secret")

    def test_set_field(self):
        obj = MQTT()
        self.acc.set_field(obj, 0, "mqtt.example.com")
        self.acc.set_field(obj, 1, "user1")
        self.acc.set_field(obj, 2, "pass123")
        self.assertEqual(obj.host, "mqtt.example.com")
        self.assertEqual(obj.user, "user1")
        self.assertEqual(obj.pwd, "pass123")

    def test_set_empty_string(self):
        obj = MQTT(host="test", user="test", pwd="test")
        self.acc.set_field(obj, 0, "")
        self.acc.set_field(obj, 1, "")
        self.acc.set_field(obj, 2, "")
        self.assertEqual(obj.host, "")
        self.assertEqual(obj.user, "")
        self.assertEqual(obj.pwd, "")

    def test_set_utf8(self):
        obj = MQTT()
        self.acc.set_field(obj, 0, "中文主机")
        self.acc.set_field(obj, 1, "用户🎉")
        self.assertEqual(obj.host, "中文主机")
        self.assertEqual(obj.user, "用户🎉")

    def test_out_of_bounds(self):
        obj = MQTT()
        with self.assertRaises(ValueError):
            self.acc.get_field(obj, 3)
        with self.assertRaises(ValueError):
            self.acc.set_field(obj, 3, "x")


# ================================================================
# 6. Test 访问器测试
# ================================================================

class TestTestAccessor(unittest.TestCase):
    def setUp(self):
        self.acc = TestAccessor()

    def test_field_count(self):
        self.assertEqual(self.acc.field_count(), 7)

    def test_get_field(self):
        obj = Test()
        obj.name = "net1"
        obj.pwd = "pwd1"
        obj.gateWay = "192.168.1.1"
        obj.mask = "255.255.255.0"
        obj.ip = "192.168.1.100"
        obj.dns1 = "8.8.8.8"
        obj.dns2 = "8.8.4.4"

        self.assertEqual(self.acc.get_field(obj, 0), "net1")
        self.assertEqual(self.acc.get_field(obj, 4), "192.168.1.100")
        self.assertEqual(self.acc.get_field(obj, 6), "8.8.4.4")

    def test_set_field(self):
        obj = Test()
        self.acc.set_field(obj, 0, "test-net")
        self.acc.set_field(obj, 3, "255.0.0.0")
        self.acc.set_field(obj, 6, "1.1.1.1")
        self.assertEqual(obj.name, "test-net")
        self.assertEqual(obj.mask, "255.0.0.0")
        self.assertEqual(obj.dns2, "1.1.1.1")

    def test_all_fields_round_trip(self):
        obj = Test()
        fields = ["name1", "pwd1", "gw1", "mask1", "ip1", "Dns1_1", "Dns2_1"]
        for i, f in enumerate(fields):
            self.acc.set_field(obj, i, f)
        for i, f in enumerate(fields):
            self.assertEqual(self.acc.get_field(obj, i), f)

    def test_set_out_of_order(self):
        obj = Test()
        self.acc.set_field(obj, 5, "Dns1_val")
        self.acc.set_field(obj, 0, "name_val")
        self.acc.set_field(obj, 6, "Dns2_val")
        self.acc.set_field(obj, 2, "gw_val")

        self.assertEqual(obj.name, "name_val")
        self.assertEqual(obj.gateWay, "gw_val")
        self.assertEqual(obj.dns1, "Dns1_val")
        self.assertEqual(obj.dns2, "Dns2_val")

    def test_out_of_bounds(self):
        obj = Test()
        with self.assertRaises(ValueError):
            self.acc.get_field(obj, 7)
        with self.assertRaises(ValueError):
            self.acc.set_field(obj, 7, "x")


# ================================================================
# 7. AllBasicTypes 访问器测试
# ================================================================

class TestAllBasicTypesAccessor(unittest.TestCase):
    def setUp(self):
        self.acc = AllBasicTypesAccessor()

    def test_field_count(self):
        self.assertEqual(self.acc.field_count(), 15)

    def test_get_field(self):
        obj = AllBasicTypes()
        obj.b = True
        obj.i8_v = -1
        obj.u8_v = 255
        obj.i16_v = -32768
        obj.u16_v = 65535
        obj.i32_v = -2147483648
        obj.u32_v = 4294967295
        obj.i64_v = -9223372036854775808
        obj.u64_v = 18446744073709551615
        obj.f = 1.5
        obj.d = 2.718281828
        obj.c = 65
        obj.c8 = 66
        obj.c16 = 0x4e2d
        obj.c32 = 0x1f600

        self.assertEqual(self.acc.get_field(obj, 0), True)
        self.assertEqual(self.acc.get_field(obj, 1), -1)
        self.assertEqual(self.acc.get_field(obj, 2), 255)
        self.assertEqual(self.acc.get_field(obj, 5), -2147483648)
        self.assertEqual(self.acc.get_field(obj, 6), 4294967295)
        self.assertEqual(self.acc.get_field(obj, 7), -9223372036854775808)
        self.assertEqual(self.acc.get_field(obj, 8), 18446744073709551615)
        self.assertAlmostEqual(self.acc.get_field(obj, 9), 1.5, places=5)
        self.assertAlmostEqual(self.acc.get_field(obj, 10), 2.718281828, places=10)
        self.assertEqual(self.acc.get_field(obj, 11), 65)
        self.assertEqual(self.acc.get_field(obj, 14), 0x1f600)

    def test_set_field(self):
        obj = AllBasicTypes()
        self.acc.set_field(obj, 0, True)
        self.acc.set_field(obj, 1, -128)
        self.acc.set_field(obj, 2, 128)
        self.acc.set_field(obj, 5, 42)
        self.acc.set_field(obj, 9, 3.14)
        self.acc.set_field(obj, 10, 2.71)
        self.acc.set_field(obj, 11, 88)
        self.acc.set_field(obj, 14, 0x263a)

        self.assertEqual(obj.b, True)
        self.assertEqual(obj.i8_v, -128)
        self.assertEqual(obj.u8_v, 128)
        self.assertEqual(obj.i32_v, 42)
        self.assertAlmostEqual(obj.f, 3.14, places=5)
        self.assertAlmostEqual(obj.d, 2.71, places=10)
        self.assertEqual(obj.c, 88)
        self.assertEqual(obj.c32, 0x263a)

    def test_zero_values(self):
        obj = AllBasicTypes()
        self.assertEqual(self.acc.get_field(obj, 0), False)
        self.assertEqual(self.acc.get_field(obj, 1), 0)
        self.assertEqual(self.acc.get_field(obj, 5), 0)
        self.assertEqual(self.acc.get_field(obj, 7), 0)

    def test_set_f32_nan(self):
        obj = AllBasicTypes()
        self.acc.set_field(obj, 9, float('nan'))
        self.assertTrue(math.isnan(obj.f))

    def test_set_f64_inf(self):
        obj = AllBasicTypes()
        self.acc.set_field(obj, 10, float('inf'))
        self.assertTrue(math.isinf(obj.d) and obj.d > 0)

    def test_set_f64_neg_inf(self):
        obj = AllBasicTypes()
        self.acc.set_field(obj, 10, float('-inf'))
        self.assertTrue(math.isinf(obj.d) and obj.d < 0)

    def test_int_boundary_values(self):
        obj = AllBasicTypes()
        # i8 边界
        self.acc.set_field(obj, 1, 127)
        self.assertEqual(obj.i8_v, 127)
        self.acc.set_field(obj, 1, -128)
        self.assertEqual(obj.i8_v, -128)

        # u8 边界
        self.acc.set_field(obj, 2, 255)
        self.assertEqual(obj.u8_v, 255)
        self.acc.set_field(obj, 2, 0)
        self.assertEqual(obj.u8_v, 0)

        # u16 边界
        self.acc.set_field(obj, 4, 65535)
        self.assertEqual(obj.u16_v, 65535)

        # i64 边界
        self.acc.set_field(obj, 7, 9223372036854775807)
        self.assertEqual(obj.i64_v, 9223372036854775807)
        self.acc.set_field(obj, 7, -9223372036854775808)
        self.assertEqual(obj.i64_v, -9223372036854775808)

        # u64 max
        self.acc.set_field(obj, 8, 18446744073709551615)
        self.assertEqual(obj.u64_v, 18446744073709551615)

    def test_out_of_bounds(self):
        obj = AllBasicTypes()
        with self.assertRaises(ValueError):
            self.acc.get_field(obj, 15)
        with self.assertRaises(ValueError):
            self.acc.set_field(obj, 15, 0)


# ================================================================
# 8. Child 访问器测试
# ================================================================

class TestChildAccessor(unittest.TestCase):
    def setUp(self):
        self.acc = ChildAccessor()

    def test_field_count(self):
        self.assertEqual(self.acc.field_count(), 1)

    def test_get_field(self):
        obj = Child(child_field=999)
        self.assertEqual(self.acc.get_field(obj, 0), 999)

    def test_set_field(self):
        obj = Child()
        self.acc.set_field(obj, 0, 777)
        self.assertEqual(obj.child_field, 777)

    def test_out_of_bounds(self):
        obj = Child()
        with self.assertRaises(ValueError):
            self.acc.get_field(obj, 1)

    def test_negative_index(self):
        obj = Child()
        with self.assertRaises(ValueError):
            self.acc.get_field(obj, -1)


# ================================================================
# 9. PointerDemo 访问器测试
# ================================================================

class TestPointerDemoAccessor(unittest.TestCase):
    def setUp(self):
        self.acc = PointerDemoAccessor()

    def test_field_count(self):
        self.assertEqual(self.acc.field_count(), 4)

    def test_get_set_field(self):
        obj = PointerDemo()
        self.acc.set_field(obj, 0, "raw_value")
        self.acc.set_field(obj, 1, 42)
        self.acc.set_field(obj, 2, "unique_value")
        self.acc.set_field(obj, 3, 3.14)

        self.assertEqual(self.acc.get_field(obj, 0), "raw_value")
        self.assertEqual(self.acc.get_field(obj, 1), 42)
        self.assertEqual(self.acc.get_field(obj, 2), "unique_value")
        self.assertEqual(self.acc.get_field(obj, 3), 3.14)

    def test_nil_fields(self):
        obj = PointerDemo()
        self.assertIsNone(self.acc.get_field(obj, 0))
        self.assertIsNone(self.acc.get_field(obj, 1))
        self.assertIsNone(self.acc.get_field(obj, 2))
        self.assertIsNone(self.acc.get_field(obj, 3))


# ================================================================
# 10. ShadowTestData 访问器测试
# ================================================================

class TestShadowTestDataAccessor(unittest.TestCase):
    def setUp(self):
        self.acc = ShadowTestDataAccessor()

    def test_field_count(self):
        self.assertEqual(self.acc.field_count(), 4)

    def test_get_set_field(self):
        obj = ShadowTestData()
        obj.numbers = [1, 2, 3]
        obj.items = {1: "one", 2: "two"}
        obj.optVal = None
        pos = MousePosition(x=5, y=10)
        obj.pos = pos

        self.assertEqual(self.acc.get_field(obj, 0), [1, 2, 3])
        self.assertEqual(self.acc.get_field(obj, 1), {1: "one", 2: "two"})
        self.assertIsNone(self.acc.get_field(obj, 2))
        self.assertEqual(self.acc.get_field(obj, 3), pos)

    def test_set_numbers(self):
        obj = ShadowTestData()
        expected = [10, 20, 30]
        self.acc.set_field(obj, 0, expected)
        self.assertEqual(obj.numbers, [10, 20, 30])
        self.assertEqual(self.acc.get_field(obj, 0), [10, 20, 30])

    def test_set_opt_val(self):
        obj = ShadowTestData()
        self.acc.set_field(obj, 2, 42)
        self.assertEqual(obj.optVal, 42)
        self.assertEqual(self.acc.get_field(obj, 2), 42)

    def test_set_pos(self):
        obj = ShadowTestData()
        pos = MousePosition(x=100, y=200)
        self.acc.set_field(obj, 3, pos)
        self.assertEqual(obj.pos, pos)
        self.assertEqual(self.acc.get_field(obj, 3), pos)


# ================================================================
# 11. Device 访问器测试
# ================================================================

class TestDeviceAccessor(unittest.TestCase):
    def setUp(self):
        self.acc = DeviceAccessor()

    def test_field_count(self):
        self.assertEqual(self.acc.field_count(), 3)

    def test_get_set_field(self):
        obj = Device()
        obj.deviceId = "dev-001"
        obj.manufacturer = "ACME Corp"

        self.assertEqual(self.acc.get_field(obj, 0), "dev-001")
        self.assertEqual(self.acc.get_field(obj, 1), "ACME Corp")

        self.acc.set_field(obj, 0, "dev-002")
        self.acc.set_field(obj, 1, "NewCorp")
        self.assertEqual(obj.deviceId, "dev-002")
        self.assertEqual(obj.manufacturer, "NewCorp")


# ================================================================
# 12. NetworkDevice 访问器测试
# ================================================================

class TestNetworkDeviceAccessor(unittest.TestCase):
    def setUp(self):
        self.acc = NetworkDeviceAccessor()

    def test_field_count(self):
        self.assertEqual(self.acc.field_count(), 3)

    def test_get_field(self):
        obj = NetworkDevice()
        obj.ipAddress = "192.168.1.1"
        obj.macAddress = "AA:BB:CC:DD:EE:FF"
        obj.port = 8080

        self.assertEqual(self.acc.get_field(obj, 0), "192.168.1.1")
        self.assertEqual(self.acc.get_field(obj, 1), "AA:BB:CC:DD:EE:FF")
        self.assertEqual(self.acc.get_field(obj, 2), 8080)

    def test_set_field(self):
        obj = NetworkDevice()
        self.acc.set_field(obj, 0, "10.0.0.1")
        self.acc.set_field(obj, 1, "00:11:22:33:44:55")
        self.acc.set_field(obj, 2, 443)

        self.assertEqual(obj.ipAddress, "10.0.0.1")
        self.assertEqual(obj.macAddress, "00:11:22:33:44:55")
        self.assertEqual(obj.port, 443)

    def test_port_boundary(self):
        obj = NetworkDevice()
        self.acc.set_field(obj, 2, 0)
        self.assertEqual(obj.port, 0)
        self.acc.set_field(obj, 2, 65535)
        self.assertEqual(obj.port, 65535)


# ================================================================
# 13. TemplateContainer 访问器测试
# ================================================================

class TestTemplateContainerAccessor(unittest.TestCase):
    def setUp(self):
        self.acc = TemplateContainerAccessor()

    def test_field_count(self):
        self.assertEqual(self.acc.field_count(), 10)

    def test_get_set_string_fields(self):
        obj = TemplateContainer()
        obj.s = "hello"
        obj.u8s = "world"

        self.assertEqual(self.acc.get_field(obj, 0), "hello")
        self.assertEqual(self.acc.get_field(obj, 1), "world")

        self.acc.set_field(obj, 0, "updated")
        self.acc.set_field(obj, 1, "changed")
        self.assertEqual(obj.s, "updated")
        self.assertEqual(obj.u8s, "changed")

    def test_set_vec(self):
        obj = TemplateContainer()
        expected = [1, 2, 3]
        self.acc.set_field(obj, 2, expected)
        self.assertEqual(obj.vec, [1, 2, 3])
        self.assertEqual(self.acc.get_field(obj, 2), [1, 2, 3])

    def test_set_deq(self):
        obj = TemplateContainer()
        expected = [1.1, 2.2, 3.3]
        self.acc.set_field(obj, 3, expected)
        self.assertEqual(obj.deq, [1.1, 2.2, 3.3])
        self.assertEqual(self.acc.get_field(obj, 3), [1.1, 2.2, 3.3])

    def test_set_lst(self):
        obj = TemplateContainer()
        expected = ["a", "b", "c"]
        self.acc.set_field(obj, 4, expected)
        self.assertEqual(obj.lst, ["a", "b", "c"])

    def test_set_map(self):
        obj = TemplateContainer()
        expected = {1: "one", 2: "two"}
        self.acc.set_field(obj, 8, expected)
        self.assertEqual(obj.intStringMap, {1: "one", 2: "two"})

    def test_nil_container_fields(self):
        obj = TemplateContainer()
        self.assertIsNone(self.acc.get_field(obj, 2))  # vec
        self.assertIsNone(self.acc.get_field(obj, 5))  # shortForwardList
        self.assertIsNone(self.acc.get_field(obj, 6))  # uintSet


# ================================================================
# 14. PointerContainer 访问器测试
# ================================================================

class TestPointerContainerAccessor(unittest.TestCase):
    def setUp(self):
        self.acc = PointerContainerAccessor()

    def test_field_count(self):
        self.assertEqual(self.acc.field_count(), 3)

    def test_set_raw_ptr(self):
        obj = PointerContainer()
        self.acc.set_field(obj, 0, 42)
        self.assertEqual(obj.raw_ptr, 42)
        self.assertEqual(self.acc.get_field(obj, 0), 42)

    def test_set_shared_ptr_int(self):
        obj = PointerContainer()
        self.acc.set_field(obj, 1, 100)
        self.assertEqual(obj.shared_ptr_int, 100)
        self.assertEqual(self.acc.get_field(obj, 1), 100)

    def test_set_unique_ptr_int(self):
        obj = PointerContainer()
        self.acc.set_field(obj, 2, 200)
        self.assertEqual(obj.unique_ptr_int, 200)
        self.assertEqual(self.acc.get_field(obj, 2), 200)


# ================================================================
# 15. ComplexTemplateNesting 访问器测试
# ================================================================

class TestComplexTemplateNestingAccessor(unittest.TestCase):
    def setUp(self):
        self.acc = ComplexTemplateNestingAccessor()

    def test_field_count(self):
        self.assertEqual(self.acc.field_count(), 4)

    def test_set_nested_vectors(self):
        obj = ComplexTemplateNesting()
        expected = [[[1, 2], [3]], [[4, 5, 6]]]
        self.acc.set_field(obj, 0, expected)
        self.assertEqual(obj.nestedVectors, expected)
        self.assertEqual(self.acc.get_field(obj, 0), expected)

    def test_set_array_vectors(self):
        obj = ComplexTemplateNesting()
        expected = [[1.0, 2.0], [3.0, 4.0]]
        self.acc.set_field(obj, 1, expected)
        self.assertEqual(obj.arrayVectors, expected)

    def test_set_map_vectors(self):
        obj = ComplexTemplateNesting()
        expected = {"a": [1, 2], "b": [3, 4]}
        self.acc.set_field(obj, 2, expected)
        self.assertEqual(obj.mapVectors, expected)

    def test_set_set_vecs(self):
        obj = ComplexTemplateNesting()
        expected = [[1, 2], [3, 4]]
        self.acc.set_field(obj, 3, expected)
        self.assertEqual(obj.setVecs, expected)


# ================================================================
# 16. TemplateAndPointer 访问器测试
# ================================================================

class TestTemplateAndPointerAccessor(unittest.TestCase):
    def setUp(self):
        self.acc = TemplateAndPointerAccessor()

    def test_field_count(self):
        self.assertEqual(self.acc.field_count(), 2)

    def test_set_v_raw_ptr(self):
        obj = TemplateAndPointer()
        expected = [1, 2, 3]
        self.acc.set_field(obj, 0, expected)
        self.assertEqual(obj.v_raw_ptr, [1, 2, 3])
        self.assertEqual(self.acc.get_field(obj, 0), [1, 2, 3])

    def test_set_m_str_shared_ptr(self):
        obj = TemplateAndPointer()
        expected = {"key1": 100, "key2": 200}
        self.acc.set_field(obj, 1, expected)
        self.assertEqual(obj.m_str_shared_ptr, {"key1": 100, "key2": 200})
        self.assertEqual(self.acc.get_field(obj, 1), {"key1": 100, "key2": 200})


# ================================================================
# 17. SpoiAccessorRegistry 测试
# ================================================================

class TestSpoiAccessorRegistry(unittest.TestCase):
    def test_contains_all_types(self):
        expected_types = [
            "MousePosition", "MQTT", "Test", "AllBasicTypes", "Child",
            "PointerDemo", "ShadowTestData", "Device", "NetworkDevice",
            "TemplateContainer", "PointerContainer", "ComplexTemplateNesting", "TemplateAndPointer",
        ]
        self.assertEqual(len(SpoiAccessorRegistry), len(expected_types))
        for type_name in expected_types:
            self.assertIn(type_name, SpoiAccessorRegistry)

    def test_get_via_name(self):
        acc = SpoiAccessorRegistry["MousePosition"]
        self.assertEqual(acc.field_count(), 2)

        acc = SpoiAccessorRegistry["Test"]
        self.assertEqual(acc.field_count(), 7)

        acc = SpoiAccessorRegistry["AllBasicTypes"]
        self.assertEqual(acc.field_count(), 15)

    def test_unknown_type(self):
        self.assertNotIn("NonExistentType", SpoiAccessorRegistry)

    def test_empty_string_lookup(self):
        self.assertNotIn("", SpoiAccessorRegistry)

    def test_registry_driven_get_set(self):
        acc = SpoiAccessorRegistry["MousePosition"]
        obj = MousePosition()
        acc.set_field(obj, 0, 42)
        acc.set_field(obj, 1, 84)
        self.assertEqual(obj.x, 42)
        self.assertEqual(obj.y, 84)
        self.assertEqual(acc.get_field(obj, 0), 42)
        self.assertEqual(acc.get_field(obj, 1), 84)

    def test_registry_driven_mqtt(self):
        acc = SpoiAccessorRegistry["MQTT"]
        obj = MQTT()
        acc.set_field(obj, 0, "broker.local")
        acc.set_field(obj, 1, "dev")
        self.assertEqual(obj.host, "broker.local")
        self.assertEqual(obj.user, "dev")
        self.assertEqual(acc.get_field(obj, 0), "broker.local")
        self.assertEqual(acc.get_field(obj, 1), "dev")

    def test_all_types_field_count_positive(self):
        for name, acc in SpoiAccessorRegistry.items():
            self.assertGreater(acc.field_count(), 0,
                               f"Registry {name}.field_count() should be > 0")


# ================================================================
# 18. 刁钻跨类型测试
# ================================================================

class TestCrossTypeTricky(unittest.TestCase):
    def test_float_int_conversion(self):
        """Python 中 float 和 int 可以互转"""
        acc = AllBasicTypesAccessor()
        obj = AllBasicTypes()

        # f32 字段接受 int（Python 是动态类型，存什么就是什么）
        acc.set_field(obj, 9, 3)
        self.assertEqual(obj.f, 3)
        self.assertEqual(acc.get_field(obj, 9), 3)

        # f32 字段接受 float
        acc.set_field(obj, 9, 3.14)
        self.assertAlmostEqual(obj.f, 3.14, places=5)
        self.assertIsInstance(acc.get_field(obj, 9), float)

        # f64 字段接受 int
        acc.set_field(obj, 10, 5)
        self.assertEqual(obj.d, 5)

    def test_bool_from_int(self):
        """Python 中 int 可以赋值给 bool 字段"""
        acc = AllBasicTypesAccessor()
        obj = AllBasicTypes()

        acc.set_field(obj, 0, 1)
        self.assertEqual(obj.b, 1)  # Python 中 1 == True
        self.assertTrue(obj.b)

        acc.set_field(obj, 0, 0)
        self.assertEqual(obj.b, 0)
        self.assertFalse(obj.b)

    def test_large_string_utf8(self):
        """大量 UTF-8 字符"""
        s = "测试" * 5000
        data = make_typed_value(TypeId.STRING, s.encode('utf-8'))
        result = deserialize_value(data)
        self.assertEqual(result, s)
        self.assertEqual(len(result), len(s))

    def test_deserialize_many_cycles(self):
        """大量重复序列化/反序列化"""
        for i in range(1000):
            data = make_typed_value(TypeId.I32, struct.pack('<i', i))
            self.assertEqual(deserialize_value(data), i)

    def test_deserialize_many_floats(self):
        """大量浮点数序列化/反序列化"""
        for i in range(1000):
            val = i * 0.001
            data = make_typed_value(TypeId.F64, struct.pack('<d', val))
            result = deserialize_value(data)
            self.assertAlmostEqual(result, val, places=10)

    def test_cross_struct_using_wrong_accessor(self):
        """用 MousePosition 的 accessor 操作 MQTT 对象 — 因缺少属性报错"""
        acc = MousePositionAccessor()
        obj = MQTT(host="localhost", user="admin", pwd="secret")

        # Python 鸭子类型 — MQTT 没有 x 属性，所以会报 AttributeError
        with self.assertRaises(AttributeError):
            acc.get_field(obj, 0)

    def test_set_field_on_plain_object(self):
        """对普通 Python 对象设置属性"""
        acc = MousePositionAccessor()

        class PlainObj:
            pass

        obj = PlainObj()
        acc.set_field(obj, 0, 42)
        self.assertEqual(acc.get_field(obj, 0), 42)
        self.assertEqual(obj.x, 42)

    def test_all_basic_types_full_round_trip(self):
        """AllBasicTypes 全部字段 round-trip"""
        acc = AllBasicTypesAccessor()
        obj = AllBasicTypes()

        values = [
            True,           # 0: b
            -100,           # 1: i8_v
            200,            # 2: u8_v
            -30000,         # 3: i16_v
            60000,          # 4: u16_v
            -2000000000,    # 5: i32_v
            4000000000,     # 6: u32_v
            -9000000000000, # 7: i64_v
            18000000000000, # 8: u64_v
            1.23,           # 9: f
            4.567,          # 10: d
            65,             # 11: c
            66,             # 12: c8
            0x4e2d,         # 13: c16
            0x1f600,        # 14: c32
        ]

        for i, v in enumerate(values):
            acc.set_field(obj, i, v)

        for i, v in enumerate(values):
            got = acc.get_field(obj, i)
            if isinstance(v, float):
                self.assertAlmostEqual(got, v, places=5,
                    msg=f"field {i}: expected ~{v}, got {got}")
            else:
                self.assertEqual(got, v,
                    msg=f"field {i}: expected {v}, got {got}")

    def test_i32_overflow(self):
        """Python 中 int 没有溢出，但验证大值可以正确设置"""
        acc = MousePositionAccessor()
        obj = MousePosition()
        big_val = 2**31 - 1
        acc.set_field(obj, 0, big_val)
        self.assertEqual(obj.x, big_val)
        self.assertEqual(acc.get_field(obj, 0), big_val)

    def test_empty_string_null_byte(self):
        """空字符串中包含 null 字节"""
        data = make_typed_value(TypeId.STRING, b"\x00")
        result = deserialize_value(data)
        self.assertEqual(result, "\x00")

    def test_chinese_emoji_string(self):
        """中文和 emoji 字符串"""
        s = "中文测试 🎉🎊🎃 日本語テスト 한국어"
        data = make_typed_value(TypeId.STRING, s.encode('utf-8'))
        result = deserialize_value(data)
        self.assertEqual(result, s)


if __name__ == '__main__':
    unittest.main(verbosity=2)