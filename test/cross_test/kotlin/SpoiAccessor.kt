// ============================================================
// SPOI Accessor — Kotlin 类型特化访问器（自动生成）
// 由 sp-gen spoi-kotlin-accessor 从 C++ 元数据生成
// 替代反射机制，直接通过字段索引访问/设置值
// ============================================================

import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.nio.charset.StandardCharsets

// ============================================================
// 基本类型 ID（与 C++ E_type 枚举值一致）
// ============================================================

object TypeId {
    const val U8: Long     = 26L
    const val U16: Long    = 27L
    const val U32: Long    = 28L
    const val U64: Long    = 29L
    const val I8: Long     = 30L
    const val I16: Long    = 31L
    const val I32: Long    = 32L
    const val I64: Long    = 33L
    const val F32: Long    = 34L
    const val F64: Long    = 35L
    const val STRING: Long = 9L
    const val BOOL: Long   = 40L
}

// ============================================================
// SpoiAccessor — 类型特化访问器接口
// ============================================================

interface SpoiAccessor {
    fun fieldCount(): Int
    fun getField(obj: Any, idx: Int): Any?
    fun setField(obj: Any, idx: Int, value: Any?)
}

// ============================================================
// DeserializeValue — 通用值反序列化（基于 type_id 前缀）
// 格式: [type_id(u32 LE) + value_bytes]
// ============================================================

object SpoiDeserializer {
    fun deserializeValue(data: ByteArray): Any? {
        if (data.size < 4) return null
        val typeId = ByteBuffer.wrap(data, 0, 4).order(ByteOrder.LITTLE_ENDIAN).int.toLong() and 0xFFFFFFFFL
        val valueBytes = data.copyOfRange(4, data.size)
        return when (typeId) {
            TypeId.U8     -> if (valueBytes.isNotEmpty()) valueBytes[0].toInt() and 0xFF else 0
            TypeId.U16    -> if (valueBytes.size >= 2) (ByteBuffer.wrap(valueBytes).order(ByteOrder.LITTLE_ENDIAN).short.toInt() and 0xFFFF) else 0
            TypeId.U32    -> if (valueBytes.size >= 4) (ByteBuffer.wrap(valueBytes).order(ByteOrder.LITTLE_ENDIAN).int.toLong() and 0xFFFFFFFFL) else 0L
            TypeId.U64    -> if (valueBytes.size >= 8) ByteBuffer.wrap(valueBytes).order(ByteOrder.LITTLE_ENDIAN).long else 0L
            TypeId.I8     -> if (valueBytes.isNotEmpty()) valueBytes[0] else 0.toByte()
            TypeId.I16    -> if (valueBytes.size >= 2) ByteBuffer.wrap(valueBytes).order(ByteOrder.LITTLE_ENDIAN).short else 0.toShort()
            TypeId.I32    -> if (valueBytes.size >= 4) ByteBuffer.wrap(valueBytes).order(ByteOrder.LITTLE_ENDIAN).int else 0
            TypeId.I64    -> if (valueBytes.size >= 8) ByteBuffer.wrap(valueBytes).order(ByteOrder.LITTLE_ENDIAN).long else 0L
            TypeId.F32    -> if (valueBytes.size >= 4) ByteBuffer.wrap(valueBytes).order(ByteOrder.LITTLE_ENDIAN).float else 0.0f
            TypeId.F64    -> if (valueBytes.size >= 8) ByteBuffer.wrap(valueBytes).order(ByteOrder.LITTLE_ENDIAN).double else 0.0
            TypeId.STRING -> String(valueBytes, StandardCharsets.UTF_8)
            TypeId.BOOL   -> if (valueBytes.isNotEmpty()) valueBytes[0].toInt() != 0 else false
            else          -> valueBytes
        }
    }
}

// ============================================================
// MousePositionAccessor
// ============================================================

class MousePositionAccessor : SpoiAccessor {

    override fun fieldCount(): Int = 2

    override fun getField(obj: Any, idx: Int): Any? {
        val o = obj as MousePosition
        return when (idx) {
            0 -> o.x
            1 -> o.y
            else -> throw IllegalArgumentException("invalid field index for MousePosition: $idx")
        }
    }

    override fun setField(obj: Any, idx: Int, value: Any?) {
        val o = obj as MousePosition
        when (idx) {
            0 -> o.x = (value as? Number)?.toInt() ?: 0
            1 -> o.y = (value as? Number)?.toInt() ?: 0
            else -> throw IllegalArgumentException("invalid field index for MousePosition: $idx")
        }
    }
}

// ============================================================
// MQTTAccessor
// ============================================================

class MQTTAccessor : SpoiAccessor {

    override fun fieldCount(): Int = 3

    override fun getField(obj: Any, idx: Int): Any? {
        val o = obj as MQTT
        return when (idx) {
            0 -> o.host
            1 -> o.user
            2 -> o.pwd
            else -> throw IllegalArgumentException("invalid field index for MQTT: $idx")
        }
    }

    override fun setField(obj: Any, idx: Int, value: Any?) {
        val o = obj as MQTT
        when (idx) {
            0 -> o.host = value?.toString() ?: ""
            1 -> o.user = value?.toString() ?: ""
            2 -> o.pwd = value?.toString() ?: ""
            else -> throw IllegalArgumentException("invalid field index for MQTT: $idx")
        }
    }
}

// ============================================================
// TestAccessor
// ============================================================

class TestAccessor : SpoiAccessor {

    override fun fieldCount(): Int = 7

    override fun getField(obj: Any, idx: Int): Any? {
        val o = obj as Test
        return when (idx) {
            0 -> o.name
            1 -> o.pwd
            2 -> o.gateWay
            3 -> o.mask
            4 -> o.ip
            5 -> o.dns1
            6 -> o.dns2
            else -> throw IllegalArgumentException("invalid field index for Test: $idx")
        }
    }

    override fun setField(obj: Any, idx: Int, value: Any?) {
        val o = obj as Test
        when (idx) {
            0 -> o.name = value?.toString() ?: ""
            1 -> o.pwd = value?.toString() ?: ""
            2 -> o.gateWay = value?.toString() ?: ""
            3 -> o.mask = value?.toString() ?: ""
            4 -> o.ip = value?.toString() ?: ""
            5 -> o.dns1 = value?.toString() ?: ""
            6 -> o.dns2 = value?.toString() ?: ""
            else -> throw IllegalArgumentException("invalid field index for Test: $idx")
        }
    }
}

// ============================================================
// AllBasicTypesAccessor
// ============================================================

class AllBasicTypesAccessor : SpoiAccessor {

    override fun fieldCount(): Int = 15

    override fun getField(obj: Any, idx: Int): Any? {
        val o = obj as AllBasicTypes
        return when (idx) {
            0 -> o.b
            1 -> o.i8_v
            2 -> o.u8_v
            3 -> o.i16_v
            4 -> o.u16_v
            5 -> o.i32_v
            6 -> o.u32_v
            7 -> o.i64_v
            8 -> o.u64_v
            9 -> o.f
            10 -> o.d
            11 -> o.c
            12 -> o.c8
            13 -> o.c16
            14 -> o.c32
            else -> throw IllegalArgumentException("invalid field index for AllBasicTypes: $idx")
        }
    }

    override fun setField(obj: Any, idx: Int, value: Any?) {
        val o = obj as AllBasicTypes
        when (idx) {
            0 -> o.b = value as? Boolean ?: false
            1 -> o.i8_v = (value as? Number)?.toByte() ?: 0
            2 -> o.u8_v = (value as? Number)?.toInt()?.and(0xFF) ?: 0
            3 -> o.i16_v = (value as? Number)?.toShort() ?: 0
            4 -> o.u16_v = (value as? Number)?.toInt()?.and(0xFFFF) ?: 0
            5 -> o.i32_v = (value as? Number)?.toInt() ?: 0
            6 -> o.u32_v = (value as? Number)?.toLong()?.and(0xFFFFFFFFL) ?: 0L
            7 -> o.i64_v = (value as? Number)?.toLong() ?: 0L
            8 -> o.u64_v = (value as? Number)?.toLong() ?: 0L
            9 -> o.f = (value as? Number)?.toFloat() ?: 0.0f
            10 -> o.d = (value as? Number)?.toDouble() ?: 0.0
            11 -> o.c = (value as? Number)?.toInt()?.and(0xFF) ?: 0
            12 -> o.c8 = (value as? Number)?.toInt()?.and(0xFF) ?: 0
            13 -> o.c16 = (value as? Number)?.toInt()?.and(0xFFFF) ?: 0
            14 -> o.c32 = (value as? Number)?.toLong()?.and(0xFFFFFFFFL) ?: 0L
            else -> throw IllegalArgumentException("invalid field index for AllBasicTypes: $idx")
        }
    }
}

// ============================================================
// ChildAccessor
// ============================================================

class ChildAccessor : SpoiAccessor {

    override fun fieldCount(): Int = 1

    override fun getField(obj: Any, idx: Int): Any? {
        val o = obj as Child
        return when (idx) {
            0 -> o.child_field
            else -> throw IllegalArgumentException("invalid field index for Child: $idx")
        }
    }

    override fun setField(obj: Any, idx: Int, value: Any?) {
        val o = obj as Child
        when (idx) {
            0 -> o.child_field = (value as? Number)?.toInt() ?: 0
            else -> throw IllegalArgumentException("invalid field index for Child: $idx")
        }
    }
}

// ============================================================
// PointerDemoAccessor
// ============================================================

class PointerDemoAccessor : SpoiAccessor {

    override fun fieldCount(): Int = 4

    override fun getField(obj: Any, idx: Int): Any? {
        val o = obj as PointerDemo
        return when (idx) {
            0 -> o.rawPtr
            1 -> o.sharedPtr
            2 -> o.uniquePtr
            3 -> o.weakSelf
            else -> throw IllegalArgumentException("invalid field index for PointerDemo: $idx")
        }
    }

    override fun setField(obj: Any, idx: Int, value: Any?) {
        val o = obj as PointerDemo
        when (idx) {
            0 -> o.rawPtr = value
            1 -> o.sharedPtr = value
            2 -> o.uniquePtr = value
            3 -> o.weakSelf = value
            else -> throw IllegalArgumentException("invalid field index for PointerDemo: $idx")
        }
    }
}

// ============================================================
// ShadowTestDataAccessor
// ============================================================

class ShadowTestDataAccessor : SpoiAccessor {

    override fun fieldCount(): Int = 4

    override fun getField(obj: Any, idx: Int): Any? {
        val o = obj as ShadowTestData
        return when (idx) {
            0 -> o.numbers
            1 -> o.items
            2 -> o.optVal
            3 -> o.pos
            else -> throw IllegalArgumentException("invalid field index for ShadowTestData: $idx")
        }
    }

    override fun setField(obj: Any, idx: Int, value: Any?) {
        val o = obj as ShadowTestData
        when (idx) {
            0 -> o.numbers = value
            1 -> o.items = value
            2 -> o.optVal = value
            3 -> o.pos = value
            else -> throw IllegalArgumentException("invalid field index for ShadowTestData: $idx")
        }
    }
}

// ============================================================
// DeviceAccessor
// ============================================================

class DeviceAccessor : SpoiAccessor {

    override fun fieldCount(): Int = 3

    override fun getField(obj: Any, idx: Int): Any? {
        val o = obj as Device
        return when (idx) {
            0 -> o.deviceId
            1 -> o.manufacturer
            2 -> o.lastSeen
            else -> throw IllegalArgumentException("invalid field index for Device: $idx")
        }
    }

    override fun setField(obj: Any, idx: Int, value: Any?) {
        val o = obj as Device
        when (idx) {
            0 -> o.deviceId = value?.toString() ?: ""
            1 -> o.manufacturer = value?.toString() ?: ""
            2 -> o.lastSeen = value
            else -> throw IllegalArgumentException("invalid field index for Device: $idx")
        }
    }
}

// ============================================================
// NetworkDeviceAccessor
// ============================================================

class NetworkDeviceAccessor : SpoiAccessor {

    override fun fieldCount(): Int = 3

    override fun getField(obj: Any, idx: Int): Any? {
        val o = obj as NetworkDevice
        return when (idx) {
            0 -> o.ipAddress
            1 -> o.macAddress
            2 -> o.port
            else -> throw IllegalArgumentException("invalid field index for NetworkDevice: $idx")
        }
    }

    override fun setField(obj: Any, idx: Int, value: Any?) {
        val o = obj as NetworkDevice
        when (idx) {
            0 -> o.ipAddress = value?.toString() ?: ""
            1 -> o.macAddress = value?.toString() ?: ""
            2 -> o.port = (value as? Number)?.toInt()?.and(0xFFFF) ?: 0
            else -> throw IllegalArgumentException("invalid field index for NetworkDevice: $idx")
        }
    }
}

// ============================================================
// TemplateContainerAccessor
// ============================================================

class TemplateContainerAccessor : SpoiAccessor {

    override fun fieldCount(): Int = 10

    override fun getField(obj: Any, idx: Int): Any? {
        val o = obj as TemplateContainer
        return when (idx) {
            0 -> o.s
            1 -> o.u8s
            2 -> o.vec
            3 -> o.deq
            4 -> o.lst
            5 -> o.shortForwardList
            6 -> o.uintSet
            7 -> o.stringHashSet
            8 -> o.intStringMap
            9 -> o.stringFloatHashMap
            else -> throw IllegalArgumentException("invalid field index for TemplateContainer: $idx")
        }
    }

    override fun setField(obj: Any, idx: Int, value: Any?) {
        val o = obj as TemplateContainer
        when (idx) {
            0 -> o.s = value?.toString() ?: ""
            1 -> o.u8s = value?.toString() ?: ""
            2 -> o.vec = value
            3 -> o.deq = value
            4 -> o.lst = value
            5 -> o.shortForwardList = value
            6 -> o.uintSet = value
            7 -> o.stringHashSet = value
            8 -> o.intStringMap = value
            9 -> o.stringFloatHashMap = value
            else -> throw IllegalArgumentException("invalid field index for TemplateContainer: $idx")
        }
    }
}

// ============================================================
// PointerContainerAccessor
// ============================================================

class PointerContainerAccessor : SpoiAccessor {

    override fun fieldCount(): Int = 3

    override fun getField(obj: Any, idx: Int): Any? {
        val o = obj as PointerContainer
        return when (idx) {
            0 -> o.raw_ptr
            1 -> o.shared_ptr_int
            2 -> o.unique_ptr_int
            else -> throw IllegalArgumentException("invalid field index for PointerContainer: $idx")
        }
    }

    override fun setField(obj: Any, idx: Int, value: Any?) {
        val o = obj as PointerContainer
        when (idx) {
            0 -> o.raw_ptr = value
            1 -> o.shared_ptr_int = value
            2 -> o.unique_ptr_int = value
            else -> throw IllegalArgumentException("invalid field index for PointerContainer: $idx")
        }
    }
}

// ============================================================
// ComplexTemplateNestingAccessor
// ============================================================

class ComplexTemplateNestingAccessor : SpoiAccessor {

    override fun fieldCount(): Int = 4

    override fun getField(obj: Any, idx: Int): Any? {
        val o = obj as ComplexTemplateNesting
        return when (idx) {
            0 -> o.nestedVectors
            1 -> o.arrayVectors
            2 -> o.mapVectors
            3 -> o.setVecs
            else -> throw IllegalArgumentException("invalid field index for ComplexTemplateNesting: $idx")
        }
    }

    override fun setField(obj: Any, idx: Int, value: Any?) {
        val o = obj as ComplexTemplateNesting
        when (idx) {
            0 -> o.nestedVectors = value
            1 -> o.arrayVectors = value
            2 -> o.mapVectors = value
            3 -> o.setVecs = value
            else -> throw IllegalArgumentException("invalid field index for ComplexTemplateNesting: $idx")
        }
    }
}

// ============================================================
// TemplateAndPointerAccessor
// ============================================================

class TemplateAndPointerAccessor : SpoiAccessor {

    override fun fieldCount(): Int = 2

    override fun getField(obj: Any, idx: Int): Any? {
        val o = obj as TemplateAndPointer
        return when (idx) {
            0 -> o.v_raw_ptr
            1 -> o.m_str_shared_ptr
            else -> throw IllegalArgumentException("invalid field index for TemplateAndPointer: $idx")
        }
    }

    override fun setField(obj: Any, idx: Int, value: Any?) {
        val o = obj as TemplateAndPointer
        when (idx) {
            0 -> o.v_raw_ptr = value
            1 -> o.m_str_shared_ptr = value
            else -> throw IllegalArgumentException("invalid field index for TemplateAndPointer: $idx")
        }
    }
}

// ============================================================
// SpoiAccessorRegistry — 静态类型注册表
// 替代运行时 Map<String, List<String>>（反射版本）
// ============================================================

object SpoiAccessorRegistry {
    val registry: Map<String, SpoiAccessor> = mapOf(
        "MousePosition" to MousePositionAccessor(),
        "MQTT" to MQTTAccessor(),
        "Test" to TestAccessor(),
        "AllBasicTypes" to AllBasicTypesAccessor(),
        "Child" to ChildAccessor(),
        "PointerDemo" to PointerDemoAccessor(),
        "ShadowTestData" to ShadowTestDataAccessor(),
        "Device" to DeviceAccessor(),
        "NetworkDevice" to NetworkDeviceAccessor(),
        "TemplateContainer" to TemplateContainerAccessor(),
        "PointerContainer" to PointerContainerAccessor(),
        "ComplexTemplateNesting" to ComplexTemplateNestingAccessor(),
        "TemplateAndPointer" to TemplateAndPointerAccessor()
    )
    fun get(typeName: String): SpoiAccessor? = registry[typeName]
}
