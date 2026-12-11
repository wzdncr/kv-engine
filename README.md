# KV Engine

用 C++17 实现的 LSM-Tree 键值存储引擎。

## 进度

- [x] 阶段一：内存版（Put / Get / Delete / Size + 单元测试）
- [ ] 阶段二：WAL 预写日志 + 崩溃恢复
- [ ] 阶段二：SSTable 刷盘 + 启动加载
- [ ] 阶段三：Bloom Filter + Compaction

## 目录结构

```
KV_ENGINE/
├── CMakeLists.txt        构建脚本：告诉编译器编译哪些文件、怎么链接
├── README.md             项目说明（本文件）
├── .gitignore            告诉 Git 哪些文件不要提交
├── include/
│   └── kv_engine.h       接口声明：对外提供哪些功能
├── src/
│   └── kv_engine.cpp     接口实现：每个功能具体怎么写
├── test/
│   └── test_main.cpp     单元测试：验证功能是否符合预期
└── build/                编译产物（自动生成，不要手改，不要提交）
```

## 编译与运行

```bash
# 1. 生成构建文件（只需执行一次，改了 CMakeLists.txt 才需要重新执行）
cmake -S . -B build -G "MinGW Makefiles"

# 2. 编译
cmake --build build

# 3. 运行测试
./build/kv_engine_test.exe
```

Linux / macOS 上去掉 `-G "MinGW Makefiles"`，运行 `./build/kv_engine_test`。

## 预期输出

```
===== KVEngine 阶段一测试 =====

[PASS] 写入后能读回原值
[PASS] 覆盖写后读到最新值
[PASS] 覆盖写不会产生重复 key
[PASS] 删除存在的 key 返回 true
[PASS] 删除后再读拿不到值
[PASS] 删除后数量归零
[PASS] 读不存在的 key 返回空
[PASS] 删除不存在的 key 返回 false
[PASS] 空字符串是合法 value
[PASS] 不存在的 key 是 nullopt
[PASS] 写入 1000 条后逐条读回全部正确

==============================
通过 11 项，失败 0 项
ALL TESTS PASSED
```

## 设计说明

### 底层为什么用 std::map

`std::map` 是红黑树，保证 key 按字典序排列。有序是 LSM-Tree 的前提：MemTable 刷盘时，只有有序数据才能写成支持二分查找的 SSTable。

### Get 为什么返回 std::optional

空字符串 `""` 是合法 value。用空串表示"不存在"，就无法区分"存了空值"和"没有这个 key"。`std::optional` 把"有没有值"和"值是什么"分开表达。

### Delete 为什么返回 bool

调用方需要知道删的到底是不是存在的 key。`std::map::erase` 返回删除个数，正好能区分。

## 已知限制

- 数据只在内存，进程退出即丢失（阶段二解决）
- 不支持并发访问（阶段三可选）
- 不支持事务、范围查询、快照
