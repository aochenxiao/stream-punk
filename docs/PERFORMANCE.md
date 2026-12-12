# SPOI 性能基准

> 环境：编译主机，MinGW-w64 g++ 15.2，Release（`-O3 -DNDEBUG`），2026-11-25。
> 数据来源：`test/test_spoi_bench.cpp`，单机测量，用于回归对比，不作为与其他库的横向结论。

| 场景 | 序列化大小 | 1000 次平均耗时 |
|---|---:|---:|
| 201 条 SET 指令（tick + 100 玩家 hp/x） | 6225 B（6.1 KB） | 201.6 μs |
| 单字段 SET | 25 B | — |
| 200 条 SET（100 玩家位置） | 6604 B（6.4 KB） | — |
| 402 条 SET（完整帧同步） | 12460 B（12.2 KB） | 361.7 μs |
| 查询 filter + sort + take（1000 元素，指令） | 94 B | 5587.6 μs |

说明：

- “1000 次平均耗时”包含指令流反序列化 + SPOI 执行；不含网络 I/O。
- 查询场景的耗时主要由排序主导，指令本身只有 94 B。
- 回归阈值写在 `test_spoi_bench.cpp`：201 条 SET < 10 ms、402 条 SET < 20 ms、查询 < 10 ms。

复现：

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target test-spoi-bench
./build/test-spoi-bench --success
```
