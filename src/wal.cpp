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

    uint32_t crc = 0xFFFFFFFF;

    ofs_.write((const char*)&type,sizeof(type));;
    crc=Crc32Update(crc,(const char*)&type,sizeof(type));    

    ofs_.write((const char*)&lkey,sizeof(lkey));
    crc=Crc32Update(crc,(const char *)&lkey,sizeof(lkey));

    
    ofs_.write(key.data(),key.size());
    crc=Crc32Update(crc,key.data(),key.size());

    ofs_.write((const char*)&lvalue,sizeof(lvalue));
    crc=Crc32Update(crc,(const char*)&lvalue,sizeof(lvalue));

    
    ofs_.write(value.data(),value.size());
    crc=Crc32Update(crc,value.data(),value.size());

    crc^= 0xFFFFFFFF;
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
    uint32_t crc = 0xFFFFFFFF;

    ofs_.write((const char*)&type,sizeof(type));;
    crc=Crc32Update(crc,(const char*)&type,sizeof(type));    

    ofs_.write((const char*)&lkey,sizeof(lkey));
    crc=Crc32Update(crc,(const char *)&lkey,sizeof(lkey));

    
    ofs_.write(key.data(),key.size());
    crc=Crc32Update(crc,key.data(),key.size());

    ofs_.write((const char*)&lvalue,sizeof(lvalue));
    crc=Crc32Update(crc,(const char*)&lvalue,sizeof(lvalue));

    crc^= 0xFFFFFFFF;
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
        uint32_t crc = 0xFFFFFFFF;

        ifs.read((char*)&type,sizeof(type));;
        crc=Crc32Update(crc,(const char*)&type,sizeof(type));    
        
        ifs.read((char*)&lkey,sizeof(lkey));
        if(ifs.gcount()!=sizeof(lkey)){
            break;
        }
        crc=Crc32Update(crc,(const char *)&lkey,sizeof(lkey));

        string key(lkey,'\0');
        ifs.read(key.data(),key.size());
        if(ifs.gcount()!=key.size()){
            break;
        }
        crc=Crc32Update(crc,key.data(),key.size());

        ifs.read((char*)&lvalue,sizeof(lvalue));
        if(ifs.gcount()!=sizeof(lvalue)){
            break;
        }
        crc=Crc32Update(crc,(const char*)&lvalue,sizeof(lvalue));

        string value(lvalue,'\0');
        ifs.read(value.data(),value.size());
        if(ifs.gcount()!=value.size()){
            break;
        }
        crc=Crc32Update(crc,value.data(),value.size());

        crc^= 0xFFFFFFFF;
        
        uint32_t tcrc=0;
        ifs.read((char*)&tcrc,sizeof(tcrc));
        if(ifs.gcount()!=sizeof(tcrc)){
            break;
        }

        if(tcrc!=crc){
            break;
        }
        
        lr.type=type;
        lr.key=key;
        lr.value=value;
        LR.push_back(lr);
        
    }
    return LR;
}