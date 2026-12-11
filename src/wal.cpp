#include<wal.h>
using std::vector;
using std::string;
using std::ios;

WAL::WAL(string path){
    path_=path;
}

bool WAL::AppendPut(const string& key,const string& value){
    if(!ofs_.is_open()){
        ofs_.open(path_,ios::binary|ios::app);
    }

    char type='1';
    uint32_t lkey=key.size();
    uint32_t lvalue=value.size();

    string buf;
    buf.push_back(type);
    buf.append((const char*)&lkey,sizeof(lkey));
    buf+=key;
    buf.append((const char*)&lvalue,sizeof(lvalue));
    buf+=value;

    uint32_t crc=Crc32(buf.data(),buf.size());

    ofs_.write(buf.data(),buf.size());
    ofs_.write((const char*)&crc,sizeof(crc));
    
    
    if(!ofs_){
        return false;
    }
    return true;
}

bool WAL::AppendDelete(const string& key){
    if(!ofs_.is_open()){
        ofs_.open(path_,ios::binary|ios::app);
    }

    char type='2';

    uint32_t lkey=key.size();
    uint32_t lvalue=0;
    string buf;
    buf.push_back(type);
    buf.append((const char*)&lkey,sizeof(lkey));
    buf+=key;
    buf.append((const char*)&lvalue,sizeof(lvalue));

    uint32_t crc=Crc32(buf.data(),buf.size());

    ofs_.write(buf.data(),buf.size());
    ofs_.write((const char*)&crc,sizeof(crc));
    
    
    
    
    if(!ofs_){
        return false;
    }
    return true;
}

vector<LogRecord> WAL::Recover(){

    vector<LogRecord> LR;
    std::ifstream ifs;
    ifs.open(path_,ios::binary|ios::in);
    if(!ifs){
        return LR;
    }
    while(true){
        
        
        LogRecord lr;
        char type;
        uint32_t lkey=0;
        uint32_t lvalue=0;
        
        

        ifs.read(&type,sizeof(type));
        if(ifs.gcount()!=1)break;
        if(type!='1'&&type!='2')break;

        ifs.read((char*)&lkey,sizeof(lkey));
        if(ifs.gcount()!=4)break;

        string key(lkey,'\0');

        ifs.read(key.data(),key.size());
        if(ifs.gcount()!=lkey)break;
        
        
        ifs.read((char*)&lvalue,sizeof(lvalue));
        if(ifs.gcount()!=4)break;

        string value(lvalue,'\0');

        ifs.read(value.data(),value.size());
        if(ifs.gcount()!=lvalue)break;

        uint32_t crc_read = 0;
        ifs.read((char*)&crc_read, 4);
        if (ifs.gcount() != 4) break;

        string buf;
        buf.push_back(type);
        buf.append((const char*)&lkey,sizeof(lkey));
        buf.append(key);
        buf.append((const char*)&lvalue,sizeof(lvalue));
        buf.append(value);

        if (Crc32(buf.data(), buf.size()) != crc_read) break;
        
        lr.type=type;
        lr.key=key;
        lr.value=value;
        LR.push_back(lr);
        
    }
    return LR;
}