#pragma once

#include <cstdint>     
#include <cstddef>     
#include <string>


#include <array>

inline const std::array<uint32_t,256>& CrcTable(){
    static const std::array<uint32_t,256> t = []{
        std::array<uint32_t,256> a{};
        for(uint32_t i=0;i<256;++i){
            uint32_t c=i;
            for(int j=0;j<8;++j) c=(c&1)?((c>>1)^0xEDB88320):(c>>1);
            a[i]=c;
        }
        return a;
    }();
    return t;
}

inline uint32_t Crc32Update(uint32_t crc,const char* data,size_t len){
    const auto& t=CrcTable();
    for(size_t i=0;i<len;++i)
        crc=(crc>>8)^t[(crc^(uint8_t)data[i])&0xFF];
    return crc;
}



inline uint32_t Crc32(const char* data, size_t len) {
    return Crc32Update(0xFFFFFFFF, data, len) ^ 0xFFFFFFFF;
}



inline uint32_t Crc32(const std::string& s) {
    return Crc32(s.data(), s.size());
}
