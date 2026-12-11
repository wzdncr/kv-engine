#include "sstable.h"

#include <cstdio>
#include <cstdint>
#include <iostream>
#include <map>
#include <string>
#include <vector>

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

int main() {
    std::cout << "===== SSTable 测试 =====\n\n";

    // 用例 1：基本写入读出
    {
        const std::string path = "sst_case1.dat";
        std::remove(path.c_str());

        std::map<std::string, std::string> data = {
            {"a", "1"}, {"b", "2"}, {"c", "3"}, {"d", "4"}, {"e", "5"}};

        SSTable sst;
        Check(sst.Write(path, data), "Write 返回 true");

        auto recs = sst.ReadAll(path);
        Check(recs.size() == 5, "读回 5 条");
        Check(recs.size() == 5 && recs[0].first == "a" && recs[0].second == "1",
              "第 1 条内容正确");
        Check(recs.size() == 5 && recs[4].first == "e" && recs[4].second == "5",
              "最后一条内容正确");

        bool sorted = true;
        for (std::size_t i = 1; i < recs.size(); ++i) {
            if (recs[i - 1].first > recs[i].first) sorted = false;
        }
        Check(sorted, "文件内 key 严格递增");
    }

    // 用例 2：Find 四种情况
    {
        const std::string path = "sst_case2.dat";
        std::remove(path.c_str());

        std::map<std::string, std::string> data = {
            {"b", "2"}, {"d", "4"}, {"f", "6"}, {"h", "8"}};

        SSTable sst;
        sst.Write(path, data);

        auto v1 = sst.Find(path, "d");
        Check(v1.has_value() && *v1 == "4", "Find 命中中间 key");

        auto v2 = sst.Find(path, "e");
        Check(!v2.has_value(), "Find 未命中但夹在中间 → nullopt");

        auto v3 = sst.Find(path, "z");
        Check(!v3.has_value(), "Find 比最大 key 还大 → nullopt");

        auto v4 = sst.Find(path, "a");
        Check(!v4.has_value(), "Find 比最小 key 还小 → nullopt");

        auto v5 = sst.Find(path, "b");
        Check(v5.has_value() && *v5 == "2", "Find 命中第一条");
        auto v6 = sst.Find(path, "h");
        Check(v6.has_value() && *v6 == "8", "Find 命中最后一条");
    }

    // 用例 3：同一路径重复写，不能追加
    {
        const std::string path = "sst_case3.dat";
        std::remove(path.c_str());

        SSTable sst;
        std::map<std::string, std::string> d1 = {{"a", "1"}, {"b", "2"}};
        sst.Write(path, d1);
        sst.Write(path, d1);   // 再写一次同一路径

        auto recs = sst.ReadAll(path);
        Check(recs.size() == 2, "重复写同一路径不追加（trunc 生效）");
    }

    // 用例 4：空 value 是合法的
    {
        const std::string path = "sst_case4.dat";
        std::remove(path.c_str());

        SSTable sst;
        std::map<std::string, std::string> data = {{"k1", ""}, {"k2", "v2"}};
        Check(sst.Write(path, data), "Write 含空 value 的数据成功");

        auto recs = sst.ReadAll(path);
        Check(recs.size() == 2, "空 value 读回 2 条");
        Check(recs.size() == 2 && recs[0].first == "k1" && recs[0].second.empty(),
              "空 value 正确读回空串");

        auto v = sst.Find(path, "k1");
        Check(v.has_value() && v->empty(), "Find 空 value 返回有值但为空串");
    }

    // 用例 5：二进制安全（换行、\\0 必须原样还原）
    {
        const std::string path = "sst_case5.dat";
        std::remove(path.c_str());

        SSTable sst;
        const std::string with_nl = "line1\nline2";
        const std::string with_nul("a\0b", 3);

        std::map<std::string, std::string> data = {
            {"bin", with_nl}, {"nul", with_nul}};
        sst.Write(path, data);

        auto recs = sst.ReadAll(path);
        bool ok_nl = false, ok_nul = false;
        for (const auto& r : recs) {
            if (r.first == "bin" && r.second == with_nl) ok_nl = true;
            if (r.first == "nul" && r.second == with_nul) ok_nul = true;
        }
        Check(ok_nl, "含换行的 value 原样读回");
        Check(ok_nul, "含 \\0 的 value 原样读回（binary 模式生效）");
    }

    // 用例 6：文件不存在
    {
        const std::string path = "sst_no_such_file.dat";
        std::remove(path.c_str());

        SSTable sst;
        Check(sst.ReadAll(path).empty(), "文件不存在时 ReadAll 返回空");
        Check(!sst.Find(path, "x").has_value(), "文件不存在时 Find 返回 nullopt");
    }

    // 用例 7：写失败路径
    {
        SSTable sst;
        std::map<std::string, std::string> d = {{"a", "1"}};
        Check(!sst.Write("no_such_dir/x.dat", d), "目录不存在时 Write 返回 false");
    }

    // 用例 8：1000 条规模
    {
        const std::string path = "sst_case8.dat";
        std::remove(path.c_str());

        SSTable sst;
        std::map<std::string, std::string> data;
        for (int i = 0; i < 1000; ++i) {
            char buf[16];
            std::snprintf(buf, sizeof(buf), "k%04d", i);
            data[buf] = std::to_string(i);
        }

        Check(sst.Write(path, data), "1000 条 Write 成功");

        auto recs = sst.ReadAll(path);
        Check(recs.size() == 1000, "1000 条全部读回");

        bool all_ok = (recs.size() == 1000);
        for (std::size_t i = 0; i < recs.size() && all_ok; ++i) {
            char buf[16];
            std::snprintf(buf, sizeof(buf), "k%04d", static_cast<int>(i));
            if (recs[i].first != buf ||
                recs[i].second != std::to_string(static_cast<int>(i))) {
                all_ok = false;
            }
        }
        Check(all_ok, "1000 条内容与顺序全部正确");

        auto v = sst.Find(path, "k0999");
        Check(v.has_value() && *v == "999", "Find 找最后一条");
    }

    // 用例：稀疏索引边界（17 条，跨过第一个索引块）
    {
        const std::string path = "sst_index.dat";
        std::remove(path.c_str());

        SSTable sst;
        std::map<std::string, std::string> m;
        for (int i = 0; i < 17; ++i) {
            char k[16];
            std::snprintf(k, sizeof(k), "k%03d", i);
            m[k] = std::to_string(i);
        }
        Check(sst.Write(path, m), "17 条写入成功（跨过第一个索引块）");

        auto recs = sst.ReadAll(path);
        Check(recs.size() == 17, "17 条全部读回（索引区没被当成记录）");

        bool order_ok = (recs.size() == 17);
        for (std::size_t i = 0; i < recs.size() && order_ok; ++i) {
            char k[16];
            std::snprintf(k, sizeof(k), "k%03d", static_cast<int>(i));
            if (recs[i].first != k) order_ok = false;
        }
        Check(order_ok, "17 条顺序正确");

        auto v0 = sst.Find(path, "k000");
        Check(v0.has_value() && *v0 == "0", "Find 第一条（起点刚好是索引项）");

        auto v8 = sst.Find(path, "k008");
        Check(v8.has_value() && *v8 == "8", "Find 中间那条（靠块内扫描）");

        auto v16 = sst.Find(path, "k016");
        Check(v16.has_value() && *v16 == "16", "Find 最后一条");

        Check(!sst.Find(path, "k0085").has_value(), "Find 不存在的 key 返回空");
        Check(!sst.Find(path, "a").has_value(), "Find 比最小 key 还小");
        Check(!sst.Find(path, "zzz").has_value(), "Find 比最大 key 还大");
    }

    // 用例：空表
    {
        const std::string path = "sst_empty.dat";
        std::remove(path.c_str());

        SSTable sst;
        std::map<std::string, std::string> m;
        Check(sst.Write(path, m), "空表写入成功");
        Check(sst.ReadAll(path).empty(), "空表读回 0 条");
        Check(!sst.Find(path, "k").has_value(), "空表 Find 返回空");
    }

    std::cout << "\n==============================\n";
    std::cout << "通过 " << g_pass << " 项，失败 " << g_fail << " 项\n";
    if (g_fail == 0) {
        std::cout << "ALL TESTS PASSED\n";
        return 0;
    }
    return 1;
}
