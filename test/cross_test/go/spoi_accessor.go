// ============================================================
// SPOI Accessor — Go 类型特化访问器（自动生成）
// 由 sp-gen spoi-go-accessor 从 C++ 元数据生成
// 替代反射机制，直接通过字段索引访问/设置值
// ============================================================

package main

import (
	"encoding/binary"
	"math"
)

// ============================================================
// 基本类型 ID（与 C++ E_type 枚举值一致）
// ============================================================

const (
	TypeIdU8     uint32 = 26
	TypeIdU16    uint32 = 27
	TypeIdU32    uint32 = 28
	TypeIdU64    uint32 = 29
	TypeIdI8     uint32 = 30
	TypeIdI16    uint32 = 31
	TypeIdI32    uint32 = 32
	TypeIdI64    uint32 = 33
	TypeIdF32    uint32 = 34
	TypeIdF64    uint32 = 35
	TypeIdString uint32 = 9
	TypeIdBool   uint32 = 40
	TypeIdCh     uint32 = 36
	TypeIdCh8    uint32 = 37
	TypeIdCh16   uint32 = 38
	TypeIdCh32   uint32 = 39
)

// ============================================================
// SpoiAccessor — 类型特化访问器接口
// ============================================================

type SpoiAccessor interface {
	FieldCount() int
	GetField(obj any, idx int) any
	SetField(obj any, idx int, val any)
}

// ============================================================
// DeserializeValue — 通用值反序列化（基于 type_id 前缀）
// 格式: [type_id(u32 LE) + value_bytes]
// ============================================================

func DeserializeValue(data []byte) any {
	if len(data) < 4 {
		return nil
	}
	typeId := binary.LittleEndian.Uint32(data[:4])
	valueBytes := data[4:]
	switch typeId {
	case TypeIdU8:
		if len(valueBytes) >= 1 {
			return valueBytes[0]
		}
		return uint8(0)
	case TypeIdU16:
		if len(valueBytes) >= 2 {
			return binary.LittleEndian.Uint16(valueBytes)
		}
		return uint16(0)
	case TypeIdU32:
		if len(valueBytes) >= 4 {
			return binary.LittleEndian.Uint32(valueBytes)
		}
		return uint32(0)
	case TypeIdU64:
		if len(valueBytes) >= 8 {
			return binary.LittleEndian.Uint64(valueBytes)
		}
		return uint64(0)
	case TypeIdI8:
		if len(valueBytes) >= 1 {
			return int8(valueBytes[0])
		}
		return int8(0)
	case TypeIdI16:
		if len(valueBytes) >= 2 {
			return int16(binary.LittleEndian.Uint16(valueBytes))
		}
		return int16(0)
	case TypeIdI32:
		if len(valueBytes) >= 4 {
			return int32(binary.LittleEndian.Uint32(valueBytes))
		}
		return int32(0)
	case TypeIdI64:
		if len(valueBytes) >= 8 {
			return int64(binary.LittleEndian.Uint64(valueBytes))
		}
		return int64(0)
	case TypeIdF32:
		if len(valueBytes) >= 4 {
			return math.Float32frombits(binary.LittleEndian.Uint32(valueBytes))
		}
		return float32(0)
	case TypeIdF64:
		if len(valueBytes) >= 8 {
			return math.Float64frombits(binary.LittleEndian.Uint64(valueBytes))
		}
		return float64(0)
	case TypeIdString:
		return string(valueBytes)
	case TypeIdBool:
		if len(valueBytes) >= 1 {
			return valueBytes[0] != 0
		}
		return false
	case TypeIdCh:
		if len(valueBytes) >= 1 {
			return valueBytes[0]
		}
		return uint8(0)
	case TypeIdCh8:
		if len(valueBytes) >= 1 {
			return valueBytes[0]
		}
		return uint8(0)
	case TypeIdCh16:
		if len(valueBytes) >= 2 {
			return binary.LittleEndian.Uint16(valueBytes)
		}
		return uint16(0)
	case TypeIdCh32:
		if len(valueBytes) >= 4 {
			return binary.LittleEndian.Uint32(valueBytes)
		}
		return uint32(0)
	default:
		return valueBytes
	}
}

// ============================================================
// MousePositionAccessor
// ============================================================

type MousePositionAccessor struct{}

func (a MousePositionAccessor) FieldCount() int {
	return 2
}

func (a MousePositionAccessor) GetField(obj any, idx int) any {
	o := obj.(*MousePosition)
	switch idx {
	case 0:
		return o.X
	case 1:
		return o.Y
	default:
		panic("invalid field index for MousePosition")
	}
}

func (a MousePositionAccessor) SetField(obj any, idx int, val any) {
	o := obj.(*MousePosition)
	switch idx {
	case 0:
		o.X = val.(int32)
	case 1:
		o.Y = val.(int32)
	default:
		panic("invalid field index for MousePosition")
	}
}

// ============================================================
// MQTTAccessor
// ============================================================

type MQTTAccessor struct{}

func (a MQTTAccessor) FieldCount() int {
	return 3
}

func (a MQTTAccessor) GetField(obj any, idx int) any {
	o := obj.(*MQTT)
	switch idx {
	case 0:
		return o.Host
	case 1:
		return o.User
	case 2:
		return o.Pwd
	default:
		panic("invalid field index for MQTT")
	}
}

func (a MQTTAccessor) SetField(obj any, idx int, val any) {
	o := obj.(*MQTT)
	switch idx {
	case 0:
		o.Host = val.(string)
	case 1:
		o.User = val.(string)
	case 2:
		o.Pwd = val.(string)
	default:
		panic("invalid field index for MQTT")
	}
}

// ============================================================
// TestAccessor
// ============================================================

type TestAccessor struct{}

func (a TestAccessor) FieldCount() int {
	return 7
}

func (a TestAccessor) GetField(obj any, idx int) any {
	o := obj.(*Test)
	switch idx {
	case 0:
		return o.Name
	case 1:
		return o.Pwd
	case 2:
		return o.GateWay
	case 3:
		return o.Mask
	case 4:
		return o.Ip
	case 5:
		return o.Dns1
	case 6:
		return o.Dns2
	default:
		panic("invalid field index for Test")
	}
}

func (a TestAccessor) SetField(obj any, idx int, val any) {
	o := obj.(*Test)
	switch idx {
	case 0:
		o.Name = val.(string)
	case 1:
		o.Pwd = val.(string)
	case 2:
		o.GateWay = val.(string)
	case 3:
		o.Mask = val.(string)
	case 4:
		o.Ip = val.(string)
	case 5:
		o.Dns1 = val.(string)
	case 6:
		o.Dns2 = val.(string)
	default:
		panic("invalid field index for Test")
	}
}

// ============================================================
// AllBasicTypesAccessor
// ============================================================

type AllBasicTypesAccessor struct{}

func (a AllBasicTypesAccessor) FieldCount() int {
	return 15
}

func (a AllBasicTypesAccessor) GetField(obj any, idx int) any {
	o := obj.(*AllBasicTypes)
	switch idx {
	case 0:
		return o.B
	case 1:
		return o.I8_v
	case 2:
		return o.U8_v
	case 3:
		return o.I16_v
	case 4:
		return o.U16_v
	case 5:
		return o.I32_v
	case 6:
		return o.U32_v
	case 7:
		return o.I64_v
	case 8:
		return o.U64_v
	case 9:
		return o.F
	case 10:
		return o.D
	case 11:
		return o.C
	case 12:
		return o.C8
	case 13:
		return o.C16
	case 14:
		return o.C32
	default:
		panic("invalid field index for AllBasicTypes")
	}
}

func (a AllBasicTypesAccessor) SetField(obj any, idx int, val any) {
	o := obj.(*AllBasicTypes)
	switch idx {
	case 0:
		o.B = val.(bool)
	case 1:
		o.I8_v = val.(int8)
	case 2:
		o.U8_v = val.(uint8)
	case 3:
		o.I16_v = val.(int16)
	case 4:
		o.U16_v = val.(uint16)
	case 5:
		o.I32_v = val.(int32)
	case 6:
		o.U32_v = val.(uint32)
	case 7:
		o.I64_v = val.(int64)
	case 8:
		o.U64_v = val.(uint64)
	case 9:
		switch v := val.(type) {
		case float32:
			o.F = v
		case float64:
			o.F = float32(v)
		default:
			panic("invalid type for F")
		}
	case 10:
		switch v := val.(type) {
		case float64:
			o.D = v
		case float32:
			o.D = float64(v)
		default:
			panic("invalid type for D")
		}
	case 11:
		o.C = val.(uint8)
	case 12:
		o.C8 = val.(uint8)
	case 13:
		o.C16 = val.(uint16)
	case 14:
		o.C32 = val.(uint32)
	default:
		panic("invalid field index for AllBasicTypes")
	}
}

// ============================================================
// ChildAccessor
// ============================================================

type ChildAccessor struct{}

func (a ChildAccessor) FieldCount() int {
	return 1
}

func (a ChildAccessor) GetField(obj any, idx int) any {
	o := obj.(*Child)
	switch idx {
	case 0:
		return o.Child_field
	default:
		panic("invalid field index for Child")
	}
}

func (a ChildAccessor) SetField(obj any, idx int, val any) {
	o := obj.(*Child)
	switch idx {
	case 0:
		o.Child_field = val.(int32)
	default:
		panic("invalid field index for Child")
	}
}

// ============================================================
// PointerDemoAccessor
// ============================================================

type PointerDemoAccessor struct{}

func (a PointerDemoAccessor) FieldCount() int {
	return 4
}

func (a PointerDemoAccessor) GetField(obj any, idx int) any {
	o := obj.(*PointerDemo)
	switch idx {
	case 0:
		return o.RawPtr
	case 1:
		return o.SharedPtr
	case 2:
		return o.UniquePtr
	case 3:
		return o.WeakSelf
	default:
		panic("invalid field index for PointerDemo")
	}
}

func (a PointerDemoAccessor) SetField(obj any, idx int, val any) {
	o := obj.(*PointerDemo)
	switch idx {
	case 0:
		o.RawPtr = val
	case 1:
		o.SharedPtr = val
	case 2:
		o.UniquePtr = val
	case 3:
		o.WeakSelf = val
	default:
		panic("invalid field index for PointerDemo")
	}
}

// ============================================================
// ShadowTestDataAccessor
// ============================================================

type ShadowTestDataAccessor struct{}

func (a ShadowTestDataAccessor) FieldCount() int {
	return 4
}

func (a ShadowTestDataAccessor) GetField(obj any, idx int) any {
	o := obj.(*ShadowTestData)
	switch idx {
	case 0:
		return o.Numbers
	case 1:
		return o.Items
	case 2:
		return o.OptVal
	case 3:
		return o.Pos
	default:
		panic("invalid field index for ShadowTestData")
	}
}

func (a ShadowTestDataAccessor) SetField(obj any, idx int, val any) {
	o := obj.(*ShadowTestData)
	switch idx {
	case 0:
		o.Numbers = val
	case 1:
		o.Items = val
	case 2:
		o.OptVal = val
	case 3:
		o.Pos = val
	default:
		panic("invalid field index for ShadowTestData")
	}
}

// ============================================================
// DeviceAccessor
// ============================================================

type DeviceAccessor struct{}

func (a DeviceAccessor) FieldCount() int {
	return 3
}

func (a DeviceAccessor) GetField(obj any, idx int) any {
	o := obj.(*Device)
	switch idx {
	case 0:
		return o.DeviceId
	case 1:
		return o.Manufacturer
	case 2:
		return o.LastSeen
	default:
		panic("invalid field index for Device")
	}
}

func (a DeviceAccessor) SetField(obj any, idx int, val any) {
	o := obj.(*Device)
	switch idx {
	case 0:
		o.DeviceId = val.(string)
	case 1:
		o.Manufacturer = val.(string)
	case 2:
		o.LastSeen = val
	default:
		panic("invalid field index for Device")
	}
}

// ============================================================
// NetworkDeviceAccessor
// ============================================================

type NetworkDeviceAccessor struct{}

func (a NetworkDeviceAccessor) FieldCount() int {
	return 3
}

func (a NetworkDeviceAccessor) GetField(obj any, idx int) any {
	o := obj.(*NetworkDevice)
	switch idx {
	case 0:
		return o.IpAddress
	case 1:
		return o.MacAddress
	case 2:
		return o.Port
	default:
		panic("invalid field index for NetworkDevice")
	}
}

func (a NetworkDeviceAccessor) SetField(obj any, idx int, val any) {
	o := obj.(*NetworkDevice)
	switch idx {
	case 0:
		o.IpAddress = val.(string)
	case 1:
		o.MacAddress = val.(string)
	case 2:
		o.Port = val.(uint16)
	default:
		panic("invalid field index for NetworkDevice")
	}
}

// ============================================================
// TemplateContainerAccessor
// ============================================================

type TemplateContainerAccessor struct{}

func (a TemplateContainerAccessor) FieldCount() int {
	return 10
}

func (a TemplateContainerAccessor) GetField(obj any, idx int) any {
	o := obj.(*TemplateContainer)
	switch idx {
	case 0:
		return o.S
	case 1:
		return o.U8s
	case 2:
		return o.Vec
	case 3:
		return o.Deq
	case 4:
		return o.Lst
	case 5:
		return o.ShortForwardList
	case 6:
		return o.UintSet
	case 7:
		return o.StringHashSet
	case 8:
		return o.IntStringMap
	case 9:
		return o.StringFloatHashMap
	default:
		panic("invalid field index for TemplateContainer")
	}
}

func (a TemplateContainerAccessor) SetField(obj any, idx int, val any) {
	o := obj.(*TemplateContainer)
	switch idx {
	case 0:
		o.S = val.(string)
	case 1:
		o.U8s = val.(string)
	case 2:
		o.Vec = val
	case 3:
		o.Deq = val
	case 4:
		o.Lst = val
	case 5:
		o.ShortForwardList = val
	case 6:
		o.UintSet = val
	case 7:
		o.StringHashSet = val
	case 8:
		o.IntStringMap = val
	case 9:
		o.StringFloatHashMap = val
	default:
		panic("invalid field index for TemplateContainer")
	}
}

// ============================================================
// PointerContainerAccessor
// ============================================================

type PointerContainerAccessor struct{}

func (a PointerContainerAccessor) FieldCount() int {
	return 3
}

func (a PointerContainerAccessor) GetField(obj any, idx int) any {
	o := obj.(*PointerContainer)
	switch idx {
	case 0:
		return o.Raw_ptr
	case 1:
		return o.Shared_ptr_int
	case 2:
		return o.Unique_ptr_int
	default:
		panic("invalid field index for PointerContainer")
	}
}

func (a PointerContainerAccessor) SetField(obj any, idx int, val any) {
	o := obj.(*PointerContainer)
	switch idx {
	case 0:
		o.Raw_ptr = val
	case 1:
		o.Shared_ptr_int = val
	case 2:
		o.Unique_ptr_int = val
	default:
		panic("invalid field index for PointerContainer")
	}
}

// ============================================================
// ComplexTemplateNestingAccessor
// ============================================================

type ComplexTemplateNestingAccessor struct{}

func (a ComplexTemplateNestingAccessor) FieldCount() int {
	return 4
}

func (a ComplexTemplateNestingAccessor) GetField(obj any, idx int) any {
	o := obj.(*ComplexTemplateNesting)
	switch idx {
	case 0:
		return o.NestedVectors
	case 1:
		return o.ArrayVectors
	case 2:
		return o.MapVectors
	case 3:
		return o.SetVecs
	default:
		panic("invalid field index for ComplexTemplateNesting")
	}
}

func (a ComplexTemplateNestingAccessor) SetField(obj any, idx int, val any) {
	o := obj.(*ComplexTemplateNesting)
	switch idx {
	case 0:
		o.NestedVectors = val
	case 1:
		o.ArrayVectors = val
	case 2:
		o.MapVectors = val
	case 3:
		o.SetVecs = val
	default:
		panic("invalid field index for ComplexTemplateNesting")
	}
}

// ============================================================
// TemplateAndPointerAccessor
// ============================================================

type TemplateAndPointerAccessor struct{}

func (a TemplateAndPointerAccessor) FieldCount() int {
	return 2
}

func (a TemplateAndPointerAccessor) GetField(obj any, idx int) any {
	o := obj.(*TemplateAndPointer)
	switch idx {
	case 0:
		return o.V_raw_ptr
	case 1:
		return o.M_str_shared_ptr
	default:
		panic("invalid field index for TemplateAndPointer")
	}
}

func (a TemplateAndPointerAccessor) SetField(obj any, idx int, val any) {
	o := obj.(*TemplateAndPointer)
	switch idx {
	case 0:
		o.V_raw_ptr = val
	case 1:
		o.M_str_shared_ptr = val
	default:
		panic("invalid field index for TemplateAndPointer")
	}
}

// ============================================================
// SpoiAccessorRegistry — 静态类型注册表
// 替代运行时 map[string][]string
// ============================================================

var SpoiAccessorRegistry = map[string]SpoiAccessor{
	"MousePosition": MousePositionAccessor{},
	"MQTT": MQTTAccessor{},
	"Test": TestAccessor{},
	"AllBasicTypes": AllBasicTypesAccessor{},
	"Child": ChildAccessor{},
	"PointerDemo": PointerDemoAccessor{},
	"ShadowTestData": ShadowTestDataAccessor{},
	"Device": DeviceAccessor{},
	"NetworkDevice": NetworkDeviceAccessor{},
	"TemplateContainer": TemplateContainerAccessor{},
	"PointerContainer": PointerContainerAccessor{},
	"ComplexTemplateNesting": ComplexTemplateNestingAccessor{},
	"TemplateAndPointer": TemplateAndPointerAccessor{},
}

