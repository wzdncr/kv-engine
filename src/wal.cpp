#include<wal.h>
using std::vector;
using std::string;
using std::ios;

WAL::WAL(string path){
    path_=path;
}

bool WAL::AppendPut(const string& key,const string& value){
    std::ofstream ofs;
    ofs.open(path_,ios::binary | ios::app); 

    if(!ofs){
        return false;
    }

    char type='1';
    uint32_t lkey=key.size();
    uint32_t lvalue=value.size();

    ofs.write(&type,sizeof(type));
    ofs.write((const char*)&lkey,sizeof(lkey));
    ofs.write(key.data(),key.size());
    ofs.write((const char*)&lvalue,sizeof(lvalue));
    ofs.write(value.data(),value.size());

    ofs.flush();
    if(!ofs){
        return false;
    }
    return true;
}

bool WAL::AppendDelete(const string& key){
    std::ofstream ofs;
    ofs.open(path_,ios::binary|ios::app);

    if(!ofs){
        return false;
    }

    char type='2';
    uint32_t lkey=key.size();
    
    uint32_t lvalue=0;

    ofs.write(&type,sizeof(type));
    ofs.write((const char*)&lkey,sizeof(lkey));
    ofs.write(key.data(),key.size());
    ofs.write((const char*)&lvalue,sizeof(lvalue));
    
    ofs.flush();
    if(!ofs){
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

        
        
        lr.type=type;
        lr.key=key;
        lr.value=value;
        LR.push_back(lr);
        
    }
    return LR;
}