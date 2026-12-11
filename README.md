# KV Engine

用 C++17 实现的 LSM-Tree 持久化键值存储引擎，支持 Put / Get / Delete 与崩溃恢复。

## 进度

- [x] 阶段一：内存版（Put / Get / Delete / Size + 单元测试）
- [x] 阶段二：WAL 预写日志 + CRC32 校验 + 崩溃恢复
- [x] 阶段二：SSTable 刷盘 + 稀疏索引 + 启动加载
- [ ] 阶段三：Bloom Filter + Compaction（未实现，规划中）

测试：76 项单元测试全绿（13 + 37 + 26），另有 2 个破坏性验证程序（篡改磁盘字节，验证校验生效）。

## 实测数据

| 场景 | 结果 |
|---|---|
| 顺序写 10 万条（100B） | 1847 ms / 5.4 万 QPS |
| 重启恢复 10 万条（WAL 重放 + SST 加载） | 900 ms |
| 点查（走稀疏索引）2000 条 / 1KB | 1.1 ms |
| 点查（全表扫描）同上 | 508 ms |
| 磁盘占用（10 万条） | 逻辑 10.7 MB → 实际 20.3 MB |

完整数据与测试方法见 [BENCHMARK.md](BENCHMARK.md)。

## 目录结构

```
KV_ENGINE/
├── CMakeLists.txt        构建脚本
├── README.md             项目说明（本文件）
├── BENCHMARK.md          基准测试方法与结果
├── .gitignore            不提交编译产物与运行时数据
├── include/
│   ├── kv_engine.h       对外接口与引擎主体声明
│   ├── wal.h             预写日志
│   ├── sstable.h         有序文件格式：写入、全量读、点查
│   └── crc32.h           CRC32 校验（查表法 + 增量计算）
├── src/
│   ├── kv_engine.cpp     写入路径、刷盘、启动恢复、锁
│   ├── wal.cpp           WAL 追加写与重放
│   └── sstable.cpp       SSTable 序列化与二分查找
├── test/
│   ├── test_main.cpp     内存版功能（13 项）
│   ├── test_sstable.cpp  SSTable 格式与查找（37 项）
│   └── test_flush.cpp    刷盘与重启恢复（26 项）
├── bench/
│   └── bench.cpp         基准测试
└── build/                编译产物（自动生成，不要手改，不要提交）
```

## 编译与运行

```bash
# 1. 生成构建文件（只执行一次；改了 CMakeLists.txt 才需重跑）
cmake -S . -B build -G "MinGW Makefiles"

# 2. 编译
cmake --build build -j

# 3. 跑测试
./build/kv_engine_test.exe
./build/sstable_test.exe
./build/flush_test.exe

# 4. 跑基准测试
./build/bench.exe
```

Linux / macOS 上去掉 `-G "MinGW Makefiles"`，可执行文件去掉 `.exe` 后缀。

预期三套测试各自输出 `ALL TESTS PASSED`，通过项数依次为 13 / 37 / 26。

## 设计说明

### 底层为什么用 std::map

`std::map` 是红黑树，保证 key 按字典序排列。有序是 LSM-Tree 的前提：MemTable 刷盘时，只有有序数据才能写成支持二分查找的 SSTable。

### Get 为什么返回 std::optional

空字符串 `""` 是合法 value。用空串表示"不存在"，就无法区分"存了空值"和"没有这个 key"。`std::optional` 把"有没有值"和"值是什么"分开表达。

### Delete 为什么返回 bool，Put 也返回 bool

`Delete` 的返回值告诉调用方删的到底是不是存在的 key。`Put` 的返回值反映的是刷盘是否成功——写入失败时不静默丢数据，由调用方决定怎么处理。

### WAL 记录为什么带 CRC32

日志追加写过程中进程被 kill，最后一条记录可能只写了一半。没有校验的话，重启时这半条会被当成合法数据读进来，长度字段一旦被读成垃圾值还会直接越界。CRC32 覆盖 `type + 长度字段 + key + value`，读回时重算比对，不匹配就截断——宁可少最后一条，也不返回错值。

校验用的是 256 项查表法，每字节一次查表，比逐位运算快约 8 倍。

### SSTable 为什么要写稀疏索引

记录区是无序追加的，查找时若从头扫到尾，2000 条 1KB 数据的点查要 508 ms。文件尾部额外写一份索引（每 16 条记录一项，存 key 与偏移），再加 12 字节 footer 记录索引区的位置和项数。点查时先读 footer、二分定位起始偏移，只需顺序扫 16 条记录，降到 1.1 ms。

索引不常驻内存，每次查找重新读——用每次 12 字节读的代价换启动速度；条目数涨到几万条时才值得改成常驻。

### 落盘为什么用临时文件 + rename

直接往最终文件名写，写到一半崩溃会留下半截文件，下次启动会被当成有效 SSTable 加载。改成先写 `.tmp`、写完后 `rename` 到最终名——`rename` 在同一文件系统内是原子操作，文件要么完整出现，要么不存在。失败时只浪费一个编号，绝不覆盖已有数据。

### 并发保护为什么用表级锁

红黑树旋转会跨 key 移动节点，做不到真正的 key 级隔离。用一把 `std::mutex` 保护整张 MemTable，简单且不会错。文件 IO 放在锁外执行——写一个 4MB 的 sst 要几十毫秒，握着锁等于让所有写入排队。

## 已知限制

- 刷盘是同步的，写入路径会等磁盘 IO 完成（后台刷盘线程未实现）
- 不做压缩，磁盘占用约为逻辑数据的 1.9 倍
- 未实现 Compaction，SSTable 文件数随刷盘次数线性增长，读路径需要逐个文件查找
- 未实现 Bloom Filter，查不存在的 key 必须扫完所有候选文件
- 不支持事务、范围查询、快照
