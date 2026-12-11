#pragma once

#include<vector>
#include<optional>
#include<map>
#include<string>

#include"crc32.h"


class SSTable{

public:
    bool Write(const std::string& path,const std::map<std::string ,std::string>& data);

    std::vector<std::pair<std::string,std::string>> ReadAll(const std::string& path) const;

    std::optional<std::string> Find(const std::string& path,const std::string& rkey) const;

private:
    bool ReadFooter(std::ifstream& ifs,std::uint64_t& index_offest,std::uint32_t& index_count)const;
};