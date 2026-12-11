#include <iostream>
#include <string>

#include "kv_engine.h"


// 极简测试框架：一个计数器 + 一个判断函数，够用就行。
static int g_pass = 0;
static int g_fail = 0;

void Check(bool condition, const std::string& case_name) {
    if (condition) {
        std::cout << "[PASS] " << case_name << "\n";
        ++g_pass;
    } else {
        std::cout << "[FAIL] " << case_name << "\n";
        ++g_fail;
    }
}

int main() {
    Check(Crc32("123456789",9) == 0xCBF43926u, "CRC32 标准向量");

    std::cout << "===== KVEngine 阶段一测试 =====\n\n";

    // 用例 1：正常读写
    {
        std::remove("test1.log");
        KVEngine db("test1.log");
        db.Put("name", "xiaojia");
        auto v = db.Get("name");
        Check(v.has_value() && *v == "xiaojia", "写入后能读回原值");
    }

    // 用例 2：覆盖写
    {
        std::remove("test1.log");
        KVEngine db("test1.log");
        db.Put("city", "wuhan");
        db.Put("city", "beijing");
        auto v = db.Get("city");
        Check(v.has_value() && *v == "beijing", "覆盖写后读到最新值");
        Check(db.Size() == 1, "覆盖写不会产生重复 key");
    }

    // 用例 3：删除后读
    {
        std::remove("test1.log");
        KVEngine db("test1.log");
        db.Put("tmp", "1");
        Check(db.Delete("tmp") == true, "删除存在的 key 返回 true");
        Check(!db.Get("tmp").has_value(), "删除后再读拿不到值");
        Check(db.Size() == 0, "删除后数量归零");
    }

    // 用例 4：读/删不存在的 key
    {
        std::remove("test1.log");
        KVEngine db("test1.log");
        Check(!db.Get("nothing").has_value(), "读不存在的 key 返回空");
        Check(db.Delete("nothing") == true, "删除不存在的 key 也记录墓碑");
        Check(!db.Get("nothing").has_value(), "删不存在的 key 后读仍是空");
    }

    // 用例 5：空字符串是合法 value
    {
        std::remove("test1.log");
        KVEngine db("test1.log");
        db.Put("empty", "");
        auto v = db.Get("empty");
        Check(v.has_value() && v->empty(), "空字符串是合法 value");
        Check(!db.Get("missing").has_value(), "不存在的 key 是 nullopt");
    }

    // 用例 6：批量数据
    {
        std::remove("test1.log");
        KVEngine db("test1.log");
        for (int i = 0; i < 1000; ++i) {
            db.Put("key" + std::to_string(i), std::to_string(i * 2));
        }
        bool all_ok = true;
        for (int i = 0; i < 1000; ++i) {
            auto v = db.Get("key" + std::to_string(i));
            if (!v.has_value() || *v != std::to_string(i * 2)) {
                all_ok = false;
                break;
            }
        }
        Check(all_ok && db.Size() == 1000, "写入 1000 条后逐条读回全部正确");
    }

    std::cout << "\n==============================\n";
    std::cout << "通过 " << g_pass << " 项，失败 " << g_fail << " 项\n";
    if (g_fail == 0) {
        std::cout << "ALL TESTS PASSED\n";
        return 0;
    }
    std::cout << "SOME TESTS FAILED\n";
    return 1;
}
