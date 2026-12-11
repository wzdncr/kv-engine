#pragma once
#include<fstream>
#include<string>
#include<vector>
#include <cstdint>


#include"crc32.h"

struct LogRecord{
    char type;
    std::string key;
    std::string value;
};
class WAL{
    
    
public:
    WAL(std::string path);

    bool AppendPut(const std::string& key,const std::string& value);

    bool AppendDelete(const std::string& key);

    std::vector<LogRecord> Recover();

private:
    std::string path_;
    std::ofstream ofs_;
};