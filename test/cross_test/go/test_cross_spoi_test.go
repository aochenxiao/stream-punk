// ============================================================
// SPOI 交叉测试 — Go
// 测试从 Data.hpp 类型定义生成的访问器代码
// 覆盖: TypeId 常量、DeserializeValue、访问器 get/set、注册表
// 刁钻测试: 边界值、panic恢复、类型错误、空数据、短数据
// ============================================================

package main

import (
	"encoding/binary"
	"math"
	"testing"
)

// =============================== 类型定义 ===============================
// 对应 C++ Data.hpp 中的类型，字段名和类型与元数据一致

type MousePosition struct {
	X int32
	Y int32
}

type MQTT struct {
	Host string
	User string
	Pwd  string
}

type Test struct {
	Name    string
	Pwd     string
	GateWay string
	Mask    string
	Ip      string
	Dns1    string
	Dns2    string
}

type AllBasicTypes struct {
	B    bool
	I8_v  int8
	U8_v  uint8
	I16_v int16
	U16_v uint16
	I32_v int32
	U32_v uint32
	I64_v int64
	U64_v uint64
	F    float32
	D    float64
	C    interface{}
	C8   interface{}
	C16  interface{}
	C32  interface{}
}

type Child struct {
	Child_field int32
}

type PointerDemo struct {
	RawPtr    interface{}
	SharedPtr interface{}
	UniquePtr interface{}
	WeakSelf  interface{}
}

type ShadowTestData struct {
	Numbers interface{}
	Items   interface{}
	OptVal  interface{}
	Pos     interface{}
}

type Device struct {
	DeviceId     string
	Manufacturer string
	LastSeen     interface{}
}

type NetworkDevice struct {
	IpAddress  string
	MacAddress string
	Port       uint16
}

type TemplateContainer struct {
	S                 string
	U8s               string
	Vec               interface{}
	Deq               interface{}
	Lst               interface{}
	ShortForwardList  interface{}
	UintSet           interface{}
	StringHashSet     interface{}
	IntStringMap      interface{}
	StringFloatHashMap interface{}
}

type PointerContainer struct {
	Raw_ptr       interface{}
	Shared_ptr_int interface{}
	Unique_ptr_int interface{}
}

type ComplexTemplateNesting struct {
	NestedVectors interface{}
	ArrayVectors  interface{}
	MapVectors    interface{}
	SetVecs       interface{}
}

type TemplateAndPointer struct {
	V_raw_ptr       interface{}
	M_str_shared_ptr interface{}
}

// =============================== 辅助函数 ===============================

// 构造 type_id(u32 LE) + value_bytes 的字节数组
func makeTypedValue(typeId uint32, valueBytes []byte) []byte {
	data := make([]byte, 4)
	binary.LittleEndian.PutUint32(data, typeId)
	return append(data, valueBytes...)
}

// =============================== 1. TypeId 常量测试 ===============================

func TestTypeIdConstants(t *testing.T) {
	if TypeIdU8 != 26 {
		t.Errorf("TypeIdU8 = %d, want 26", TypeIdU8)
	}
	if TypeIdU16 != 27 {
		t.Errorf("TypeIdU16 = %d, want 27", TypeIdU16)
	}
	if TypeIdU32 != 28 {
		t.Errorf("TypeIdU32 = %d, want 28", TypeIdU32)
	}
	if TypeIdU64 != 29 {
		t.Errorf("TypeIdU64 = %d, want 29", TypeIdU64)
	}
	if TypeIdI8 != 30 {
		t.Errorf("TypeIdI8 = %d, want 30", TypeIdI8)
	}
	if TypeIdI16 != 31 {
		t.Errorf("TypeIdI16 = %d, want 31", TypeIdI16)
	}
	if TypeIdI32 != 32 {
		t.Errorf("TypeIdI32 = %d, want 32", TypeIdI32)
	}
	if TypeIdI64 != 33 {
		t.Errorf("TypeIdI64 = %d, want 33", TypeIdI64)
	}
	if TypeIdF32 != 34 {
		t.Errorf("TypeIdF32 = %d, want 34", TypeIdF32)
	}
	if TypeIdF64 != 35 {
		t.Errorf("TypeIdF64 = %d, want 35", TypeIdF64)
	}
	if TypeIdString != 9 {
		t.Errorf("TypeIdString = %d, want 9", TypeIdString)
	}
	if TypeIdBool != 40 {
		t.Errorf("TypeIdBool = %d, want 40", TypeIdBool)
	}
	if TypeIdCh != 36 {
		t.Errorf("TypeIdCh = %d, want 36", TypeIdCh)
	}
	if TypeIdCh8 != 37 {
		t.Errorf("TypeIdCh8 = %d, want 37", TypeIdCh8)
	}
	if TypeIdCh16 != 38 {
		t.Errorf("TypeIdCh16 = %d, want 38", TypeIdCh16)
	}
	if TypeIdCh32 != 39 {
		t.Errorf("TypeIdCh32 = %d, want 39", TypeIdCh32)
	}
}

// =============================== 2. DeserializeValue 基础测试 ===============================

func TestDeserializeU8(t *testing.T) {
	data := makeTypedValue(TypeIdU8, []byte{42})
	val := DeserializeValue(data)
	if val != uint8(42) {
		t.Errorf("DeserializeValue(u8, 42) = %v(%T), want uint8(42)", val, val)
	}
}

func TestDeserializeI32(t *testing.T) {
	data := makeTypedValue(TypeIdI32, []byte{100, 0, 0, 0})
	val := DeserializeValue(data)
	if val != int32(100) {
		t.Errorf("DeserializeValue(i32, 100) = %v(%T), want int32(100)", val, val)
	}
}

func TestDeserializeI32Negative(t *testing.T) {
	buf := make([]byte, 4)
	binary.LittleEndian.PutUint32(buf, 0xFFFFFFFF) // -1 as uint32
	data := makeTypedValue(TypeIdI32, buf)
	val := DeserializeValue(data)
	if val != int32(-1) {
		t.Errorf("DeserializeValue(i32, -1) = %v(%T), want int32(-1)", val, val)
	}
}

func TestDeserializeF64(t *testing.T) {
	buf := make([]byte, 8)
	binary.LittleEndian.PutUint64(buf, math.Float64bits(3.14))
	data := makeTypedValue(TypeIdF64, buf)
	val := DeserializeValue(data)
	v, ok := val.(float64)
	if !ok {
		t.Fatalf("DeserializeValue(f64, 3.14) type = %T, want float64", val)
	}
	if math.Abs(v-3.14) > 1e-10 {
		t.Errorf("DeserializeValue(f64, 3.14) = %v, diff too large", v)
	}
}

func TestDeserializeF32(t *testing.T) {
	buf := make([]byte, 4)
	binary.LittleEndian.PutUint32(buf, math.Float32bits(1.5))
	data := makeTypedValue(TypeIdF32, buf)
	val := DeserializeValue(data)
	v, ok := val.(float32)
	if !ok {
		t.Fatalf("DeserializeValue(f32, 1.5) type = %T, want float32", val)
	}
	if math.Abs(float64(v-1.5)) > 1e-6 {
		t.Errorf("DeserializeValue(f32, 1.5) = %v, diff too large", v)
	}
}

func TestDeserializeString(t *testing.T) {
	data := makeTypedValue(TypeIdString, []byte("hello"))
	val := DeserializeValue(data)
	if val != "hello" {
		t.Errorf("DeserializeValue(string, 'hello') = %v, want 'hello'", val)
	}
}

func TestDeserializeStringEmpty(t *testing.T) {
	data := makeTypedValue(TypeIdString, []byte{})
	val := DeserializeValue(data)
	if val != "" {
		t.Errorf("DeserializeValue(string, '') = %v, want ''", val)
	}
}

func TestDeserializeBoolTrue(t *testing.T) {
	data := makeTypedValue(TypeIdBool, []byte{1})
	val := DeserializeValue(data)
	if val != true {
		t.Errorf("DeserializeValue(bool, true) = %v, want true", val)
	}
}

func TestDeserializeBoolFalse(t *testing.T) {
	data := makeTypedValue(TypeIdBool, []byte{0})
	val := DeserializeValue(data)
	if val != false {
		t.Errorf("DeserializeValue(bool, false) = %v, want false", val)
	}
}

func TestDeserializeI64(t *testing.T) {
	buf := make([]byte, 8)
	binary.LittleEndian.PutUint64(buf, uint64(int64(12345678901)))
	data := makeTypedValue(TypeIdI64, buf)
	val := DeserializeValue(data)
	if val != int64(12345678901) {
		t.Errorf("DeserializeValue(i64, 12345678901) = %v(%T), want int64(12345678901)", val, val)
	}
}

func TestDeserializeU64(t *testing.T) {
	buf := make([]byte, 8)
	binary.LittleEndian.PutUint64(buf, 18446744073709551615)
	data := makeTypedValue(TypeIdU64, buf)
	val := DeserializeValue(data)
	if val != uint64(18446744073709551615) {
		t.Errorf("DeserializeValue(u64, max) = %v(%T), want uint64(18446744073709551615)", val, val)
	}
}

func TestDeserializeU16(t *testing.T) {
	buf := make([]byte, 2)
	binary.LittleEndian.PutUint16(buf, 65535)
	data := makeTypedValue(TypeIdU16, buf)
	val := DeserializeValue(data)
	if val != uint16(65535) {
		t.Errorf("DeserializeValue(u16, 65535) = %v(%T), want uint16(65535)", val, val)
	}
}

func TestDeserializeU32(t *testing.T) {
	buf := make([]byte, 4)
	binary.LittleEndian.PutUint32(buf, 4294967295)
	data := makeTypedValue(TypeIdU32, buf)
	val := DeserializeValue(data)
	if val != uint32(4294967295) {
		t.Errorf("DeserializeValue(u32, max) = %v(%T), want uint32(4294967295)", val, val)
	}
}

func TestDeserializeI8(t *testing.T) {
	data := makeTypedValue(TypeIdI8, []byte{255}) // -1 as signed
	val := DeserializeValue(data)
	if val != int8(-1) {
		t.Errorf("DeserializeValue(i8, -1) = %v(%T), want int8(-1)", val, val)
	}
}

func TestDeserializeI16(t *testing.T) {
	buf := make([]byte, 2)
	binary.LittleEndian.PutUint16(buf, 0x8000) // -32768 as uint16
	data := makeTypedValue(TypeIdI16, buf)
	val := DeserializeValue(data)
	if val != int16(-32768) {
		t.Errorf("DeserializeValue(i16, -32768) = %v(%T), want int16(-32768)", val, val)
	}
}

// =============================== 3. DeserializeValue 刁钻测试 ===============================

func TestDeserializeShortData(t *testing.T) {
	// 数据不足4字节（连type_id都不完整）
	data := []byte{0x01, 0x02, 0x03}
	val := DeserializeValue(data)
	if val != nil {
		t.Errorf("DeserializeValue(short data) = %v, want nil", val)
	}
}

func TestDeserializeUnknownTypeId(t *testing.T) {
	data := makeTypedValue(9999, []byte{1, 2, 3})
	val := DeserializeValue(data)
	// 未知type_id应该返回原始valueBytes
	b, ok := val.([]byte)
	if !ok {
		t.Errorf("DeserializeValue(unknown typeId) type = %T, want []byte", val)
		return
	}
	if len(b) != 3 || b[0] != 1 || b[1] != 2 || b[2] != 3 {
		t.Errorf("DeserializeValue(unknown typeId) = %v, want [1,2,3]", b)
	}
}

func TestDeserializeZeroTypeId(t *testing.T) {
	// type_id=0 是未知类型
	data := makeTypedValue(0, []byte{0xAA, 0xBB})
	val := DeserializeValue(data)
	b, ok := val.([]byte)
	if !ok {
		t.Errorf("DeserializeValue(typeId=0) type = %T, want []byte", val)
		return
	}
	if len(b) != 2 {
		t.Errorf("DeserializeValue(typeId=0) len = %d, want 2", len(b))
	}
}

func TestDeserializeI64Max(t *testing.T) {
	buf := make([]byte, 8)
	binary.LittleEndian.PutUint64(buf, uint64(math.MaxInt64))
	data := makeTypedValue(TypeIdI64, buf)
	val := DeserializeValue(data)
	if val != int64(math.MaxInt64) {
		t.Errorf("DeserializeValue(i64, MaxInt64) = %v, want %d", val, math.MaxInt64)
	}
}

func TestDeserializeI64Min(t *testing.T) {
	buf := make([]byte, 8)
	binary.LittleEndian.PutUint64(buf, 0x8000000000000000) // MinInt64 as uint64
	data := makeTypedValue(TypeIdI64, buf)
	val := DeserializeValue(data)
	if val != int64(math.MinInt64) {
		t.Errorf("DeserializeValue(i64, MinInt64) = %v, want %d", val, math.MinInt64)
	}
}

func TestDeserializeU64Max(t *testing.T) {
	buf := make([]byte, 8)
	binary.LittleEndian.PutUint64(buf, math.MaxUint64)
	data := makeTypedValue(TypeIdU64, buf)
	val := DeserializeValue(data)
	if val != uint64(math.MaxUint64) {
		t.Errorf("DeserializeValue(u64, MaxUint64) = %v, want %v", val, uint64(math.MaxUint64))
	}
}

func TestDeserializeF32NaN(t *testing.T) {
	buf := make([]byte, 4)
	binary.LittleEndian.PutUint32(buf, math.Float32bits(float32(math.NaN())))
	data := makeTypedValue(TypeIdF32, buf)
	val := DeserializeValue(data)
	v, ok := val.(float32)
	if !ok {
		t.Fatalf("DeserializeValue(f32, NaN) type = %T, want float32", val)
	}
	if !math.IsNaN(float64(v)) {
		t.Errorf("DeserializeValue(f32, NaN) = %v, want NaN", v)
	}
}

func TestDeserializeF64Inf(t *testing.T) {
	buf := make([]byte, 8)
	binary.LittleEndian.PutUint64(buf, math.Float64bits(math.Inf(1)))
	data := makeTypedValue(TypeIdF64, buf)
	val := DeserializeValue(data)
	v, ok := val.(float64)
	if !ok {
		t.Fatalf("DeserializeValue(f64, +Inf) type = %T, want float64", val)
	}
	if !math.IsInf(v, 1) {
		t.Errorf("DeserializeValue(f64, +Inf) = %v, want +Inf", v)
	}
}

func TestDeserializeF64NegInf(t *testing.T) {
	buf := make([]byte, 8)
	binary.LittleEndian.PutUint64(buf, math.Float64bits(math.Inf(-1)))
	data := makeTypedValue(TypeIdF64, buf)
	val := DeserializeValue(data)
	v, ok := val.(float64)
	if !ok {
		t.Fatalf("DeserializeValue(f64, -Inf) type = %T, want float64", val)
	}
	if !math.IsInf(v, -1) {
		t.Errorf("DeserializeValue(f64, -Inf) = %v, want -Inf", v)
	}
}

func TestDeserializeF32NegZero(t *testing.T) {
	// 负零 (-0.0) 在二进制中不同于正零
	buf := make([]byte, 4)
	binary.LittleEndian.PutUint32(buf, 0x80000000) // IEEE 754 negative zero
	data := makeTypedValue(TypeIdF32, buf)
	val := DeserializeValue(data)
	v, ok := val.(float32)
	if !ok {
		t.Fatalf("DeserializeValue(f32, -0.0) type = %T, want float32", val)
	}
	if math.Float32bits(v) != 0x80000000 {
		t.Errorf("DeserializeValue(f32, -0.0) bits = 0x%08x, want 0x80000000", math.Float32bits(v))
	}
}

func TestDeserializeF64NegZero(t *testing.T) {
	buf := make([]byte, 8)
	binary.LittleEndian.PutUint64(buf, 0x8000000000000000) // IEEE 754 negative zero
	data := makeTypedValue(TypeIdF64, buf)
	val := DeserializeValue(data)
	v, ok := val.(float64)
	if !ok {
		t.Fatalf("DeserializeValue(f64, -0.0) type = %T, want float64", val)
	}
	if math.Float64bits(v) != 0x8000000000000000 {
		t.Errorf("DeserializeValue(f64, -0.0) bits = 0x%016x, want 0x8000000000000000", math.Float64bits(v))
	}
}

func TestDeserializeUTF8Chinese(t *testing.T) {
	s := "你好世界"
	data := makeTypedValue(TypeIdString, []byte(s))
	val := DeserializeValue(data)
	if val != "你好世界" {
		t.Errorf("DeserializeValue(string, '你好世界') = %v, want '你好世界'", val)
	}
}

func TestDeserializeUTF8Emoji(t *testing.T) {
	s := "Hello 🎉 World 🌍"
	data := makeTypedValue(TypeIdString, []byte(s))
	val := DeserializeValue(data)
	if val != s {
		t.Errorf("DeserializeValue(string, emoji) = %v, want %q", val, s)
	}
}

func TestDeserializeStringNullByte(t *testing.T) {
	// 字符串中包含空字节
	s := []byte{'a', 0, 'b'}
	data := makeTypedValue(TypeIdString, s)
	val := DeserializeValue(data)
	v, ok := val.(string)
	if !ok {
		t.Fatalf("DeserializeValue(string, null byte) type = %T, want string", val)
	}
	if len(v) != 3 || v[0] != 'a' || v[1] != 0 || v[2] != 'b' {
		t.Errorf("DeserializeValue(string, null byte) = %v, want [a, 0, b]", []byte(v))
	}
}

// 刁钻：u8 deserialize 时 valueBytes 为空，应返回零值
func TestDeserializeU8EmptyValueBytes(t *testing.T) {
	data := makeTypedValue(TypeIdU8, []byte{})
	val := DeserializeValue(data)
	if val != uint8(0) {
		t.Errorf("DeserializeValue(u8, empty) = %v, want uint8(0)", val)
	}
}

// 刁钻：bool deserialize 时 valueBytes 为空，应返回零值
func TestDeserializeBoolEmptyValueBytes(t *testing.T) {
	data := makeTypedValue(TypeIdBool, []byte{})
	val := DeserializeValue(data)
	if val != false {
		t.Errorf("DeserializeValue(bool, empty) = %v, want false", val)
	}
}

// 刁钻：u16 deserialize 时 valueBytes 只有1字节，应返回零值
func TestDeserializeU16ShortValueBytes(t *testing.T) {
	data := makeTypedValue(TypeIdU16, []byte{0x01})
	val := DeserializeValue(data)
	if val != uint16(0) {
		t.Errorf("DeserializeValue(u16, 1 byte) = %v, want uint16(0)", val)
	}
}

// 刁钻：i32 deserialize 时 valueBytes 只有1字节，应返回零值
func TestDeserializeI32ShortValueBytes(t *testing.T) {
	data := makeTypedValue(TypeIdI32, []byte{0x01})
	val := DeserializeValue(data)
	if val != int32(0) {
		t.Errorf("DeserializeValue(i32, 1 byte) = %v, want int32(0)", val)
	}
}

// 刁钻：f64 deserialize 时 valueBytes 不足，应返回零值
func TestDeserializeF64ShortValueBytes(t *testing.T) {
	data := makeTypedValue(TypeIdF64, []byte{1, 2, 3, 4})
	val := DeserializeValue(data)
	if val != float64(0) {
		t.Errorf("DeserializeValue(f64, 4 bytes) = %v, want float64(0)", val)
	}
}

// 刁钻：空数据（0字节）
func TestDeserializeEmptyData(t *testing.T) {
	val := DeserializeValue([]byte{})
	if val != nil {
		t.Errorf("DeserializeValue(empty) = %v, want nil", val)
	}
}

// 刁钻：非常大的数据
func TestDeserializeLargeString(t *testing.T) {
	largeStr := make([]byte, 10000)
	for i := range largeStr {
		largeStr[i] = byte('A' + (i % 26))
	}
	data := makeTypedValue(TypeIdString, largeStr)
	val := DeserializeValue(data)
	v, ok := val.(string)
	if !ok {
		t.Fatalf("DeserializeValue(large string) type = %T, want string", val)
	}
	if len(v) != 10000 {
		t.Errorf("DeserializeValue(large string) len = %d, want 10000", len(v))
	}
}

// =============================== 4. MousePosition 访问器测试 ===============================

func TestMousePositionFieldCount(t *testing.T) {
	acc := MousePositionAccessor{}
	if acc.FieldCount() != 2 {
		t.Errorf("MousePosition.FieldCount() = %d, want 2", acc.FieldCount())
	}
}

func TestMousePositionGetField(t *testing.T) {
	acc := MousePositionAccessor{}
	obj := &MousePosition{X: 10, Y: 20}

	if acc.GetField(obj, 0) != int32(10) {
		t.Errorf("MousePosition.GetField(0) = %v, want 10", acc.GetField(obj, 0))
	}
	if acc.GetField(obj, 1) != int32(20) {
		t.Errorf("MousePosition.GetField(1) = %v, want 20", acc.GetField(obj, 1))
	}
}

func TestMousePositionSetField(t *testing.T) {
	acc := MousePositionAccessor{}
	obj := &MousePosition{}

	acc.SetField(obj, 0, int32(100))
	acc.SetField(obj, 1, int32(200))

	if obj.X != 100 {
		t.Errorf("MousePosition.X = %d, want 100", obj.X)
	}
	if obj.Y != 200 {
		t.Errorf("MousePosition.Y = %d, want 200", obj.Y)
	}
}

// 刁钻：GetField 越界索引
func TestMousePositionGetFieldOutOfBounds(t *testing.T) {
	defer func() {
		r := recover()
		if r == nil {
			t.Error("MousePosition.GetField(99) should panic on out-of-bounds")
		} else {
			t.Logf("MousePosition.GetField(99) panic recovered: %v", r)
		}
	}()
	acc := MousePositionAccessor{}
	obj := &MousePosition{}
	acc.GetField(obj, 99)
}

// 刁钻：SetField 越界索引
func TestMousePositionSetFieldOutOfBounds(t *testing.T) {
	defer func() {
		r := recover()
		if r == nil {
			t.Error("MousePosition.SetField(99, ...) should panic on out-of-bounds")
		} else {
			t.Logf("MousePosition.SetField(99, ...) panic recovered: %v", r)
		}
	}()
	acc := MousePositionAccessor{}
	obj := &MousePosition{}
	acc.SetField(obj, 99, int32(999))
}

// 刁钻：SetField 传入错误类型
func TestMousePositionSetFieldWrongType(t *testing.T) {
	defer func() {
		r := recover()
		if r == nil {
			t.Error("MousePosition.SetField(0, string) should panic on wrong type")
		} else {
			t.Logf("MousePosition.SetField(0, string) panic recovered: %v", r)
		}
	}()
	acc := MousePositionAccessor{}
	obj := &MousePosition{X: 10, Y: 20}
	acc.SetField(obj, 0, "wrong type")
}

// 刁钻：GetField 传入错误结构体类型
func TestMousePositionGetFieldWrongStructType(t *testing.T) {
	defer func() {
		r := recover()
		if r == nil {
			t.Error("MousePosition.GetField on MQTT should panic on wrong type assertion")
		} else {
			t.Logf("MousePosition.GetField on MQTT panic recovered: %v", r)
		}
	}()
	acc := MousePositionAccessor{}
	obj := &MQTT{Host: "localhost", User: "admin", Pwd: "secret"}
	acc.GetField(obj, 0)
}

// 刁钻：SetField 传入错误结构体类型
func TestMousePositionSetFieldWrongStructType(t *testing.T) {
	defer func() {
		r := recover()
		if r == nil {
			t.Error("MousePosition.SetField on MQTT should panic on wrong type assertion")
		} else {
			t.Logf("MousePosition.SetField on MQTT panic recovered: %v", r)
		}
	}()
	acc := MousePositionAccessor{}
	obj := &MQTT{Host: "localhost", User: "admin", Pwd: "secret"}
	acc.SetField(obj, 0, int32(999))
}

// 刁钻：GetField 传入 nil
func TestMousePositionGetFieldNil(t *testing.T) {
	defer func() {
		r := recover()
		if r == nil {
			t.Error("MousePosition.GetField(nil) should panic")
		} else {
			t.Logf("MousePosition.GetField(nil) panic recovered: %v", r)
		}
	}()
	acc := MousePositionAccessor{}
	acc.GetField(nil, 0)
}

// 刁钻：SetField 传入 nil
func TestMousePositionSetFieldNil(t *testing.T) {
	defer func() {
		r := recover()
		if r == nil {
			t.Error("MousePosition.SetField(nil, ...) should panic")
		} else {
			t.Logf("MousePosition.SetField(nil, ...) panic recovered: %v", r)
		}
	}()
	acc := MousePositionAccessor{}
	acc.SetField(nil, 0, int32(999))
}

// 刁钻：SetField 传入 nil 值
func TestMousePositionSetFieldNilValue(t *testing.T) {
	defer func() {
		r := recover()
		if r == nil {
			t.Error("MousePosition.SetField(0, nil) should panic")
		} else {
			t.Logf("MousePosition.SetField(0, nil) panic recovered: %v", r)
		}
	}()
	acc := MousePositionAccessor{}
	obj := &MousePosition{}
	acc.SetField(obj, 0, nil)
}

// =============================== 5. MQTT 访问器测试 ===============================

func TestMQTTFieldCount(t *testing.T) {
	acc := MQTTAccessor{}
	if acc.FieldCount() != 3 {
		t.Errorf("MQTT.FieldCount() = %d, want 3", acc.FieldCount())
	}
}

func TestMQTTGetField(t *testing.T) {
	acc := MQTTAccessor{}
	obj := &MQTT{
		Host: "localhost",
		User: "admin",
		Pwd:  "secret",
	}

	if acc.GetField(obj, 0) != "localhost" {
		t.Errorf("MQTT.GetField(0) = %v", acc.GetField(obj, 0))
	}
	if acc.GetField(obj, 1) != "admin" {
		t.Errorf("MQTT.GetField(1) = %v", acc.GetField(obj, 1))
	}
	if acc.GetField(obj, 2) != "secret" {
		t.Errorf("MQTT.GetField(2) = %v", acc.GetField(obj, 2))
	}
}

func TestMQTTSetField(t *testing.T) {
	acc := MQTTAccessor{}
	obj := &MQTT{}

	acc.SetField(obj, 0, "mqtt.example.com")
	acc.SetField(obj, 1, "user1")
	acc.SetField(obj, 2, "pass123")

	if obj.Host != "mqtt.example.com" {
		t.Errorf("MQTT.Host = %q, want %q", obj.Host, "mqtt.example.com")
	}
	if obj.User != "user1" {
		t.Errorf("MQTT.User = %q, want %q", obj.User, "user1")
	}
	if obj.Pwd != "pass123" {
		t.Errorf("MQTT.Pwd = %q, want %q", obj.Pwd, "pass123")
	}
}

// 刁钻：MQTT SetField 空字符串
func TestMQTTSetFieldEmptyString(t *testing.T) {
	acc := MQTTAccessor{}
	obj := &MQTT{Host: "test", User: "test", Pwd: "test"}

	acc.SetField(obj, 0, "")
	acc.SetField(obj, 1, "")
	acc.SetField(obj, 2, "")

	if obj.Host != "" {
		t.Errorf("MQTT.Host = %q, want empty", obj.Host)
	}
	if obj.User != "" {
		t.Errorf("MQTT.User = %q, want empty", obj.User)
	}
	if obj.Pwd != "" {
		t.Errorf("MQTT.Pwd = %q, want empty", obj.Pwd)
	}
}

// 刁钻：MQTT SetField UTF-8
func TestMQTTSetFieldUTF8(t *testing.T) {
	acc := MQTTAccessor{}
	obj := &MQTT{}

	acc.SetField(obj, 0, "中文主机")
	acc.SetField(obj, 1, "用户🎉")

	if obj.Host != "中文主机" {
		t.Errorf("MQTT.Host = %q, want %q", obj.Host, "中文主机")
	}
	if obj.User != "用户🎉" {
		t.Errorf("MQTT.User = %q, want %q", obj.User, "用户🎉")
	}
}

// =============================== 6. Test 访问器测试 ===============================

func TestTestFieldCount(t *testing.T) {
	acc := TestAccessor{}
	if acc.FieldCount() != 7 {
		t.Errorf("Test.FieldCount() = %d, want 7", acc.FieldCount())
	}
}

func TestTestGetField(t *testing.T) {
	acc := TestAccessor{}
	obj := &Test{
		Name:    "net1",
		Pwd:     "pwd1",
		GateWay: "192.168.1.1",
		Mask:    "255.255.255.0",
		Ip:      "192.168.1.100",
		Dns1:    "8.8.8.8",
		Dns2:    "8.8.4.4",
	}

	if acc.GetField(obj, 0) != "net1" {
		t.Errorf("Test.GetField(0) = %v", acc.GetField(obj, 0))
	}
	if acc.GetField(obj, 4) != "192.168.1.100" {
		t.Errorf("Test.GetField(4) = %v", acc.GetField(obj, 4))
	}
	if acc.GetField(obj, 6) != "8.8.4.4" {
		t.Errorf("Test.GetField(6) = %v", acc.GetField(obj, 6))
	}
}

func TestTestSetField(t *testing.T) {
	acc := TestAccessor{}
	obj := &Test{}

	acc.SetField(obj, 0, "test-net")
	acc.SetField(obj, 3, "255.0.0.0")
	acc.SetField(obj, 6, "1.1.1.1")

	if obj.Name != "test-net" {
		t.Errorf("Test.Name = %q, want %q", obj.Name, "test-net")
	}
	if obj.Mask != "255.0.0.0" {
		t.Errorf("Test.Mask = %q, want %q", obj.Mask, "255.0.0.0")
	}
	if obj.Dns2 != "1.1.1.1" {
		t.Errorf("Test.Dns2 = %q, want %q", obj.Dns2, "1.1.1.1")
	}
}

// 刁钻：Test 全部字段 set/get 遍历
func TestTestAllFieldsRoundTrip(t *testing.T) {
	acc := TestAccessor{}
	obj := &Test{}

	fields := []string{"name1", "pwd1", "gw1", "mask1", "ip1", "Dns1_1", "Dns2_1"}
	for i, f := range fields {
		acc.SetField(obj, i, f)
	}

	for i, f := range fields {
		got := acc.GetField(obj, i)
		if got != f {
			t.Errorf("Test.GetField(%d) = %q, want %q", i, got, f)
		}
	}
}

// 刁钻：Test SetField 乱序设置
func TestTestSetFieldOutOfOrder(t *testing.T) {
	acc := TestAccessor{}
	obj := &Test{}

	// 乱序设置
	acc.SetField(obj, 5, "Dns1_val")
	acc.SetField(obj, 0, "name_val")
	acc.SetField(obj, 6, "Dns2_val")
	acc.SetField(obj, 2, "gw_val")

	if obj.Name != "name_val" {
		t.Errorf("Test.Name = %q, want %q", obj.Name, "name_val")
	}
	if obj.GateWay != "gw_val" {
		t.Errorf("Test.GateWay = %q, want %q", obj.GateWay, "gw_val")
	}
	if obj.Dns1 != "Dns1_val" {
		t.Errorf("Test.Dns1 = %q, want %q", obj.Dns1, "Dns1_val")
	}
	if obj.Dns2 != "Dns2_val" {
		t.Errorf("Test.Dns2 = %q, want %q", obj.Dns2, "Dns2_val")
	}
}

// =============================== 7. AllBasicTypes 访问器测试 ===============================

func TestAllBasicTypesFieldCount(t *testing.T) {
	acc := AllBasicTypesAccessor{}
	if acc.FieldCount() != 15 {
		t.Errorf("AllBasicTypes.FieldCount() = %d, want 15", acc.FieldCount())
	}
}

func TestAllBasicTypesGetField(t *testing.T) {
	acc := AllBasicTypesAccessor{}
	obj := &AllBasicTypes{
		B:    true,
		I8_v:  -1,
		U8_v:  255,
		I16_v: -32768,
		U16_v: 65535,
		I32_v: -2147483648,
		U32_v: 4294967295,
		I64_v: -9223372036854775808,
		U64_v: 18446744073709551615,
		F:    1.5,
		D:    2.718281828,
		C:    uint8(65),
		C8:   uint8(66),
		C16:  uint16(0x4e2d),
		C32:  uint32(0x1f600),
	}

	if acc.GetField(obj, 0) != true {
		t.Errorf("AllBasicTypes.GetField(0) = %v, want true", acc.GetField(obj, 0))
	}
	if acc.GetField(obj, 1) != int8(-1) {
		t.Errorf("AllBasicTypes.GetField(1) = %v, want int8(-1)", acc.GetField(obj, 1))
	}
	if acc.GetField(obj, 2) != uint8(255) {
		t.Errorf("AllBasicTypes.GetField(2) = %v, want uint8(255)", acc.GetField(obj, 2))
	}
	if acc.GetField(obj, 5) != int32(-2147483648) {
		t.Errorf("AllBasicTypes.GetField(5) = %v, want int32(-2147483648)", acc.GetField(obj, 5))
	}
	if acc.GetField(obj, 6) != uint32(4294967295) {
		t.Errorf("AllBasicTypes.GetField(6) = %v, want uint32(4294967295)", acc.GetField(obj, 6))
	}
	if acc.GetField(obj, 7) != int64(-9223372036854775808) {
		t.Errorf("AllBasicTypes.GetField(7) = %v, want int64(-9223372036854775808)", acc.GetField(obj, 7))
	}
	if acc.GetField(obj, 8) != uint64(18446744073709551615) {
		t.Errorf("AllBasicTypes.GetField(8) = %v, want uint64(18446744073709551615)", acc.GetField(obj, 8))
	}

	f := acc.GetField(obj, 9).(float32)
	if math.Abs(float64(f-1.5)) > 1e-6 {
		t.Errorf("AllBasicTypes.GetField(9) = %v, want 1.5", f)
	}
	d := acc.GetField(obj, 10).(float64)
	if math.Abs(d-2.718281828) > 1e-10 {
		t.Errorf("AllBasicTypes.GetField(10) = %v, want 2.718281828", d)
	}

	c := acc.GetField(obj, 11).(uint8)
	if c != 65 {
		t.Errorf("AllBasicTypes.GetField(11) = %v, want 65", c)
	}
	C32 := acc.GetField(obj, 14).(uint32)
	if C32 != 0x1f600 {
		t.Errorf("AllBasicTypes.GetField(14) = 0x%x, want 0x1f600", C32)
	}
}

func TestAllBasicTypesSetField(t *testing.T) {
	acc := AllBasicTypesAccessor{}
	obj := &AllBasicTypes{}

	acc.SetField(obj, 0, true)
	acc.SetField(obj, 1, int8(-128))
	acc.SetField(obj, 2, uint8(128))
	acc.SetField(obj, 5, int32(42))
	acc.SetField(obj, 9, float32(3.14))
	acc.SetField(obj, 10, float64(2.71))
	acc.SetField(obj, 11, uint8(88))
	acc.SetField(obj, 14, uint32(0x263a))

	if obj.B != true {
		t.Errorf("AllBasicTypes.B = %v, want true", obj.B)
	}
	if obj.I8_v != -128 {
		t.Errorf("AllBasicTypes.I8_v = %d, want -128", obj.I8_v)
	}
	if obj.U8_v != 128 {
		t.Errorf("AllBasicTypes.U8_v = %d, want 128", obj.U8_v)
	}
	if obj.I32_v != 42 {
		t.Errorf("AllBasicTypes.I32_v = %d, want 42", obj.I32_v)
	}
	if math.Abs(float64(obj.F-3.14)) > 1e-6 {
		t.Errorf("AllBasicTypes.F = %v, want 3.14", obj.F)
	}
	if math.Abs(obj.D-2.71) > 1e-10 {
		t.Errorf("AllBasicTypes.D = %v, want 2.71", obj.D)
	}
	if obj.C.(uint8) != 88 {
		t.Errorf("AllBasicTypes.C = %v, want 88", obj.C)
	}
	if obj.C32.(uint32) != 0x263a {
		t.Errorf("AllBasicTypes.C32 = 0x%x, want 0x263a", obj.C32)
	}
}

// 刁钻：AllBasicTypes 零值测试
func TestAllBasicTypesZeroValues(t *testing.T) {
	acc := AllBasicTypesAccessor{}
	obj := &AllBasicTypes{}

	// 所有字段应该为零值
	if acc.GetField(obj, 0) != false {
		t.Errorf("AllBasicTypes.GetField(0) zero = %v, want false", acc.GetField(obj, 0))
	}
	if acc.GetField(obj, 1) != int8(0) {
		t.Errorf("AllBasicTypes.GetField(1) zero = %v, want 0", acc.GetField(obj, 1))
	}
	if acc.GetField(obj, 5) != int32(0) {
		t.Errorf("AllBasicTypes.GetField(5) zero = %v, want 0", acc.GetField(obj, 5))
	}
	if acc.GetField(obj, 7) != int64(0) {
		t.Errorf("AllBasicTypes.GetField(7) zero = %v, want 0", acc.GetField(obj, 7))
	}
}

// 刁钻：AllBasicTypes f32 设置 float64 值
func TestAllBasicTypesSetF32FromF64(t *testing.T) {
	acc := AllBasicTypesAccessor{}
	obj := &AllBasicTypes{}
	acc.SetField(obj, 9, float64(3.1415926535))
	if math.Abs(float64(obj.F-float32(3.1415926535))) > 1e-6 {
		t.Errorf("AllBasicTypes.F = %v, want ~3.1415927", obj.F)
	}
}

// 刁钻：AllBasicTypes f64 设置 float32 值
func TestAllBasicTypesSetF64FromF32(t *testing.T) {
	acc := AllBasicTypesAccessor{}
	obj := &AllBasicTypes{}
	acc.SetField(obj, 10, float32(2.71828))
	if math.Abs(obj.D-float64(float32(2.71828))) > 1e-6 {
		t.Errorf("AllBasicTypes.D = %v, want ~2.71828", obj.D)
	}
}

// 刁钻：AllBasicTypes 设置 f32 为 NaN
func TestAllBasicTypesSetF32NaN(t *testing.T) {
	acc := AllBasicTypesAccessor{}
	obj := &AllBasicTypes{F: 0}
	acc.SetField(obj, 9, float32(math.NaN()))
	if !math.IsNaN(float64(obj.F)) {
		t.Errorf("AllBasicTypes.F = %v, want NaN", obj.F)
	}
}

// 刁钻：AllBasicTypes 设置 f64 为 Inf
func TestAllBasicTypesSetF64Inf(t *testing.T) {
	acc := AllBasicTypesAccessor{}
	obj := &AllBasicTypes{D: 0}
	acc.SetField(obj, 10, math.Inf(1))
	if !math.IsInf(obj.D, 1) {
		t.Errorf("AllBasicTypes.D = %v, want +Inf", obj.D)
	}
}

// 刁钻：AllBasicTypes f32 设置错误类型
func TestAllBasicTypesSetF32WrongType(t *testing.T) {
	defer func() {
		r := recover()
		if r == nil {
			t.Error("AllBasicTypes.SetField(f32, string) should panic on wrong type")
		} else {
			t.Logf("AllBasicTypes.SetField(f32, string) panic recovered: %v", r)
		}
	}()
	acc := AllBasicTypesAccessor{}
	obj := &AllBasicTypes{}
	acc.SetField(obj, 9, "not a float")
}

// =============================== 8. Child 访问器测试 ===============================

func TestChildFieldCount(t *testing.T) {
	acc := ChildAccessor{}
	if acc.FieldCount() != 1 {
		t.Errorf("Child.FieldCount() = %d, want 1", acc.FieldCount())
	}
}

func TestChildGetField(t *testing.T) {
	acc := ChildAccessor{}
	obj := &Child{Child_field: 999}

	if acc.GetField(obj, 0) != int32(999) {
		t.Errorf("Child.GetField(0) = %v, want 999", acc.GetField(obj, 0))
	}
}

func TestChildSetField(t *testing.T) {
	acc := ChildAccessor{}
	obj := &Child{}

	acc.SetField(obj, 0, int32(777))
	if obj.Child_field != 777 {
		t.Errorf("Child.Child_field = %d, want 777", obj.Child_field)
	}
}

// 刁钻：Child 越界索引
func TestChildGetFieldOutOfBounds(t *testing.T) {
	defer func() {
		r := recover()
		if r == nil {
			t.Error("Child.GetField(1) should panic on out-of-bounds")
		} else {
			t.Logf("Child.GetField(1) panic recovered: %v", r)
		}
	}()
	acc := ChildAccessor{}
	obj := &Child{}
	acc.GetField(obj, 1)
}

// 刁钻：Child 负索引
func TestChildGetFieldNegativeIndex(t *testing.T) {
	defer func() {
		r := recover()
		if r == nil {
			t.Error("Child.GetField(-1) should panic on negative index")
		} else {
			t.Logf("Child.GetField(-1) panic recovered: %v", r)
		}
	}()
	acc := ChildAccessor{}
	obj := &Child{}
	acc.GetField(obj, -1)
}

// =============================== 9. NetworkDevice 访问器测试 ===============================

func TestNetworkDeviceFieldCount(t *testing.T) {
	acc := NetworkDeviceAccessor{}
	if acc.FieldCount() != 3 {
		t.Errorf("NetworkDevice.FieldCount() = %d, want 3", acc.FieldCount())
	}
}

func TestNetworkDeviceGetField(t *testing.T) {
	acc := NetworkDeviceAccessor{}
	obj := &NetworkDevice{
		IpAddress:  "192.168.1.1",
		MacAddress: "AA:BB:CC:DD:EE:FF",
		Port:       8080,
	}

	if acc.GetField(obj, 0) != "192.168.1.1" {
		t.Errorf("NetworkDevice.GetField(0) = %v", acc.GetField(obj, 0))
	}
	if acc.GetField(obj, 1) != "AA:BB:CC:DD:EE:FF" {
		t.Errorf("NetworkDevice.GetField(1) = %v", acc.GetField(obj, 1))
	}
	if acc.GetField(obj, 2) != uint16(8080) {
		t.Errorf("NetworkDevice.GetField(2) = %v, want 8080", acc.GetField(obj, 2))
	}
}

func TestNetworkDeviceSetField(t *testing.T) {
	acc := NetworkDeviceAccessor{}
	obj := &NetworkDevice{}

	acc.SetField(obj, 0, "10.0.0.1")
	acc.SetField(obj, 1, "00:11:22:33:44:55")
	acc.SetField(obj, 2, uint16(443))

	if obj.IpAddress != "10.0.0.1" {
		t.Errorf("NetworkDevice.IpAddress = %q, want %q", obj.IpAddress, "10.0.0.1")
	}
	if obj.MacAddress != "00:11:22:33:44:55" {
		t.Errorf("NetworkDevice.MacAddress = %q, want %q", obj.MacAddress, "00:11:22:33:44:55")
	}
	if obj.Port != 443 {
		t.Errorf("NetworkDevice.Port = %d, want 443", obj.Port)
	}
}

// 刁钻：NetworkDevice u16 边界值
func TestNetworkDeviceSetPortBoundary(t *testing.T) {
	acc := NetworkDeviceAccessor{}
	obj := &NetworkDevice{}

	acc.SetField(obj, 2, uint16(0))
	if obj.Port != 0 {
		t.Errorf("NetworkDevice.Port = %d, want 0", obj.Port)
	}

	acc.SetField(obj, 2, uint16(65535))
	if obj.Port != 65535 {
		t.Errorf("NetworkDevice.Port = %d, want 65535", obj.Port)
	}
}

// =============================== 10. Device 访问器测试 ===============================

func TestDeviceFieldCount(t *testing.T) {
	acc := DeviceAccessor{}
	if acc.FieldCount() != 3 {
		t.Errorf("Device.FieldCount() = %d, want 3", acc.FieldCount())
	}
}

func TestDeviceGetSetField(t *testing.T) {
	acc := DeviceAccessor{}
	obj := &Device{
		DeviceId:     "dev-001",
		Manufacturer: "ACME Corp",
		LastSeen:     nil,
	}

	if acc.GetField(obj, 0) != "dev-001" {
		t.Errorf("Device.GetField(0) = %v", acc.GetField(obj, 0))
	}
	if acc.GetField(obj, 1) != "ACME Corp" {
		t.Errorf("Device.GetField(1) = %v", acc.GetField(obj, 1))
	}

	acc.SetField(obj, 0, "dev-002")
	acc.SetField(obj, 1, "NewCorp")

	if obj.DeviceId != "dev-002" {
		t.Errorf("Device.DeviceId = %q, want %q", obj.DeviceId, "dev-002")
	}
	if obj.Manufacturer != "NewCorp" {
		t.Errorf("Device.Manufacturer = %q, want %q", obj.Manufacturer, "NewCorp")
	}
}

// =============================== 11. PointerDemo 访问器测试 ===============================

func TestPointerDemoFieldCount(t *testing.T) {
	acc := PointerDemoAccessor{}
	if acc.FieldCount() != 4 {
		t.Errorf("PointerDemo.FieldCount() = %d, want 4", acc.FieldCount())
	}
}

func TestPointerDemoGetSetField(t *testing.T) {
	acc := PointerDemoAccessor{}
	obj := &PointerDemo{
		RawPtr:    nil,
		SharedPtr: nil,
		UniquePtr: nil,
		WeakSelf:  nil,
	}

	// 设置和获取 interface{} 字段
	acc.SetField(obj, 0, "raw_value")
	acc.SetField(obj, 1, int32(42))
	acc.SetField(obj, 2, "unique_value")
	acc.SetField(obj, 3, float64(3.14))

	if acc.GetField(obj, 0) != "raw_value" {
		t.Errorf("PointerDemo.GetField(0) = %v, want 'raw_value'", acc.GetField(obj, 0))
	}
	if acc.GetField(obj, 1) != int32(42) {
		t.Errorf("PointerDemo.GetField(1) = %v, want 42", acc.GetField(obj, 1))
	}
	if acc.GetField(obj, 2) != "unique_value" {
		t.Errorf("PointerDemo.GetField(2) = %v, want 'unique_value'", acc.GetField(obj, 2))
	}
	if acc.GetField(obj, 3) != float64(3.14) {
		t.Errorf("PointerDemo.GetField(3) = %v, want 3.14", acc.GetField(obj, 3))
	}
}

// =============================== 12. ShadowTestData 访问器测试 ===============================

func TestShadowTestDataFieldCount(t *testing.T) {
	acc := ShadowTestDataAccessor{}
	if acc.FieldCount() != 4 {
		t.Errorf("ShadowTestData.FieldCount() = %d, want 4", acc.FieldCount())
	}
}

// 刁钻：验证 sp-gen 对复杂类型的 SetField 类型处理
// ShadowTestData 的 Numbers 字段是 vector<i32>，理论上应该接受 []int32
// 如果 sp-gen 生成了错误类型，这里会 panic
func TestShadowTestDataGetSetField(t *testing.T) {
	acc := ShadowTestDataAccessor{}
	obj := &ShadowTestData{
		Numbers: []int32{1, 2, 3},
		Items:   map[int32]string{1: "one", 2: "two"},
		OptVal:  (*int32)(nil),
		Pos:     &MousePosition{X: 5, Y: 10},
	}

	// 验证 FieldCount
	if acc.FieldCount() != 4 {
		t.Errorf("ShadowTestData.FieldCount() = %d, want 4", acc.FieldCount())
	}

	// 验证 GetField
	Numbers := acc.GetField(obj, 0)
	if Numbers == nil {
		t.Error("ShadowTestData.GetField(0) is nil")
	}

	Items := acc.GetField(obj, 1)
	if Items == nil {
		t.Error("ShadowTestData.GetField(1) is nil")
	}

	OptVal := acc.GetField(obj, 2)
	_ = OptVal // 可能为 nil

	Pos := acc.GetField(obj, 3)
	if Pos == nil {
		t.Error("ShadowTestData.GetField(3) is nil")
	}
}

// 刁钻：ShadowTestData 的 Numbers 字段设置
// 如果 sp-gen 生成的代码有问题（如 val.(int32)），此处会 panic，测试失败
// 原则：测试理论上正确 → sp-gen 必须修复
func TestShadowTestDataSetNumbers(t *testing.T) {
	acc := ShadowTestDataAccessor{}
	obj := &ShadowTestData{}

	// Numbers 是 vector<i32>，应接受 []int32
	expected := []int32{10, 20, 30}
	acc.SetField(obj, 0, expected)

	// 验证值正确写入
	numbers := obj.Numbers.([]int32)
	if len(numbers) != 3 {
		t.Fatalf("ShadowTestData.Numbers len = %d, want 3", len(numbers))
	}
	if numbers[0] != 10 || numbers[1] != 20 || numbers[2] != 30 {
		t.Errorf("ShadowTestData.Numbers = %v, want [10, 20, 30]", numbers)
	}

	// 通过 GetField 验证 round-trip
	retrieved := acc.GetField(obj, 0).([]int32)
	if retrieved[0] != 10 || retrieved[1] != 20 || retrieved[2] != 30 {
		t.Errorf("GetField(0) = %v, want [10, 20, 30]", retrieved)
	}
}

// 刁钻：ShadowTestData 的 OptVal 字段设置
// OptVal 是 optional<i32>，sp-gen 正确处理为 interface{} 类型
func TestShadowTestDataSetOptVal(t *testing.T) {
	acc := ShadowTestDataAccessor{}
	obj := &ShadowTestData{}

	// OptVal 是 optional<i32>
	acc.SetField(obj, 2, int32(42))

	// 验证值正确写入
	optVal := obj.OptVal.(int32)
	if optVal != 42 {
		t.Errorf("ShadowTestData.OptVal = %v, want int32(42)", optVal)
	}

	// 通过 GetField 验证 round-trip
	retrieved := acc.GetField(obj, 2).(int32)
	if retrieved != 42 {
		t.Errorf("GetField(2) = %v, want int32(42)", retrieved)
	}
}

// =============================== 13. TemplateContainer 访问器测试 ===============================

func TestTemplateContainerFieldCount(t *testing.T) {
	acc := TemplateContainerAccessor{}
	if acc.FieldCount() != 10 {
		t.Errorf("TemplateContainer.FieldCount() = %d, want 10", acc.FieldCount())
	}
}

func TestTemplateContainerGetSetField(t *testing.T) {
	acc := TemplateContainerAccessor{}
	obj := &TemplateContainer{
		S:  "hello",
		U8s: "world",
	}

	if acc.GetField(obj, 0) != "hello" {
		t.Errorf("TemplateContainer.GetField(0) = %v, want 'hello'", acc.GetField(obj, 0))
	}
	if acc.GetField(obj, 1) != "world" {
		t.Errorf("TemplateContainer.GetField(1) = %v, want 'world'", acc.GetField(obj, 1))
	}

	acc.SetField(obj, 0, "updated")
	acc.SetField(obj, 1, "changed")

	if obj.S != "updated" {
		t.Errorf("TemplateContainer.S = %q, want %q", obj.S, "updated")
	}
	if obj.U8s != "changed" {
		t.Errorf("TemplateContainer.U8s = %q, want %q", obj.U8s, "changed")
	}
}

// 刁钻：TemplateContainer 的 Vec 字段（vector<int>）设置
// 如果 sp-gen 生成的代码有问题，此处会 panic，测试失败
func TestTemplateContainerSetVec(t *testing.T) {
	acc := TemplateContainerAccessor{}
	obj := &TemplateContainer{}

	// Vec 是 vector<int>，应接受 []int32
	expected := []int32{1, 2, 3}
	acc.SetField(obj, 2, expected)

	// 验证值正确写入
	vec := obj.Vec.([]int32)
	if len(vec) != 3 {
		t.Fatalf("TemplateContainer.Vec len = %d, want 3", len(vec))
	}
	if vec[0] != 1 || vec[1] != 2 || vec[2] != 3 {
		t.Errorf("TemplateContainer.Vec = %v, want [1, 2, 3]", vec)
	}

	// 通过 GetField 验证 round-trip
	retrieved := acc.GetField(obj, 2).([]int32)
	if retrieved[0] != 1 || retrieved[1] != 2 || retrieved[2] != 3 {
		t.Errorf("GetField(2) = %v, want [1, 2, 3]", retrieved)
	}
}

// 刁钻：TemplateContainer 的 Deq 字段（Deque<double>）设置
func TestTemplateContainerSetDeq(t *testing.T) {
	acc := TemplateContainerAccessor{}
	obj := &TemplateContainer{}

	// Deq 是 Deque<double>，应接受 []float64
	expected := []float64{1.1, 2.2, 3.3}
	acc.SetField(obj, 3, expected)

	// 验证值正确写入
	deq := obj.Deq.([]float64)
	if len(deq) != 3 {
		t.Fatalf("TemplateContainer.Deq len = %d, want 3", len(deq))
	}
	if deq[0] != 1.1 || deq[1] != 2.2 || deq[2] != 3.3 {
		t.Errorf("TemplateContainer.Deq = %v, want [1.1, 2.2, 3.3]", deq)
	}

	// 通过 GetField 验证 round-trip
	retrieved := acc.GetField(obj, 3).([]float64)
	if retrieved[0] != 1.1 || retrieved[1] != 2.2 || retrieved[2] != 3.3 {
		t.Errorf("GetField(3) = %v, want [1.1, 2.2, 3.3]", retrieved)
	}
}

// =============================== 14. PointerContainer 访问器测试 ===============================

func TestPointerContainerFieldCount(t *testing.T) {
	acc := PointerContainerAccessor{}
	if acc.FieldCount() != 3 {
		t.Errorf("PointerContainer.FieldCount() = %d, want 3", acc.FieldCount())
	}
}

// 刁钻：PointerContainer 的 Raw_ptr 字段（int*）设置
// 如果 sp-gen 生成的代码有问题，此处会 panic，测试失败
func TestPointerContainerSetRawPtr(t *testing.T) {
	acc := PointerContainerAccessor{}
	obj := &PointerContainer{}

	// Raw_ptr 是 int*，在 Go 中表示为 interface{}
	acc.SetField(obj, 0, int32(42))

	// 验证值正确写入
	rawPtr := obj.Raw_ptr.(int32)
	if rawPtr != 42 {
		t.Errorf("PointerContainer.Raw_ptr = %v, want int32(42)", rawPtr)
	}

	// 通过 GetField 验证 round-trip
	retrieved := acc.GetField(obj, 0).(int32)
	if retrieved != 42 {
		t.Errorf("GetField(0) = %v, want int32(42)", retrieved)
	}
}

// =============================== 15. ComplexTemplateNesting 访问器测试 ===============================

func TestComplexTemplateNestingFieldCount(t *testing.T) {
	acc := ComplexTemplateNestingAccessor{}
	if acc.FieldCount() != 4 {
		t.Errorf("ComplexTemplateNesting.FieldCount() = %d, want 4", acc.FieldCount())
	}
}

// 刁钻：ComplexTemplateNesting 的 NestedVectors（vector<vector<vector<u64>>>）设置
func TestComplexTemplateNestingSetNestedVectors(t *testing.T) {
	acc := ComplexTemplateNestingAccessor{}
	obj := &ComplexTemplateNesting{}

	// NestedVectors 是 vector<vector<vector<u64>>>
	expected := [][][]uint64{{{1, 2}, {3}}, {{4, 5, 6}}}
	acc.SetField(obj, 0, expected)

	// 验证值正确写入
	nested := obj.NestedVectors.([][][]uint64)
	if len(nested) != 2 {
		t.Fatalf("ComplexTemplateNesting.NestedVectors len = %d, want 2", len(nested))
	}
	if len(nested[0]) != 2 || nested[0][0][0] != 1 || nested[0][0][1] != 2 {
		t.Errorf("ComplexTemplateNesting.NestedVectors[0] = %v, want [[1,2],[3]]", nested[0])
	}
	if len(nested[1]) != 1 || nested[1][0][0] != 4 || nested[1][0][1] != 5 || nested[1][0][2] != 6 {
		t.Errorf("ComplexTemplateNesting.NestedVectors[1] = %v, want [[4,5,6]]", nested[1])
	}

	// 通过 GetField 验证 round-trip
	retrieved := acc.GetField(obj, 0).([][][]uint64)
	if len(retrieved) != 2 {
		t.Errorf("GetField(0) len = %d, want 2", len(retrieved))
	}
}

// =============================== 16. TemplateAndPointer 访问器测试 ===============================

func TestTemplateAndPointerFieldCount(t *testing.T) {
	acc := TemplateAndPointerAccessor{}
	if acc.FieldCount() != 2 {
		t.Errorf("TemplateAndPointer.FieldCount() = %d, want 2", acc.FieldCount())
	}
}

// 刁钻：TemplateAndPointer 的 V_raw_ptr（vector<int*>）设置
func TestTemplateAndPointerSetVRawPtr(t *testing.T) {
	acc := TemplateAndPointerAccessor{}
	obj := &TemplateAndPointer{}

	// V_raw_ptr 是 vector<int*>，在 Go 中表示为 []interface{} 或 []int32
	expected := []int32{1, 2, 3}
	acc.SetField(obj, 0, expected)

	// 验证值正确写入
	vRawPtr := obj.V_raw_ptr.([]int32)
	if len(vRawPtr) != 3 {
		t.Fatalf("TemplateAndPointer.V_raw_ptr len = %d, want 3", len(vRawPtr))
	}
	if vRawPtr[0] != 1 || vRawPtr[1] != 2 || vRawPtr[2] != 3 {
		t.Errorf("TemplateAndPointer.V_raw_ptr = %v, want [1, 2, 3]", vRawPtr)
	}

	// 通过 GetField 验证 round-trip
	retrieved := acc.GetField(obj, 0).([]int32)
	if retrieved[0] != 1 || retrieved[1] != 2 || retrieved[2] != 3 {
		t.Errorf("GetField(0) = %v, want [1, 2, 3]", retrieved)
	}
}

// =============================== 17. SpoiAccessorRegistry 测试 ===============================

func TestRegistryContainsAllTypes(t *testing.T) {
	registry := SpoiAccessorRegistry

	expectedTypes := []string{
		"MousePosition", "MQTT", "Test", "AllBasicTypes", "Child",
		"PointerDemo", "ShadowTestData", "Device", "NetworkDevice",
		"TemplateContainer", "PointerContainer", "ComplexTemplateNesting", "TemplateAndPointer",
	}

	if len(registry) != len(expectedTypes) {
		t.Errorf("Registry len = %d, want %d", len(registry), len(expectedTypes))
	}

	for _, typeName := range expectedTypes {
		if _, ok := registry[typeName]; !ok {
			t.Errorf("Registry missing type: %s", typeName)
		}
	}
}

func TestRegistryGetViaName(t *testing.T) {
	registry := SpoiAccessorRegistry

	acc, ok := registry["MousePosition"]
	if !ok {
		t.Fatal("Registry missing MousePosition")
	}
	if acc.FieldCount() != 2 {
		t.Errorf("Registry MousePosition.FieldCount() = %d, want 2", acc.FieldCount())
	}

	acc, ok = registry["Test"]
	if !ok {
		t.Fatal("Registry missing Test")
	}
	if acc.FieldCount() != 7 {
		t.Errorf("Registry Test.FieldCount() = %d, want 7", acc.FieldCount())
	}

	acc, ok = registry["AllBasicTypes"]
	if !ok {
		t.Fatal("Registry missing AllBasicTypes")
	}
	if acc.FieldCount() != 15 {
		t.Errorf("Registry AllBasicTypes.FieldCount() = %d, want 15", acc.FieldCount())
	}
}

func TestRegistryUnknownType(t *testing.T) {
	registry := SpoiAccessorRegistry
	if _, ok := registry["NonExistentType"]; ok {
		t.Error("Registry should not contain NonExistentType")
	}
}

func TestRegistryDrivenGetSet(t *testing.T) {
	registry := SpoiAccessorRegistry

	acc := registry["MousePosition"]
	obj := &MousePosition{}

	acc.SetField(obj, 0, int32(42))
	acc.SetField(obj, 1, int32(84))

	if obj.X != 42 {
		t.Errorf("Registry MousePosition.X = %d, want 42", obj.X)
	}
	if obj.Y != 84 {
		t.Errorf("Registry MousePosition.Y = %d, want 84", obj.Y)
	}

	if acc.GetField(obj, 0) != int32(42) {
		t.Errorf("Registry MousePosition.GetField(0) = %v, want 42", acc.GetField(obj, 0))
	}
	if acc.GetField(obj, 1) != int32(84) {
		t.Errorf("Registry MousePosition.GetField(1) = %v, want 84", acc.GetField(obj, 1))
	}
}

func TestRegistryDrivenMQTT(t *testing.T) {
	registry := SpoiAccessorRegistry

	acc := registry["MQTT"]
	obj := &MQTT{}

	acc.SetField(obj, 0, "broker.local")
	acc.SetField(obj, 1, "dev")

	if obj.Host != "broker.local" {
		t.Errorf("Registry MQTT.Host = %q, want %q", obj.Host, "broker.local")
	}
	if obj.User != "dev" {
		t.Errorf("Registry MQTT.User = %q, want %q", obj.User, "dev")
	}

	if acc.GetField(obj, 0) != "broker.local" {
		t.Errorf("Registry MQTT.GetField(0) = %v", acc.GetField(obj, 0))
	}
	if acc.GetField(obj, 1) != "dev" {
		t.Errorf("Registry MQTT.GetField(1) = %v", acc.GetField(obj, 1))
	}
}

// 刁钻：Registry 空字符串查找
func TestRegistryEmptyStringLookup(t *testing.T) {
	registry := SpoiAccessorRegistry
	if _, ok := registry[""]; ok {
		t.Error("Registry should not contain empty string key")
	}
}

// 刁钻：Registry 获取所有类型并遍历
func TestRegistryAllTypesRoundTrip(t *testing.T) {
	registry := SpoiAccessorRegistry

	// 对所有类型验证 FieldCount > 0
	for name, acc := range registry {
		if acc.FieldCount() <= 0 {
			t.Errorf("Registry %s.FieldCount() = %d, want > 0", name, acc.FieldCount())
		}
	}
}

// =============================== 18. 跨类型刁钻测试 ===============================

// 刁钻：重复调用 GetField 和 SetField 验证稳定性
func TestRepeatedGetSetField(t *testing.T) {
	acc := MousePositionAccessor{}
	obj := &MousePosition{}

	for i := 0; i < 100; i++ {
		acc.SetField(obj, 0, int32(i))
		acc.SetField(obj, 1, int32(i*2))

		if acc.GetField(obj, 0) != int32(i) {
			t.Errorf("Iteration %d: GetField(0) = %v, want %d", i, acc.GetField(obj, 0), i)
		}
		if acc.GetField(obj, 1) != int32(i*2) {
			t.Errorf("Iteration %d: GetField(1) = %v, want %d", i, acc.GetField(obj, 1), i*2)
		}
	}
}

// 刁钻：同一个 accessor 操作多个对象
func TestMultipleObjectsSameAccessor(t *testing.T) {
	acc := MousePositionAccessor{}

	obj1 := &MousePosition{X: 1, Y: 2}
	obj2 := &MousePosition{X: 10, Y: 20}
	obj3 := &MousePosition{X: 100, Y: 200}

	if acc.GetField(obj1, 0) != int32(1) {
		t.Errorf("obj1.GetField(0) = %v, want 1", acc.GetField(obj1, 0))
	}
	if acc.GetField(obj2, 0) != int32(10) {
		t.Errorf("obj2.GetField(0) = %v, want 10", acc.GetField(obj2, 0))
	}
	if acc.GetField(obj3, 0) != int32(100) {
		t.Errorf("obj3.GetField(0) = %v, want 100", acc.GetField(obj3, 0))
	}

	// 修改 obj1，验证 obj2 和 obj3 不受影响
	acc.SetField(obj1, 0, int32(999))
	if acc.GetField(obj1, 0) != int32(999) {
		t.Errorf("obj1.GetField(0) after set = %v, want 999", acc.GetField(obj1, 0))
	}
	if acc.GetField(obj2, 0) != int32(10) {
		t.Errorf("obj2.GetField(0) should be unchanged = %v, want 10", acc.GetField(obj2, 0))
	}
	if acc.GetField(obj3, 0) != int32(100) {
		t.Errorf("obj3.GetField(0) should be unchanged = %v, want 100", acc.GetField(obj3, 0))
	}
}

// 刁钻：i32 最大值和最小值
func TestI32BoundaryValues(t *testing.T) {
	acc := MousePositionAccessor{}
	obj := &MousePosition{}

	acc.SetField(obj, 0, int32(math.MaxInt32))
	acc.SetField(obj, 1, int32(math.MinInt32))

	if obj.X != math.MaxInt32 {
		t.Errorf("MousePosition.X = %d, want %d", obj.X, math.MaxInt32)
	}
	if obj.Y != math.MinInt32 {
		t.Errorf("MousePosition.Y = %d, want %d", obj.Y, math.MinInt32)
	}

	if acc.GetField(obj, 0) != int32(math.MaxInt32) {
		t.Errorf("GetField(0) = %v, want %d", acc.GetField(obj, 0), math.MaxInt32)
	}
	if acc.GetField(obj, 1) != int32(math.MinInt32) {
		t.Errorf("GetField(1) = %v, want %d", acc.GetField(obj, 1), math.MinInt32)
	}
}

// 刁钻：整数溢出行为（Go 中 int32 乘法溢出）
func TestI32Overflow(t *testing.T) {
	acc := MousePositionAccessor{}
	obj := &MousePosition{}

	// 设置一个大值
	acc.SetField(obj, 0, int32(math.MaxInt32))
	obj.X = obj.X + 1 // 溢出到 MinInt32

	if obj.X != math.MinInt32 {
		t.Errorf("MousePosition.X overflow = %d, want %d (MinInt32)", obj.X, math.MinInt32)
	}
}

// 刁钻：DeserializeValue 后类型断言错误
func TestDeserializeValueTypeMismatch(t *testing.T) {
	// 用 i32 的 type_id 但期望 f64
	data := makeTypedValue(TypeIdI32, []byte{100, 0, 0, 0})
	val := DeserializeValue(data)

	// 应该返回 int32，不是 float64
	_, ok := val.(float64)
	if ok {
		t.Error("DeserializeValue(i32).(float64) should fail")
	}

	v, ok := val.(int32)
	if !ok {
		t.Errorf("DeserializeValue(i32) should be int32, got %T", val)
	} else if v != 100 {
		t.Errorf("DeserializeValue(i32) = %d, want 100", v)
	}
}

// 刁钻：bool 非0非1的值
func TestDeserializeBoolNonStandardValue(t *testing.T) {
	// bool 类型反序列化：非0即true
	data := makeTypedValue(TypeIdBool, []byte{255})
	val := DeserializeValue(data)
	if val != true {
		t.Errorf("DeserializeValue(bool, 255) = %v, want true", val)
	}

	data = makeTypedValue(TypeIdBool, []byte{2})
	val = DeserializeValue(data)
	if val != true {
		t.Errorf("DeserializeValue(bool, 2) = %v, want true", val)
	}
}

// 刁钻：ch 类型反序列化（char → uint8）
func TestDeserializeCh(t *testing.T) {
	data := makeTypedValue(TypeIdCh, []byte{65}) // 'A'
	val := DeserializeValue(data)
	if val != uint8(65) {
		t.Errorf("DeserializeValue(ch, 'A') = %v(%T), want uint8(65)", val, val)
	}
}

// 刁钻：ch8 类型反序列化（char8_t → uint8）
func TestDeserializeCh8(t *testing.T) {
	data := makeTypedValue(TypeIdCh8, []byte{0xE4}) // UTF-8 首字节
	val := DeserializeValue(data)
	if val != uint8(0xE4) {
		t.Errorf("DeserializeValue(ch8, 0xE4) = %v(%T), want uint8(0xE4)", val, val)
	}
}

// 刁钻：ch16 类型反序列化（char16_t → uint16 LE）
func TestDeserializeCh16(t *testing.T) {
	buf := make([]byte, 2)
	binary.LittleEndian.PutUint16(buf, 0x4E2D) // '中'
	data := makeTypedValue(TypeIdCh16, buf)
	val := DeserializeValue(data)
	if val != uint16(0x4E2D) {
		t.Errorf("DeserializeValue(ch16, 0x4E2D) = %v(%T), want uint16(0x4E2D)", val, val)
	}
}

// 刁钻：ch32 类型反序列化（char32_t → uint32 LE）
func TestDeserializeCh32(t *testing.T) {
	buf := make([]byte, 4)
	binary.LittleEndian.PutUint32(buf, 0x1F600) // 😀
	data := makeTypedValue(TypeIdCh32, buf)
	val := DeserializeValue(data)
	if val != uint32(0x1F600) {
		t.Errorf("DeserializeValue(ch32, 0x1F600) = %v(%T), want uint32(0x1F600)", val, val)
	}
}

// 刁钻：ch 类型空数据反序列化，应返回零值
func TestDeserializeChEmptyValueBytes(t *testing.T) {
	data := makeTypedValue(TypeIdCh, []byte{})
	val := DeserializeValue(data)
	if val != uint8(0) {
		t.Errorf("DeserializeValue(ch, empty) = %v, want uint8(0)", val)
	}
}

// 刁钻：AllBasicTypes 中 ch 类型字段的类型安全验证
// SetField 应使用具体类型（uint8/uint16/uint32）而非 interface{} 空操作
func TestAllBasicTypesChTypeAssertion(t *testing.T) {
	acc := AllBasicTypesAccessor{}
	obj := &AllBasicTypes{}

	// ch 类型 SetField 应接受 uint8，拒绝其他类型
	acc.SetField(obj, 11, uint8(65)) // 'A' → 应成功
	if obj.C.(uint8) != 65 {
		t.Errorf("C = %v, want uint8(65)", obj.C)
	}

	// 传入错误类型应 panic
	defer func() {
		r := recover()
		if r == nil {
			t.Error("SetField(C, string) should panic — ch type must reject wrong types")
		}
	}()
	acc.SetField(obj, 11, "not a char") // 应 panic，sp-gen 必须做类型检查
}

// 刁钻：u8 最大值
func TestDeserializeU8Max(t *testing.T) {
	data := makeTypedValue(TypeIdU8, []byte{255})
	val := DeserializeValue(data)
	if val != uint8(255) {
		t.Errorf("DeserializeValue(u8, 255) = %v, want uint8(255)", val)
	}
}

// 刁钻：i8 最小值
func TestDeserializeI8Min(t *testing.T) {
	data := makeTypedValue(TypeIdI8, []byte{128}) // -128 as signed
	val := DeserializeValue(data)
	if val != int8(-128) {
		t.Errorf("DeserializeValue(i8, -128) = %v, want int8(-128)", val)
	}
}

// 刁钻：f32 最大值
func TestDeserializeF32Max(t *testing.T) {
	buf := make([]byte, 4)
	binary.LittleEndian.PutUint32(buf, math.Float32bits(math.MaxFloat32))
	data := makeTypedValue(TypeIdF32, buf)
	val := DeserializeValue(data)
	v, ok := val.(float32)
	if !ok {
		t.Fatalf("DeserializeValue(f32, MaxFloat32) type = %T, want float32", val)
	}
	if v != math.MaxFloat32 {
		t.Errorf("DeserializeValue(f32, MaxFloat32) = %v, want %v", v, math.MaxFloat32)
	}
}

// 刁钻：f32 最小正数（subnormal）
func TestDeserializeF32MinPositive(t *testing.T) {
	buf := make([]byte, 4)
	binary.LittleEndian.PutUint32(buf, math.Float32bits(math.SmallestNonzeroFloat32))
	data := makeTypedValue(TypeIdF32, buf)
	val := DeserializeValue(data)
	v, ok := val.(float32)
	if !ok {
		t.Fatalf("DeserializeValue(f32, min Positive) type = %T, want float32", val)
	}
	if v != math.SmallestNonzeroFloat32 {
		t.Errorf("DeserializeValue(f32, min Positive) = %v, want %v", v, math.SmallestNonzeroFloat32)
	}
}

// 刁钻：f64 最大值
func TestDeserializeF64Max(t *testing.T) {
	buf := make([]byte, 8)
	binary.LittleEndian.PutUint64(buf, math.Float64bits(math.MaxFloat64))
	data := makeTypedValue(TypeIdF64, buf)
	val := DeserializeValue(data)
	v, ok := val.(float64)
	if !ok {
		t.Fatalf("DeserializeValue(f64, MaxFloat64) type = %T, want float64", val)
	}
	if v != math.MaxFloat64 {
		t.Errorf("DeserializeValue(f64, MaxFloat64) = %v, want %v", v, math.MaxFloat64)
	}
}

// 刁钻：f64 最小正数
func TestDeserializeF64MinPositive(t *testing.T) {
	buf := make([]byte, 8)
	binary.LittleEndian.PutUint64(buf, math.Float64bits(math.SmallestNonzeroFloat64))
	data := makeTypedValue(TypeIdF64, buf)
	val := DeserializeValue(data)
	v, ok := val.(float64)
	if !ok {
		t.Fatalf("DeserializeValue(f64, min Positive) type = %T, want float64", val)
	}
	if v != math.SmallestNonzeroFloat64 {
		t.Errorf("DeserializeValue(f64, min Positive) = %v, want %v", v, math.SmallestNonzeroFloat64)
	}
}

// =============================== 19. 极限压力测试 ===============================

// 刁钻：大量重复的序列化/反序列化循环
func TestManySerializeDeserializeCycles(t *testing.T) {
	for i := 0; i < 1000; i++ {
		buf := make([]byte, 4)
		binary.LittleEndian.PutUint32(buf, uint32(i))
		data := makeTypedValue(TypeIdI32, buf)
		val := DeserializeValue(data)
		if val != int32(i) {
			t.Errorf("Cycle %d: DeserializeValue(i32, %d) = %v", i, i, val)
			return
		}
	}
}

// 刁钻：字符串包含特殊字符
func TestDeserializeStringSpecialChars(t *testing.T) {
	specialStrings := []string{
		"\x00\x01\x02",
		"\r\n\t",
		"\\\"'",
		"<>&\"'",
		"\x00hello\x00world\x00",
	}

	for _, s := range specialStrings {
		data := makeTypedValue(TypeIdString, []byte(s))
		val := DeserializeValue(data)
		if val != s {
			t.Errorf("DeserializeValue(string, %q) = %q, want %q", s, val, s)
		}
	}
}