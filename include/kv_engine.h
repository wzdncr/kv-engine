#pragma once

#include <mutex>
#include <map>
#include <vector>
#include <string>
#include <optional>

#include "wal.h" 
#include "sstable.h"


class KVEngine {
public:
    static constexpr char ktypevalue='1';
    static constexpr char ktypetomb='2';
    

    KVEngine(const std::string& path,const std::size_t& memtable_limit=4*1024*1024);
    bool Put(const std::string& key,const std::string& value);

    std::optional<std::string> Get(const std::string& key) const;

    bool Delete(const std::string& key);

    size_t Size() const;

    std::string Stempath()const;
private:
    bool flush_failed=false;

    static std::optional<std::string> FindIn(const std::map<std::string,std::string>& table,const std::string& key);

    bool MaybeFlush();

    bool FlushImmutable();

    bool WriteSstfile(std::uint64_t id,const std::map<std::string,std::string>& data);

    void LoadSSTables();

    std::string Sspath(std::uint64_t id)const;

    std::map<std::string,std::string> active_;
    std::map<std::string,std::string> immutable_;

    std::optional<std::string> FindInSSTables(const std::string& key)const;

    WAL wal_;
    SSTable sst;
    std::string path_;
    std::size_t mem_bytes_=0;
    std::size_t memtable_limit_;
    std::uint64_t next_sst_id_=1;

    mutable std::mutex mtx_;
};
