#include<sstable.h>
#include<fstream>
using std::string;
using std::nullopt;
using std::map;
using std::vector;
using std::pair;
using std::optional;
using std::ios;
using std::ofstream;
using std::ifstream;

bool SSTable::Write(const string& path,const map<string,string>& data){

    std::ofstream ofs;
    ofs.open(path,ios::binary|ios::trunc);

    if(!ofs){
        return false;
    }

    for(auto& it:data){
        uint32_t lkey=it.first.size();
        uint32_t lvalue=it.second.size();

        ofs.write((const char*)&lkey,sizeof(lkey));
        ofs.write(it.first.data(),it.first.size());
        ofs.write((const char*)&lvalue,sizeof(lvalue));
        ofs.write(it.second.data(),it.second.size());

    }

    ofs.flush();
    if(!ofs){
        return false;
    }
    
    return true;
}

vector<pair<string,string>> SSTable::ReadAll(const string& path) const{
    ifstream ifs;
    ifs.open(path,ios::binary|ios::in);

    if(!ifs){
        return {};
    }

    vector<pair<string,string>> sstable;
    
    while(1){
        uint32_t lkey=0;
        ifs.read((char*)&lkey,sizeof(lkey));
        if(ifs.gcount()!=sizeof(lkey)){
            break;
        }

        string key(lkey,'\0');
        ifs.read(key.data(),key.size());
        if(ifs.gcount()!=key.size()){
            break;
        }

        uint32_t lvalue=0;
        ifs.read((char*)&lvalue,sizeof(lvalue));
        if(ifs.gcount()!=sizeof(lvalue)){
            break;
        }

        string value(lvalue,'\0');
        ifs.read(value.data(),value.size());
        if(ifs.gcount()!=value.size()){
            break;
        }

        sstable.push_back({key,value});
    }

    return sstable;
}

    

optional<string> SSTable::Find(const string& path,const string& rkey) const{

    ifstream ifs;
    ifs.open(path,ios::binary|ios::in);

    if(!ifs){
        return nullopt;
    }

    while(1){
        uint32_t lkey=0;
        ifs.read((char*)&lkey,sizeof(lkey));
        if(ifs.gcount()!=sizeof(lkey)){
            break;
        }

        string key(lkey,'\0');
        ifs.read(key.data(),key.size());
        if(ifs.gcount()!=key.size()){
            break;
        }

        uint32_t lvalue=0;
        ifs.read((char*)&lvalue,sizeof(lvalue));
        if(ifs.gcount()!=sizeof(lvalue)){
            break;
        }

        string value(lvalue,'\0');
        ifs.read(value.data(),value.size());
        if(ifs.gcount()!=value.size()){
            break;
        }

        if(rkey==key){
            return value;
        }
        else if(rkey>key){
            continue;
        }
        else {
            return nullopt;
        }
    }
    return nullopt;
}
