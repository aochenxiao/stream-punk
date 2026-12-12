/**
 * SPOI 交叉测试 — Kotlin
 * 测试从 Data.hpp 类型定义生成的访问器代码
 * 覆盖: TypeId 常量、DeserializeValue、访问器 get/set、注册表
 * 刁钻测试: 边界值、异常处理、类型错误、空数据、短数据、容器/指针类型
 *
 * 编译: kotlinc SpoiAccessor.kt TestCrossSpoi.kt -include-runtime -d TestCrossSpoi.jar
 * 运行: kotlin -cp TestCrossSpoi.jar TestCrossSpoiKt
 */

import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.nio.charset.StandardCharsets

// =============================== 数据类（对应 C++ Data.hpp 中的类型） ===============================

class MousePosition(var x: Int = 0, var y: Int = 0)
class MQTT(var host: String = "", var user: String = "", var pwd: String = "")
class Test(var name: String = "", var pwd: String = "", var gateWay: String = "",
           var mask: String = "", var ip: String = "", var dns1: String = "", var dns2: String = "")
class AllBasicTypes(
    var b: Boolean = false, var i8_v: Byte = 0, var u8_v: Int = 0,
    var i16_v: Short = 0, var u16_v: Int = 0, var i32_v: Int = 0,
    var u32_v: Long = 0L, var i64_v: Long = 0L, var u64_v: Long = 0L,
    var f: Float = 0.0f, var d: Double = 0.0,
    var c: Int = 0, var c8: Int = 0, var c16: Int = 0, var c32: Long = 0L
)
class Child(var child_field: Int = 0)
class PointerDemo(var rawPtr: Any? = null, var sharedPtr: Any? = null,
                  var uniquePtr: Any? = null, var weakSelf: Any? = null)
class ShadowTestData(var numbers: Any? = null, var items: Any? = null,
                     var optVal: Any? = null, var pos: Any? = null)
class Device(var deviceId: String = "", var manufacturer: String = "", var lastSeen: Any? = null)
class NetworkDevice(var ipAddress: String = "", var macAddress: String = "", var port: Int = 0)
class TemplateContainer(
    var s: String = "", var u8s: String = "",
    var vec: Any? = null, var deq: Any? = null, var lst: Any? = null,
    var shortForwardList: Any? = null, var uintSet: Any? = null,
    var stringHashSet: Any? = null, var intStringMap: Any? = null,
    var stringFloatHashMap: Any? = null
)
class PointerContainer(var raw_ptr: Any? = null, var shared_ptr_int: Any? = null,
                       var unique_ptr_int: Any? = null)
class ComplexTemplateNesting(var nestedVectors: Any? = null, var arrayVectors: Any? = null,
                             var mapVectors: Any? = null, var setVecs: Any? = null)
class TemplateAndPointer(var v_raw_ptr: Any? = null, var m_str_shared_ptr: Any? = null)

// =============================== 测试基础设施 ===============================

var passed = 0
var failed = 0

fun test(name: String, fn: () -> Unit) {
    try {
        fn()
        passed++
        println("   ✔ $name")
    } catch (e: Throwable) {
        failed++
        println("   ✘ $name")
        println("    ${e::class.simpleName}: ${e.message}")
    }
}

fun assertEqual(actual: Any?, expected: Any?, msg: String? = null) {
    if (actual != expected) {
        throw AssertionError(msg ?: "expected $expected, got $actual")
    }
}

fun assertTrue(v: Boolean, msg: String? = null) {
    if (!v) throw AssertionError(msg ?: "expected true, got false")
}

fun assertFalse(v: Boolean, msg: String? = null) {
    if (v) throw AssertionError(msg ?: "expected false, got true")
}

fun assertNull(v: Any?, msg: String? = null) {
    if (v != null) throw AssertionError(msg ?: "expected null, got $v")
}

fun assertNotNull(v: Any?, msg: String? = null) {
    if (v == null) throw AssertionError(msg ?: "expected non-null, got null")
}

fun assertThrows(fn: () -> Unit, msg: String? = null) {
    try {
        fn()
        throw AssertionError(msg ?: "expected exception, but none thrown")
    } catch (e: AssertionError) {
        throw e
    } catch (e: Throwable) {
        // expected
    }
}

// =============================== 辅助函数 ===============================

/** 构造 [type_id(u32 LE) + value_bytes] 格式的 ByteArray */
fun encodeTypedValue(typeId: Long, valueBytes: ByteArray): ByteArray {
    val buf = ByteBuffer.allocate(4 + valueBytes.size).order(ByteOrder.LITTLE_ENDIAN)
    buf.putInt(typeId.toInt())
    buf.put(valueBytes)
    return buf.array()
}

// =============================== 1. TypeId 常量测试 ===============================

fun testTypeIdConstants() {
    println("\nTypeId 常量")

    test("U8 = 26")     { assertEqual(TypeId.U8, 26L) }
    test("U16 = 27")    { assertEqual(TypeId.U16, 27L) }
    test("U32 = 28")    { assertEqual(TypeId.U32, 28L) }
    test("U64 = 29")    { assertEqual(TypeId.U64, 29L) }
    test("I8 = 30")     { assertEqual(TypeId.I8, 30L) }
    test("I16 = 31")    { assertEqual(TypeId.I16, 31L) }
    test("I32 = 32")    { assertEqual(TypeId.I32, 32L) }
    test("I64 = 33")    { assertEqual(TypeId.I64, 33L) }
    test("F32 = 34")    { assertEqual(TypeId.F32, 34L) }
    test("F64 = 35")    { assertEqual(TypeId.F64, 35L) }
    test("STRING = 9")  { assertEqual(TypeId.STRING, 9L) }
    test("BOOL = 40")   { assertEqual(TypeId.BOOL, 40L) }
}

// =============================== 2. DeserializeValue 基础测试 ===============================

fun testDeserializeBasic() {
    println("\nDeserializeValue 基础")

    test("U8 普通值") {
        val data = encodeTypedValue(TypeId.U8, byteArrayOf(200.toByte()))
        assertEqual(SpoiDeserializer.deserializeValue(data), 200)
    }

    test("U8 最大值") {
        val data = encodeTypedValue(TypeId.U8, byteArrayOf(0xFF.toByte()))
        assertEqual(SpoiDeserializer.deserializeValue(data), 255)
    }

    test("U16 普通值") {
        val buf = ByteBuffer.allocate(2).order(ByteOrder.LITTLE_ENDIAN)
        buf.putShort(1000.toShort())
        val data = encodeTypedValue(TypeId.U16, buf.array())
        assertEqual(SpoiDeserializer.deserializeValue(data), 1000)
    }

    test("U16 最大值") {
        val buf = ByteBuffer.allocate(2).order(ByteOrder.LITTLE_ENDIAN)
        buf.putShort(0xFFFF.toShort())
        val data = encodeTypedValue(TypeId.U16, buf.array())
        assertEqual(SpoiDeserializer.deserializeValue(data), 65535)
    }

    test("U32 普通值") {
        val buf = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN)
        buf.putInt(100000)
        val data = encodeTypedValue(TypeId.U32, buf.array())
        assertEqual(SpoiDeserializer.deserializeValue(data), 100000L)
    }

    test("U32 大值（溢出）") {
        val buf = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN)
        buf.putInt(-1)
        val data = encodeTypedValue(TypeId.U32, buf.array())
        assertEqual(SpoiDeserializer.deserializeValue(data), 4294967295L)
    }

    test("U64 普通值") {
        val buf = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN)
        buf.putLong(9999999999L)
        val data = encodeTypedValue(TypeId.U64, buf.array())
        assertEqual(SpoiDeserializer.deserializeValue(data), 9999999999L)
    }

    test("U64 最大值") {
        val buf = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN)
        buf.putLong(-1L)
        val data = encodeTypedValue(TypeId.U64, buf.array())
        assertEqual(SpoiDeserializer.deserializeValue(data), -1L)
    }

    test("I8 正数") {
        val data = encodeTypedValue(TypeId.I8, byteArrayOf(100.toByte()))
        assertEqual(SpoiDeserializer.deserializeValue(data), 100.toByte())
    }

    test("I8 负数") {
        val data = encodeTypedValue(TypeId.I8, byteArrayOf((-50).toByte()))
        assertEqual(SpoiDeserializer.deserializeValue(data), (-50).toByte())
    }

    test("I16 负数") {
        val buf = ByteBuffer.allocate(2).order(ByteOrder.LITTLE_ENDIAN)
        buf.putShort((-30000).toShort())
        val data = encodeTypedValue(TypeId.I16, buf.array())
        assertEqual(SpoiDeserializer.deserializeValue(data), (-30000).toShort())
    }

    test("I32 负数") {
        val buf = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN)
        buf.putInt(-1000000)
        val data = encodeTypedValue(TypeId.I32, buf.array())
        assertEqual(SpoiDeserializer.deserializeValue(data), -1000000)
    }

    test("I64 负数") {
        val buf = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN)
        buf.putLong(-9999999999L)
        val data = encodeTypedValue(TypeId.I64, buf.array())
        assertEqual(SpoiDeserializer.deserializeValue(data), -9999999999L)
    }

    test("F32 普通值") {
        val buf = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN)
        buf.putFloat(3.14f)
        val data = encodeTypedValue(TypeId.F32, buf.array())
        val result = SpoiDeserializer.deserializeValue(data)
        assertTrue(result is Float)
        assertTrue(Math.abs((result as Float) - 3.14f) < 0.0001f)
    }

    test("F64 普通值") {
        val buf = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN)
        buf.putDouble(2.718281828)
        val data = encodeTypedValue(TypeId.F64, buf.array())
        val result = SpoiDeserializer.deserializeValue(data)
        assertTrue(result is Double)
        assertTrue(Math.abs((result as Double) - 2.718281828) < 0.000000001)
    }

    test("String 普通") {
        val strBytes = "hello world".toByteArray(StandardCharsets.UTF_8)
        val data = encodeTypedValue(TypeId.STRING, strBytes)
        assertEqual(SpoiDeserializer.deserializeValue(data), "hello world")
    }

    test("String 空") {
        val data = encodeTypedValue(TypeId.STRING, ByteArray(0))
        assertEqual(SpoiDeserializer.deserializeValue(data), "")
    }

    test("Bool true") {
        val data = encodeTypedValue(TypeId.BOOL, byteArrayOf(1))
        assertEqual(SpoiDeserializer.deserializeValue(data), true)
    }

    test("Bool false") {
        val data = encodeTypedValue(TypeId.BOOL, byteArrayOf(0))
        assertEqual(SpoiDeserializer.deserializeValue(data), false)
    }
}

// =============================== 3. DeserializeValue 刁钻测试 ===============================

fun testDeserializeTricky() {
    println("\nDeserializeValue 刁钻")

    test("null 数据") {
        // 注意：Kotlin 中 ByteArray 不能为 null，跳过此测试
        // 但可以测试空数组
        val result = SpoiDeserializer.deserializeValue(ByteArray(0))
        assertNull(result)
    }

    test("空数组") {
        assertNull(SpoiDeserializer.deserializeValue(ByteArray(0)))
    }

    test("短数据（< 4字节）") {
        assertNull(SpoiDeserializer.deserializeValue(byteArrayOf(1, 2, 3)))
    }

    test("未知 type_id") {
        val data = encodeTypedValue(9999, byteArrayOf(1, 2, 3))
        val result = SpoiDeserializer.deserializeValue(data)
        assertTrue(result is ByteArray)
        assertEqual((result as ByteArray).size, 3)
    }

    test("type_id=0") {
        val data = encodeTypedValue(0, byteArrayOf(0xAA.toByte(), 0xBB.toByte()))
        val result = SpoiDeserializer.deserializeValue(data)
        assertTrue(result is ByteArray)
        assertEqual((result as ByteArray).size, 2)
    }

    test("I32 最大值") {
        val buf = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN)
        buf.putInt(Int.MAX_VALUE)
        val data = encodeTypedValue(TypeId.I32, buf.array())
        assertEqual(SpoiDeserializer.deserializeValue(data), Int.MAX_VALUE)
    }

    test("I32 最小值") {
        val buf = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN)
        buf.putInt(Int.MIN_VALUE)
        val data = encodeTypedValue(TypeId.I32, buf.array())
        assertEqual(SpoiDeserializer.deserializeValue(data), Int.MIN_VALUE)
    }

    test("I64 最大值") {
        val buf = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN)
        buf.putLong(Long.MAX_VALUE)
        val data = encodeTypedValue(TypeId.I64, buf.array())
        assertEqual(SpoiDeserializer.deserializeValue(data), Long.MAX_VALUE)
    }

    test("I64 最小值") {
        val buf = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN)
        buf.putLong(Long.MIN_VALUE)
        val data = encodeTypedValue(TypeId.I64, buf.array())
        assertEqual(SpoiDeserializer.deserializeValue(data), Long.MIN_VALUE)
    }

    test("F32 NaN") {
        val buf = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN)
        buf.putFloat(Float.NaN)
        val data = encodeTypedValue(TypeId.F32, buf.array())
        val result = SpoiDeserializer.deserializeValue(data)
        assertTrue(result is Float)
        assertTrue((result as Float).isNaN())
    }

    test("F32 +Inf") {
        val buf = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN)
        buf.putFloat(Float.POSITIVE_INFINITY)
        val data = encodeTypedValue(TypeId.F32, buf.array())
        val result = SpoiDeserializer.deserializeValue(data)
        assertTrue(result is Float)
        assertTrue((result as Float).isInfinite() && (result as Float) > 0)
    }

    test("F32 -Inf") {
        val buf = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN)
        buf.putFloat(Float.NEGATIVE_INFINITY)
        val data = encodeTypedValue(TypeId.F32, buf.array())
        val result = SpoiDeserializer.deserializeValue(data)
        assertTrue(result is Float)
        assertTrue((result as Float).isInfinite() && (result as Float) < 0)
    }

    test("F64 NaN") {
        val buf = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN)
        buf.putDouble(Double.NaN)
        val data = encodeTypedValue(TypeId.F64, buf.array())
        val result = SpoiDeserializer.deserializeValue(data)
        assertTrue(result is Double)
        assertTrue((result as Double).isNaN())
    }

    test("F64 +Inf") {
        val buf = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN)
        buf.putDouble(Double.POSITIVE_INFINITY)
        val data = encodeTypedValue(TypeId.F64, buf.array())
        val result = SpoiDeserializer.deserializeValue(data)
        assertTrue(result is Double)
        assertTrue((result as Double).isInfinite() && (result as Double) > 0)
    }

    test("F64 -Inf") {
        val buf = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN)
        buf.putDouble(Double.NEGATIVE_INFINITY)
        val data = encodeTypedValue(TypeId.F64, buf.array())
        val result = SpoiDeserializer.deserializeValue(data)
        assertTrue(result is Double)
        assertTrue((result as Double).isInfinite() && (result as Double) < 0)
    }

    test("F32 负零") {
        val buf = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN)
        buf.putFloat(-0.0f)
        val data = encodeTypedValue(TypeId.F32, buf.array())
        val result = SpoiDeserializer.deserializeValue(data)
        assertTrue(result is Float)
        val bits = java.lang.Float.floatToRawIntBits(result as Float)
        assertEqual(bits, java.lang.Float.floatToRawIntBits(-0.0f))
    }

    test("F64 负零") {
        val buf = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN)
        buf.putDouble(-0.0)
        val data = encodeTypedValue(TypeId.F64, buf.array())
        val result = SpoiDeserializer.deserializeValue(data)
        assertTrue(result is Double)
        val bits = java.lang.Double.doubleToRawLongBits(result as Double)
        assertEqual(bits, java.lang.Double.doubleToRawLongBits(-0.0))
    }

    test("String UTF-8 中文") {
        val strBytes = "你好世界".toByteArray(StandardCharsets.UTF_8)
        val data = encodeTypedValue(TypeId.STRING, strBytes)
        assertEqual(SpoiDeserializer.deserializeValue(data), "你好世界")
    }

    test("String UTF-8 Emoji") {
        val s = "Hello 🎉 World 🌍"
        val strBytes = s.toByteArray(StandardCharsets.UTF_8)
        val data = encodeTypedValue(TypeId.STRING, strBytes)
        assertEqual(SpoiDeserializer.deserializeValue(data), s)
    }

    test("String 含空字节") {
        val bytes = byteArrayOf('a'.toByte(), 0, 'b'.toByte())
        val data = encodeTypedValue(TypeId.STRING, bytes)
        val result = SpoiDeserializer.deserializeValue(data) as String
        assertEqual(result.length, 3)
        assertEqual(result[0].code, 'a'.code)
        assertEqual(result[1].code, 0)
        assertEqual(result[2].code, 'b'.code)
    }

    test("String 特殊字符") {
        val s = "\r\n\t\\\"'<>&"
        val strBytes = s.toByteArray(StandardCharsets.UTF_8)
        val data = encodeTypedValue(TypeId.STRING, strBytes)
        assertEqual(SpoiDeserializer.deserializeValue(data), s)
    }

    test("Bool 非0非1值") {
        var data = encodeTypedValue(TypeId.BOOL, byteArrayOf(0xFF.toByte()))
        assertEqual(SpoiDeserializer.deserializeValue(data), true)
        data = encodeTypedValue(TypeId.BOOL, byteArrayOf(2))
        assertEqual(SpoiDeserializer.deserializeValue(data), true)
    }

    test("U8 valueBytes 为空 → 零值") {
        val data = encodeTypedValue(TypeId.U8, ByteArray(0))
        assertEqual(SpoiDeserializer.deserializeValue(data), 0)
    }

    test("U16 valueBytes 不足 → 零值") {
        val data = encodeTypedValue(TypeId.U16, byteArrayOf(0x01))
        assertEqual(SpoiDeserializer.deserializeValue(data), 0)
    }

    test("I32 valueBytes 不足 → 零值") {
        val data = encodeTypedValue(TypeId.I32, byteArrayOf(0x01))
        assertEqual(SpoiDeserializer.deserializeValue(data), 0)
    }

    test("F64 valueBytes 不足 → 零值") {
        val data = encodeTypedValue(TypeId.F64, byteArrayOf(1, 2, 3, 4))
        assertEqual(SpoiDeserializer.deserializeValue(data), 0.0)
    }

    test("Bool valueBytes 为空 → 零值") {
        val data = encodeTypedValue(TypeId.BOOL, ByteArray(0))
        assertEqual(SpoiDeserializer.deserializeValue(data), false)
    }

    test("I8 valueBytes 为空 → 零值") {
        val data = encodeTypedValue(TypeId.I8, ByteArray(0))
        assertEqual(SpoiDeserializer.deserializeValue(data), 0.toByte())
    }

    test("大量 Deserialize 循环") {
        for (i in 0 until 1000) {
            val buf = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN)
            buf.putInt(i)
            val data = encodeTypedValue(TypeId.I32, buf.array())
            assertEqual(SpoiDeserializer.deserializeValue(data), i)
        }
    }

    test("长字符串") {
        val sb = StringBuilder()
        for (i in 0 until 10000) sb.append(('A' + (i % 26)).toChar())
        val strBytes = sb.toString().toByteArray(StandardCharsets.UTF_8)
        val data = encodeTypedValue(TypeId.STRING, strBytes)
        val result = SpoiDeserializer.deserializeValue(data) as String
        assertEqual(result.length, 10000)
    }
}

// =============================== 4. MousePosition 访问器测试 ===============================

fun testMousePosition() {
    println("\nMousePosition 访问器")
    val acc = MousePositionAccessor()

    test("fieldCount = 2") { assertEqual(acc.fieldCount(), 2) }

    test("getField x") {
        val obj = MousePosition(10, 20)
        assertEqual(acc.getField(obj, 0), 10)
    }

    test("getField y") {
        val obj = MousePosition(10, 20)
        assertEqual(acc.getField(obj, 1), 20)
    }

    test("setField x") {
        val obj = MousePosition()
        acc.setField(obj, 0, 100)
        assertEqual(obj.x, 100)
    }

    test("setField y") {
        val obj = MousePosition()
        acc.setField(obj, 1, 200)
        assertEqual(obj.y, 200)
    }

    // 刁钻
    test("getField 越界索引") {
        assertThrows({ acc.getField(MousePosition(), 99) })
    }

    test("setField 越界索引") {
        assertThrows({ acc.setField(MousePosition(), 99, 0) })
    }

    test("getField 负索引") {
        assertThrows({ acc.getField(MousePosition(), -1) })
    }

    test("setField 错误类型 → 应优雅降级") {
        val obj = MousePosition(5, 10)
        acc.setField(obj, 0, "not a number")
        assertEqual(obj.x, 0) // 应降级为 0
    }

    test("setField null 值 → 应降级") {
        val obj = MousePosition(5, 10)
        acc.setField(obj, 0, null)
        assertEqual(obj.x, 0)
    }

    test("getField 错误对象类型 → ClassCastException") {
        assertThrows({ acc.getField(MQTT("h", "u", "p"), 0) })
    }

    test("setField 错误对象类型 → ClassCastException") {
        assertThrows({ acc.setField(MQTT("h", "u", "p"), 0, 999) })
    }

    test("重复 get/set 100次") {
        val obj = MousePosition()
        for (i in 0 until 100) {
            acc.setField(obj, 0, i)
            acc.setField(obj, 1, i * 2)
            assertEqual(acc.getField(obj, 0), i)
            assertEqual(acc.getField(obj, 1), i * 2)
        }
    }

    test("同一个 accessor 操作多个对象") {
        val obj1 = MousePosition(1, 2)
        val obj2 = MousePosition(10, 20)
        val obj3 = MousePosition(100, 200)

        assertEqual(acc.getField(obj1, 0), 1)
        assertEqual(acc.getField(obj2, 0), 10)
        assertEqual(acc.getField(obj3, 0), 100)

        acc.setField(obj1, 0, 999)
        assertEqual(acc.getField(obj1, 0), 999)
        assertEqual(acc.getField(obj2, 0), 10)  // 不受影响
        assertEqual(acc.getField(obj3, 0), 100) // 不受影响
    }

    test("I32 边界值") {
        val obj = MousePosition()
        acc.setField(obj, 0, Int.MAX_VALUE)
        acc.setField(obj, 1, Int.MIN_VALUE)
        assertEqual(obj.x, Int.MAX_VALUE)
        assertEqual(obj.y, Int.MIN_VALUE)
        assertEqual(acc.getField(obj, 0), Int.MAX_VALUE)
        assertEqual(acc.getField(obj, 1), Int.MIN_VALUE)
    }
}

// =============================== 5. MQTT 访问器测试 ===============================

fun testMQTT() {
    println("\nMQTT 访问器")
    val acc = MQTTAccessor()

    test("fieldCount = 3") { assertEqual(acc.fieldCount(), 3) }

    test("getField host/user/pwd") {
        val obj = MQTT("localhost", "admin", "secret")
        assertEqual(acc.getField(obj, 0), "localhost")
        assertEqual(acc.getField(obj, 1), "admin")
        assertEqual(acc.getField(obj, 2), "secret")
    }

    test("setField 全部字段") {
        val obj = MQTT()
        acc.setField(obj, 0, "mqtt.example.com")
        acc.setField(obj, 1, "user1")
        acc.setField(obj, 2, "pass123")
        assertEqual(obj.host, "mqtt.example.com")
        assertEqual(obj.user, "user1")
        assertEqual(obj.pwd, "pass123")
    }

    // 刁钻
    test("setField 空字符串") {
        val obj = MQTT("test", "test", "test")
        acc.setField(obj, 0, "")
        acc.setField(obj, 1, "")
        acc.setField(obj, 2, "")
        assertEqual(obj.host, "")
        assertEqual(obj.user, "")
        assertEqual(obj.pwd, "")
    }

    test("setField null → 空字符串") {
        val obj = MQTT("test", "test", "test")
        acc.setField(obj, 0, null)
        assertEqual(obj.host, "")
    }

    test("setField UTF-8 中文") {
        val obj = MQTT()
        acc.setField(obj, 0, "中文主机")
        acc.setField(obj, 1, "用户🎉")
        assertEqual(obj.host, "中文主机")
        assertEqual(obj.user, "用户🎉")
    }

    test("setField 乱序") {
        val obj = MQTT()
        acc.setField(obj, 2, "pw")
        acc.setField(obj, 0, "host")
        acc.setField(obj, 1, "usr")
        assertEqual(obj.host, "host")
        assertEqual(obj.user, "usr")
        assertEqual(obj.pwd, "pw")
    }

    test("getField 越界") {
        assertThrows({ acc.getField(MQTT(), 3) })
    }
}

// =============================== 6. Test 访问器测试 ===============================

fun testTestType() {
    println("\nTest 访问器")
    val acc = TestAccessor()

    test("fieldCount = 7") { assertEqual(acc.fieldCount(), 7) }

    test("getField 部分字段") {
        val obj = Test("net1", "pwd1", "192.168.1.1", "255.255.255.0", "192.168.1.100", "8.8.8.8", "8.8.4.4")
        assertEqual(acc.getField(obj, 0), "net1")
        assertEqual(acc.getField(obj, 4), "192.168.1.100")
        assertEqual(acc.getField(obj, 6), "8.8.4.4")
    }

    test("setField 部分字段") {
        val obj = Test()
        acc.setField(obj, 0, "test-net")
        acc.setField(obj, 3, "255.0.0.0")
        acc.setField(obj, 6, "1.1.1.1")
        assertEqual(obj.name, "test-net")
        assertEqual(obj.mask, "255.0.0.0")
        assertEqual(obj.dns2, "1.1.1.1")
    }

    // 刁钻
    test("全部字段 round-trip") {
        val obj = Test()
        val fields = arrayOf("n1", "p1", "g1", "m1", "i1", "D1", "D2")
        for (i in fields.indices) {
            acc.setField(obj, i, fields[i])
        }
        for (i in fields.indices) {
            assertEqual(acc.getField(obj, i), fields[i])
        }
    }

    test("乱序设置") {
        val obj = Test()
        acc.setField(obj, 5, "Dns1_val")
        acc.setField(obj, 0, "name_val")
        acc.setField(obj, 6, "Dns2_val")
        acc.setField(obj, 2, "gw_val")
        assertEqual(obj.name, "name_val")
        assertEqual(obj.gateWay, "gw_val")
        assertEqual(obj.dns1, "Dns1_val")
        assertEqual(obj.dns2, "Dns2_val")
    }
}

// =============================== 7. AllBasicTypes 访问器测试 ===============================

fun testAllBasicTypes() {
    println("\nAllBasicTypes 访问器")
    val acc = AllBasicTypesAccessor()

    test("fieldCount = 15") { assertEqual(acc.fieldCount(), 15) }

    test("getField 全部基本类型") {
        val obj = AllBasicTypes(
            b = true, i8_v = (-1).toByte(), u8_v = 255,
            i16_v = (-32768).toShort(), u16_v = 65535,
            i32_v = -2147483648, u32_v = 4294967295L,
            i64_v = -9223372036854775807L - 1, u64_v = -1L, // max u64
            f = 1.5f, d = 2.718281828,
            c = 65, c8 = 66, c16 = 0x4e2d, c32 = 0x1f600L
        )

        assertEqual(acc.getField(obj, 0), true)
        assertEqual(acc.getField(obj, 1), (-1).toByte())
        assertEqual(acc.getField(obj, 2), 255)
        assertEqual(acc.getField(obj, 5), -2147483648)
        assertEqual(acc.getField(obj, 6), 4294967295L)
        assertEqual(acc.getField(obj, 7), Long.MIN_VALUE)
        assertEqual(acc.getField(obj, 8), -1L) // u64 max
        assertEqual(acc.getField(obj, 9), 1.5f)
        assertEqual(acc.getField(obj, 10), 2.718281828)
        assertEqual(acc.getField(obj, 11), 65)
        assertEqual(acc.getField(obj, 12), 66)
        assertEqual(acc.getField(obj, 13), 0x4e2d)
        assertEqual(acc.getField(obj, 14), 0x1f600L)
    }

    test("setField 基本类型") {
        val obj = AllBasicTypes()
        acc.setField(obj, 0, true)
        acc.setField(obj, 1, (-128).toByte())
        acc.setField(obj, 2, 128)
        acc.setField(obj, 5, 42)
        acc.setField(obj, 9, 3.14f)
        acc.setField(obj, 10, 2.71)
        assertEqual(obj.b, true)
        assertEqual(obj.i8_v, (-128).toByte())
        assertEqual(obj.u8_v, 128)
        assertEqual(obj.i32_v, 42)
        assertTrue(Math.abs(obj.f - 3.14f) < 0.0001f)
        assertTrue(Math.abs(obj.d - 2.71) < 0.000000001)
    }

    // ch 类型测试：ch→Int(0-255), ch8→Int(0-255), ch16→Int(0-65535), ch32→Long(0-4294967295)
    test("ch 类型 setField（0-255）") {
        val obj = AllBasicTypes()
        acc.setField(obj, 11, 65) // 'A'
        assertEqual(obj.c, 65)
        acc.setField(obj, 11, 255)
        assertEqual(obj.c, 255)
    }

    test("ch 类型 getField") {
        val obj = AllBasicTypes()
        obj.c = 65
        assertEqual(acc.getField(obj, 11), 65)
    }

    test("ch8 类型 setField/getField round-trip") {
        val obj = AllBasicTypes()
        acc.setField(obj, 12, 128)
        assertEqual(obj.c8, 128)
        assertEqual(acc.getField(obj, 12), 128)
    }

    test("ch16 类型 setField/getField round-trip") {
        val obj = AllBasicTypes()
        acc.setField(obj, 13, 0x4e2d) // '中'
        assertEqual(obj.c16, 0x4e2d)
        assertEqual(acc.getField(obj, 13), 0x4e2d)
    }

    test("ch32 类型 setField/getField round-trip") {
        val obj = AllBasicTypes()
        acc.setField(obj, 14, 0x1f600L) // '😀'
        assertEqual(obj.c32, 0x1f600L)
        assertEqual(acc.getField(obj, 14), 0x1f600L)
    }

    test("ch 类型越界截断（>255）") {
        val obj = AllBasicTypes()
        acc.setField(obj, 11, 256)
        assertEqual(obj.c, 0) // 256 & 0xFF = 0
    }

    test("ch8 类型越界截断") {
        val obj = AllBasicTypes()
        acc.setField(obj, 12, 300)
        assertEqual(obj.c8, 44) // 300 & 0xFF = 44
    }

    test("ch16 类型越界截断") {
        val obj = AllBasicTypes()
        acc.setField(obj, 13, 65536)
        assertEqual(obj.c16, 0) // 65536 & 0xFFFF = 0
    }

    test("ch32 类型越界截断") {
        val obj = AllBasicTypes()
        acc.setField(obj, 14, 4294967296L)
        assertEqual(obj.c32, 0L) // 4294967296 & 0xFFFFFFFF = 0
    }

    test("ch 类型 setField 错误类型 → 降级为 0") {
        val obj = AllBasicTypes()
        obj.c = 100
        acc.setField(obj, 11, "not a number")
        assertEqual(obj.c, 0)
    }

    test("ch16 类型最大值") {
        val obj = AllBasicTypes()
        acc.setField(obj, 13, 65535)
        assertEqual(obj.c16, 65535)
    }

    test("ch32 类型最大值") {
        val obj = AllBasicTypes()
        acc.setField(obj, 14, 4294967295L)
        assertEqual(obj.c32, 4294967295L)
    }

    test("f32 设置 f64 值") {
        val obj = AllBasicTypes()
        acc.setField(obj, 9, 3.1415926535) // Double
        assertTrue(Math.abs(obj.f - 3.1415926535f) < 0.0001f)
    }

    test("f64 设置 f32 值") {
        val obj = AllBasicTypes()
        acc.setField(obj, 10, 2.71828f) // Float
        assertTrue(Math.abs(obj.d - 2.71828f.toDouble()) < 0.000001)
    }

    test("f32 NaN") {
        val obj = AllBasicTypes()
        acc.setField(obj, 9, Float.NaN)
        assertTrue(obj.f.isNaN())
    }

    test("f64 Inf") {
        val obj = AllBasicTypes()
        acc.setField(obj, 10, Double.POSITIVE_INFINITY)
        assertTrue(obj.d.isInfinite() && obj.d > 0)
    }

    test("f32 设置错误类型") {
        val obj = AllBasicTypes()
        acc.setField(obj, 9, "not a float")
        assertEqual(obj.f, 0.0f) // 应降级为 0
    }

    test("零值测试") {
        val obj = AllBasicTypes()
        assertEqual(acc.getField(obj, 0), false)
        assertEqual(acc.getField(obj, 1), 0.toByte())
        assertEqual(acc.getField(obj, 5), 0)
        assertEqual(acc.getField(obj, 7), 0L)
        assertEqual(acc.getField(obj, 9), 0.0f)
        assertEqual(acc.getField(obj, 10), 0.0)
        assertEqual(acc.getField(obj, 11), 0)  // ch
        assertEqual(acc.getField(obj, 12), 0)  // ch8
        assertEqual(acc.getField(obj, 13), 0)  // ch16
        assertEqual(acc.getField(obj, 14), 0L) // ch32
    }
}

// =============================== 8. Child 访问器测试 ===============================

fun testChild() {
    println("\nChild 访问器")
    val acc = ChildAccessor()

    test("fieldCount = 1") { assertEqual(acc.fieldCount(), 1) }

    test("getField") {
        val obj = Child(999)
        assertEqual(acc.getField(obj, 0), 999)
    }

    test("setField") {
        val obj = Child()
        acc.setField(obj, 0, 777)
        assertEqual(obj.child_field, 777)
    }

    // 刁钻
    test("getField 越界") {
        assertThrows({ acc.getField(Child(), 1) })
    }

    test("getField 负索引") {
        assertThrows({ acc.getField(Child(), -1) })
    }
}

// =============================== 9. Device 访问器测试 ===============================

fun testDevice() {
    println("\nDevice 访问器")
    val acc = DeviceAccessor()

    test("fieldCount = 3") { assertEqual(acc.fieldCount(), 3) }

    test("getField") {
        val obj = Device("dev-001", "ACME Corp", null)
        assertEqual(acc.getField(obj, 0), "dev-001")
        assertEqual(acc.getField(obj, 1), "ACME Corp")
    }

    test("setField") {
        val obj = Device()
        acc.setField(obj, 0, "dev-002")
        acc.setField(obj, 1, "NewCorp")
        assertEqual(obj.deviceId, "dev-002")
        assertEqual(obj.manufacturer, "NewCorp")
    }

    // 刁钻
    test("setField lastSeen（非基本类型）") {
        val obj = Device()
        val ts = "2024-01-01T00:00:00Z"
        acc.setField(obj, 2, ts)
        assertEqual(obj.lastSeen, ts)
    }
}

// =============================== 10. NetworkDevice 访问器测试 ===============================

fun testNetworkDevice() {
    println("\nNetworkDevice 访问器")
    val acc = NetworkDeviceAccessor()

    test("fieldCount = 3") { assertEqual(acc.fieldCount(), 3) }

    test("getField") {
        val obj = NetworkDevice("192.168.1.1", "AA:BB:CC:DD:EE:FF", 8080)
        assertEqual(acc.getField(obj, 0), "192.168.1.1")
        assertEqual(acc.getField(obj, 1), "AA:BB:CC:DD:EE:FF")
        assertEqual(acc.getField(obj, 2), 8080)
    }

    test("setField") {
        val obj = NetworkDevice()
        acc.setField(obj, 0, "10.0.0.1")
        acc.setField(obj, 1, "00:11:22:33:44:55")
        acc.setField(obj, 2, 443)
        assertEqual(obj.ipAddress, "10.0.0.1")
        assertEqual(obj.macAddress, "00:11:22:33:44:55")
        assertEqual(obj.port, 443)
    }

    // 刁钻
    test("u16 边界值") {
        val obj = NetworkDevice()
        acc.setField(obj, 2, 0)
        assertEqual(obj.port, 0)
        acc.setField(obj, 2, 65535)
        assertEqual(obj.port, 65535)
    }
}

// =============================== 11. PointerDemo 访问器测试（刁钻） ===============================

fun testPointerDemo() {
    println("\nPointerDemo 访问器")
    val acc = PointerDemoAccessor()

    test("fieldCount = 4") { assertEqual(acc.fieldCount(), 4) }

    test("getField rawPtr") {
        val obj = PointerDemo(rawPtr = "raw_value")
        assertEqual(acc.getField(obj, 0), "raw_value")
    }

    test("setField rawPtr") {
        val obj = PointerDemo()
        acc.setField(obj, 0, "raw_ptr_value")
        assertEqual(obj.rawPtr, "raw_ptr_value")
    }

    test("setField sharedPtr") {
        val obj = PointerDemo()
        acc.setField(obj, 1, 42)
        assertEqual(obj.sharedPtr, 42)
    }

    test("setField uniquePtr") {
        val obj = PointerDemo()
        acc.setField(obj, 2, "unique_value")
        assertEqual(obj.uniquePtr, "unique_value")
    }

    test("setField weakSelf") {
        val obj = PointerDemo()
        acc.setField(obj, 3, 3.14)
        assertEqual(obj.weakSelf, 3.14)
    }

    // 刁钻：指针字段 set/get round-trip
    test("指针字段全部 round-trip") {
        val obj = PointerDemo()
        val vals = arrayOf<Any?>("raw", 100, "uniq", 2.718)
        for (i in vals.indices) {
            acc.setField(obj, i, vals[i])
        }
        for (i in vals.indices) {
            assertEqual(acc.getField(obj, i), vals[i])
        }
    }
}

// =============================== 12. ShadowTestData 访问器测试（刁钻：容器/optional/嵌套） ===============================

fun testShadowTestData() {
    println("\nShadowTestData 访问器")
    val acc = ShadowTestDataAccessor()

    test("fieldCount = 4") { assertEqual(acc.fieldCount(), 4) }

    test("getField items（map）") {
        val obj = ShadowTestData()
        val items = mapOf(1 to "one")
        obj.items = items
        assertEqual(acc.getField(obj, 1), items)
    }

    test("setField items（map）") {
        val obj = ShadowTestData()
        val items = mapOf(1 to "one")
        acc.setField(obj, 1, items)
        assertEqual(obj.items, items)
    }

    test("getField pos（嵌套结构体）") {
        val obj = ShadowTestData()
        val pos = MousePosition(5, 10)
        obj.pos = pos
        assertEqual(acc.getField(obj, 3), pos)
    }

    test("setField pos（嵌套结构体）") {
        val obj = ShadowTestData()
        val pos = MousePosition(5, 10)
        acc.setField(obj, 3, pos)
        assertEqual(obj.pos, pos)
    }

    // 刁钻：容器类型字段 set/get
    // numbers 是 vector<i32>，理论上应接受 List<Int>
    test("setField numbers（vector<i32>）") {
        val obj = ShadowTestData()
        val nums = listOf(10, 20, 30)
        acc.setField(obj, 0, nums)
        @Suppress("UNCHECKED_CAST")
        val retrieved = obj.numbers as List<Int>
        assertNotNull(retrieved)
        assertEqual(retrieved.size, 3)
        assertEqual(retrieved[0], 10)
        assertEqual(retrieved[1], 20)
        assertEqual(retrieved[2], 30)
        // 通过 GetField 验证 round-trip
        @Suppress("UNCHECKED_CAST")
        val fromGet = acc.getField(obj, 0) as List<Int>
        assertEqual(fromGet.size, 3)
        assertEqual(fromGet[0], 10)
    }

    // 刁钻：optional<i32> 类型
    test("setField optVal（optional<i32>）") {
        val obj = ShadowTestData()
        acc.setField(obj, 2, 42)
        assertEqual(obj.optVal, 42)
        assertEqual(acc.getField(obj, 2), 42)
    }

    // 刁钻：optVal 设置为 null
    test("setField optVal → null") {
        val obj = ShadowTestData()
        obj.optVal = 42
        acc.setField(obj, 2, null)
        assertNull(obj.optVal)
    }
}

// =============================== 13. TemplateContainer 访问器测试（刁钻：全部 STL 容器） ===============================

fun testTemplateContainer() {
    println("\nTemplateContainer 访问器")
    val acc = TemplateContainerAccessor()

    test("fieldCount = 10") { assertEqual(acc.fieldCount(), 10) }

    test("getField s/u8s") {
        val obj = TemplateContainer(s = "hello", u8s = "world")
        assertEqual(acc.getField(obj, 0), "hello")
        assertEqual(acc.getField(obj, 1), "world")
    }

    test("setField s/u8s") {
        val obj = TemplateContainer()
        acc.setField(obj, 0, "updated")
        acc.setField(obj, 1, "changed")
        assertEqual(obj.s, "updated")
        assertEqual(obj.u8s, "changed")
    }

    // 刁钻：容器类型字段
    test("setField vec（vector<int>）") {
        val obj = TemplateContainer()
        val vec = listOf(1, 2, 3)
        acc.setField(obj, 2, vec)
        @Suppress("UNCHECKED_CAST")
        val retrieved = obj.vec as List<Int>
        assertNotNull(retrieved)
        assertEqual(retrieved.size, 3)
        assertEqual(retrieved[0], 1)
        assertEqual(retrieved[1], 2)
        assertEqual(retrieved[2], 3)
        // round-trip via getField
        @Suppress("UNCHECKED_CAST")
        val fromGet = acc.getField(obj, 2) as List<Int>
        assertEqual(fromGet.size, 3)
    }

    test("setField deq（deque<double>）") {
        val obj = TemplateContainer()
        val deq = listOf(1.1, 2.2, 3.3)
        acc.setField(obj, 3, deq)
        @Suppress("UNCHECKED_CAST")
        val retrieved = obj.deq as List<Double>
        assertNotNull(retrieved)
        assertEqual(retrieved.size, 3)
        assertTrue(Math.abs(retrieved[0] - 1.1) < 0.0001)
    }

    test("setField lst（list<string>）") {
        val obj = TemplateContainer()
        val lst = listOf("a", "b", "c")
        acc.setField(obj, 4, lst)
        @Suppress("UNCHECKED_CAST")
        val retrieved = obj.lst as List<String>
        assertNotNull(retrieved)
        assertEqual(retrieved.size, 3)
        assertEqual(retrieved[0], "a")
    }

    test("setField stringHashSet（unordered_set<string>）") {
        val obj = TemplateContainer()
        val set = setOf("x", "y", "z")
        acc.setField(obj, 7, set)
        @Suppress("UNCHECKED_CAST")
        val retrieved = obj.stringHashSet as Set<String>
        assertNotNull(retrieved)
        assertEqual(retrieved.size, 3)
    }

    test("setField intStringMap（map<int, string>）") {
        val obj = TemplateContainer()
        val map = mapOf(1 to "one", 2 to "two")
        acc.setField(obj, 8, map)
        @Suppress("UNCHECKED_CAST")
        val retrieved = obj.intStringMap as Map<Int, String>
        assertNotNull(retrieved)
        assertEqual(retrieved.size, 2)
        assertEqual(retrieved[1], "one")
    }

    // 刁钻：empty containers
    test("setField vec → empty list") {
        val obj = TemplateContainer()
        acc.setField(obj, 2, emptyList<Int>())
        @Suppress("UNCHECKED_CAST")
        val retrieved = obj.vec as List<Int>
        assertNotNull(retrieved)
        assertEqual(retrieved.size, 0)
    }

    test("setField intStringMap → empty map") {
        val obj = TemplateContainer()
        acc.setField(obj, 8, emptyMap<Int, String>())
        @Suppress("UNCHECKED_CAST")
        val retrieved = obj.intStringMap as Map<Int, String>
        assertNotNull(retrieved)
        assertEqual(retrieved.size, 0)
    }

    // 刁钻：forward_list<short> — 单链表
    test("setField shortForwardList（forward_list<short>）") {
        val obj = TemplateContainer()
        val fl = listOf(1.toShort(), 2.toShort(), 3.toShort())
        acc.setField(obj, 5, fl)
        @Suppress("UNCHECKED_CAST")
        val retrieved = obj.shortForwardList as List<Short>
        assertNotNull(retrieved)
        assertEqual(retrieved.size, 3)
        assertEqual(retrieved[0], 1.toShort())
        assertEqual(retrieved[1], 2.toShort())
        assertEqual(retrieved[2], 3.toShort())
    }

    test("setField shortForwardList getField round-trip") {
        val obj = TemplateContainer()
        val fl = listOf((-5).toShort(), 0.toShort(), 5.toShort())
        acc.setField(obj, 5, fl)
        @Suppress("UNCHECKED_CAST")
        val fromGet = acc.getField(obj, 5) as List<Short>
        assertEqual(fromGet.size, 3)
        assertEqual(fromGet[0], (-5).toShort())
    }

    // 刁钻：set<unsigned int> — 有序集合（无符号）
    test("setField uintSet（set<u32>）") {
        val obj = TemplateContainer()
        val s = setOf(100, 200, 300)
        acc.setField(obj, 6, s)
        @Suppress("UNCHECKED_CAST")
        val retrieved = obj.uintSet as Set<Int>
        assertNotNull(retrieved)
        assertEqual(retrieved.size, 3)
        assertTrue(retrieved.contains(100))
        assertTrue(retrieved.contains(200))
        assertTrue(retrieved.contains(300))
    }

    test("setField uintSet getField round-trip") {
        val obj = TemplateContainer()
        val s = setOf(0, 4294967295.toInt()) // u32 min/max → 在 Kotlin Int 中
        acc.setField(obj, 6, s)
        @Suppress("UNCHECKED_CAST")
        val fromGet = acc.getField(obj, 6) as Set<Int>
        assertEqual(fromGet.size, 2)
    }

    test("setField uintSet → empty") {
        val obj = TemplateContainer()
        acc.setField(obj, 6, emptySet<Int>())
        @Suppress("UNCHECKED_CAST")
        val retrieved = obj.uintSet as Set<Int>
        assertNotNull(retrieved)
        assertEqual(retrieved.size, 0)
    }

    // 刁钻：unordered_map<string, float>
    test("setField stringFloatHashMap（unordered_map<string, float>）") {
        val obj = TemplateContainer()
        val map = mapOf("pi" to 3.14f, "e" to 2.718f)
        acc.setField(obj, 9, map)
        @Suppress("UNCHECKED_CAST")
        val retrieved = obj.stringFloatHashMap as Map<String, Float>
        assertNotNull(retrieved)
        assertEqual(retrieved.size, 2)
        assertTrue(Math.abs(retrieved["pi"]!! - 3.14f) < 0.001f)
        assertTrue(Math.abs(retrieved["e"]!! - 2.718f) < 0.001f)
    }

    test("setField stringFloatHashMap getField round-trip") {
        val obj = TemplateContainer()
        val map = mapOf("zero" to 0.0f, "one" to 1.0f)
        acc.setField(obj, 9, map)
        @Suppress("UNCHECKED_CAST")
        val fromGet = acc.getField(obj, 9) as Map<String, Float>
        assertEqual(fromGet.size, 2)
        assertEqual(fromGet["zero"], 0.0f)
    }

    test("setField stringFloatHashMap → empty") {
        val obj = TemplateContainer()
        acc.setField(obj, 9, emptyMap<String, Float>())
        @Suppress("UNCHECKED_CAST")
        val retrieved = obj.stringFloatHashMap as Map<String, Float>
        assertNotNull(retrieved)
        assertEqual(retrieved.size, 0)
    }
}

// =============================== 14. PointerContainer 访问器测试（刁钻：指针类型） ===============================

fun testPointerContainer() {
    println("\nPointerContainer 访问器")
    val acc = PointerContainerAccessor()

    test("fieldCount = 3") { assertEqual(acc.fieldCount(), 3) }

    // 刁钻：int* 类型
    test("setField raw_ptr（int*）") {
        val obj = PointerContainer()
        acc.setField(obj, 0, 42)
        assertEqual(obj.raw_ptr, 42)
        assertEqual(acc.getField(obj, 0), 42)
    }

    // 刁钻：Sptr<int> 类型
    test("setField shared_ptr_int（Sptr<int>）") {
        val obj = PointerContainer()
        acc.setField(obj, 1, 100)
        assertEqual(obj.shared_ptr_int, 100)
        assertEqual(acc.getField(obj, 1), 100)
    }

    // 刁钻：Uptr<int> 类型
    test("setField unique_ptr_int（Uptr<int>）") {
        val obj = PointerContainer()
        acc.setField(obj, 2, 200)
        assertEqual(obj.unique_ptr_int, 200)
        assertEqual(acc.getField(obj, 2), 200)
    }

    // 刁钻：指针字段设置 null
    test("setField raw_ptr → null") {
        val obj = PointerContainer()
        obj.raw_ptr = 42
        acc.setField(obj, 0, null)
        assertNull(obj.raw_ptr)
    }
}

// =============================== 15. ComplexTemplateNesting 访问器测试（刁钻：嵌套容器） ===============================

fun testComplexTemplateNesting() {
    println("\nComplexTemplateNesting 访问器")
    val acc = ComplexTemplateNestingAccessor()

    test("fieldCount = 4") { assertEqual(acc.fieldCount(), 4) }

    // 刁钻：vector<vector<vector<u64>>>
    test("setField nestedVectors（嵌套向量）") {
        val obj = ComplexTemplateNesting()
        val nested: List<List<List<Long>>> = listOf(
            listOf(listOf(1L, 2L), listOf(3L)),
            listOf(listOf(4L, 5L, 6L))
        )
        acc.setField(obj, 0, nested)
        @Suppress("UNCHECKED_CAST")
        val retrieved = obj.nestedVectors as List<List<List<Long>>>
        assertNotNull(retrieved)
        assertEqual(retrieved.size, 2)
        assertEqual(retrieved[0][0][0], 1L)
        assertEqual(retrieved[1][0][2], 6L)
    }

    // 刁钻：vector<vector<f32>>
    test("setField arrayVectors（vector<vector<f32>>）") {
        val obj = ComplexTemplateNesting()
        val arr: List<List<Float>> = listOf(
            listOf(1.0f, 2.0f),
            listOf(3.0f, 4.0f)
        )
        acc.setField(obj, 1, arr)
        @Suppress("UNCHECKED_CAST")
        val retrieved = obj.arrayVectors as List<List<Float>>
        assertNotNull(retrieved)
        assertEqual(retrieved.size, 2)
    }

    // 刁钻：map<string, vector<u32>>
    test("setField mapVectors（map<string, vector<u32>>）") {
        val obj = ComplexTemplateNesting()
        val map: Map<String, List<Long>> = mapOf(
            "key1" to listOf(1L, 2L),
            "key2" to listOf(3L, 4L)
        )
        acc.setField(obj, 2, map)
        @Suppress("UNCHECKED_CAST")
        val retrieved = obj.mapVectors as Map<String, List<Long>>
        assertNotNull(retrieved)
        assertEqual(retrieved.size, 2)
        assertEqual(retrieved["key1"]!![0], 1L)
    }

    // 刁钻：set<vector<i64>>
    test("setField setVecs（set<vector<i64>>）") {
        val obj = ComplexTemplateNesting()
        val set: Set<List<Long>> = setOf(
            listOf(1L, 2L),
            listOf(3L, 4L)
        )
        acc.setField(obj, 3, set)
        @Suppress("UNCHECKED_CAST")
        val retrieved = obj.setVecs as Set<List<Long>>
        assertNotNull(retrieved)
        assertEqual(retrieved.size, 2)
    }
}

// =============================== 16. TemplateAndPointer 访问器测试（刁钻：模板+指针） ===============================

fun testTemplateAndPointer() {
    println("\nTemplateAndPointer 访问器")
    val acc = TemplateAndPointerAccessor()

    test("fieldCount = 2") { assertEqual(acc.fieldCount(), 2) }

    // 刁钻：vector<int*>
    test("setField v_raw_ptr（vector<int*>）") {
        val obj = TemplateAndPointer()
        val v = listOf(1, 2, 3)
        acc.setField(obj, 0, v)
        @Suppress("UNCHECKED_CAST")
        val retrieved = obj.v_raw_ptr as List<Int>
        assertNotNull(retrieved)
        assertEqual(retrieved.size, 3)
        assertEqual(retrieved[0], 1)
        // round-trip
        @Suppress("UNCHECKED_CAST")
        val fromGet = acc.getField(obj, 0) as List<Int>
        assertEqual(fromGet.size, 3)
    }

    // 刁钻：map<string, Sptr<int>>
    test("setField m_str_shared_ptr（map<string, Sptr<int>>）") {
        val obj = TemplateAndPointer()
        val m = mapOf("a" to 1, "b" to 2)
        acc.setField(obj, 1, m)
        @Suppress("UNCHECKED_CAST")
        val retrieved = obj.m_str_shared_ptr as Map<String, Int>
        assertNotNull(retrieved)
        assertEqual(retrieved.size, 2)
        assertEqual(retrieved["a"], 1)
    }
}

// =============================== 17. SpoiAccessorRegistry 测试 ===============================

fun testRegistry() {
    println("\nSpoiAccessorRegistry")

    val expectedTypes = arrayOf(
        "MousePosition", "MQTT", "Test", "AllBasicTypes", "Child",
        "PointerDemo", "ShadowTestData", "Device", "NetworkDevice",
        "TemplateContainer", "PointerContainer", "ComplexTemplateNesting", "TemplateAndPointer"
    )

    test("registry 包含全部 13 个类型") {
        assertEqual(SpoiAccessorRegistry.registry.size, 13)
        for (name in expectedTypes) {
            assertNotNull(SpoiAccessorRegistry.get(name), "Registry missing: $name")
        }
    }

    test("registry 按名获取 MousePosition") {
        val acc = SpoiAccessorRegistry.get("MousePosition")
        assertNotNull(acc)
        assertEqual(acc!!.fieldCount(), 2)
    }

    test("registry 按名获取 Test") {
        val acc = SpoiAccessorRegistry.get("Test")
        assertNotNull(acc)
        assertEqual(acc!!.fieldCount(), 7)
    }

    test("registry 按名获取 AllBasicTypes") {
        val acc = SpoiAccessorRegistry.get("AllBasicTypes")
        assertNotNull(acc)
        assertEqual(acc!!.fieldCount(), 15)
    }

    test("registry 未知类型返回 null") {
        assertNull(SpoiAccessorRegistry.get("NonExistentType"))
    }

    test("registry 空字符串返回 null") {
        assertNull(SpoiAccessorRegistry.get(""))
    }

    test("registry 驱动 get/set") {
        val acc = SpoiAccessorRegistry.get("MousePosition")!!
        val obj = MousePosition()
        acc.setField(obj, 0, 42)
        acc.setField(obj, 1, 84)
        assertEqual(obj.x, 42)
        assertEqual(obj.y, 84)
        assertEqual(acc.getField(obj, 0), 42)
        assertEqual(acc.getField(obj, 1), 84)
    }

    test("registry 驱动 MQTT") {
        val acc = SpoiAccessorRegistry.get("MQTT")!!
        val obj = MQTT()
        acc.setField(obj, 0, "broker.local")
        acc.setField(obj, 1, "dev")
        assertEqual(obj.host, "broker.local")
        assertEqual(obj.user, "dev")
    }

    test("registry 所有类型 FieldCount > 0") {
        for ((name, entry) in SpoiAccessorRegistry.registry) {
            assertTrue(entry.fieldCount() > 0, "$name.fieldCount() = ${entry.fieldCount()}")
        }
    }
}

// =============================== 18. 跨类型/边界刁钻测试 ===============================

fun testCrossTypeTricky() {
    println("\n跨类型刁钻测试")

    test("Deserialize type mismatch（i32→f64 断言失败）") {
        val buf = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN)
        buf.putInt(100)
        val data = encodeTypedValue(TypeId.I32, buf.array())
        val result = SpoiDeserializer.deserializeValue(data)
        assertFalse(result is Double)
        assertTrue(result is Int)
        assertEqual(result as Int, 100)
    }

    test("Deserialize 后类型安全") {
        // i32 不应该被当成 String
        val buf = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN)
        buf.putInt(42)
        val data = encodeTypedValue(TypeId.I32, buf.array())
        val result = SpoiDeserializer.deserializeValue(data)
        assertFalse(result is String)
    }

    test("u32 不应该是 Int") {
        val buf = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN)
        buf.putInt(100)
        val data = encodeTypedValue(TypeId.U32, buf.array())
        val result = SpoiDeserializer.deserializeValue(data)
        assertTrue(result is Long) // u32 → Long（无符号）
    }

    test("String 不应该是 ByteArray") {
        val strBytes = "test".toByteArray(StandardCharsets.UTF_8)
        val data = encodeTypedValue(TypeId.STRING, strBytes)
        val result = SpoiDeserializer.deserializeValue(data)
        assertTrue(result is String)
    }

    // 刁钻：i8 最大值 127
    test("I8 最大值") {
        val data = encodeTypedValue(TypeId.I8, byteArrayOf(127.toByte()))
        assertEqual(SpoiDeserializer.deserializeValue(data), 127.toByte())
    }

    // 刁钻：i8 最小值 -128
    test("I8 最小值") {
        val data = encodeTypedValue(TypeId.I8, byteArrayOf(0x80.toByte()))
        assertEqual(SpoiDeserializer.deserializeValue(data), (-128).toByte())
    }

    // 刁钻：i16 最大值
    test("I16 最大值") {
        val buf = ByteBuffer.allocate(2).order(ByteOrder.LITTLE_ENDIAN)
        buf.putShort(32767.toShort())
        val data = encodeTypedValue(TypeId.I16, buf.array())
        assertEqual(SpoiDeserializer.deserializeValue(data), 32767.toShort())
    }

    // 刁钻：i16 最小值
    test("I16 最小值") {
        val buf = ByteBuffer.allocate(2).order(ByteOrder.LITTLE_ENDIAN)
        buf.putShort(0x8000.toShort())
        val data = encodeTypedValue(TypeId.I16, buf.array())
        assertEqual(SpoiDeserializer.deserializeValue(data), (-32768).toShort())
    }

    // 刁钻：F32 最大值
    test("F32 最大值") {
        val buf = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN)
        buf.putFloat(Float.MAX_VALUE)
        val data = encodeTypedValue(TypeId.F32, buf.array())
        assertEqual(SpoiDeserializer.deserializeValue(data), Float.MAX_VALUE)
    }

    // 刁钻：F32 最小正数
    test("F32 最小正数") {
        val buf = ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN)
        buf.putFloat(Float.MIN_VALUE)
        val data = encodeTypedValue(TypeId.F32, buf.array())
        assertEqual(SpoiDeserializer.deserializeValue(data), Float.MIN_VALUE)
    }

    // 刁钻：F64 最大值
    test("F64 最大值") {
        val buf = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN)
        buf.putDouble(Double.MAX_VALUE)
        val data = encodeTypedValue(TypeId.F64, buf.array())
        assertEqual(SpoiDeserializer.deserializeValue(data), Double.MAX_VALUE)
    }

    // 刁钻：F64 最小正数
    test("F64 最小正数") {
        val buf = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN)
        buf.putDouble(Double.MIN_VALUE)
        val data = encodeTypedValue(TypeId.F64, buf.array())
        assertEqual(SpoiDeserializer.deserializeValue(data), Double.MIN_VALUE)
    }
}

// =============================== 19. Kotlin 特有刁钻测试 ===============================

fun testKotlinSpecificTricky() {
    println("\nKotlin 特有刁钻测试")

    // Kotlin nullable 类型安全测试
    test("setField 传入 Kotlin null 到基本类型 → 应降级为零值") {
        val acc = MousePositionAccessor()
        val obj = MousePosition(5, 10)
        acc.setField(obj, 0, null)
        assertEqual(obj.x, 0)
        acc.setField(obj, 1, null)
        assertEqual(obj.y, 0)
    }

    // Kotlin 数字类型转换测试
    test("setField i32 传入 Long → 应截断为 Int") {
        val acc = AllBasicTypesAccessor()
        val obj = AllBasicTypes()
        acc.setField(obj, 5, Long.MAX_VALUE) // 传入 Long 到 i32 字段
        // Kotlin 中 Number.toInt() 会截断
        assertEqual(obj.i32_v, Long.MAX_VALUE.toInt())
    }

    // Kotlin 字符串模板注入测试
    test("setField 字符串含 $ 符号") {
        val acc = MQTTAccessor()
        val obj = MQTT()
        val trickyStr = "\$not_a_var"
        acc.setField(obj, 0, trickyStr)
        assertEqual(obj.host, trickyStr)
    }

    // Kotlin data class 风格测试
    test("setField 使用 Kotlin 集合操作符") {
        val acc = TemplateContainerAccessor()
        val obj = TemplateContainer()
        val list = (1..5).toList()
        acc.setField(obj, 2, list)
        @Suppress("UNCHECKED_CAST")
        val retrieved = obj.vec as List<Int>
        assertEqual(retrieved.size, 5)
        assertEqual(retrieved[0], 1)
        assertEqual(retrieved[4], 5)
    }

    // Kotlin nullable 容器
    test("nullable 容器字段 round-trip") {
        val acc = ShadowTestDataAccessor()
        val obj = ShadowTestData()
        // 先设置值
        val nums = listOf(1, 2, 3)
        acc.setField(obj, 0, nums)
        assertEqual(acc.getField(obj, 0), nums)
        // 再设置为 null
        acc.setField(obj, 0, null)
        assertNull(acc.getField(obj, 0))
    }

    // Kotlin Pair 和 Triple 通过 Any 传递
    test("通过 Any 传递 Pair") {
        val acc = PointerDemoAccessor()
        val obj = PointerDemo()
        val pair = Pair("key", 42)
        acc.setField(obj, 0, pair)
        assertEqual(obj.rawPtr, pair)
        assertEqual(acc.getField(obj, 0), pair)
    }

    // 大量访问器调用压力测试
    test("压力测试：10000 次 set/get") {
        val acc = MousePositionAccessor()
        val obj = MousePosition()
        for (i in 0 until 10000) {
            acc.setField(obj, 0, i)
            assertEqual(acc.getField(obj, 0), i)
        }
    }
}

// =============================== 主入口 ===============================

fun main() {
    println("========================================")
    println("SPOI Kotlin 交叉测试（Data.hpp 类型）")
    println("========================================")

    testTypeIdConstants()
    testDeserializeBasic()
    testDeserializeTricky()
    testMousePosition()
    testMQTT()
    testTestType()
    testAllBasicTypes()
    testChild()
    testDevice()
    testNetworkDevice()
    testPointerDemo()
    testShadowTestData()
    testTemplateContainer()
    testPointerContainer()
    testComplexTemplateNesting()
    testTemplateAndPointer()
    testRegistry()
    testCrossTypeTricky()
    testKotlinSpecificTricky()

    println("\n========================================")
    println("通过: $passed, 失败: $failed")
    println("========================================")
    if (failed > 0) {
        kotlin.system.exitProcess(1)
    }
}