"""验证可疑测试点"""
import struct, math, unittest

print("=" * 60)
print("1. 负零: Python struct.unpack 到底保不保留负零?")
print("=" * 60)
f32_packed = struct.pack('<f', -0.0)
f32_unpacked = struct.unpack('<f', f32_packed)[0]
print(f"  f32 packed: {f32_packed.hex()}")
print(f"  f32 unpacked repr: {repr(f32_unpacked)}")
print(f"  f32 == 0.0: {f32_unpacked == 0.0}")
print(f"  math.copysign(1.0, f32): {math.copysign(1.0, f32_unpacked)}")
print(f"  结论: struct.unpack 保留了负零! (copysign = -1.0)")

f64_packed = struct.pack('<d', -0.0)
f64_unpacked = struct.unpack('<d', f64_packed)[0]
print(f"  f64 packed: {f64_packed.hex()}")
print(f"  f64 unpacked repr: {repr(f64_unpacked)}")
print(f"  f64 == 0.0: {f64_unpacked == 0.0}")
print(f"  math.copysign(1.0, f64): {math.copysign(1.0, f64_unpacked)}")
print(f"  结论: struct.unpack 保留了负零! (copysign = -1.0)")

print()
print("=" * 60)
print("2. 无效 UTF-8: deserialize_value 会崩溃吗?")
print("=" * 60)
# 模拟 deserialize_value 的行为
def simulate_deserialize_string(value_bytes):
    return value_bytes.decode('utf-8')

invalid_cases = [
    (b'\xff\xfe', "0xFF 0xFE (BOM reversed)"),
    (b'\x80', "0x80 (continuation byte without start)"),
    (b'\xc0\x80', "overlong encoding of NUL"),
    (b'\xed\xa0\x80', "surrogate half (U+D800)"),
    (b'\xf8\x80\x80\x80\x80', "5-byte sequence (invalid in UTF-8)"),
    (b'\xc3\x28', "incomplete 2-byte sequence"),
]

for data, desc in invalid_cases:
    try:
        result = simulate_deserialize_string(data)
        print(f"  {desc}: OK -> {repr(result)}")
    except UnicodeDecodeError as e:
        print(f"  {desc}: CRASH! UnicodeDecodeError: {e}")

print(f"  结论: deserialize_value 对无效 UTF-8 会崩溃!")

print()
print("=" * 60)
print("3. 浮点精度测试: assertAlmostEqual 的 places 参数真的有效吗?")
print("=" * 60)

# f32 max
val_f32 = struct.unpack('<f', struct.pack('<f', 3.4028234663852886e+38))[0]
diff = abs(val_f32 - 3.4028234663852886e+38)
print(f"  f32 max: unpacked={repr(val_f32)}")
print(f"  f32 max: diff={diff}")
print(f"  round(diff, 32)={round(diff, 32)}")
print(f"  round(diff, 32) <= 0: {round(diff, 32) <= 0}")

# f32 min positive
val_f32_min = struct.unpack('<f', struct.pack('<f', 1.1754943508222875e-38))[0]
diff = abs(val_f32_min - 1.1754943508222875e-38)
print(f"  f32 min: unpacked={repr(val_f32_min)}")
print(f"  f32 min: diff={diff}")
print(f"  round(diff, 40)={round(diff, 40)}")
print(f"  round(diff, 40) <= 0: {round(diff, 40) <= 0}")

# f64 max
val_f64 = struct.unpack('<d', struct.pack('<d', 1.7976931348623157e+308))[0]
diff = abs(val_f64 - 1.7976931348623157e+308)
print(f"  f64 max: unpacked={repr(val_f64)}")
print(f"  f64 max: diff={diff}")
print(f"  round(diff, 290)={round(diff, 290)}")
print(f"  round(diff, 290) <= 0: {round(diff, 290) <= 0}")

# f64 min positive
val_f64_min = struct.unpack('<d', struct.pack('<d', 2.2250738585072014e-308))[0]
diff = abs(val_f64_min - 2.2250738585072014e-308)
print(f"  f64 min: unpacked={repr(val_f64_min)}")
print(f"  f64 min: diff={diff}")
print(f"  round(diff, 310)={round(diff, 310)}")
print(f"  round(diff, 310) <= 0: {round(diff, 310) <= 0}")

print()
print("=" * 60)
print("4. 哪些测试是虚的（places 过大导致任何值都通过）?")
print("=" * 60)

# 测试: 如果 deserialize 返回完全错误的值，断言会通过吗?
wrong_val = 0.0  # 完全错误的值
for name, expected, places in [
    ("f32 max", 3.4028234663852886e+38, 32),
    ("f32 min", 1.1754943508222875e-38, 40),
    ("f64 max", 1.7976931348623157e+308, 290),
    ("f64 min", 2.2250738585072014e-308, 310),
]:
    diff = abs(wrong_val - expected)
    passed = round(diff, places) <= 0
    print(f"  {name}: wrong=0.0, expected={expected:.4e}, places={places}")
    print(f"    diff={diff:.4e}, round(diff,{places})={round(diff, places)}, passed={passed}")