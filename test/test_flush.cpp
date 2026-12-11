#include "kv_engine.h"
#include "sstable.h"

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>

static int g_pass = 0;
static int g_fail = 0;

static void Check(bool cond, const std::string& name) {
    if (cond) {
        std::cout << "[PASS] " << name << "\n";
        ++g_pass;
    } else {
        std::cout << "[FAIL] " << name << "\n";
        ++g_fail;
    }
}

// 删掉某个 base 名下的所有产物：WAL、sstid、所有 sst 文件
static void Cleanup(const std::string& base) {
    std::remove((base + ".log").c_str());
    std::remove((base + ".sstid").c_str());
    for (int i = 1; i <= 30; ++i) {
        char buf[160];
        std::snprintf(buf, sizeof(buf), "%s_sst_%04d.dat", base.c_str(), i);
        std::remove(buf);
        std::snprintf(buf, sizeof(buf), "%s_sst_%04d.dat.tmp", base.c_str(), i);
        std::remove(buf);
    }
}

static bool FileExists(const std::string& p) {
    std::ifstream f(p, std::ios::binary);
    return static_cast<bool>(f);
}

static std::string ReadText(const std::string& p) {
    std::ifstream f(p);
    if (!f) return "";
    std::string s;
    std::getline(f, s);
    return s;
}

// .sstid 存的是 8 字节二进制 uint64，不是文本。用 getline 读会拿到垃圾。
static std::uint64_t ReadSstId(const std::string& base) {
    std::uint64_t id = 0;
    std::ifstream f(base + ".sstid", std::ios::binary);
    if (!f) return 0;
    f.read(reinterpret_cast<char*>(&id), sizeof(id));
    if (f.gcount() != static_cast<std::streamsize>(sizeof(id))) return 0;
    return id;
}

static std::string SstName(const std::string& base, int id) {
    char buf[160];
    std::snprintf(buf, sizeof(buf), "%s_sst_%04d.dat", base.c_str(), id);
    return buf;
}

int main() {
    std::cout << "===== 刷盘测试 =====\n\n";

    // 用例 1：阈值极小，每条 Put 都触发刷盘，文件应该真的生成
    {
        const std::string base = "f1";
        Cleanup(base);

        KVEngine db(base + ".log", 1);   // limit = 1 字节，每条必刷
        db.Put("k00", "0");
        db.Put("k01", "1");
        db.Put("k02", "2");

        Check(FileExists(SstName(base, 1)), "刷盘生成了 f1_sst_0001.dat");
        Check(FileExists(SstName(base, 2)), "刷盘生成了 f1_sst_0002.dat");
        Check(FileExists(SstName(base, 3)), "刷盘生成了 f1_sst_0003.dat");
        Check(!FileExists(SstName(base, 3) + ".tmp"), ".tmp 已被 rename 掉，没有残留");
        Check(ReadSstId(base) == 4, "f1.sstid 内容是 4（下一个可用编号）");
    }

    // 用例 2：刷盘后重启，数据要从 SSTable 读回来
    {
        const std::string base = "f2";
        Cleanup(base);

        {
            KVEngine db(base + ".log", 1);
            db.Put("a", "1");
            db.Put("b", "2");
            db.Put("c", "3");
        }

        KVEngine db2(base + ".log", 1);
        auto a = db2.Get("a");
        auto b = db2.Get("b");
        auto c = db2.Get("c");
        Check(a.has_value() && *a == "1", "重启后 a 读回 1");
        Check(b.has_value() && *b == "2", "重启后 b 读回 2");
        Check(c.has_value() && *c == "3", "重启后 c 读回 3");
    }

    // 用例 3：删掉 WAL 后重启，数据只能来自 SSTable
    //         这条专测 LoadSSTables 有没有被调用
    {
        const std::string base = "f3";
        Cleanup(base);

        {
            KVEngine db(base + ".log", 1);
            db.Put("x", "10");
            db.Put("y", "20");
            db.Put("z", "30");
        }

        std::remove((base + ".log").c_str());   // WAL 删掉，只剩 sst

        KVEngine db2(base + ".log", 1);
        Check(db2.Get("x").has_value() && *db2.Get("x") == "10",
              "WAL 删除后 x 仍能读到（LoadSSTables 生效）");
        Check(db2.Get("z").has_value() && *db2.Get("z") == "30",
              "WAL 删除后 z 仍能读到");
        Check(!db2.Get("nothere").has_value(), "不存在的 key 返回 nullopt");
    }

    // 用例 4：覆盖写跨刷盘，重启必须读到新值
    //         验证「恢复顺序：先旧 sst，后新 WAL」
    {
        const std::string base = "f4";
        Cleanup(base);

        {
            KVEngine db(base + ".log", 1);
            db.Put("k", "1");        // 刷进 sst_0001
            db.Put("k", "2");        // 刷进 sst_0002
        }

        KVEngine db2(base + ".log", 1);
        auto v = db2.Get("k");
        Check(v.has_value() && *v == "2", "覆盖写后重启读到 2，不是 1");
    }

    // 用例 5：sst 文件内部必须有序
    {
        const std::string base = "f5";
        Cleanup(base);

        {
            KVEngine db(base + ".log", 1);
            db.Put("d", "4");
            db.Put("a", "1");
            db.Put("c", "3");
            db.Put("b", "2");
        }

        SSTable sst;
        bool all_sorted = true;
        bool found_any = false;
        for (int id = 1; id <= 4; ++id) {
            auto recs = sst.ReadAll(SstName(base, id));
            if (recs.empty()) continue;
            found_any = true;
            for (std::size_t i = 1; i < recs.size(); ++i) {
                if (recs[i - 1].first > recs[i].first) all_sorted = false;
            }
        }
        Check(found_any, "f5 至少生成了一个非空 sst 文件");
        Check(all_sorted, "所有 sst 文件内部 key 递增");
    }

    // 用例 6：不同 path 的引擎互不干扰
    {
        const std::string b1 = "f6a";
        const std::string b2 = "f6b";
        Cleanup(b1);
        Cleanup(b2);

        {
            KVEngine db1(b1 + ".log", 1);
            db1.Put("only_in_a", "A");
        }
        {
            KVEngine db2(b2 + ".log", 1);
            db2.Put("only_in_b", "B");
        }

        KVEngine r1(b1 + ".log", 1);
        KVEngine r2(b2 + ".log", 1);
        Check(r1.Get("only_in_a").has_value(), "a 库有自己的数据");
        Check(!r1.Get("only_in_b").has_value(), "a 库读不到 b 库的数据");
        Check(r2.Get("only_in_b").has_value(), "b 库有自己的数据");
        Check(!r2.Get("only_in_a").has_value(), "b 库读不到 a 库的数据");
    }

    // 用例 7：重启后继续刷盘，不能覆盖旧文件
    {
        const std::string base = "f7";
        Cleanup(base);

        {
            KVEngine db(base + ".log", 1);
            db.Put("p1", "111");   // 长一些
            db.Put("p3", "3");    // 短

        }

        std::size_t size1_before = 0;
        {
            std::ifstream f(SstName(base, 1), std::ios::binary | std::ios::ate);
            if (f) size1_before = static_cast<std::size_t>(f.tellg());
        }
        Check(size1_before > 0, "重启前 sst_0001 非空");

        {
            KVEngine db2(base + ".log", 1);
            db2.Put("p3", "3");      // 应该写成 sst_0003，不是覆盖 0001
        }

        std::size_t size1_after = 0;
        {
            std::ifstream f(SstName(base, 1), std::ios::binary | std::ios::ate);
            if (f) size1_after = static_cast<std::size_t>(f.tellg());
        }
        Check(size1_after == size1_before, "重启后刷盘没有覆盖 sst_0001");
        Check(FileExists(SstName(base, 3)), "新数据写到 sst_0003");
        Check(ReadSstId(base) == 4, "f7.sstid 继续增长到 4");
    }

    // 用例 8：Put 刷盘 → Delete → Get 必须读不到
    //         专测「墓碑必须在读路径生效」。不认墓碑就会从旧 sst 把值捞回来
    {
        const std::string base = "f8";
        Cleanup(base);

        KVEngine db(base + ".log", 1);
        db.Put("gone", "old");                  // 刷进 sst_0001
        Check(db.Get("gone").has_value(), "删除前读得到");

        db.Delete("gone");
        Check(!db.Get("gone").has_value(), "删除后读不到（没有被 sst 旧值污染）");
    }

    // 用例 9：墓碑只在 WAL 里、没进任何 sst 时，重启必须仍然读不到
    //         专测构造函数里的 WAL 恢复分支：'2' 不能写成 erase
    //         erase 会让 active_ 没有墓碑 → 往下读 sst_0001 → 旧值复活
    {
        const std::string base = "f9";
        Cleanup(base);

        {
            KVEngine db(base + ".log", 1);      // 小 limit：先把 old 推进 sst
            db.Put("gone", "old");
        }
        {
            KVEngine db(base + ".log", 4096);   // 大 limit：Delete 不会刷盘
            db.Delete("gone");                  // 墓碑只落在 WAL
        }

        KVEngine db2(base + ".log", 1);
        Check(!db2.Get("gone").has_value(), "只有 WAL 存在墓碑时，重启后仍读不到旧值");
    }

    // 用例 10：删掉 WAL，只剩 sst 里的墓碑，必须仍然生效
    //          专测 LoadSSTables 有没有把墓碑一起灌进 active_
    {
        const std::string base = "f10";
        Cleanup(base);

        {
            KVEngine db(base + ".log", 1);
            db.Put("gone", "old");      // sst_0001 存旧值
            db.Delete("gone");          // sst_0002 存墓碑
        }

        std::remove((base + ".log").c_str());   // 只留 sst

        KVEngine db2(base + ".log", 1);
        Check(!db2.Get("gone").has_value(), "WAL 删除后，sst 里的墓碑仍然生效");
    }

    std::cout << "\n==============================\n";
    std::cout << "通过 " << g_pass << " 项，失败 " << g_fail << " 项\n";
    if (g_fail == 0) {
        std::cout << "ALL TESTS PASSED\n";
        return 0;
    }
    std::cout << "有失败项，按上面的 bug 清单逐条查\n";
    return 1;
}
