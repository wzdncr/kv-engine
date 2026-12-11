// 基准测试：跑出可直接写进简历 / BENCHMARK.md 的量化指标
//
// 覆盖：
//   1. 顺序写吞吐（10 万条 / 100B）
//   2. 重启恢复耗时（WAL 重放 + SSTable 加载）
//   3. 随机读延迟
//   4. 稀疏索引 vs 全扫
//   5. 大规模写入（100 万条）+ 空间放大
//
// 用法：build 目录下运行 bench.exe，输出为 markdown 表格。

#include "kv_engine.h"
#include "sstable.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <map>
#include <optional>
#include <random>
#include <string>

using Clock = std::chrono::steady_clock;
using std::string;

namespace {

double Ms(Clock::duration d) {
    return std::chrono::duration<double, std::milli>(d).count();
}

// 删掉某个 stem 之前产生的所有文件：stem.log / stem.sstid / stem_sst_XXXX.dat
void Cleanup(const string& stem) {
    std::remove((stem + ".log").c_str());
    std::remove((stem + ".sstid").c_str());
    for (int i = 1; i <= 512; ++i) {
        char buf[160];
        std::snprintf(buf, sizeof(buf), "%s_sst_%04d.dat", stem.c_str(), i);
        std::remove(buf);
    }
}

string KeyOf(int i) {
    char buf[24];
    std::snprintf(buf, sizeof(buf), "key%08d", i);
    return string(buf);
}

// 统计某个 stem 产生的所有文件总字节数
long long DiskBytes(const string& stem) {
    long long total = 0;
    auto add = [&total](const string& p) {
        std::ifstream f(p, std::ios::binary | std::ios::in);
        if (!f) return;
        f.seekg(0, std::ios::end);
        total += (long long)(std::streamoff)f.tellg();
    };
    add(stem + ".log");
    for (int i = 1; i <= 512; ++i) {
        char buf[160];
        std::snprintf(buf, sizeof(buf), "%s_sst_%04d.dat", stem.c_str(), i);
        add(buf);
    }
    return total;
}

// 对照组：不带索引的全文件扫描（老版 Find）
std::optional<string> FullScanFind(const string& path, const string& rkey) {
    std::ifstream ifs(path, std::ios::binary | std::ios::in);
    if (!ifs) return std::nullopt;
    while (true) {
        std::uint32_t lk = 0;
        ifs.read((char*)&lk, 4);
        if (ifs.gcount() != 4) break;
        string k(lk, '\0');
        ifs.read(k.data(), k.size());
        if (ifs.gcount() != (std::streamsize)k.size()) break;
        std::uint32_t lv = 0;
        ifs.read((char*)&lv, 4);
        if (ifs.gcount() != 4) break;
        string v(lv, '\0');
        ifs.read(v.data(), v.size());
        if (ifs.gcount() != (std::streamsize)v.size()) break;
        if (rkey == k) return v;
        if (rkey > k) continue;
        return std::nullopt;
    }
    return std::nullopt;
}

}  // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);  // 关掉缓冲，跑一半崩了也能看到进度
    std::printf("## 基准测试结果\n\n");
    std::printf("| 场景 | 数据量 | 耗时 | 结果 |\n");
    std::printf("|---|---|---|---|\n");

    const string val(100, 'x');
    const int N_WRITE = 100000;

    // ---------- 1. 顺序写 ----------
    const string stem = "bench_w";
    Cleanup(stem);
    Clock::time_point t0 = Clock::now();
    {
        KVEngine db(stem + ".log");
        for (int i = 0; i < N_WRITE; ++i) db.Put(KeyOf(i), val);
    }
    Clock::time_point t1 = Clock::now();
    double write_ms = Ms(t1 - t0);
    std::printf("| 顺序写 | %d 条 / 100B | %.0f ms | %.1f 万 QPS |\n",
                N_WRITE, write_ms, N_WRITE / write_ms / 10.0);

    // ---------- 2. 重启恢复 ----------
    Clock::time_point t2 = Clock::now();
    {
        KVEngine db(stem + ".log");
        (void)db.Get(KeyOf(0));
    }
    Clock::time_point t3 = Clock::now();
    std::printf("| 重启恢复 | %d 条（WAL 重放 + SST 加载） | %.0f ms | - |\n",
                N_WRITE, Ms(t3 - t2));

    // ---------- 3. 随机读 ----------
    {
        KVEngine db(stem + ".log");
        std::mt19937 rng(20261210u);
        std::uniform_int_distribution<int> dist(0, N_WRITE - 1);
        const int N_READ = 5000;
        int hit = 0;

        Clock::time_point r0 = Clock::now();
        for (int i = 0; i < N_READ; ++i) {
            if (db.Get(KeyOf(dist(rng))).has_value()) ++hit;
        }
        Clock::time_point r1 = Clock::now();
        double read_ms = Ms(r1 - r0);
        std::printf("| 随机读 | %d 次（命中 %d%%） | %.0f ms | %.0f \\u03bcs/次 |\n",
                    N_READ, hit * 100 / N_READ, read_ms, read_ms * 1000.0 / N_READ);
    }

    long long disk10w = DiskBytes(stem);
    std::printf("| 磁盘占用（10 万条） | 逻辑 10.7 MB | - | %.1f MB |\n",
                disk10w / 1048576.0);
    Cleanup(stem);

    // ---------- 4. 索引 vs 全扫 ----------
    {
        const string path = "bench_idx.sst";
        std::remove(path.c_str());

        std::map<string, string> m;
        string big(1024, 'y');
        for (int i = 0; i < 2000; ++i) m[KeyOf(i)] = big;

        SSTable sst;
        if (!sst.Write(path, m)) {
            std::printf("| 索引对比 | 写入失败 | - | - |\n");
        } else {
            const int N = 300;
            const string target = KeyOf(1999);

            Clock::time_point a0 = Clock::now();
            for (int i = 0; i < N; ++i) (void)sst.Find(path, target);
            Clock::time_point a1 = Clock::now();

            Clock::time_point b0 = Clock::now();
            for (int i = 0; i < N; ++i) (void)FullScanFind(path, target);
            Clock::time_point b1 = Clock::now();

            double idx_ms = Ms(a1 - a0) / N;
            double scan_ms = Ms(b1 - b0) / N;
            std::printf("| 点查（稀疏索引） | 2000 条 / 1KB / 1.9MB | %.3f ms | 基准 |\n", idx_ms);
            std::printf("| 点查（全扫） | 同上 | %.3f ms | 慢 %.1f 倍 |\n",
                        scan_ms, scan_ms / idx_ms);
        }
        std::remove(path.c_str());
    }

    // ---------- 5. 大规模写入 ----------
    {
        const string stem2 = "bench_big";
        const int N_BIG = 1000000;
        Cleanup(stem2);

        Clock::time_point c0 = Clock::now();
        {
            KVEngine db(stem2 + ".log");
            for (int i = 0; i < N_BIG; ++i) {
                db.Put(KeyOf(i), val);
                if ((i + 1) % 200000 == 0) {
                    std::printf("  ...大规模写入 %d 条，已用 %.1f s\n",
                                i + 1, Ms(Clock::now() - c0) / 1000.0);
                }
            }
        }
        Clock::time_point c1 = Clock::now();
        double ms = Ms(c1 - c0);
        long long disk = DiskBytes(stem2);

        std::printf("| 顺序写（大规模） | %d 条 / 100B | %.0f ms | %.1f 万 QPS |\n",
                    N_BIG, ms, N_BIG / ms / 10.0);
        std::printf("| 磁盘占用（100 万条） | 逻辑 120 MB | - | %.0f MB（放大 %.2f 倍） |\n",
                    disk / 1048576.0, (double)disk / (N_BIG * 120.0));

        Cleanup(stem2);
    }

    std::printf("\n");
    std::printf("说明：\n");
    std::printf("- memtable_limit 使用默认 4 MB，写满即同步刷盘，耗时已包含刷盘开销。\n");
    std::printf("- 随机读的每个 key 都要依次开文件查每个 sst，是当前架构的真实成本。\n");
    std::printf("- 磁盘放大 = 实际占用 / 逻辑数据量，没有 Compaction，删改越多放大越明显。\n");
    return 0;
}
