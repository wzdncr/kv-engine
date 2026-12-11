#pragma once
#include<fstream>
#include<string>
#include<vector>
#include <cstdint>

struct LogRecord{
    char type;
    std::string key;
    std::string value;
};
class WAL{
    std::string path_;
    
    
public:
    WAL(std::string path);

    bool AppendPut(const std::string& key,const std::string& value);

    bool AppendDelete(const std::string& key);

    std::vector<LogRecord> Recover();


};