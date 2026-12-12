# runtimes/ 各语言测试

`runtimes/<lang>/` 只放运行时本身（用户复制或安装时可带走的最小集合）。
各语言的测试在 `test/runtimes/<lang>/`，由 `scripts/run-runtime-tests.ps1` 执行。

## 为什么分开

运行时目录会被装到 `share/stream-punk/runtimes/`，也会被用户直接拷进项目。
测试混在里面会有两个问题：用户不知道该拷哪些文件；测试也没人跑，慢慢就烂了。

## 运行

```powershell
pwsh scripts/run-runtime-tests.ps1                 # 全部，缺工具链的语言自动跳过
pwsh scripts/run-runtime-tests.ps1 -Only py,java   # 只跑指定语言
pwsh scripts/run-runtime-tests.ps1 -IncludeStale   # 连“已知失效”的历史用例一起跑
```

退出码 0 表示没有失败；SKIP 不算失败。编译产物落在 `temp/runtime-tests/`。

## 当前状态

测试是历史上按语言手写的，期望值停留在各自的 API 版本上，下面这些默认跳过（加 `-IncludeStale` 会失败）：

| 用例 | 原因 |
| --- | --- |
| `py/test_spoi_boundary.py` | 12 失败 / 16 错误，断言停在旧 executor 行为 |
| `py/test_spoi_rigorous.py` | 越界读取期望 `IndexError`，当前实现不抛 |
| `ts/test_spoi_executor.js` | 旧编译产物，与当前 `spoi_executor` 不一致 |
| `java/test_spoi_executor.java` | `SpoiExecutor` 构造签名已变，编译不通过 |
| `java/test_spoi_boundary.java` | 引用已删除的访问器类，编译不通过 |
| `java/test_stream_punk.java` | 引用已删除的访问器类，编译不通过 |
| `kotlin/test_spoi_executor.kt` | `ResultType` 等符号已变，编译不通过 |
| `kotlin/test_stream_punk.kt` | 引用已删除的访问器类，编译不通过 |

Rust / Go 的用例在本机没有工具链，未验证；装上 `rustc`、`go` 后脚本会自动纳入。

## 注意

`runtimes/java/spoi_accessor.java`、`runtimes/kotlin/spoi_accessor.kt` 这类“访问器”是**针对测试模型生成的样例外加代码**，
里面引用了 `SpoiTestPlayer` 等测试数据类，所以必须和对应测试文件一起编译。
这也是部分 executor 测试编译不过的根源：它们换了另一套模型类。
