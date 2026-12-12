"use strict";
// ============================================================
// SPOI 交叉测试 — TypeScript
// 测试从 Data.hpp 类型定义生成的访问器代码
// 覆盖: TypeId 常量、deserializeValue、访问器 getField/setField/fieldCount、注册表
// 刁钻测试: 边界值、NaN/Inf/-0、UTF-8/无效UTF-8、越界、错误类型、空数据、短数据
// 运行: tsc --target ES2020 --module commonjs --esModuleInterop test_cross_spoi.ts spoi_ts_accessor.ts && node test_cross_spoi.js
// ============================================================
Object.defineProperty(exports, "__esModule", { value: true });
const spoi_ts_accessor_1 = require("./spoi_ts_accessor");
const assert = require('assert');
// ================================================================
// 测试数据类（对应 C++ Data.hpp 中的类型定义）
// ================================================================
class MousePosition {
    constructor(x = 0, y = 0) {
        this.x = 0;
        this.y = 0;
        this.x = x;
        this.y = y;
    }
}
class MQTT {
    constructor(host = '', user = '', pwd = '') {
        this.host = '';
        this.user = '';
        this.pwd = '';
        this.host = host;
        this.user = user;
        this.pwd = pwd;
    }
}
class Test {
    constructor() {
        this.name = '';
        this.pwd = '';
        this.gateWay = '';
        this.mask = '';
        this.ip = '';
        this.dns1 = '';
        this.dns2 = '';
    }
}
class AllBasicTypes {
    constructor() {
        this.b = false;
        this.i8_v = 0;
        this.u8_v = 0;
        this.i16_v = 0;
        this.u16_v = 0;
        this.i32_v = 0;
        this.u32_v = 0;
        this.i64_v = 0n;
        this.u64_v = 0n;
        this.f = 0.0;
        this.d = 0.0;
        this.c = 0;
        this.c8 = 0;
        this.c16 = 0;
        this.c32 = 0;
    }
}
class Child {
    constructor(child_field = 100) {
        this.child_field = 100;
        this.child_field = child_field;
    }
}
class PointerDemo {
    constructor() {
        this.rawPtr = null;
        this.sharedPtr = null;
        this.uniquePtr = null;
        this.weakSelf = null;
    }
}
class ShadowTestData {
    constructor() {
        this.numbers = null;
        this.items = null;
        this.optVal = null;
        this.pos = null;
    }
}
class Device {
    constructor() {
        this.deviceId = 'unknown';
        this.manufacturer = '';
        this.lastSeen = null;
    }
}
class NetworkDevice {
    constructor() {
        this.ipAddress = '0.0.0.0';
        this.macAddress = '00:00:00:00:00:00';
        this.port = 0;
    }
}
class TemplateContainer {
    constructor() {
        this.s = '';
        this.u8s = '';
        this.vec = null;
        this.deq = null;
        this.lst = null;
        this.shortForwardList = null;
        this.uintSet = null;
        this.stringHashSet = null;
        this.intStringMap = null;
        this.stringFloatHashMap = null;
    }
}
class PointerContainer {
    constructor() {
        this.raw_ptr = null;
        this.shared_ptr_int = null;
        this.unique_ptr_int = null;
    }
}
class ComplexTemplateNesting {
    constructor() {
        this.nestedVectors = null;
        this.arrayVectors = null;
        this.mapVectors = null;
        this.setVecs = null;
    }
}
class TemplateAndPointer {
    constructor() {
        this.v_raw_ptr = null;
        this.m_str_shared_ptr = null;
    }
}
// ================================================================
// 辅助函数
// ================================================================
/** 构造带 type_id 前缀的 operand（格式：[type_id(u32 LE) + value_bytes]） */
function typedOperand(typeId, valueBytes) {
    const total = 4 + valueBytes.length;
    const buf = new ArrayBuffer(total);
    const view = new DataView(buf);
    view.setUint32(0, typeId, true);
    const arr = new Uint8Array(buf);
    for (let i = 0; i < valueBytes.length; i++)
        arr[4 + i] = valueBytes[i];
    return arr;
}
function i32Bytes(n) {
    const buf = new ArrayBuffer(4);
    new DataView(buf).setInt32(0, n, true);
    return Array.from(new Uint8Array(buf));
}
function u32Bytes(n) {
    const buf = new ArrayBuffer(4);
    new DataView(buf).setUint32(0, n, true);
    return Array.from(new Uint8Array(buf));
}
function i16Bytes(n) {
    const buf = new ArrayBuffer(2);
    new DataView(buf).setInt16(0, n, true);
    return Array.from(new Uint8Array(buf));
}
function u16Bytes(n) {
    const buf = new ArrayBuffer(2);
    new DataView(buf).setUint16(0, n, true);
    return Array.from(new Uint8Array(buf));
}
function f32Bytes(n) {
    const buf = new ArrayBuffer(4);
    new DataView(buf).setFloat32(0, n, true);
    return Array.from(new Uint8Array(buf));
}
function f64Bytes(n) {
    const buf = new ArrayBuffer(8);
    new DataView(buf).setFloat64(0, n, true);
    return Array.from(new Uint8Array(buf));
}
function i64Bytes(n) {
    const buf = new ArrayBuffer(8);
    new DataView(buf).setBigInt64(0, n, true);
    return Array.from(new Uint8Array(buf));
}
function u64Bytes(n) {
    const buf = new ArrayBuffer(8);
    new DataView(buf).setBigUint64(0, n, true);
    return Array.from(new Uint8Array(buf));
}
function strBytes(s) {
    return Array.from(new TextEncoder().encode(s));
}
// ================================================================
// 测试框架
// ================================================================
let passed = 0;
let failed = 0;
function test(name, fn) {
    try {
        fn();
        passed++;
        console.log(`  \u2713 ${name}`);
    }
    catch (e) {
        failed++;
        console.log(`  \u2717 ${name}`);
        console.log(`    ${e.message}`);
    }
}
function suite(name, fn) {
    console.log(`\n${name}`);
    fn();
}
// ================================================================
// 1. TypeId 常量测试
// ================================================================
suite('1. TypeId 常量', () => {
    test('整数类型', () => {
        assert.strictEqual(spoi_ts_accessor_1.TypeId.U8, 26);
        assert.strictEqual(spoi_ts_accessor_1.TypeId.U16, 27);
        assert.strictEqual(spoi_ts_accessor_1.TypeId.U32, 28);
        assert.strictEqual(spoi_ts_accessor_1.TypeId.U64, 29);
    });
    test('有符号整数类型', () => {
        assert.strictEqual(spoi_ts_accessor_1.TypeId.I8, 30);
        assert.strictEqual(spoi_ts_accessor_1.TypeId.I16, 31);
        assert.strictEqual(spoi_ts_accessor_1.TypeId.I32, 32);
        assert.strictEqual(spoi_ts_accessor_1.TypeId.I64, 33);
    });
    test('浮点类型', () => {
        assert.strictEqual(spoi_ts_accessor_1.TypeId.F32, 34);
        assert.strictEqual(spoi_ts_accessor_1.TypeId.F64, 35);
    });
    test('字符串与布尔类型', () => {
        assert.strictEqual(spoi_ts_accessor_1.TypeId.STRING, 9);
        assert.strictEqual(spoi_ts_accessor_1.TypeId.BOOL, 40);
    });
    test('CUSTOM 类型', () => {
        assert.strictEqual(spoi_ts_accessor_1.TypeId.CUSTOM, 0);
    });
});
// ================================================================
// 2. deserializeValue 基础测试
// ================================================================
suite('2. deserializeValue 基础', () => {
    test('U8', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.U8, [42]);
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), 42);
    });
    test('U8 最大值', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.U8, [255]);
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), 255);
    });
    test('U8 零', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.U8, [0]);
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), 0);
    });
    test('U16', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.U16, u16Bytes(4660));
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), 4660);
    });
    test('U16 最大值', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.U16, u16Bytes(65535));
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), 65535);
    });
    test('U32', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.U32, u32Bytes(3735928559));
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), 3735928559);
    });
    test('U32 最大值', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.U32, u32Bytes(4294967295));
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), 4294967295);
    });
    test('U64', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.U64, u64Bytes(1311768467294899695n));
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), 1311768467294899695n);
    });
    test('I8 正数', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.I8, [100]);
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), 100);
    });
    test('I8 负数', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.I8, [128]); // -128 as unsigned byte
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), -128);
    });
    test('I8 最大值', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.I8, [127]);
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), 127);
    });
    test('I16', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.I16, i16Bytes(-1000));
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), -1000);
    });
    test('I16 最小值', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.I16, i16Bytes(-32768));
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), -32768);
    });
    test('I32', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.I32, i32Bytes(-123456));
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), -123456);
    });
    test('I32 最小值', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.I32, i32Bytes(-2147483648));
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), -2147483648);
    });
    test('I64', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.I64, i64Bytes(12345678901n));
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), 12345678901n);
    });
    test('I64 负数', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.I64, i64Bytes(-12345678901n));
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), -12345678901n);
    });
    test('I64 最大值', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.I64, i64Bytes(9223372036854775807n));
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), 9223372036854775807n);
    });
    test('I64 最小值', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.I64, i64Bytes(-9223372036854775808n));
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), -9223372036854775808n);
    });
    test('F32', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.F32, f32Bytes(3.14));
        assert.ok(Math.abs((0, spoi_ts_accessor_1.deserializeValue)(data) - 3.14) < 0.001);
    });
    test('F64', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.F64, f64Bytes(2.718281828));
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), 2.718281828);
    });
    test('String', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.STRING, strBytes('hello world'));
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), 'hello world');
    });
    test('String 空串', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.STRING, []);
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), '');
    });
    test('Bool true', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.BOOL, [1]);
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), true);
    });
    test('Bool false', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.BOOL, [0]);
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), false);
    });
});
// ================================================================
// 3. deserializeValue 刁钻测试
// ================================================================
suite('3. deserializeValue 刁钻', () => {
    test('空数据（0字节）', () => {
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(new Uint8Array(0)), null);
    });
    test('数据不足4字节', () => {
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(new Uint8Array([0x01])), null);
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(new Uint8Array([0x01, 0x02])), null);
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(new Uint8Array([0x01, 0x02, 0x03])), null);
    });
    test('未知 type_id 返回原始 valueBytes', () => {
        const data = typedOperand(9999, [1, 2, 3]);
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.ok(result instanceof Uint8Array);
        assert.deepStrictEqual(Array.from(result), [1, 2, 3]);
    });
    test('type_id=0 是未知类型', () => {
        const data = typedOperand(0, [0xAA, 0xBB]);
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.ok(result instanceof Uint8Array);
        assert.deepStrictEqual(Array.from(result), [0xAA, 0xBB]);
    });
    test('F32 NaN', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.F32, f32Bytes(NaN));
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.ok(Number.isNaN(result));
    });
    test('F64 NaN', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.F64, f64Bytes(NaN));
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.ok(Number.isNaN(result));
    });
    test('F32 Infinity', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.F32, f32Bytes(Infinity));
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.strictEqual(result, Infinity);
    });
    test('F32 -Infinity', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.F32, f32Bytes(-Infinity));
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.strictEqual(result, -Infinity);
    });
    test('F64 Infinity', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.F64, f64Bytes(Infinity));
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.strictEqual(result, Infinity);
    });
    test('F64 -Infinity', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.F64, f64Bytes(-Infinity));
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.strictEqual(result, -Infinity);
    });
    test('F32 -0', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.F32, f32Bytes(-0.0));
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.strictEqual(result, -0.0);
        assert.strictEqual(Object.is(result, -0), true);
    });
    test('F64 -0', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.F64, f64Bytes(-0.0));
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.strictEqual(result, -0.0);
        assert.strictEqual(Object.is(result, -0), true);
    });
    test('F32 最大值', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.F32, f32Bytes(3.4028234663852886e+38));
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.ok(Math.abs(result - 3.4028234663852886e+38) < 1e+32);
    });
    test('F64 最大值', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.F64, f64Bytes(1.7976931348623157e+308));
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.ok(Math.abs(result - 1.7976931348623157e+308) < 1e+290);
    });
    test('F32 最小正数', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.F32, f32Bytes(1.1754943508222875e-38));
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.ok(Math.abs(result - 1.1754943508222875e-38) < 1e-40);
    });
    test('F64 最小正数', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.F64, f64Bytes(2.2250738585072014e-308));
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.ok(Math.abs(result - 2.2250738585072014e-308) < 1e-310);
    });
    test('UTF-8 中文', () => {
        const s = '你好世界';
        const data = typedOperand(spoi_ts_accessor_1.TypeId.STRING, strBytes(s));
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), s);
    });
    test('UTF-8 Emoji', () => {
        const s = 'Hello 🎉 World 🌍';
        const data = typedOperand(spoi_ts_accessor_1.TypeId.STRING, strBytes(s));
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), s);
    });
    test('UTF-8 中日韩混合', () => {
        const s = '中文 🎉 日本語 한국어';
        const data = typedOperand(spoi_ts_accessor_1.TypeId.STRING, strBytes(s));
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), s);
    });
    test('String 包含 null 字节', () => {
        const s = 'a\x00b';
        const data = typedOperand(spoi_ts_accessor_1.TypeId.STRING, strBytes(s));
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), s);
    });
    test('String 特殊字符', () => {
        const specials = ['\x00\x01\x02', '\r\n\t', '\\"\'', '<>&"\'', '\x00hello\x00world\x00'];
        for (const s of specials) {
            const data = typedOperand(spoi_ts_accessor_1.TypeId.STRING, strBytes(s));
            assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), s);
        }
    });
    test('Bool 非标准值', () => {
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(typedOperand(spoi_ts_accessor_1.TypeId.BOOL, [255])), true);
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(typedOperand(spoi_ts_accessor_1.TypeId.BOOL, [2])), true);
    });
    test('U8 valueBytes 为空', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.U8, []);
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.strictEqual(result, 0);
    });
    test('Bool valueBytes 为空', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.BOOL, []);
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.strictEqual(result, false);
    });
    test('U16 valueBytes 不足', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.U16, [0x01]);
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.strictEqual(result, 0);
    });
    test('I32 valueBytes 不足', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.I32, [0x01]);
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.strictEqual(result, 0);
    });
    test('F64 valueBytes 不足', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.F64, [1, 2, 3, 4]);
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.strictEqual(result, 0.0);
    });
    test('U64 valueBytes 不足', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.U64, [1, 2, 3]);
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.strictEqual(result, 0n);
    });
    test('I64 valueBytes 不足', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.I64, [1, 2, 3]);
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.strictEqual(result, 0n);
    });
    test('大字符串', () => {
        const largeStr = Array.from({ length: 10000 }, (_, i) => String.fromCharCode(65 + (i % 26))).join('');
        const data = typedOperand(spoi_ts_accessor_1.TypeId.STRING, strBytes(largeStr));
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.strictEqual(result.length, 10000);
        assert.strictEqual(result, largeStr);
    });
    test('无效 UTF-8: 0xFF', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.STRING, [0xFF]);
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.ok(typeof result === 'string');
    });
    test('无效 UTF-8: 0x80', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.STRING, [0x80]);
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.ok(typeof result === 'string');
    });
    test('无效 UTF-8: 0xFE', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.STRING, [0xFE]);
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.ok(typeof result === 'string');
    });
    test('无效 UTF-8: surrogate half', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.STRING, [0xED, 0xA0, 0x80]);
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.ok(typeof result === 'string');
    });
    test('无效 UTF-8: overlong encoding', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.STRING, [0xC0, 0x80]);
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.ok(typeof result === 'string');
    });
    test('无效 UTF-8: 不完整序列', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.STRING, [0xC3, 0x28]);
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.ok(typeof result === 'string');
    });
    test('混合有效/无效 UTF-8', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.STRING, [...strBytes('abc'), 0xFF, 0xFE, ...strBytes('def')]);
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.ok(typeof result === 'string');
        assert.ok(result.startsWith('abc'));
        assert.ok(result.endsWith('def'));
    });
    test('I32 类型反序列化后不是 float', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.I32, i32Bytes(100));
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.strictEqual(typeof result, 'number');
        assert.strictEqual(result, 100);
    });
    test('大量重复序列化/反序列化', () => {
        for (let i = 0; i < 1000; i++) {
            const data = typedOperand(spoi_ts_accessor_1.TypeId.I32, i32Bytes(i));
            assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), i);
        }
    });
    test('大量浮点数序列化/反序列化', () => {
        for (let i = 0; i < 1000; i++) {
            const val = i * 0.001;
            const data = typedOperand(spoi_ts_accessor_1.TypeId.F64, f64Bytes(val));
            assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), val);
        }
    });
});
// ================================================================
// 4. MousePosition 访问器测试
// ================================================================
suite('4. MousePositionAccessor', () => {
    const acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('MousePosition');
    test('fieldCount', () => {
        assert.strictEqual(acc.fieldCount(), 2);
    });
    test('getField', () => {
        const obj = new MousePosition(10, 20);
        assert.strictEqual(acc.getField(obj, 0), 10);
        assert.strictEqual(acc.getField(obj, 1), 20);
    });
    test('setField', () => {
        const obj = new MousePosition();
        acc.setField(obj, 0, 100);
        acc.setField(obj, 1, 200);
        assert.strictEqual(obj.x, 100);
        assert.strictEqual(obj.y, 200);
    });
    test('getField 越界', () => {
        const obj = new MousePosition();
        assert.throws(() => acc.getField(obj, 99), /invalid field index/);
        assert.throws(() => acc.getField(obj, -1), /invalid field index/);
    });
    test('setField 越界', () => {
        const obj = new MousePosition();
        assert.throws(() => acc.setField(obj, 99, 999), /invalid field index/);
        assert.throws(() => acc.setField(obj, -1, 999), /invalid field index/);
    });
    test('i32 边界值', () => {
        const obj = new MousePosition();
        acc.setField(obj, 0, 2147483647);
        acc.setField(obj, 1, -2147483648);
        assert.strictEqual(obj.x, 2147483647);
        assert.strictEqual(obj.y, -2147483648);
        assert.strictEqual(acc.getField(obj, 0), 2147483647);
        assert.strictEqual(acc.getField(obj, 1), -2147483648);
    });
    test('重复 get/set', () => {
        const obj = new MousePosition();
        for (let i = 0; i < 100; i++) {
            acc.setField(obj, 0, i);
            acc.setField(obj, 1, i * 2);
            assert.strictEqual(acc.getField(obj, 0), i);
            assert.strictEqual(acc.getField(obj, 1), i * 2);
        }
    });
    test('多个对象', () => {
        const obj1 = new MousePosition(1, 2);
        const obj2 = new MousePosition(10, 20);
        const obj3 = new MousePosition(100, 200);
        assert.strictEqual(acc.getField(obj1, 0), 1);
        assert.strictEqual(acc.getField(obj2, 0), 10);
        assert.strictEqual(acc.getField(obj3, 0), 100);
        acc.setField(obj1, 0, 999);
        assert.strictEqual(acc.getField(obj1, 0), 999);
        assert.strictEqual(acc.getField(obj2, 0), 10);
        assert.strictEqual(acc.getField(obj3, 0), 100);
    });
});
// ================================================================
// 5. MQTT 访问器测试
// ================================================================
suite('5. MQTTAccessor', () => {
    const acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('MQTT');
    test('fieldCount', () => {
        assert.strictEqual(acc.fieldCount(), 3);
    });
    test('getField', () => {
        const obj = new MQTT('localhost', 'admin', 'secret');
        assert.strictEqual(acc.getField(obj, 0), 'localhost');
        assert.strictEqual(acc.getField(obj, 1), 'admin');
        assert.strictEqual(acc.getField(obj, 2), 'secret');
    });
    test('setField', () => {
        const obj = new MQTT();
        acc.setField(obj, 0, 'mqtt.example.com');
        acc.setField(obj, 1, 'user1');
        acc.setField(obj, 2, 'pass123');
        assert.strictEqual(obj.host, 'mqtt.example.com');
        assert.strictEqual(obj.user, 'user1');
        assert.strictEqual(obj.pwd, 'pass123');
    });
    test('setField 空字符串', () => {
        const obj = new MQTT('test', 'test', 'test');
        acc.setField(obj, 0, '');
        acc.setField(obj, 1, '');
        acc.setField(obj, 2, '');
        assert.strictEqual(obj.host, '');
        assert.strictEqual(obj.user, '');
        assert.strictEqual(obj.pwd, '');
    });
    test('setField UTF-8', () => {
        const obj = new MQTT();
        acc.setField(obj, 0, '中文主机');
        acc.setField(obj, 1, '用户🎉');
        assert.strictEqual(obj.host, '中文主机');
        assert.strictEqual(obj.user, '用户🎉');
    });
    test('越界', () => {
        const obj = new MQTT();
        assert.throws(() => acc.getField(obj, 3), /invalid field index/);
        assert.throws(() => acc.setField(obj, 3, 'x'), /invalid field index/);
    });
});
// ================================================================
// 6. Test 访问器测试
// ================================================================
suite('6. TestAccessor', () => {
    const acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('Test');
    test('fieldCount', () => {
        assert.strictEqual(acc.fieldCount(), 7);
    });
    test('getField', () => {
        const obj = new Test();
        obj.name = 'net1';
        obj.pwd = 'pwd1';
        obj.gateWay = '192.168.1.1';
        obj.mask = '255.255.255.0';
        obj.ip = '192.168.1.100';
        obj.dns1 = '8.8.8.8';
        obj.dns2 = '8.8.4.4';
        assert.strictEqual(acc.getField(obj, 0), 'net1');
        assert.strictEqual(acc.getField(obj, 4), '192.168.1.100');
        assert.strictEqual(acc.getField(obj, 6), '8.8.4.4');
    });
    test('setField', () => {
        const obj = new Test();
        acc.setField(obj, 0, 'test-net');
        acc.setField(obj, 3, '255.0.0.0');
        acc.setField(obj, 6, '1.1.1.1');
        assert.strictEqual(obj.name, 'test-net');
        assert.strictEqual(obj.mask, '255.0.0.0');
        assert.strictEqual(obj.dns2, '1.1.1.1');
    });
    test('全部字段 round-trip', () => {
        const obj = new Test();
        const fields = ['name1', 'pwd1', 'gw1', 'mask1', 'ip1', 'Dns1_1', 'Dns2_1'];
        for (let i = 0; i < fields.length; i++) {
            acc.setField(obj, i, fields[i]);
        }
        for (let i = 0; i < fields.length; i++) {
            assert.strictEqual(acc.getField(obj, i), fields[i]);
        }
    });
    test('乱序 set', () => {
        const obj = new Test();
        acc.setField(obj, 5, 'Dns1_val');
        acc.setField(obj, 0, 'name_val');
        acc.setField(obj, 6, 'Dns2_val');
        acc.setField(obj, 2, 'gw_val');
        assert.strictEqual(obj.name, 'name_val');
        assert.strictEqual(obj.gateWay, 'gw_val');
        assert.strictEqual(obj.dns1, 'Dns1_val');
        assert.strictEqual(obj.dns2, 'Dns2_val');
    });
    test('越界', () => {
        const obj = new Test();
        assert.throws(() => acc.getField(obj, 7), /invalid field index/);
        assert.throws(() => acc.setField(obj, 7, 'x'), /invalid field index/);
    });
});
// ================================================================
// 7. AllBasicTypes 访问器测试
// ================================================================
suite('7. AllBasicTypesAccessor', () => {
    const acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('AllBasicTypes');
    test('fieldCount', () => {
        assert.strictEqual(acc.fieldCount(), 15);
    });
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
        assert.strictEqual(acc.getField(obj, 0), true);
        assert.strictEqual(acc.getField(obj, 1), -1);
        assert.strictEqual(acc.getField(obj, 2), 255);
        assert.strictEqual(acc.getField(obj, 5), -2147483648);
        assert.strictEqual(acc.getField(obj, 6), 4294967295);
        assert.strictEqual(acc.getField(obj, 7), -9223372036854775808n);
        assert.strictEqual(acc.getField(obj, 8), 18446744073709551615n);
        assert.ok(Math.abs(acc.getField(obj, 9) - 1.5) < 0.001);
        assert.ok(Math.abs(acc.getField(obj, 10) - 2.718281828) < 1e-10);
        assert.strictEqual(acc.getField(obj, 11), 65);
        assert.strictEqual(acc.getField(obj, 14), 0x1f600);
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
        assert.strictEqual(obj.b, true);
        assert.strictEqual(obj.i8_v, -128);
        assert.strictEqual(obj.u8_v, 128);
        assert.strictEqual(obj.i32_v, 42);
        assert.ok(Math.abs(obj.f - 3.14) < 0.001);
        assert.ok(Math.abs(obj.d - 2.71) < 0.001);
        assert.strictEqual(obj.c, 88);
        assert.strictEqual(obj.c32, 0x263a);
    });
    test('零值', () => {
        const obj = new AllBasicTypes();
        assert.strictEqual(acc.getField(obj, 0), false);
        assert.strictEqual(acc.getField(obj, 1), 0);
        assert.strictEqual(acc.getField(obj, 5), 0);
        assert.strictEqual(acc.getField(obj, 7), 0n);
    });
    test('setField NaN', () => {
        const obj = new AllBasicTypes();
        acc.setField(obj, 9, NaN);
        assert.ok(Number.isNaN(obj.f));
    });
    test('setField Infinity', () => {
        const obj = new AllBasicTypes();
        acc.setField(obj, 10, Infinity);
        assert.strictEqual(obj.d, Infinity);
    });
    test('setField -Infinity', () => {
        const obj = new AllBasicTypes();
        acc.setField(obj, 10, -Infinity);
        assert.strictEqual(obj.d, -Infinity);
    });
    test('整数边界值', () => {
        const obj = new AllBasicTypes();
        acc.setField(obj, 1, 127);
        assert.strictEqual(obj.i8_v, 127);
        acc.setField(obj, 1, -128);
        assert.strictEqual(obj.i8_v, -128);
        acc.setField(obj, 2, 255);
        assert.strictEqual(obj.u8_v, 255);
        acc.setField(obj, 2, 0);
        assert.strictEqual(obj.u8_v, 0);
        acc.setField(obj, 4, 65535);
        assert.strictEqual(obj.u16_v, 65535);
        acc.setField(obj, 7, 9223372036854775807n);
        assert.strictEqual(obj.i64_v, 9223372036854775807n);
        acc.setField(obj, 7, -9223372036854775808n);
        assert.strictEqual(obj.i64_v, -9223372036854775808n);
        acc.setField(obj, 8, 18446744073709551615n);
        assert.strictEqual(obj.u64_v, 18446744073709551615n);
    });
    test('越界', () => {
        const obj = new AllBasicTypes();
        assert.throws(() => acc.getField(obj, 15), /invalid field index/);
        assert.throws(() => acc.setField(obj, 15, 0), /invalid field index/);
    });
    test('全部字段 round-trip', () => {
        const acc2 = spoi_ts_accessor_1.SpoiAccessorRegistry.get('AllBasicTypes');
        const obj = new AllBasicTypes();
        const values = [
            true, -100, 200, -30000, 60000, -2000000000, 4000000000,
            -9000000000000n, 18000000000000n, 1.23, 4.567, 65, 66, 0x4e2d, 0x1f600,
        ];
        for (let i = 0; i < values.length; i++) {
            acc2.setField(obj, i, values[i]);
        }
        for (let i = 0; i < values.length; i++) {
            const got = acc2.getField(obj, i);
            if (typeof values[i] === 'number' && (i === 9 || i === 10)) {
                assert.ok(Math.abs(got - values[i]) < 0.001, `field ${i}: expected ~${values[i]}, got ${got}`);
            }
            else {
                assert.strictEqual(got, values[i], `field ${i}: expected ${values[i]}, got ${got}`);
            }
        }
    });
});
// ================================================================
// 8. Child 访问器测试
// ================================================================
suite('8. ChildAccessor', () => {
    const acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('Child');
    test('fieldCount', () => {
        assert.strictEqual(acc.fieldCount(), 1);
    });
    test('getField', () => {
        const obj = new Child(999);
        assert.strictEqual(acc.getField(obj, 0), 999);
    });
    test('setField', () => {
        const obj = new Child();
        acc.setField(obj, 0, 777);
        assert.strictEqual(obj.child_field, 777);
    });
    test('越界', () => {
        const obj = new Child();
        assert.throws(() => acc.getField(obj, 1), /invalid field index/);
        assert.throws(() => acc.getField(obj, -1), /invalid field index/);
    });
});
// ================================================================
// 9. PointerDemo 访问器测试
// ================================================================
suite('9. PointerDemoAccessor', () => {
    const acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('PointerDemo');
    test('fieldCount', () => {
        assert.strictEqual(acc.fieldCount(), 4);
    });
    test('getField/setField', () => {
        const obj = new PointerDemo();
        acc.setField(obj, 0, 'raw_value');
        acc.setField(obj, 1, 42);
        acc.setField(obj, 2, 'unique_value');
        acc.setField(obj, 3, 3.14);
        assert.strictEqual(acc.getField(obj, 0), 'raw_value');
        assert.strictEqual(acc.getField(obj, 1), 42);
        assert.strictEqual(acc.getField(obj, 2), 'unique_value');
        assert.strictEqual(acc.getField(obj, 3), 3.14);
    });
    test('null 字段', () => {
        const obj = new PointerDemo();
        assert.strictEqual(acc.getField(obj, 0), null);
        assert.strictEqual(acc.getField(obj, 1), null);
        assert.strictEqual(acc.getField(obj, 2), null);
        assert.strictEqual(acc.getField(obj, 3), null);
    });
    test('set null', () => {
        const obj = new PointerDemo();
        acc.setField(obj, 0, 'test');
        assert.strictEqual(acc.getField(obj, 0), 'test');
        acc.setField(obj, 0, null);
        assert.strictEqual(acc.getField(obj, 0), null);
    });
});
// ================================================================
// 10. ShadowTestData 访问器测试
// ================================================================
suite('10. ShadowTestDataAccessor', () => {
    const acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('ShadowTestData');
    test('fieldCount', () => {
        assert.strictEqual(acc.fieldCount(), 4);
    });
    test('getField', () => {
        const obj = new ShadowTestData();
        obj.numbers = [1, 2, 3];
        obj.items = { 1: 'one', 2: 'two' };
        obj.optVal = null;
        const pos = new MousePosition(5, 10);
        obj.pos = pos;
        assert.deepStrictEqual(acc.getField(obj, 0), [1, 2, 3]);
        assert.deepStrictEqual(acc.getField(obj, 1), { 1: 'one', 2: 'two' });
        assert.strictEqual(acc.getField(obj, 2), null);
        assert.strictEqual(acc.getField(obj, 3), pos);
    });
    test('setField numbers', () => {
        const obj = new ShadowTestData();
        const expected = [10, 20, 30];
        acc.setField(obj, 0, expected);
        assert.deepStrictEqual(obj.numbers, [10, 20, 30]);
        assert.deepStrictEqual(acc.getField(obj, 0), [10, 20, 30]);
    });
    test('setField optVal', () => {
        const obj = new ShadowTestData();
        acc.setField(obj, 2, 42);
        assert.strictEqual(obj.optVal, 42);
        assert.strictEqual(acc.getField(obj, 2), 42);
    });
    test('setField pos', () => {
        const obj = new ShadowTestData();
        const pos = new MousePosition(100, 200);
        acc.setField(obj, 3, pos);
        assert.strictEqual(obj.pos, pos);
        assert.strictEqual(acc.getField(obj, 3), pos);
    });
});
// ================================================================
// 11. Device 访问器测试
// ================================================================
suite('11. DeviceAccessor', () => {
    const acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('Device');
    test('fieldCount', () => {
        assert.strictEqual(acc.fieldCount(), 3);
    });
    test('getField/setField', () => {
        const obj = new Device();
        obj.deviceId = 'dev-001';
        obj.manufacturer = 'ACME Corp';
        assert.strictEqual(acc.getField(obj, 0), 'dev-001');
        assert.strictEqual(acc.getField(obj, 1), 'ACME Corp');
        acc.setField(obj, 0, 'dev-002');
        acc.setField(obj, 1, 'NewCorp');
        assert.strictEqual(obj.deviceId, 'dev-002');
        assert.strictEqual(obj.manufacturer, 'NewCorp');
    });
    test('lastSeen 字段', () => {
        const obj = new Device();
        acc.setField(obj, 2, 1234567890);
        assert.strictEqual(obj.lastSeen, 1234567890);
        assert.strictEqual(acc.getField(obj, 2), 1234567890);
    });
});
// ================================================================
// 12. NetworkDevice 访问器测试
// ================================================================
suite('12. NetworkDeviceAccessor', () => {
    const acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('NetworkDevice');
    test('fieldCount', () => {
        assert.strictEqual(acc.fieldCount(), 3);
    });
    test('getField', () => {
        const obj = new NetworkDevice();
        obj.ipAddress = '192.168.1.1';
        obj.macAddress = 'AA:BB:CC:DD:EE:FF';
        obj.port = 8080;
        assert.strictEqual(acc.getField(obj, 0), '192.168.1.1');
        assert.strictEqual(acc.getField(obj, 1), 'AA:BB:CC:DD:EE:FF');
        assert.strictEqual(acc.getField(obj, 2), 8080);
    });
    test('setField', () => {
        const obj = new NetworkDevice();
        acc.setField(obj, 0, '10.0.0.1');
        acc.setField(obj, 1, '00:11:22:33:44:55');
        acc.setField(obj, 2, 443);
        assert.strictEqual(obj.ipAddress, '10.0.0.1');
        assert.strictEqual(obj.macAddress, '00:11:22:33:44:55');
        assert.strictEqual(obj.port, 443);
    });
    test('port 边界', () => {
        const obj = new NetworkDevice();
        acc.setField(obj, 2, 0);
        assert.strictEqual(obj.port, 0);
        acc.setField(obj, 2, 65535);
        assert.strictEqual(obj.port, 65535);
    });
});
// ================================================================
// 13. TemplateContainer 访问器测试
// ================================================================
suite('13. TemplateContainerAccessor', () => {
    const acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('TemplateContainer');
    test('fieldCount', () => {
        assert.strictEqual(acc.fieldCount(), 10);
    });
    test('getField/setField string 字段', () => {
        const obj = new TemplateContainer();
        obj.s = 'hello';
        obj.u8s = 'world';
        assert.strictEqual(acc.getField(obj, 0), 'hello');
        assert.strictEqual(acc.getField(obj, 1), 'world');
        acc.setField(obj, 0, 'updated');
        acc.setField(obj, 1, 'changed');
        assert.strictEqual(obj.s, 'updated');
        assert.strictEqual(obj.u8s, 'changed');
    });
    test('setField vec', () => {
        const obj = new TemplateContainer();
        const expected = [1, 2, 3];
        acc.setField(obj, 2, expected);
        assert.deepStrictEqual(obj.vec, [1, 2, 3]);
        assert.deepStrictEqual(acc.getField(obj, 2), [1, 2, 3]);
    });
    test('setField deq', () => {
        const obj = new TemplateContainer();
        const expected = [1.1, 2.2, 3.3];
        acc.setField(obj, 3, expected);
        assert.deepStrictEqual(obj.deq, [1.1, 2.2, 3.3]);
        assert.deepStrictEqual(acc.getField(obj, 3), [1.1, 2.2, 3.3]);
    });
    test('setField lst', () => {
        const obj = new TemplateContainer();
        const expected = ['a', 'b', 'c'];
        acc.setField(obj, 4, expected);
        assert.deepStrictEqual(obj.lst, ['a', 'b', 'c']);
    });
    test('setField map', () => {
        const obj = new TemplateContainer();
        const expected = { 1: 'one', 2: 'two' };
        acc.setField(obj, 8, expected);
        assert.deepStrictEqual(obj.intStringMap, { 1: 'one', 2: 'two' });
    });
    test('null 容器字段', () => {
        const obj = new TemplateContainer();
        assert.strictEqual(acc.getField(obj, 2), null);
        assert.strictEqual(acc.getField(obj, 5), null);
        assert.strictEqual(acc.getField(obj, 6), null);
    });
});
// ================================================================
// 14. PointerContainer 访问器测试
// ================================================================
suite('14. PointerContainerAccessor', () => {
    const acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('PointerContainer');
    test('fieldCount', () => {
        assert.strictEqual(acc.fieldCount(), 3);
    });
    test('setField raw_ptr', () => {
        const obj = new PointerContainer();
        acc.setField(obj, 0, 42);
        assert.strictEqual(obj.raw_ptr, 42);
        assert.strictEqual(acc.getField(obj, 0), 42);
    });
    test('setField shared_ptr_int', () => {
        const obj = new PointerContainer();
        acc.setField(obj, 1, 100);
        assert.strictEqual(obj.shared_ptr_int, 100);
        assert.strictEqual(acc.getField(obj, 1), 100);
    });
    test('setField unique_ptr_int', () => {
        const obj = new PointerContainer();
        acc.setField(obj, 2, 200);
        assert.strictEqual(obj.unique_ptr_int, 200);
        assert.strictEqual(acc.getField(obj, 2), 200);
    });
});
// ================================================================
// 15. ComplexTemplateNesting 访问器测试
// ================================================================
suite('15. ComplexTemplateNestingAccessor', () => {
    const acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('ComplexTemplateNesting');
    test('fieldCount', () => {
        assert.strictEqual(acc.fieldCount(), 4);
    });
    test('setField nestedVectors', () => {
        const obj = new ComplexTemplateNesting();
        const expected = [[[1, 2], [3]], [[4, 5, 6]]];
        acc.setField(obj, 0, expected);
        assert.deepStrictEqual(obj.nestedVectors, expected);
        assert.deepStrictEqual(acc.getField(obj, 0), expected);
    });
    test('setField arrayVectors', () => {
        const obj = new ComplexTemplateNesting();
        const expected = [[1.0, 2.0], [3.0, 4.0]];
        acc.setField(obj, 1, expected);
        assert.deepStrictEqual(obj.arrayVectors, expected);
    });
    test('setField mapVectors', () => {
        const obj = new ComplexTemplateNesting();
        const expected = { a: [1, 2], b: [3, 4] };
        acc.setField(obj, 2, expected);
        assert.deepStrictEqual(obj.mapVectors, expected);
    });
    test('setField setVecs', () => {
        const obj = new ComplexTemplateNesting();
        const expected = [[1, 2], [3, 4]];
        acc.setField(obj, 3, expected);
        assert.deepStrictEqual(obj.setVecs, expected);
    });
});
// ================================================================
// 16. TemplateAndPointer 访问器测试
// ================================================================
suite('16. TemplateAndPointerAccessor', () => {
    const acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('TemplateAndPointer');
    test('fieldCount', () => {
        assert.strictEqual(acc.fieldCount(), 2);
    });
    test('setField v_raw_ptr', () => {
        const obj = new TemplateAndPointer();
        const expected = [1, 2, 3];
        acc.setField(obj, 0, expected);
        assert.deepStrictEqual(obj.v_raw_ptr, [1, 2, 3]);
        assert.deepStrictEqual(acc.getField(obj, 0), [1, 2, 3]);
    });
    test('setField m_str_shared_ptr', () => {
        const obj = new TemplateAndPointer();
        const expected = { key1: 100, key2: 200 };
        acc.setField(obj, 1, expected);
        assert.deepStrictEqual(obj.m_str_shared_ptr, { key1: 100, key2: 200 });
        assert.deepStrictEqual(acc.getField(obj, 1), { key1: 100, key2: 200 });
    });
});
// ================================================================
// 17. SpoiAccessorRegistry 测试
// ================================================================
suite('17. SpoiAccessorRegistry', () => {
    test('包含所有 13 个类型', () => {
        const expectedTypes = [
            'MousePosition', 'MQTT', 'Test', 'AllBasicTypes', 'Child',
            'PointerDemo', 'ShadowTestData', 'Device', 'NetworkDevice',
            'TemplateContainer', 'PointerContainer', 'ComplexTemplateNesting', 'TemplateAndPointer',
        ];
        assert.strictEqual(spoi_ts_accessor_1.SpoiAccessorRegistry.size, 13);
        for (const typeName of expectedTypes) {
            assert.ok(spoi_ts_accessor_1.SpoiAccessorRegistry.has(typeName), `应包含 ${typeName}`);
        }
    });
    test('每个 entry 都是 SpoiAccessor', () => {
        for (const [name, acc] of spoi_ts_accessor_1.SpoiAccessorRegistry) {
            assert.ok(typeof acc.fieldCount === 'function', `${name}: fieldCount 应为函数`);
            assert.ok(typeof acc.getField === 'function', `${name}: getField 应为函数`);
            assert.ok(typeof acc.setField === 'function', `${name}: setField 应为函数`);
            assert.ok(acc.fieldCount() > 0, `${name}: fieldCount 应 > 0`);
        }
    });
    test('按名查找', () => {
        let acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('MousePosition');
        assert.strictEqual(acc.fieldCount(), 2);
        acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('Test');
        assert.strictEqual(acc.fieldCount(), 7);
        acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('AllBasicTypes');
        assert.strictEqual(acc.fieldCount(), 15);
    });
    test('未知类型', () => {
        assert.strictEqual(spoi_ts_accessor_1.SpoiAccessorRegistry.has('NonExistentType'), false);
        assert.strictEqual(spoi_ts_accessor_1.SpoiAccessorRegistry.get('NonExistentType'), undefined);
    });
    test('空字符串查找', () => {
        assert.strictEqual(spoi_ts_accessor_1.SpoiAccessorRegistry.has(''), false);
    });
    test('registry 驱动 get/set', () => {
        const acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('MousePosition');
        const obj = new MousePosition();
        acc.setField(obj, 0, 42);
        acc.setField(obj, 1, 84);
        assert.strictEqual(obj.x, 42);
        assert.strictEqual(obj.y, 84);
        assert.strictEqual(acc.getField(obj, 0), 42);
        assert.strictEqual(acc.getField(obj, 1), 84);
    });
    test('registry 驱动 MQTT', () => {
        const acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('MQTT');
        const obj = new MQTT();
        acc.setField(obj, 0, 'broker.local');
        acc.setField(obj, 1, 'dev');
        assert.strictEqual(obj.host, 'broker.local');
        assert.strictEqual(obj.user, 'dev');
        assert.strictEqual(acc.getField(obj, 0), 'broker.local');
        assert.strictEqual(acc.getField(obj, 1), 'dev');
    });
});
// ================================================================
// 18. 刁钻跨类型测试
// ================================================================
suite('18. 刁钻跨类型', () => {
    test('用错误 accessor 操作不同对象', () => {
        const acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('MousePosition');
        const obj = new MQTT('localhost', 'admin', 'secret');
        // MQTT 没有 x 属性，getField 会返回 undefined
        assert.strictEqual(acc.getField(obj, 0), undefined);
    });
    test('对普通对象 setField', () => {
        const acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('MousePosition');
        const plainObj = {};
        acc.setField(plainObj, 0, 42);
        assert.strictEqual(acc.getField(plainObj, 0), 42);
        assert.strictEqual(plainObj.x, 42);
    });
    test('AllBasicTypes 全部字段 round-trip', () => {
        const acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('AllBasicTypes');
        const obj = new AllBasicTypes();
        const values = [
            true, -100, 200, -30000, 60000, -2000000000, 4000000000,
            -9000000000000n, 18000000000000n, 1.23, 4.567, 65, 66, 0x4e2d, 0x1f600,
        ];
        for (let i = 0; i < values.length; i++) {
            acc.setField(obj, i, values[i]);
        }
        for (let i = 0; i < values.length; i++) {
            const got = acc.getField(obj, i);
            if (typeof values[i] === 'number' && (i === 9 || i === 10)) {
                assert.ok(Math.abs(got - values[i]) < 0.001, `field ${i}: expected ~${values[i]}, got ${got}`);
            }
            else {
                assert.strictEqual(got, values[i], `field ${i}: expected ${values[i]}, got ${got}`);
            }
        }
    });
    test('setField 后 getField 一致性', () => {
        const acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('MousePosition');
        const obj = new MousePosition();
        for (let i = 0; i < 100; i++) {
            acc.setField(obj, 0, i * 100);
            assert.strictEqual(acc.getField(obj, 0), i * 100);
        }
    });
    test('多次 set 相同字段', () => {
        const acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('Test');
        const obj = new Test();
        acc.setField(obj, 0, 'first');
        acc.setField(obj, 0, 'second');
        acc.setField(obj, 0, 'third');
        assert.strictEqual(acc.getField(obj, 0), 'third');
        assert.strictEqual(obj.name, 'third');
    });
    test('set 不同字段交叉', () => {
        const acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('Test');
        const obj = new Test();
        const values = ['a', 'b', 'c', 'd', 'e', 'f', 'g'];
        for (let i = 0; i < values.length; i++) {
            acc.setField(obj, i, values[i]);
        }
        // 交叉验证
        for (let i = 0; i < values.length; i++) {
            assert.strictEqual(acc.getField(obj, i), values[i]);
        }
    });
    test('大量 UTF-8 字符串', () => {
        const s = '测试'.repeat(5000);
        const data = typedOperand(spoi_ts_accessor_1.TypeId.STRING, strBytes(s));
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.strictEqual(result, s);
        assert.strictEqual(result.length, s.length);
    });
    test('中文和 Emoji 字符串', () => {
        const s = '中文测试 🎉🎊🎃 日本語テスト 한국어';
        const data = typedOperand(spoi_ts_accessor_1.TypeId.STRING, strBytes(s));
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), s);
    });
    test('U32 最大值', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.U32, u32Bytes(4294967295));
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), 4294967295);
    });
    test('U64 最大值', () => {
        const data = typedOperand(spoi_ts_accessor_1.TypeId.U64, u64Bytes(18446744073709551615n));
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), 18446744073709551615n);
    });
    test('null 赋值给 string 字段应抛异常', () => {
        const acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('Test');
        const obj = new Test();
        obj.name = 'hello';
        assert.throws(() => acc.setField(obj, 0, null), /type mismatch/);
        // 原始值不应被修改
        assert.strictEqual(obj.name, 'hello');
    });
    test('undefined 赋值给字段应抛异常', () => {
        const acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('MousePosition');
        const obj = new MousePosition(10, 20);
        assert.throws(() => acc.setField(obj, 0, undefined), /type mismatch/);
        // 原始值不应被修改
        assert.strictEqual(obj.x, 10);
    });
    test('boolean 赋给 number 字段应抛异常', () => {
        const acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('MousePosition');
        const obj = new MousePosition();
        assert.throws(() => acc.setField(obj, 0, true), /type mismatch/);
        // 原始值不应被修改
        assert.strictEqual(obj.x, 0);
    });
    test('number 赋给 string 字段应抛异常', () => {
        const acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('Test');
        const obj = new Test();
        assert.throws(() => acc.setField(obj, 0, 12345), /type mismatch/);
        // 原始值不应被修改
        assert.strictEqual(obj.name, '');
    });
    test('TemplateContainer 全部字段 set/get', () => {
        const acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('TemplateContainer');
        const obj = new TemplateContainer();
        acc.setField(obj, 0, 'str1');
        acc.setField(obj, 1, 'str2');
        acc.setField(obj, 2, [1, 2, 3]);
        acc.setField(obj, 3, [1.1, 2.2]);
        acc.setField(obj, 4, ['a', 'b']);
        acc.setField(obj, 5, [100, 200]);
        acc.setField(obj, 6, [1, 2, 3]);
        acc.setField(obj, 7, ['x', 'y']);
        acc.setField(obj, 8, { 1: 'one' });
        acc.setField(obj, 9, { a: 1.0, b: 2.0 });
        assert.strictEqual(acc.getField(obj, 0), 'str1');
        assert.strictEqual(acc.getField(obj, 1), 'str2');
        assert.deepStrictEqual(acc.getField(obj, 2), [1, 2, 3]);
        assert.deepStrictEqual(acc.getField(obj, 3), [1.1, 2.2]);
        assert.deepStrictEqual(acc.getField(obj, 4), ['a', 'b']);
        assert.deepStrictEqual(acc.getField(obj, 5), [100, 200]);
        assert.deepStrictEqual(acc.getField(obj, 6), [1, 2, 3]);
        assert.deepStrictEqual(acc.getField(obj, 7), ['x', 'y']);
        assert.deepStrictEqual(acc.getField(obj, 8), { 1: 'one' });
        assert.deepStrictEqual(acc.getField(obj, 9), { a: 1.0, b: 2.0 });
    });
    test('ComplexTemplateNesting 嵌套结构', () => {
        const acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('ComplexTemplateNesting');
        const obj = new ComplexTemplateNesting();
        const nested = [[[1, 2]], [[3, 4, 5], [6]]];
        acc.setField(obj, 0, nested);
        assert.deepStrictEqual(acc.getField(obj, 0), nested);
        const mapV = { a: [1, 2, 3], b: [4, 5] };
        acc.setField(obj, 2, mapV);
        assert.deepStrictEqual(acc.getField(obj, 2), mapV);
    });
    test('ShadowTestData 嵌套结构体', () => {
        const acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('ShadowTestData');
        const obj = new ShadowTestData();
        const pos = new MousePosition(999, 888);
        acc.setField(obj, 3, pos);
        const retrieved = acc.getField(obj, 3);
        assert.strictEqual(retrieved, pos);
        assert.strictEqual(retrieved.x, 999);
        assert.strictEqual(retrieved.y, 888);
    });
    test('getField 返回引用一致性', () => {
        const acc = spoi_ts_accessor_1.SpoiAccessorRegistry.get('ShadowTestData');
        const obj = new ShadowTestData();
        const arr = [1, 2, 3];
        acc.setField(obj, 0, arr);
        const got = acc.getField(obj, 0);
        assert.strictEqual(got, arr);
    });
});
// ================================================================
// 结果
// ================================================================
console.log(`\n${'='.repeat(50)}`);
console.log(`结果: ${passed} 通过, ${failed} 失败`);
console.log(`${'='.repeat(50)}`);
if (failed > 0)
    process.exit(1);
