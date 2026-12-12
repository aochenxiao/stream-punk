// ============================================================
// SPOI 交叉测试 — JavaScript
// 测试从 Data.hpp 类型定义生成的访问器代码
// 覆盖: TypeId 常量、deserializeValue、访问器 get/set/fieldCount、注册表
// 刁钻测试: 边界值、NaN/Inf、BigInt、UTF-8、越界、错误类型、空数据、短数据
// ============================================================

'use strict';

const {
  TypeId, SpoiAccessor, deserializeValue, SpoiAccessorRegistry,
  MousePositionAccessor, MQTTAccessor, TestAccessor,
  AllBasicTypesAccessor, ChildAccessor,
  PointerDemoAccessor, ShadowTestDataAccessor,
  DeviceAccessor, NetworkDeviceAccessor,
  TemplateContainerAccessor, PointerContainerAccessor,
  ComplexTemplateNestingAccessor, TemplateAndPointerAccessor,
} = require('./spoi_accessor.js');

// =============================== 测试数据类 ===============================

function MousePosition() { this.x = 0; this.y = 0; }
function MQTT() { this.host = ''; this.user = ''; this.pwd = ''; }
function Test() { this.name = ''; this.pwd = ''; this.gateWay = ''; this.mask = ''; this.ip = ''; this.dns1 = ''; this.dns2 = ''; }
function AllBasicTypes() {
  this.b = false; this.i8_v = 0; this.u8_v = 0; this.i16_v = 0; this.u16_v = 0;
  this.i32_v = 0; this.u32_v = 0; this.i64_v = 0n; this.u64_v = 0n;
  this.f = 0.0; this.d = 0.0; this.c = 0; this.c8 = 0; this.c16 = 0; this.c32 = 0;
}
function Child() { this.child_field = 0; }
function PointerDemo() { this.rawPtr = null; this.sharedPtr = null; this.uniquePtr = null; this.weakSelf = null; }
function ShadowTestData() { this.numbers = null; this.items = null; this.optVal = null; this.pos = null; }
function Device() { this.deviceId = 'unknown'; this.manufacturer = ''; this.lastSeen = null; }
function NetworkDevice() { this.ipAddress = '0.0.0.0'; this.macAddress = '00:00:00:00:00:00'; this.port = 0; }
function TemplateContainer() {
  this.s = ''; this.u8s = ''; this.vec = null; this.deq = null; this.lst = null;
  this.shortForwardList = null; this.uintSet = null; this.stringHashSet = null;
  this.intStringMap = null; this.stringFloatHashMap = null;
}
function PointerContainer() { this.raw_ptr = null; this.shared_ptr_int = null; this.unique_ptr_int = null; }
function ComplexTemplateNesting() { this.nestedVectors = null; this.arrayVectors = null; this.mapVectors = null; this.setVecs = null; }
function TemplateAndPointer() { this.v_raw_ptr = null; this.m_str_shared_ptr = null; }

// =============================== 辅助函数 ===============================

function u32LE(n) {
  const buf = new ArrayBuffer(4);
  new DataView(buf).setUint32(0, n, true);
  return new Uint8Array(buf);
}

function buildValueBytes(typeId, valueBytes) {
  const header = u32LE(typeId);
  const result = new Uint8Array(4 + valueBytes.length);
  result.set(header, 0);
  result.set(valueBytes, 4);
  return result;
}

function float32Bytes(v) {
  const buf = new ArrayBuffer(4);
  new DataView(buf).setFloat32(0, v, true);
  return new Uint8Array(buf);
}

function float64Bytes(v) {
  const buf = new ArrayBuffer(8);
  new DataView(buf).setFloat64(0, v, true);
  return new Uint8Array(buf);
}

function int32Bytes(v) {
  const buf = new ArrayBuffer(4);
  new DataView(buf).setInt32(0, v, true);
  return new Uint8Array(buf);
}

function int64Bytes(v) {
  const buf = new ArrayBuffer(8);
  new DataView(buf).setBigInt64(0, v, true);
  return new Uint8Array(buf);
}

function uint64Bytes(v) {
  const buf = new ArrayBuffer(8);
  new DataView(buf).setBigUint64(0, v, true);
  return new Uint8Array(buf);
}

function uint16Bytes(v) {
  const buf = new ArrayBuffer(2);
  new DataView(buf).setUint16(0, v, true);
  return new Uint8Array(buf);
}

function uint32Bytes(v) {
  const buf = new ArrayBuffer(4);
  new DataView(buf).setUint32(0, v, true);
  return new Uint8Array(buf);
}

function int16Bytes(v) {
  const buf = new ArrayBuffer(2);
  new DataView(buf).setInt16(0, v, true);
  return new Uint8Array(buf);
}

// =============================== 测试框架 ===============================

let passed = 0;
let failed = 0;

function test(name, fn) {
  try {
    fn();
    passed++;
    console.log(`  \u2713 ${name}`);
  } catch (e) {
    failed++;
    console.log(`  \u2717 ${name}`);
    console.log(`    ${e.message}`);
  }
}

function suite(name, fn) {
  console.log(`\n${name}`);
  fn();
}

function assertEqual(actual, expected, msg) {
  if (actual !== expected) {
    throw new Error(msg || `Expected ${JSON.stringify(expected)}, got ${JSON.stringify(actual)}`);
  }
}

function deepEqual(a, b) {
  // NaN: Number.isNaN 确保 NaN === NaN 比较通过
  if (typeof a === 'number' && typeof b === 'number' && Number.isNaN(a) && Number.isNaN(b)) return true;
  // 严格相等（处理基本类型、BigInt、Infinity、-Infinity、undefined、null、-0）
  if (a === b) return true;
  // null/undefined 与其他值不可混淆
  if (a === null || b === null || a === undefined || b === undefined) return false;
  // 类型不同
  if (typeof a !== typeof b) return false;
  // BigInt
  if (typeof a === 'bigint') return a === b;
  // 数组
  if (Array.isArray(a) && Array.isArray(b)) {
    if (a.length !== b.length) return false;
    for (let i = 0; i < a.length; i++) {
      if (!deepEqual(a[i], b[i])) return false;
    }
    return true;
  }
  // 普通对象
  if (typeof a === 'object' && typeof b === 'object') {
    const keysA = Object.keys(a).sort();
    const keysB = Object.keys(b).sort();
    if (keysA.length !== keysB.length) return false;
    for (let i = 0; i < keysA.length; i++) {
      if (keysA[i] !== keysB[i]) return false;
      if (!deepEqual(a[keysA[i]], b[keysA[i]])) return false;
    }
    return true;
  }
  return false;
}

function assertDeepEqual(actual, expected, msg) {
  if (!deepEqual(actual, expected)) {
    throw new Error(msg || `deepEqual failed:\n  expected: ${JSON.stringify(expected)}\n  actual:   ${JSON.stringify(actual)}`);
  }
}

function assertThrows(fn, msg) {
  let threw = false;
  try { fn(); } catch (e) { threw = true; }
  if (!threw) throw new Error(msg || 'Expected function to throw');
}

function assertNaN(v, msg) {
  if (!Number.isNaN(v)) throw new Error(msg || `Expected NaN, got ${v}`);
}

function assertNotNaN(v, msg) {
  if (Number.isNaN(v)) throw new Error(msg || `Expected non-NaN, got ${v}`);
}

// =============================== 1. TypeId 常量测试 ===============================

suite('1. TypeId 常量', () => {
  test('U8 = 26',        () => assertEqual(TypeId.U8, 26));
  test('U16 = 27',       () => assertEqual(TypeId.U16, 27));
  test('U32 = 28',       () => assertEqual(TypeId.U32, 28));
  test('U64 = 29',       () => assertEqual(TypeId.U64, 29));
  test('I8 = 30',        () => assertEqual(TypeId.I8, 30));
  test('I16 = 31',       () => assertEqual(TypeId.I16, 31));
  test('I32 = 32',       () => assertEqual(TypeId.I32, 32));
  test('I64 = 33',       () => assertEqual(TypeId.I64, 33));
  test('F32 = 34',       () => assertEqual(TypeId.F32, 34));
  test('F64 = 35',       () => assertEqual(TypeId.F64, 35));
  test('STRING = 9',     () => assertEqual(TypeId.STRING, 9));
  test('CH = 36',        () => assertEqual(TypeId.CH, 36));
  test('CH8 = 37',       () => assertEqual(TypeId.CH8, 37));
  test('CH16 = 38',      () => assertEqual(TypeId.CH16, 38));
  test('CH32 = 39',      () => assertEqual(TypeId.CH32, 39));
  test('BOOL = 40',      () => assertEqual(TypeId.BOOL, 40));
});

// =============================== 2. deserializeValue 基础测试 ===============================

suite('2. deserializeValue 基础', () => {
  test('U8', () => {
    const data = buildValueBytes(TypeId.U8, new Uint8Array([42]));
    assertEqual(deserializeValue(data), 42);
  });

  test('U16', () => {
    const data = buildValueBytes(TypeId.U16, uint16Bytes(12345));
    assertEqual(deserializeValue(data), 12345);
  });

  test('U32', () => {
    const data = buildValueBytes(TypeId.U32, uint32Bytes(3000000000));
    assertEqual(deserializeValue(data), 3000000000);
  });

  test('U64', () => {
    const data = buildValueBytes(TypeId.U64, uint64Bytes(9007199254740991n));
    assertEqual(deserializeValue(data), 9007199254740991n);
  });

  test('I8', () => {
    const data = buildValueBytes(TypeId.I8, new Uint8Array([0xFF])); // -1
    assertEqual(deserializeValue(data), -1);
  });

  test('I8 positive', () => {
    const data = buildValueBytes(TypeId.I8, new Uint8Array([127]));
    assertEqual(deserializeValue(data), 127);
  });

  test('I16', () => {
    const data = buildValueBytes(TypeId.I16, int16Bytes(-12345));
    assertEqual(deserializeValue(data), -12345);
  });

  test('I32', () => {
    const data = buildValueBytes(TypeId.I32, int32Bytes(-100000));
    assertEqual(deserializeValue(data), -100000);
  });

  test('I32 positive', () => {
    const data = buildValueBytes(TypeId.I32, int32Bytes(100));
    assertEqual(deserializeValue(data), 100);
  });

  test('I64', () => {
    const data = buildValueBytes(TypeId.I64, int64Bytes(-9007199254740991n));
    assertEqual(deserializeValue(data), -9007199254740991n);
  });

  test('I64 positive', () => {
    const data = buildValueBytes(TypeId.I64, int64Bytes(12345678901n));
    assertEqual(deserializeValue(data), 12345678901n);
  });

  test('F32', () => {
    const data = buildValueBytes(TypeId.F32, float32Bytes(3.14));
    const val = deserializeValue(data);
    if (Math.abs(val - 3.14) > 0.001) throw new Error(`Expected ~3.14, got ${val}`);
  });

  test('F64', () => {
    const data = buildValueBytes(TypeId.F64, float64Bytes(2.718281828));
    const val = deserializeValue(data);
    if (Math.abs(val - 2.718281828) > 0.0000001) throw new Error(`Expected ~2.718281828, got ${val}`);
  });

  test('String', () => {
    const strBytes = new TextEncoder().encode('hello world');
    const data = buildValueBytes(TypeId.STRING, strBytes);
    assertEqual(deserializeValue(data), 'hello world');
  });

  test('String empty', () => {
    const data = buildValueBytes(TypeId.STRING, new Uint8Array(0));
    assertEqual(deserializeValue(data), '');
  });

  test('Bool true', () => {
    const data = buildValueBytes(TypeId.BOOL, new Uint8Array([1]));
    assertEqual(deserializeValue(data), true);
  });

  test('Bool false', () => {
    const data = buildValueBytes(TypeId.BOOL, new Uint8Array([0]));
    assertEqual(deserializeValue(data), false);
  });

  test('Bool non-standard 255', () => {
    const data = buildValueBytes(TypeId.BOOL, new Uint8Array([255]));
    assertEqual(deserializeValue(data), true);
  });

  test('Bool non-standard 2', () => {
    const data = buildValueBytes(TypeId.BOOL, new Uint8Array([2]));
    assertEqual(deserializeValue(data), true);
  });
});

// =============================== 3. deserializeValue 刁钻测试 ===============================

suite('3. deserializeValue 刁钻', () => {
  test('empty data (< 4 bytes)', () => {
    assertEqual(deserializeValue(new Uint8Array(0)), null);
    assertEqual(deserializeValue(new Uint8Array(2)), null);
    assertEqual(deserializeValue(new Uint8Array(3)), null);
  });

  test('null/undefined input', () => {
    assertEqual(deserializeValue(null), null);
    assertEqual(deserializeValue(undefined), null);
  });

  test('unknown typeId (9999)', () => {
    const data = buildValueBytes(9999, new Uint8Array([1, 2, 3]));
    const val = deserializeValue(data);
    if (!(val instanceof Uint8Array)) throw new Error(`Expected Uint8Array, got ${typeof val}`);
    assertEqual(val.length, 3);
    assertEqual(val[0], 1);
    assertEqual(val[1], 2);
    assertEqual(val[2], 3);
  });

  test('zero typeId', () => {
    const data = buildValueBytes(0, new Uint8Array([0xAA, 0xBB]));
    const val = deserializeValue(data);
    if (!(val instanceof Uint8Array)) throw new Error(`Expected Uint8Array, got ${typeof val}`);
    assertEqual(val.length, 2);
  });

  test('U8 max (255)', () => {
    const data = buildValueBytes(TypeId.U8, new Uint8Array([255]));
    assertEqual(deserializeValue(data), 255);
  });

  test('U8 zero', () => {
    const data = buildValueBytes(TypeId.U8, new Uint8Array([0]));
    assertEqual(deserializeValue(data), 0);
  });

  test('U16 max (65535)', () => {
    const data = buildValueBytes(TypeId.U16, uint16Bytes(65535));
    assertEqual(deserializeValue(data), 65535);
  });

  test('U16 zero', () => {
    const data = buildValueBytes(TypeId.U16, uint16Bytes(0));
    assertEqual(deserializeValue(data), 0);
  });

  test('U32 max (4294967295)', () => {
    const data = buildValueBytes(TypeId.U32, uint32Bytes(4294967295));
    assertEqual(deserializeValue(data), 4294967295);
  });

  test('U64 max (18446744073709551615n)', () => {
    const data = buildValueBytes(TypeId.U64, uint64Bytes(18446744073709551615n));
    assertEqual(deserializeValue(data), 18446744073709551615n);
  });

  test('U64 zero', () => {
    const data = buildValueBytes(TypeId.U64, uint64Bytes(0n));
    assertEqual(deserializeValue(data), 0n);
  });

  test('I8 min (-128)', () => {
    const data = buildValueBytes(TypeId.I8, new Uint8Array([128]));
    assertEqual(deserializeValue(data), -128);
  });

  test('I8 max (127)', () => {
    const data = buildValueBytes(TypeId.I8, new Uint8Array([127]));
    assertEqual(deserializeValue(data), 127);
  });

  test('I16 min (-32768)', () => {
    const data = buildValueBytes(TypeId.I16, int16Bytes(-32768));
    assertEqual(deserializeValue(data), -32768);
  });

  test('I16 max (32767)', () => {
    const data = buildValueBytes(TypeId.I16, int16Bytes(32767));
    assertEqual(deserializeValue(data), 32767);
  });

  test('I32 max (2147483647)', () => {
    const data = buildValueBytes(TypeId.I32, int32Bytes(2147483647));
    assertEqual(deserializeValue(data), 2147483647);
  });

  test('I32 min (-2147483648)', () => {
    const data = buildValueBytes(TypeId.I32, int32Bytes(-2147483648));
    assertEqual(deserializeValue(data), -2147483648);
  });

  test('I64 max (9223372036854775807n)', () => {
    const data = buildValueBytes(TypeId.I64, int64Bytes(9223372036854775807n));
    assertEqual(deserializeValue(data), 9223372036854775807n);
  });

  test('I64 min (-9223372036854775808n)', () => {
    const data = buildValueBytes(TypeId.I64, int64Bytes(-9223372036854775808n));
    assertEqual(deserializeValue(data), -9223372036854775808n);
  });

  test('F32 NaN', () => {
    const data = buildValueBytes(TypeId.F32, float32Bytes(NaN));
    assertNaN(deserializeValue(data));
  });

  test('F64 NaN', () => {
    const data = buildValueBytes(TypeId.F64, float64Bytes(NaN));
    assertNaN(deserializeValue(data));
  });

  test('F32 +Inf', () => {
    const data = buildValueBytes(TypeId.F32, float32Bytes(Infinity));
    assertEqual(deserializeValue(data), Infinity);
  });

  test('F32 -Inf', () => {
    const data = buildValueBytes(TypeId.F32, float32Bytes(-Infinity));
    assertEqual(deserializeValue(data), -Infinity);
  });

  test('F64 +Inf', () => {
    const data = buildValueBytes(TypeId.F64, float64Bytes(Infinity));
    assertEqual(deserializeValue(data), Infinity);
  });

  test('F64 -Inf', () => {
    const data = buildValueBytes(TypeId.F64, float64Bytes(-Infinity));
    assertEqual(deserializeValue(data), -Infinity);
  });

  test('F32 -0.0 (negative zero)', () => {
    const data = buildValueBytes(TypeId.F32, float32Bytes(-0.0));
    const val = deserializeValue(data);
    assertEqual(val, 0);
    assertEqual(1 / val, -Infinity); // 验证负零
  });

  test('F64 -0.0 (negative zero)', () => {
    const data = buildValueBytes(TypeId.F64, float64Bytes(-0.0));
    const val = deserializeValue(data);
    assertEqual(val, 0);
    assertEqual(1 / val, -Infinity); // 验证负零
  });

  test('F32 max (3.4028235e+38)', () => {
    const data = buildValueBytes(TypeId.F32, float32Bytes(3.4028234663852886e+38));
    const val = deserializeValue(data);
    if (Math.abs(val - 3.4028234663852886e+38) > 1e32) throw new Error(`Expected ~3.4028235e+38, got ${val}`);
  });

  test('F64 max (1.7976931348623157e+308)', () => {
    const data = buildValueBytes(TypeId.F64, float64Bytes(1.7976931348623157e+308));
    const val = deserializeValue(data);
    if (Math.abs(val - 1.7976931348623157e+308) > 1e290) throw new Error(`Expected ~1.7976931348623157e+308, got ${val}`);
  });

  test('F32 min positive', () => {
    const data = buildValueBytes(TypeId.F32, float32Bytes(1.1754943508222875e-38));
    const val = deserializeValue(data);
    if (Math.abs(val - 1.1754943508222875e-38) > 1e-40) throw new Error(`Expected ~1.175494e-38, got ${val}`);
  });

  test('F64 min positive', () => {
    const data = buildValueBytes(TypeId.F64, float64Bytes(2.2250738585072014e-308));
    const val = deserializeValue(data);
    if (Math.abs(val - 2.2250738585072014e-308) > 1e-310) throw new Error(`Expected ~2.2250738585072014e-308, got ${val}`);
  });

  test('UTF-8 Chinese', () => {
    const s = '你好世界';
    const data = buildValueBytes(TypeId.STRING, new TextEncoder().encode(s));
    assertEqual(deserializeValue(data), s);
  });

  test('UTF-8 Emoji', () => {
    const s = 'Hello 🎉 World 🌍';
    const data = buildValueBytes(TypeId.STRING, new TextEncoder().encode(s));
    assertEqual(deserializeValue(data), s);
  });

  test('UTF-8 CJK + Emoji mix', () => {
    const s = '中文测试 🎉🎊🎃 日本語テスト 한국어';
    const data = buildValueBytes(TypeId.STRING, new TextEncoder().encode(s));
    assertEqual(deserializeValue(data), s);
  });

  test('String with null byte', () => {
    const s = '\x00hello\x00world\x00';
    const data = buildValueBytes(TypeId.STRING, new TextEncoder().encode(s));
    assertEqual(deserializeValue(data), s);
  });

  test('String special chars', () => {
    const specials = ['\r\n\t', '\\\"\'', '<>&\"\'', '\x00\x01\x02'];
    for (const s of specials) {
      const data = buildValueBytes(TypeId.STRING, new TextEncoder().encode(s));
      assertEqual(deserializeValue(data), s);
    }
  });

  test('Large string (10000 chars)', () => {
    const largeStr = Array.from({length: 10000}, (_, i) => String.fromCharCode(65 + (i % 26))).join('');
    const data = buildValueBytes(TypeId.STRING, new TextEncoder().encode(largeStr));
    const result = deserializeValue(data);
    assertEqual(result.length, 10000);
    assertEqual(result, largeStr);
  });

  test('Invalid UTF-8: 0xFF', () => {
    const data = buildValueBytes(TypeId.STRING, new Uint8Array([0xFF]));
    const result = deserializeValue(data);
    if (typeof result !== 'string') throw new Error(`Expected string, got ${typeof result}`);
  });

  test('Invalid UTF-8: overlong NUL (0xC0 0x80)', () => {
    const data = buildValueBytes(TypeId.STRING, new Uint8Array([0xC0, 0x80]));
    const result = deserializeValue(data);
    if (typeof result !== 'string') throw new Error(`Expected string, got ${typeof result}`);
  });

  test('Invalid UTF-8: surrogate half', () => {
    const data = buildValueBytes(TypeId.STRING, new Uint8Array([0xED, 0xA0, 0x80]));
    const result = deserializeValue(data);
    if (typeof result !== 'string') throw new Error(`Expected string, got ${typeof result}`);
  });

  test('Invalid UTF-8: incomplete sequence', () => {
    const data = buildValueBytes(TypeId.STRING, new Uint8Array([0xC3, 0x28]));
    const result = deserializeValue(data);
    if (typeof result !== 'string') throw new Error(`Expected string, got ${typeof result}`);
  });

  test('Mixed valid/invalid UTF-8', () => {
    // 构造包含有效和无效 UTF-8 字节的混合序列
    const validPart = new TextEncoder().encode('abc');
    const invalidPart = new Uint8Array([0xFF, 0xFE]);
    const validSuffix = new TextEncoder().encode('def');
    const mixed = new Uint8Array(validPart.length + invalidPart.length + validSuffix.length);
    mixed.set(validPart, 0);
    mixed.set(invalidPart, validPart.length);
    mixed.set(validSuffix, validPart.length + invalidPart.length);
    const data = buildValueBytes(TypeId.STRING, mixed);
    const result = deserializeValue(data);
    if (typeof result !== 'string') throw new Error(`Expected string, got ${typeof result}`);
    if (!result.startsWith('abc')) throw new Error(`Expected starts with "abc", got "${result.substring(0, 10)}..."`);
    // 注意：由于 0xFF 0xFE 是无效 UTF-8，TextDecoder 可能用 replacement char 替代
  });

  test('U8 empty valueBytes -> 0', () => {
    const data = buildValueBytes(TypeId.U8, new Uint8Array(0));
    assertEqual(deserializeValue(data), 0);
  });

  test('U16 short valueBytes (1 byte) -> 0', () => {
    const data = buildValueBytes(TypeId.U16, new Uint8Array([0x01]));
    assertEqual(deserializeValue(data), 0);
  });

  test('I32 short valueBytes (1 byte) -> 0', () => {
    const data = buildValueBytes(TypeId.I32, new Uint8Array([0x01]));
    assertEqual(deserializeValue(data), 0);
  });

  test('F64 short valueBytes (4 bytes) -> 0.0', () => {
    const data = buildValueBytes(TypeId.F64, new Uint8Array([1, 2, 3, 4]));
    assertEqual(deserializeValue(data), 0.0);
  });

  test('Bool empty valueBytes -> false', () => {
    const data = buildValueBytes(TypeId.BOOL, new Uint8Array(0));
    assertEqual(deserializeValue(data), false);
  });

  test('I64 short valueBytes (4 bytes) -> 0n', () => {
    const data = buildValueBytes(TypeId.I64, new Uint8Array([1, 2, 3, 4]));
    assertEqual(deserializeValue(data), 0n);
  });

  test('U64 short valueBytes (4 bytes) -> 0n', () => {
    const data = buildValueBytes(TypeId.U64, new Uint8Array([1, 2, 3, 4]));
    assertEqual(deserializeValue(data), 0n);
  });

  test('Type mismatch: i32 deserialized is not float', () => {
    const data = buildValueBytes(TypeId.I32, int32Bytes(100));
    const val = deserializeValue(data);
    if (typeof val !== 'number' || !Number.isInteger(val)) throw new Error(`Expected integer, got ${typeof val} ${val}`);
    assertEqual(val, 100);
  });

  test('F32 round-trip stress (1000 cycles)', () => {
    for (let i = 0; i < 1000; i++) {
      const data = buildValueBytes(TypeId.F32, float32Bytes(i * 0.001));
      const val = deserializeValue(data);
      if (Math.abs(val - i * 0.001) > 0.01) throw new Error(`Cycle ${i}: Expected ~${i * 0.001}, got ${val}`);
    }
  });

  test('I32 round-trip stress (1000 cycles)', () => {
    for (let i = 0; i < 1000; i++) {
      const data = buildValueBytes(TypeId.I32, int32Bytes(i));
      const val = deserializeValue(data);
      assertEqual(val, i);
    }
  });

  // ── CH 类型反序列化测试 ──

  test('CH basic', () => {
    const data = buildValueBytes(TypeId.CH, new Uint8Array([0x41])); // 'A'
    assertEqual(deserializeValue(data), 0x41);
  });

  test('CH8 basic', () => {
    const data = buildValueBytes(TypeId.CH8, new Uint8Array([0x42])); // 'B'
    assertEqual(deserializeValue(data), 0x42);
  });

  test('CH16 basic', () => {
    const data = buildValueBytes(TypeId.CH16, uint16Bytes(0x4e2d)); // 中
    assertEqual(deserializeValue(data), 0x4e2d);
  });

  test('CH32 basic', () => {
    const data = buildValueBytes(TypeId.CH32, uint32Bytes(0x1f600)); // 😀
    assertEqual(deserializeValue(data), 0x1f600);
  });

  test('CH max (255)', () => {
    const data = buildValueBytes(TypeId.CH, new Uint8Array([255]));
    assertEqual(deserializeValue(data), 255);
  });

  test('CH8 max (255)', () => {
    const data = buildValueBytes(TypeId.CH8, new Uint8Array([255]));
    assertEqual(deserializeValue(data), 255);
  });

  test('CH16 max (65535)', () => {
    const data = buildValueBytes(TypeId.CH16, uint16Bytes(65535));
    assertEqual(deserializeValue(data), 65535);
  });

  test('CH32 max (4294967295)', () => {
    const data = buildValueBytes(TypeId.CH32, uint32Bytes(4294967295));
    assertEqual(deserializeValue(data), 4294967295);
  });

  test('CH zero', () => {
    const data = buildValueBytes(TypeId.CH, new Uint8Array([0]));
    assertEqual(deserializeValue(data), 0);
  });

  test('CH16 zero', () => {
    const data = buildValueBytes(TypeId.CH16, uint16Bytes(0));
    assertEqual(deserializeValue(data), 0);
  });

  test('CH32 zero', () => {
    const data = buildValueBytes(TypeId.CH32, uint32Bytes(0));
    assertEqual(deserializeValue(data), 0);
  });

  test('CH empty valueBytes -> 0', () => {
    const data = buildValueBytes(TypeId.CH, new Uint8Array(0));
    assertEqual(deserializeValue(data), 0);
  });

  test('CH16 short valueBytes (1 byte) -> 0', () => {
    const data = buildValueBytes(TypeId.CH16, new Uint8Array([0x41]));
    assertEqual(deserializeValue(data), 0);
  });

  test('CH32 short valueBytes (2 bytes) -> 0', () => {
    const data = buildValueBytes(TypeId.CH32, new Uint8Array([0x41, 0x42]));
    assertEqual(deserializeValue(data), 0);
  });
});

// =============================== 4. MousePosition 访问器测试 ===============================

suite('4. MousePositionAccessor', () => {
  const acc = new MousePositionAccessor();

  test('fieldCount = 2', () => assertEqual(acc.fieldCount(), 2));

  test('getField default values', () => {
    const obj = new MousePosition();
    assertEqual(acc.getField(obj, 0), 0);
    assertEqual(acc.getField(obj, 1), 0);
  });

  test('setField and getField', () => {
    const obj = new MousePosition();
    acc.setField(obj, 0, 100);
    acc.setField(obj, 1, 200);
    assertEqual(acc.getField(obj, 0), 100);
    assertEqual(acc.getField(obj, 1), 200);
    assertEqual(obj.x, 100);
    assertEqual(obj.y, 200);
  });

  test('getField invalid index throws', () => {
    const obj = new MousePosition();
    assertThrows(() => acc.getField(obj, 99));
  });

  test('setField invalid index throws', () => {
    const obj = new MousePosition();
    assertThrows(() => acc.setField(obj, 99, 1));
  });

  test('getField negative index throws', () => {
    const obj = new MousePosition();
    assertThrows(() => acc.getField(obj, -1));
  });

  test('setField negative index throws', () => {
    const obj = new MousePosition();
    assertThrows(() => acc.setField(obj, -1, 1));
  });

  test('i32 max/min boundary', () => {
    const obj = new MousePosition();
    acc.setField(obj, 0, 2147483647);
    acc.setField(obj, 1, -2147483648);
    assertEqual(obj.x, 2147483647);
    assertEqual(obj.y, -2147483648);
    assertEqual(acc.getField(obj, 0), 2147483647);
    assertEqual(acc.getField(obj, 1), -2147483648);
  });

  test('repeated get/set (100 iterations)', () => {
    const obj = new MousePosition();
    for (let i = 0; i < 100; i++) {
      acc.setField(obj, 0, i);
      acc.setField(obj, 1, i * 2);
      assertEqual(acc.getField(obj, 0), i);
      assertEqual(acc.getField(obj, 1), i * 2);
    }
  });

  test('multiple objects same accessor', () => {
    const obj1 = new MousePosition(); obj1.x = 1; obj1.y = 2;
    const obj2 = new MousePosition(); obj2.x = 10; obj2.y = 20;
    const obj3 = new MousePosition(); obj3.x = 100; obj3.y = 200;

    assertEqual(acc.getField(obj1, 0), 1);
    assertEqual(acc.getField(obj2, 0), 10);
    assertEqual(acc.getField(obj3, 0), 100);

    acc.setField(obj1, 0, 999);
    assertEqual(acc.getField(obj1, 0), 999);
    assertEqual(acc.getField(obj2, 0), 10); // 不受影响
    assertEqual(acc.getField(obj3, 0), 100); // 不受影响
  });

  // 刁钻：用 MousePosition accessor 操作 MQTT 对象（鸭子类型）
  test('wrong struct type getField', () => {
    const obj = new MQTT(); obj.host = 'localhost'; obj.user = 'admin'; obj.pwd = 'secret';
    // MQTT 没有 x 属性，但 getField 看起来会返回 undefined
    // 如果 sp-gen 没有类型检查，这会静默返回 undefined
    const val = acc.getField(obj, 0);
    // 在 JS 中，访问不存在的属性返回 undefined
    assertEqual(val, undefined);
  });

  test('wrong struct type setField', () => {
    const obj = new MQTT();
    acc.setField(obj, 0, 42);
    // JS 鸭子类型会动态添加属性
    assertEqual(obj.x, 42);
  });

  test('getField on plain object', () => {
    const obj = {};
    const val = acc.getField(obj, 0);
    assertEqual(val, undefined);
  });

  test('setField on plain object', () => {
    const obj = {};
    acc.setField(obj, 0, 42);
    assertEqual(acc.getField(obj, 0), 42);
    assertEqual(obj.x, 42);
  });

  test('setField with float to int field', () => {
    // i32 类型字段通过 val | 0 截断为整数，3.14 → 3
    const obj = new MousePosition();
    acc.setField(obj, 0, 3.14);
    assertEqual(acc.getField(obj, 0), 3);
    assertEqual(obj.x, 3);
    // 验证确实是整数
    if (!Number.isInteger(obj.x)) throw new Error('Expected integer, got ' + obj.x);
  });
});

// =============================== 5. MQTT 访问器测试 ===============================

suite('5. MQTTAccessor', () => {
  const acc = new MQTTAccessor();

  test('fieldCount = 3', () => assertEqual(acc.fieldCount(), 3));

  test('getField', () => {
    const obj = new MQTT();
    obj.host = 'localhost';
    obj.user = 'admin';
    obj.pwd = 'secret';
    assertEqual(acc.getField(obj, 0), 'localhost');
    assertEqual(acc.getField(obj, 1), 'admin');
    assertEqual(acc.getField(obj, 2), 'secret');
  });

  test('setField', () => {
    const obj = new MQTT();
    acc.setField(obj, 0, 'mqtt.example.com');
    acc.setField(obj, 1, 'user1');
    acc.setField(obj, 2, 'pass123');
    assertEqual(obj.host, 'mqtt.example.com');
    assertEqual(obj.user, 'user1');
    assertEqual(obj.pwd, 'pass123');
  });

  test('setField empty string', () => {
    const obj = new MQTT();
    obj.host = 'test'; obj.user = 'test'; obj.pwd = 'test';
    acc.setField(obj, 0, '');
    acc.setField(obj, 1, '');
    acc.setField(obj, 2, '');
    assertEqual(obj.host, '');
    assertEqual(obj.user, '');
    assertEqual(obj.pwd, '');
  });

  test('setField UTF-8 Chinese + Emoji', () => {
    const obj = new MQTT();
    acc.setField(obj, 0, '中文主机');
    acc.setField(obj, 1, '用户🎉');
    assertEqual(obj.host, '中文主机');
    assertEqual(obj.user, '用户🎉');
  });

  test('out of bounds', () => {
    const obj = new MQTT();
    assertThrows(() => acc.getField(obj, 3));
    assertThrows(() => acc.setField(obj, 3, 'x'));
  });
});

// =============================== 6. Test 访问器测试 ===============================

suite('6. TestAccessor', () => {
  const acc = new TestAccessor();

  test('fieldCount = 7', () => assertEqual(acc.fieldCount(), 7));

  test('getField', () => {
    const obj = new Test();
    obj.name = 'net1';
    obj.pwd = 'pwd1';
    obj.gateWay = '192.168.1.1';
    obj.mask = '255.255.255.0';
    obj.ip = '192.168.1.100';
    obj.dns1 = '8.8.8.8';
    obj.dns2 = '8.8.4.4';
    assertEqual(acc.getField(obj, 0), 'net1');
    assertEqual(acc.getField(obj, 4), '192.168.1.100');
    assertEqual(acc.getField(obj, 6), '8.8.4.4');
  });

  test('setField', () => {
    const obj = new Test();
    acc.setField(obj, 0, 'test-net');
    acc.setField(obj, 3, '255.0.0.0');
    acc.setField(obj, 6, '1.1.1.1');
    assertEqual(obj.name, 'test-net');
    assertEqual(obj.mask, '255.0.0.0');
    assertEqual(obj.dns2, '1.1.1.1');
  });

  test('all fields round-trip', () => {
    const obj = new Test();
    const fields = ['name1', 'pwd1', 'gw1', 'mask1', 'ip1', 'Dns1_1', 'Dns2_1'];
    for (let i = 0; i < fields.length; i++) {
      acc.setField(obj, i, fields[i]);
    }
    for (let i = 0; i < fields.length; i++) {
      assertEqual(acc.getField(obj, i), fields[i]);
    }
  });

  test('setField out of order', () => {
    const obj = new Test();
    acc.setField(obj, 5, 'Dns1_val');
    acc.setField(obj, 0, 'name_val');
    acc.setField(obj, 6, 'Dns2_val');
    acc.setField(obj, 2, 'gw_val');
    assertEqual(obj.name, 'name_val');
    assertEqual(obj.gateWay, 'gw_val');
    assertEqual(obj.dns1, 'Dns1_val');
    assertEqual(obj.dns2, 'Dns2_val');
  });

  test('out of bounds', () => {
    const obj = new Test();
    assertThrows(() => acc.getField(obj, 7));
    assertThrows(() => acc.setField(obj, 7, 'x'));
  });
});

// =============================== 7. AllBasicTypes 访问器测试 ===============================

suite('7. AllBasicTypesAccessor', () => {
  const acc = new AllBasicTypesAccessor();

  test('fieldCount = 15', () => assertEqual(acc.fieldCount(), 15));

  test('getField', () => {
    const obj = new AllBasicTypes();
    obj.b = true;
    obj.i8_v = -1;
    obj.u8_v = 255;
    obj.i16_v = -32768;
    obj.u16_v = 65535;
    obj.i32_v = -2147483648;
    obj.u32_v = 4294967295;
    obj.i64_v = -9223372036854775808n;
    obj.u64_v = 18446744073709551615n;
    obj.f = 1.5;
    obj.d = 2.718281828;
    obj.c = 65;
    obj.c8 = 66;
    obj.c16 = 0x4e2d;
    obj.c32 = 0x1f600;

    assertEqual(acc.getField(obj, 0), true);
    assertEqual(acc.getField(obj, 1), -1);
    assertEqual(acc.getField(obj, 2), 255);
    assertEqual(acc.getField(obj, 5), -2147483648);
    assertEqual(acc.getField(obj, 6), 4294967295);
    assertEqual(acc.getField(obj, 7), -9223372036854775808n);
    assertEqual(acc.getField(obj, 8), 18446744073709551615n);
    if (Math.abs(acc.getField(obj, 9) - 1.5) > 0.001) throw new Error(`Expected ~1.5`);
    if (Math.abs(acc.getField(obj, 10) - 2.718281828) > 0.0000001) throw new Error(`Expected ~2.718281828`);
    assertEqual(acc.getField(obj, 11), 65);
    assertEqual(acc.getField(obj, 14), 0x1f600);
  });

  test('setField', () => {
    const obj = new AllBasicTypes();
    acc.setField(obj, 0, true);
    acc.setField(obj, 1, -128);
    acc.setField(obj, 2, 128);
    acc.setField(obj, 5, 42);
    acc.setField(obj, 9, 3.14);
    acc.setField(obj, 10, 2.71);
    acc.setField(obj, 11, 88);
    acc.setField(obj, 14, 0x263a);

    assertEqual(obj.b, true);
    assertEqual(obj.i8_v, -128);
    assertEqual(obj.u8_v, 128);
    assertEqual(obj.i32_v, 42);
    if (Math.abs(obj.f - 3.14) > 0.001) throw new Error(`Expected ~3.14`);
    if (Math.abs(obj.d - 2.71) > 0.0000001) throw new Error(`Expected ~2.71`);
    assertEqual(obj.c, 88);
    assertEqual(obj.c32, 0x263a);
  });

  test('zero values', () => {
    const obj = new AllBasicTypes();
    assertEqual(acc.getField(obj, 0), false);
    assertEqual(acc.getField(obj, 1), 0);
    assertEqual(acc.getField(obj, 5), 0);
    assertEqual(acc.getField(obj, 7), 0n);
    assertEqual(acc.getField(obj, 8), 0n);
  });

  test('setF32 NaN', () => {
    const obj = new AllBasicTypes();
    acc.setField(obj, 9, NaN);
    assertNaN(obj.f);
    assertNaN(acc.getField(obj, 9));
  });

  test('setF64 +Inf', () => {
    const obj = new AllBasicTypes();
    acc.setField(obj, 10, Infinity);
    assertEqual(obj.d, Infinity);
    assertEqual(acc.getField(obj, 10), Infinity);
  });

  test('setF64 -Inf', () => {
    const obj = new AllBasicTypes();
    acc.setField(obj, 10, -Infinity);
    assertEqual(obj.d, -Infinity);
    assertEqual(acc.getField(obj, 10), -Infinity);
  });

  test('setF32 -0.0', () => {
    const obj = new AllBasicTypes();
    acc.setField(obj, 9, -0.0);
    assertEqual(obj.f, 0);
    assertEqual(1 / obj.f, -Infinity); // 验证负零
  });

  test('int boundary values', () => {
    const obj = new AllBasicTypes();
    acc.setField(obj, 1, 127); // i8 max
    assertEqual(obj.i8_v, 127);
    acc.setField(obj, 1, -128); // i8 min
    assertEqual(obj.i8_v, -128);
    acc.setField(obj, 2, 255); // u8 max
    assertEqual(obj.u8_v, 255);
    acc.setField(obj, 2, 0); // u8 min
    assertEqual(obj.u8_v, 0);
    acc.setField(obj, 4, 65535); // u16 max
    assertEqual(obj.u16_v, 65535);
    acc.setField(obj, 7, 9223372036854775807n); // i64 max
    assertEqual(obj.i64_v, 9223372036854775807n);
    acc.setField(obj, 7, -9223372036854775808n); // i64 min
    assertEqual(obj.i64_v, -9223372036854775808n);
    acc.setField(obj, 8, 18446744073709551615n); // u64 max
    assertEqual(obj.u64_v, 18446744073709551615n);
  });

  test('int out-of-range truncation', () => {
    const obj = new AllBasicTypes();
    // i8: (val << 24) >> 24 — 超出范围截断为 8 位有符号
    acc.setField(obj, 1, 128);
    assertEqual(obj.i8_v, -128); // 128 作为无符号 = -128 有符号
    acc.setField(obj, 1, 255);
    assertEqual(obj.i8_v, -1);   // 255 作为无符号 = -1 有符号
    acc.setField(obj, 1, 256);
    assertEqual(obj.i8_v, 0);    // 256 溢出 8 位归零

    // u8: val & 0xFF — 超出范围截断为 8 位无符号
    acc.setField(obj, 2, 256);
    assertEqual(obj.u8_v, 0);    // 256 & 0xFF = 0
    acc.setField(obj, 2, 257);
    assertEqual(obj.u8_v, 1);    // 257 & 0xFF = 1
    acc.setField(obj, 2, -1);
    assertEqual(obj.u8_v, 255);  // (-1) & 0xFF = 255

    // i16: (val << 16) >> 16 — 超出范围截断为 16 位有符号
    acc.setField(obj, 3, 32768);
    assertEqual(obj.i16_v, -32768); // 32768 作为无符号 = -32768 有符号
    acc.setField(obj, 3, 65535);
    assertEqual(obj.i16_v, -1);     // 65535 作为无符号 = -1 有符号
    acc.setField(obj, 3, 65536);
    assertEqual(obj.i16_v, 0);      // 65536 溢出 16 位归零

    // u16: val & 0xFFFF — 超出范围截断为 16 位无符号
    acc.setField(obj, 4, 65536);
    assertEqual(obj.u16_v, 0);   // 65536 & 0xFFFF = 0
    acc.setField(obj, 4, 65537);
    assertEqual(obj.u16_v, 1);   // 65537 & 0xFFFF = 1
    acc.setField(obj, 4, -1);
    assertEqual(obj.u16_v, 65535); // (-1) & 0xFFFF = 65535

    // u32: val >>> 0 — 超出范围截断为 32 位无符号
    acc.setField(obj, 6, -1);
    assertEqual(obj.u32_v, 4294967295); // (-1) >>> 0 = 4294967295
    acc.setField(obj, 6, 4294967296);
    assertEqual(obj.u32_v, 0);          // 4294967296 >>> 0 = 0

    // i32: val | 0 — 超出范围截断为 32 位有符号
    acc.setField(obj, 5, 2147483648);
    assertEqual(obj.i32_v, -2147483648); // 2147483648 | 0 = -2147483648
    acc.setField(obj, 5, 4294967295);
    assertEqual(obj.i32_v, -1);          // 4294967295 | 0 = -1
  });

  test('CH boundary and truncation', () => {
    const obj = new AllBasicTypes();
    // CH (ch): val & 0xFF — 8 位无符号截断
    acc.setField(obj, 11, 0);
    assertEqual(obj.c, 0);
    acc.setField(obj, 11, 255);
    assertEqual(obj.c, 255);
    acc.setField(obj, 11, 256);
    assertEqual(obj.c, 0);    // 256 & 0xFF = 0
    acc.setField(obj, 11, -1);
    assertEqual(obj.c, 255);  // (-1) & 0xFF = 255

    // CH8 (ch8): val & 0xFF — 8 位无符号截断
    acc.setField(obj, 12, 256);
    assertEqual(obj.c8, 0);
    acc.setField(obj, 12, -1);
    assertEqual(obj.c8, 255);

    // CH16 (ch16): val & 0xFFFF — 16 位无符号截断
    acc.setField(obj, 13, 0);
    assertEqual(obj.c16, 0);
    acc.setField(obj, 13, 65535);
    assertEqual(obj.c16, 65535);
    acc.setField(obj, 13, 65536);
    assertEqual(obj.c16, 0);    // 65536 & 0xFFFF = 0
    acc.setField(obj, 13, -1);
    assertEqual(obj.c16, 65535); // (-1) & 0xFFFF = 65535

    // CH32 (ch32): val >>> 0 — 32 位无符号截断
    acc.setField(obj, 14, 0);
    assertEqual(obj.c32, 0);
    acc.setField(obj, 14, 4294967295);
    assertEqual(obj.c32, 4294967295);
    acc.setField(obj, 14, -1);
    assertEqual(obj.c32, 4294967295); // (-1) >>> 0 = 4294967295
    acc.setField(obj, 14, 4294967296);
    assertEqual(obj.c32, 0);          // 4294967296 >>> 0 = 0
  });

  test('setF32 from float64', () => {
    const obj = new AllBasicTypes();
    acc.setField(obj, 9, 3.141592653589793); // 这是 float64 精度
    const val = acc.getField(obj, 9);
    if (Math.abs(val - 3.141592653589793) > 0.000001) throw new Error(`Expected ~3.14159265, got ${val}`);
  });

  test('setF64 from float32', () => {
    const obj = new AllBasicTypes();
    acc.setField(obj, 10, Math.fround(2.71828)); // float32 精度
    const val = acc.getField(obj, 10);
    if (Math.abs(val - Math.fround(2.71828)) > 0.000001) throw new Error(`Expected ~${Math.fround(2.71828)}, got ${val}`);
  });

  test('all fields full round-trip', () => {
    const acc = new AllBasicTypesAccessor();
    const obj = new AllBasicTypes();
    const values = [
      true,           // 0: b
      -100,           // 1: i8_v
      200,            // 2: u8_v
      -30000,         // 3: i16_v
      60000,          // 4: u16_v
      -2000000000,    // 5: i32_v
      4000000000,     // 6: u32_v
      -9000000000000n,// 7: i64_v
      18000000000000n,// 8: u64_v
      1.23,           // 9: f
      4.567,          // 10: d
      65,             // 11: c
      66,             // 12: c8
      0x4e2d,         // 13: c16
      0x1f600,        // 14: c32
    ];
    for (let i = 0; i < values.length; i++) {
      acc.setField(obj, i, values[i]);
    }
    for (let i = 0; i < values.length; i++) {
      const got = acc.getField(obj, i);
      if (typeof values[i] === 'number' && !Number.isInteger(values[i])) {
        if (Math.abs(got - values[i]) > 0.001) throw new Error(`field ${i}: expected ~${values[i]}, got ${got}`);
      } else {
        assertEqual(got, values[i], `field ${i}: expected ${values[i]}, got ${got}`);
      }
    }
  });

  test('out of bounds', () => {
    const obj = new AllBasicTypes();
    assertThrows(() => acc.getField(obj, 15));
    assertThrows(() => acc.setField(obj, 15, 0));
  });
});

// =============================== 8. Child 访问器测试 ===============================

suite('8. ChildAccessor', () => {
  const acc = new ChildAccessor();

  test('fieldCount = 1', () => assertEqual(acc.fieldCount(), 1));

  test('getField', () => {
    const obj = new Child(); obj.child_field = 999;
    assertEqual(acc.getField(obj, 0), 999);
  });

  test('setField', () => {
    const obj = new Child();
    acc.setField(obj, 0, 777);
    assertEqual(obj.child_field, 777);
  });

  test('out of bounds', () => {
    const obj = new Child();
    assertThrows(() => acc.getField(obj, 1));
    assertThrows(() => acc.setField(obj, 1, 0));
  });

  test('negative index', () => {
    const obj = new Child();
    assertThrows(() => acc.getField(obj, -1));
    assertThrows(() => acc.setField(obj, -1, 0));
  });
});

// =============================== 9. PointerDemo 访问器测试 ===============================

suite('9. PointerDemoAccessor', () => {
  const acc = new PointerDemoAccessor();

  test('fieldCount = 4', () => assertEqual(acc.fieldCount(), 4));

  test('getSetField', () => {
    const obj = new PointerDemo();
    acc.setField(obj, 0, 'raw_value');
    acc.setField(obj, 1, 42);
    acc.setField(obj, 2, 'unique_value');
    acc.setField(obj, 3, 3.14);
    assertEqual(acc.getField(obj, 0), 'raw_value');
    assertEqual(acc.getField(obj, 1), 42);
    assertEqual(acc.getField(obj, 2), 'unique_value');
    assertEqual(acc.getField(obj, 3), 3.14);
  });

  test('nil fields', () => {
    const obj = new PointerDemo();
    assertEqual(acc.getField(obj, 0), null);
    assertEqual(acc.getField(obj, 1), null);
    assertEqual(acc.getField(obj, 2), null);
    assertEqual(acc.getField(obj, 3), null);
  });
});

// =============================== 10. ShadowTestData 访问器测试 ===============================

suite('10. ShadowTestDataAccessor', () => {
  const acc = new ShadowTestDataAccessor();

  test('fieldCount = 4', () => assertEqual(acc.fieldCount(), 4));

  test('getSetField', () => {
    const obj = new ShadowTestData();
    obj.numbers = [1, 2, 3];
    obj.items = {'1': 'one', '2': 'two'};
    obj.optVal = null;
    const pos = new MousePosition(); pos.x = 5; pos.y = 10;
    obj.pos = pos;

    assertDeepEqual(acc.getField(obj, 0), [1, 2, 3]);
    assertDeepEqual(acc.getField(obj, 1), {'1': 'one', '2': 'two'});
    assertEqual(acc.getField(obj, 2), null);
    assertEqual(acc.getField(obj, 3), pos);
  });

  test('setNumbers', () => {
    const obj = new ShadowTestData();
    const expected = [10, 20, 30];
    acc.setField(obj, 0, expected);
    assertDeepEqual(obj.numbers, expected);
    assertDeepEqual(acc.getField(obj, 0), expected);
  });

  test('setOptVal', () => {
    const obj = new ShadowTestData();
    acc.setField(obj, 2, 42);
    assertEqual(obj.optVal, 42);
    assertEqual(acc.getField(obj, 2), 42);
  });

  test('setPos', () => {
    const obj = new ShadowTestData();
    const pos = new MousePosition(); pos.x = 100; pos.y = 200;
    acc.setField(obj, 3, pos);
    assertEqual(obj.pos, pos);
    assertEqual(acc.getField(obj, 3), pos);
  });
});

// =============================== 11. Device 访问器测试 ===============================

suite('11. DeviceAccessor', () => {
  const acc = new DeviceAccessor();

  test('fieldCount = 3', () => assertEqual(acc.fieldCount(), 3));

  test('getSetField', () => {
    const obj = new Device();
    obj.deviceId = 'dev-001';
    obj.manufacturer = 'ACME Corp';

    assertEqual(acc.getField(obj, 0), 'dev-001');
    assertEqual(acc.getField(obj, 1), 'ACME Corp');

    acc.setField(obj, 0, 'dev-002');
    acc.setField(obj, 1, 'NewCorp');
    assertEqual(obj.deviceId, 'dev-002');
    assertEqual(obj.manufacturer, 'NewCorp');
  });

  test('lastSeen is null by default', () => {
    const obj = new Device();
    assertEqual(acc.getField(obj, 2), null);
  });
});

// =============================== 12. NetworkDevice 访问器测试 ===============================

suite('12. NetworkDeviceAccessor', () => {
  const acc = new NetworkDeviceAccessor();

  test('fieldCount = 3', () => assertEqual(acc.fieldCount(), 3));

  test('getField', () => {
    const obj = new NetworkDevice();
    obj.ipAddress = '192.168.1.1';
    obj.macAddress = 'AA:BB:CC:DD:EE:FF';
    obj.port = 8080;
    assertEqual(acc.getField(obj, 0), '192.168.1.1');
    assertEqual(acc.getField(obj, 1), 'AA:BB:CC:DD:EE:FF');
    assertEqual(acc.getField(obj, 2), 8080);
  });

  test('setField', () => {
    const obj = new NetworkDevice();
    acc.setField(obj, 0, '10.0.0.1');
    acc.setField(obj, 1, '00:11:22:33:44:55');
    acc.setField(obj, 2, 443);
    assertEqual(obj.ipAddress, '10.0.0.1');
    assertEqual(obj.macAddress, '00:11:22:33:44:55');
    assertEqual(obj.port, 443);
  });

  test('port boundary', () => {
    const obj = new NetworkDevice();
    acc.setField(obj, 2, 0);
    assertEqual(obj.port, 0);
    acc.setField(obj, 2, 65535);
    assertEqual(obj.port, 65535);
  });
});

// =============================== 13. TemplateContainer 访问器测试 ===============================

suite('13. TemplateContainerAccessor', () => {
  const acc = new TemplateContainerAccessor();

  test('fieldCount = 10', () => assertEqual(acc.fieldCount(), 10));

  test('getSet string fields', () => {
    const obj = new TemplateContainer();
    obj.s = 'hello';
    obj.u8s = 'world';
    assertEqual(acc.getField(obj, 0), 'hello');
    assertEqual(acc.getField(obj, 1), 'world');

    acc.setField(obj, 0, 'updated');
    acc.setField(obj, 1, 'changed');
    assertEqual(obj.s, 'updated');
    assertEqual(obj.u8s, 'changed');
  });

  test('setVec (vector<int>)', () => {
    const obj = new TemplateContainer();
    const expected = [1, 2, 3];
    acc.setField(obj, 2, expected);
    assertDeepEqual(obj.vec, expected);
    assertDeepEqual(acc.getField(obj, 2), expected);
  });

  test('setDeq (deque<double>)', () => {
    const obj = new TemplateContainer();
    const expected = [1.1, 2.2, 3.3];
    acc.setField(obj, 3, expected);
    assertDeepEqual(obj.deq, expected);
    assertDeepEqual(acc.getField(obj, 3), expected);
  });

  test('setLst (list<string>)', () => {
    const obj = new TemplateContainer();
    const expected = ['a', 'b', 'c'];
    acc.setField(obj, 4, expected);
    assertDeepEqual(obj.lst, expected);
  });

  test('setMap (map<int, string>)', () => {
    const obj = new TemplateContainer();
    const expected = {1: 'one', 2: 'two'};
    acc.setField(obj, 8, expected);
    assertDeepEqual(obj.intStringMap, expected);
  });

  test('setStringFloatHashMap (unordered_map<string, float>)', () => {
    const obj = new TemplateContainer();
    const expected = {'pi': 3.14, 'e': 2.718};
    acc.setField(obj, 9, expected);
    assertDeepEqual(obj.stringFloatHashMap, expected);
  });

  test('nil container fields', () => {
    const obj = new TemplateContainer();
    assertEqual(acc.getField(obj, 2), null); // vec
    assertEqual(acc.getField(obj, 5), null); // shortForwardList
    assertEqual(acc.getField(obj, 6), null); // uintSet
  });
});

// =============================== 14. PointerContainer 访问器测试 ===============================

suite('14. PointerContainerAccessor', () => {
  const acc = new PointerContainerAccessor();

  test('fieldCount = 3', () => assertEqual(acc.fieldCount(), 3));

  test('setRawPtr', () => {
    const obj = new PointerContainer();
    acc.setField(obj, 0, 42);
    assertEqual(obj.raw_ptr, 42);
    assertEqual(acc.getField(obj, 0), 42);
  });

  test('setSharedPtrInt', () => {
    const obj = new PointerContainer();
    acc.setField(obj, 1, 100);
    assertEqual(obj.shared_ptr_int, 100);
    assertEqual(acc.getField(obj, 1), 100);
  });

  test('setUniquePtrInt', () => {
    const obj = new PointerContainer();
    acc.setField(obj, 2, 200);
    assertEqual(obj.unique_ptr_int, 200);
    assertEqual(acc.getField(obj, 2), 200);
  });
});

// =============================== 15. ComplexTemplateNesting 访问器测试 ===============================

suite('15. ComplexTemplateNestingAccessor', () => {
  const acc = new ComplexTemplateNestingAccessor();

  test('fieldCount = 4', () => assertEqual(acc.fieldCount(), 4));

  test('setNestedVectors (vector<vector<vector<u64>>>)', () => {
    const obj = new ComplexTemplateNesting();
    const expected = [[[1, 2], [3]], [[4, 5, 6]]];
    acc.setField(obj, 0, expected);
    assertDeepEqual(obj.nestedVectors, expected);
    assertDeepEqual(acc.getField(obj, 0), expected);
  });

  test('setArrayVectors (vector<vector<f32>>)', () => {
    const obj = new ComplexTemplateNesting();
    const expected = [[1.0, 2.0], [3.0, 4.0]];
    acc.setField(obj, 1, expected);
    assertDeepEqual(obj.arrayVectors, expected);
  });

  test('setMapVectors (map<string, vector<u32>>)', () => {
    const obj = new ComplexTemplateNesting();
    const expected = {'a': [1, 2], 'b': [3, 4]};
    acc.setField(obj, 2, expected);
    assertDeepEqual(obj.mapVectors, expected);
  });

  test('setSetVecs (set<vector<i64>>)', () => {
    const obj = new ComplexTemplateNesting();
    const expected = [[1, 2], [3, 4]];
    acc.setField(obj, 3, expected);
    assertDeepEqual(obj.setVecs, expected);
  });
});

// =============================== 16. TemplateAndPointer 访问器测试 ===============================

suite('16. TemplateAndPointerAccessor', () => {
  const acc = new TemplateAndPointerAccessor();

  test('fieldCount = 2', () => assertEqual(acc.fieldCount(), 2));

  test('setVRawPtr (vector<int*>)', () => {
    const obj = new TemplateAndPointer();
    const expected = [1, 2, 3];
    acc.setField(obj, 0, expected);
    assertDeepEqual(obj.v_raw_ptr, expected);
    assertDeepEqual(acc.getField(obj, 0), expected);
  });

  test('setMStrSharedPtr (map<string, Sptr<int>>)', () => {
    const obj = new TemplateAndPointer();
    const expected = {'key1': 100, 'key2': 200};
    acc.setField(obj, 1, expected);
    assertDeepEqual(obj.m_str_shared_ptr, expected);
    assertDeepEqual(acc.getField(obj, 1), expected);
  });
});

// =============================== 17. SpoiAccessorRegistry 测试 ===============================

suite('17. SpoiAccessorRegistry', () => {
  test('is a Map', () => {
    if (!(SpoiAccessorRegistry instanceof Map)) throw new Error('Should be a Map');
  });

  test('contains all 13 types', () => {
    const expectedTypes = [
      'MousePosition', 'MQTT', 'Test', 'AllBasicTypes', 'Child',
      'PointerDemo', 'ShadowTestData', 'Device', 'NetworkDevice',
      'TemplateContainer', 'PointerContainer', 'ComplexTemplateNesting', 'TemplateAndPointer',
    ];
    assertEqual(SpoiAccessorRegistry.size, expectedTypes.length);
    for (const typeName of expectedTypes) {
      if (!SpoiAccessorRegistry.has(typeName)) throw new Error(`Registry missing type: ${typeName}`);
    }
  });

  test('each entry is SpoiAccessor instance', () => {
    for (const [name, accessor] of SpoiAccessorRegistry) {
      if (!(accessor instanceof SpoiAccessor)) throw new Error(`${name} should be SpoiAccessor instance`);
    }
  });

  test('get via name and verify fieldCount', () => {
    assertEqual(SpoiAccessorRegistry.get('MousePosition').fieldCount(), 2);
    assertEqual(SpoiAccessorRegistry.get('MQTT').fieldCount(), 3);
    assertEqual(SpoiAccessorRegistry.get('Test').fieldCount(), 7);
    assertEqual(SpoiAccessorRegistry.get('AllBasicTypes').fieldCount(), 15);
    assertEqual(SpoiAccessorRegistry.get('Child').fieldCount(), 1);
    assertEqual(SpoiAccessorRegistry.get('PointerDemo').fieldCount(), 4);
    assertEqual(SpoiAccessorRegistry.get('ShadowTestData').fieldCount(), 4);
    assertEqual(SpoiAccessorRegistry.get('Device').fieldCount(), 3);
    assertEqual(SpoiAccessorRegistry.get('NetworkDevice').fieldCount(), 3);
    assertEqual(SpoiAccessorRegistry.get('TemplateContainer').fieldCount(), 10);
    assertEqual(SpoiAccessorRegistry.get('PointerContainer').fieldCount(), 3);
    assertEqual(SpoiAccessorRegistry.get('ComplexTemplateNesting').fieldCount(), 4);
    assertEqual(SpoiAccessorRegistry.get('TemplateAndPointer').fieldCount(), 2);
  });

  test('unknown type lookup', () => {
    if (SpoiAccessorRegistry.has('NonExistentType')) throw new Error('Should not contain NonExistentType');
    assertEqual(SpoiAccessorRegistry.get('NonExistentType'), undefined);
  });

  test('empty string lookup', () => {
    if (SpoiAccessorRegistry.has('')) throw new Error('Should not contain empty string key');
  });

  test('registry-driven getSet', () => {
    const acc = SpoiAccessorRegistry.get('MousePosition');
    const obj = new MousePosition();
    acc.setField(obj, 0, 42);
    acc.setField(obj, 1, 84);
    assertEqual(obj.x, 42);
    assertEqual(obj.y, 84);
    assertEqual(acc.getField(obj, 0), 42);
    assertEqual(acc.getField(obj, 1), 84);
  });

  test('registry-driven MQTT', () => {
    const acc = SpoiAccessorRegistry.get('MQTT');
    const obj = new MQTT();
    acc.setField(obj, 0, 'broker.local');
    acc.setField(obj, 1, 'dev');
    assertEqual(obj.host, 'broker.local');
    assertEqual(obj.user, 'dev');
    assertEqual(acc.getField(obj, 0), 'broker.local');
    assertEqual(acc.getField(obj, 1), 'dev');
  });

  test('all types fieldCount > 0', () => {
    for (const [name, acc] of SpoiAccessorRegistry) {
      if (acc.fieldCount() <= 0) throw new Error(`Registry ${name}.fieldCount() should be > 0`);
    }
  });
});

// =============================== 18. 跨类型刁钻测试 ===============================

suite('18. 跨类型刁钻测试', () => {
  test('repeated get/set stress (1000 iterations)', () => {
    const acc = new MousePositionAccessor();
    const obj = new MousePosition();
    for (let i = 0; i < 1000; i++) {
      acc.setField(obj, 0, i);
      acc.setField(obj, 1, i * 2);
      assertEqual(acc.getField(obj, 0), i);
      assertEqual(acc.getField(obj, 1), i * 2);
    }
  });

  test('i32 overflow in JS (Number is 64-bit float)', () => {
    const acc = new MousePositionAccessor();
    const obj = new MousePosition();
    const bigVal = 2**31 - 1; // MaxInt32 = 2147483647
    acc.setField(obj, 0, bigVal);
    assertEqual(obj.x, bigVal);
    assertEqual(acc.getField(obj, 0), bigVal);

    // i32 类型通过 val | 0 进行 32 位截断，超出范围的值为负数
    const bigVal2 = 2**31 + 100; // 2147483748
    const expectedI32 = bigVal2 | 0; // -2147483548 (32位有符号溢出)
    acc.setField(obj, 0, bigVal2);
    assertEqual(obj.x, expectedI32);
    assertEqual(acc.getField(obj, 0), expectedI32);
    // 验证是 32位整数
    if (obj.x !== (obj.x | 0)) throw new Error('Expected 32-bit integer, got ' + obj.x);
  });

  test('BigInt round-trip for i64/u64', () => {
    const acc = new AllBasicTypesAccessor();
    const obj = new AllBasicTypes();

    acc.setField(obj, 7, -1234567890123456789n);
    acc.setField(obj, 8, 12345678901234567890n);
    assertEqual(acc.getField(obj, 7), -1234567890123456789n);
    assertEqual(acc.getField(obj, 8), 12345678901234567890n);
  });

  test('String with 4-byte UTF-8 (emoji)', () => {
    const s = '😀🌍🎉'; // 4-byte UTF-8 characters
    const data = buildValueBytes(TypeId.STRING, new TextEncoder().encode(s));
    assertEqual(deserializeValue(data), s);
  });

  test('Large UTF-8 string (5000 CJK chars)', () => {
    const s = '测试'.repeat(5000);
    const data = buildValueBytes(TypeId.STRING, new TextEncoder().encode(s));
    const result = deserializeValue(data);
    assertEqual(result, s);
    assertEqual(result.length, s.length);
  });

  test('deserializeValue many floats (1000 cycles)', () => {
    for (let i = 0; i < 1000; i++) {
      const val = i * 0.001;
      const data = buildValueBytes(TypeId.F64, float64Bytes(val));
      const result = deserializeValue(data);
      if (Math.abs(result - val) > 0.000001) throw new Error(`Cycle ${i}: Expected ${val}, got ${result}`);
    }
  });

  test('Bool from number', () => {
    // bool 类型通过 !!val 转换为布尔值，1 → true, 0 → false
    const acc = new AllBasicTypesAccessor();
    const obj = new AllBasicTypes();

    acc.setField(obj, 0, 1);
    assertEqual(obj.b, true); // 1 → true
    if (!obj.b) throw new Error('obj.b should be truthy');

    acc.setField(obj, 0, 0);
    assertEqual(obj.b, false); // 0 → false
    if (obj.b) throw new Error('obj.b should be falsy');
  });

  test('float from integer', () => {
    const acc = new AllBasicTypesAccessor();
    const obj = new AllBasicTypes();

    acc.setField(obj, 9, 3); // int to f32
    assertEqual(obj.f, 3);
    assertEqual(acc.getField(obj, 9), 3);

    acc.setField(obj, 10, 5); // int to f64
    assertEqual(obj.d, 5);
    assertEqual(acc.getField(obj, 10), 5);
  });

  test('cross accessor get/set: MousePosition on MQTT', () => {
    const acc = new MousePositionAccessor();
    const obj = new MQTT();
    obj.host = 'localhost';
    obj.user = 'admin';
    obj.pwd = 'secret';

    // MQTT 没有 x 属性，getField 返回 undefined
    assertEqual(acc.getField(obj, 0), undefined);

    // setField 会动态添加属性
    acc.setField(obj, 0, 42);
    assertEqual(obj.x, 42);
    assertEqual(acc.getField(obj, 0), 42);
  });

  test('all accessor classes are instances of SpoiAccessor', () => {
    const classes = [
      MousePositionAccessor, MQTTAccessor, TestAccessor,
      AllBasicTypesAccessor, ChildAccessor, PointerDemoAccessor,
      ShadowTestDataAccessor, DeviceAccessor, NetworkDeviceAccessor,
      TemplateContainerAccessor, PointerContainerAccessor,
      ComplexTemplateNestingAccessor, TemplateAndPointerAccessor,
    ];
    for (const Cls of classes) {
      const inst = new Cls();
      if (!(inst instanceof SpoiAccessor)) throw new Error(`${Cls.name} not instance of SpoiAccessor`);
    }
  });

  test('BigInt deserialization type check', () => {
    const data = buildValueBytes(TypeId.I64, int64Bytes(123n));
    const val = deserializeValue(data);
    if (typeof val !== 'bigint') throw new Error(`Expected bigint, got ${typeof val}`);
    assertEqual(val, 123n);

    const data2 = buildValueBytes(TypeId.U64, uint64Bytes(456n));
    const val2 = deserializeValue(data2);
    if (typeof val2 !== 'bigint') throw new Error(`Expected bigint, got ${typeof val2}`);
    assertEqual(val2, 456n);
  });

  test('i32 deserialization is number not bigint', () => {
    const data = buildValueBytes(TypeId.I32, int32Bytes(42));
    const val = deserializeValue(data);
    if (typeof val !== 'number') throw new Error(`Expected number, got ${typeof val}`);
    assertEqual(val, 42);
  });
});

// =============================== 结果 ===============================

console.log(`\n${'='.repeat(50)}`);
console.log(`结果: ${passed} 通过, ${failed} 失败`);
console.log(`${'='.repeat(50)}`);

if (failed > 0) process.exit(1);