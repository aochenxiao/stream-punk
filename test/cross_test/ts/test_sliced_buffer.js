"use strict";
// ============================================================
// 切片缓冲区边界测试 — 验证 deserializeValue 在不同 byteOffset 场景下的正确性
// 这是对现有 test_cross_spoi.ts 的补充，专门测试 data 为切片时的行为
// ============================================================
Object.defineProperty(exports, "__esModule", { value: true });
const spoi_ts_accessor_1 = require("./spoi_ts_accessor");
const assert = require('assert');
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
// 辅助函数
// ================================================================
function u32Bytes(n) {
    const buf = new ArrayBuffer(4);
    new DataView(buf).setUint32(0, n, true);
    return Array.from(new Uint8Array(buf));
}
function f64Bytes(n) {
    const buf = new ArrayBuffer(8);
    new DataView(buf).setFloat64(0, n, true);
    return Array.from(new Uint8Array(buf));
}
function strBytes(s) {
    return Array.from(new TextEncoder().encode(s));
}
// ================================================================
// 切片缓冲区测试
// ================================================================
suite('切片缓冲区 deserializeValue', () => {
    test('byteOffset=0 的 Uint8Array（基准）', () => {
        const buf = new ArrayBuffer(8);
        const view = new DataView(buf);
        view.setUint32(0, spoi_ts_accessor_1.TypeId.U32, true);
        view.setUint32(4, 42, true);
        const data = new Uint8Array(buf, 0, 8);
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), 42);
    });
    test('byteOffset=4 的切片 Uint8Array', () => {
        const buf = new ArrayBuffer(12);
        const view = new DataView(buf);
        // 前4字节填充垃圾
        view.setUint32(0, 0xDEADBEEF, true);
        // 偏移4处写入 type_id + value
        view.setUint32(4, spoi_ts_accessor_1.TypeId.U32, true);
        view.setUint32(8, 42, true);
        const data = new Uint8Array(buf, 4, 8); // byteOffset=4
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), 42);
    });
    test('byteOffset=8 的切片 Uint8Array', () => {
        const buf = new ArrayBuffer(20);
        const view = new DataView(buf);
        view.setUint32(0, 0xAAAAAAAA, true);
        view.setUint32(4, 0xBBBBBBBB, true);
        view.setUint32(8, spoi_ts_accessor_1.TypeId.U32, true);
        view.setUint32(12, 999, true);
        const data = new Uint8Array(buf, 8, 8); // byteOffset=8
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), 999);
    });
    test('byteOffset=4 的切片 + F64 值', () => {
        const buf = new ArrayBuffer(20);
        const view = new DataView(buf);
        view.setUint32(0, 0xFFFFFFFF, true);
        view.setUint32(4, spoi_ts_accessor_1.TypeId.F64, true);
        view.setFloat64(8, 3.14159265359, true);
        const data = new Uint8Array(buf, 4, 12); // byteOffset=4
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), 3.14159265359);
    });
    test('byteOffset=4 的切片 + STRING 值', () => {
        const s = 'hello sliced';
        const sBytes = new TextEncoder().encode(s);
        const totalLen = 4 + sBytes.length; // type_id + string
        const buf = new ArrayBuffer(4 + totalLen); // 4字节padding + 数据
        const view = new DataView(buf);
        view.setUint32(0, 0xFFFFFFFF, true);
        view.setUint32(4, spoi_ts_accessor_1.TypeId.STRING, true);
        const arr = new Uint8Array(buf);
        for (let i = 0; i < sBytes.length; i++)
            arr[8 + i] = sBytes[i];
        const data = new Uint8Array(buf, 4, totalLen); // byteOffset=4
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), s);
    });
    test('byteOffset=4 的切片 + I32 负数', () => {
        const buf = new ArrayBuffer(12);
        const view = new DataView(buf);
        view.setUint32(0, 0xCCCCCCCC, true);
        view.setUint32(4, spoi_ts_accessor_1.TypeId.I32, true);
        view.setInt32(8, -123456, true);
        const data = new Uint8Array(buf, 4, 8);
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), -123456);
    });
    test('byteOffset=4 的切片 + I64 值', () => {
        const buf = new ArrayBuffer(20);
        const view = new DataView(buf);
        view.setUint32(0, 0xFFFFFFFF, true);
        view.setUint32(4, spoi_ts_accessor_1.TypeId.I64, true);
        view.setBigInt64(8, -9876543210n, true);
        const data = new Uint8Array(buf, 4, 12);
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), -9876543210n);
    });
    test('byteOffset=4 的切片 + U64 值', () => {
        const buf = new ArrayBuffer(20);
        const view = new DataView(buf);
        view.setUint32(0, 0xFFFFFFFF, true);
        view.setUint32(4, spoi_ts_accessor_1.TypeId.U64, true);
        view.setBigUint64(8, 9876543210n, true);
        const data = new Uint8Array(buf, 4, 12);
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), 9876543210n);
    });
    test('byteOffset=4 的切片 + BOOL true', () => {
        const buf = new ArrayBuffer(9);
        const view = new DataView(buf);
        view.setUint32(0, 0xFFFFFFFF, true);
        view.setUint32(4, spoi_ts_accessor_1.TypeId.BOOL, true);
        const arr = new Uint8Array(buf);
        arr[8] = 1;
        const data = new Uint8Array(buf, 4, 5);
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), true);
    });
    test('byteOffset=4 的切片 + BOOL false', () => {
        const buf = new ArrayBuffer(9);
        const view = new DataView(buf);
        view.setUint32(0, 0xFFFFFFFF, true);
        view.setUint32(4, spoi_ts_accessor_1.TypeId.BOOL, true);
        const arr = new Uint8Array(buf);
        arr[8] = 0;
        const data = new Uint8Array(buf, 4, 5);
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), false);
    });
    test('byteOffset=4 的切片 + U8 值', () => {
        const buf = new ArrayBuffer(9);
        const view = new DataView(buf);
        view.setUint32(0, 0xFFFFFFFF, true);
        view.setUint32(4, spoi_ts_accessor_1.TypeId.U8, true);
        const arr = new Uint8Array(buf);
        arr[8] = 200;
        const data = new Uint8Array(buf, 4, 5);
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), 200);
    });
    test('byteOffset=4 的切片 + I8 值', () => {
        const buf = new ArrayBuffer(9);
        const view = new DataView(buf);
        view.setUint32(0, 0xFFFFFFFF, true);
        view.setUint32(4, spoi_ts_accessor_1.TypeId.I8, true);
        const arr = new Uint8Array(buf);
        arr[8] = 0xFF; // -1 as signed 8-bit
        const data = new Uint8Array(buf, 4, 5);
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), -1);
    });
    test('byteOffset=4 的切片 + U16 值', () => {
        const buf = new ArrayBuffer(10);
        const view = new DataView(buf);
        view.setUint32(0, 0xFFFFFFFF, true);
        view.setUint32(4, spoi_ts_accessor_1.TypeId.U16, true);
        view.setUint16(8, 4660, true);
        const data = new Uint8Array(buf, 4, 6);
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), 4660);
    });
    test('byteOffset=4 的切片 + I16 值', () => {
        const buf = new ArrayBuffer(10);
        const view = new DataView(buf);
        view.setUint32(0, 0xFFFFFFFF, true);
        view.setUint32(4, spoi_ts_accessor_1.TypeId.I16, true);
        view.setInt16(8, -1000, true);
        const data = new Uint8Array(buf, 4, 6);
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), -1000);
    });
    test('byteOffset=4 的切片 + F32 值', () => {
        const buf = new ArrayBuffer(12);
        const view = new DataView(buf);
        view.setUint32(0, 0xFFFFFFFF, true);
        view.setUint32(4, spoi_ts_accessor_1.TypeId.F32, true);
        view.setFloat32(8, 3.14, true);
        const data = new Uint8Array(buf, 4, 8);
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.ok(Math.abs(result - 3.14) < 0.001);
    });
    test('byteOffset=4 的切片 + 未知 type_id', () => {
        const buf = new ArrayBuffer(11);
        const view = new DataView(buf);
        view.setUint32(0, 0xFFFFFFFF, true);
        view.setUint32(4, 9999, true); // 未知 type_id
        const arr = new Uint8Array(buf);
        arr[8] = 0xAA;
        arr[9] = 0xBB;
        arr[10] = 0xCC;
        const data = new Uint8Array(buf, 4, 7);
        const result = (0, spoi_ts_accessor_1.deserializeValue)(data);
        assert.ok(result instanceof Uint8Array);
        assert.deepStrictEqual(Array.from(result), [0xAA, 0xBB, 0xCC]);
    });
    test('空数据的切片（长度不足4）', () => {
        const buf = new ArrayBuffer(10);
        const view = new DataView(buf);
        view.setUint32(0, 0xFFFFFFFF, true);
        // 切片只有3字节
        const data = new Uint8Array(buf, 4, 3);
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), null);
    });
    test('恰好4字节的切片（只有 type_id，无 value）', () => {
        const buf = new ArrayBuffer(12);
        const view = new DataView(buf);
        view.setUint32(0, 0xFFFFFFFF, true);
        view.setUint32(4, spoi_ts_accessor_1.TypeId.U32, true);
        const data = new Uint8Array(buf, 4, 4);
        // typeId=TypeId.U32, valueBytes.length=0 < 4 → 返回 0
        assert.strictEqual((0, spoi_ts_accessor_1.deserializeValue)(data), 0);
    });
});
console.log(`\n${'='.repeat(50)}`);
console.log(`结果: ${passed} 通过, ${failed} 失败`);
console.log(`${'='.repeat(50)}`);
if (failed > 0)
    process.exit(1);
