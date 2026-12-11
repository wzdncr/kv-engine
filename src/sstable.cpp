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

    
    int i=0;
    vector<std::pair<string,uint64_t>> index;
    

    for(auto& it:data){
        uint32_t lkey=it.first.size();
        uint32_t lvalue=it.second.size();

        uint64_t offest=ofs.tellp();
        if(i%16==0)index.push_back({it.first,offest});
        
        uint32_t crc = 0xFFFFFFFF;
        
        ofs.write((const char*)&lkey,sizeof(lkey));
        crc=Crc32Update(crc,(const char *)&lkey,sizeof(lkey));

       
        ofs.write(it.first.data(),it.first.size());
        crc=Crc32Update(crc,it.first.data(),it.first.size());

        ofs.write((const char*)&lvalue,sizeof(lvalue));
        crc=Crc32Update(crc,(const char*)&lvalue,sizeof(lvalue));

        
        ofs.write(it.second.data(),it.second.size());
        crc=Crc32Update(crc,it.second.data(),it.second.size());

        crc^= 0xFFFFFFFF;
        ofs.write((const char*)&crc,sizeof(crc));

        i++;
    }

    ofs.flush();
    if(!ofs){
        return false;
    }
    
    uint64_t offset=ofs.tellp();
   

    for(auto& it:index){
        uint32_t lkey=it.first.size();
        
        ofs.write((const char*)&lkey,sizeof(lkey));
        ofs.write(it.first.data(),it.first.size());
        ofs.write((const char*)&it.second,sizeof(it.second));
    }
    ofs.flush();
    if(!ofs){
        return false;
    }

    ofs.write((const char*)&offset,sizeof(offset));
    uint32_t cnt=index.size();
    ofs.write((const char*)&cnt,sizeof(cnt));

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
    
    uint64_t index_offset=0;
    uint32_t index_count=0;
    if(!ReadFooter(ifs,index_offset,index_count)){
        return {};
    }

    while((uint64_t)ifs.tellg()<index_offset){

        
        uint32_t lkey=0;
        uint32_t lvalue=0;
        uint32_t crc = 0xFFFFFFFF;
        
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

    uint64_t index_offset=0;
    uint32_t index_count=0;
    if(!ReadFooter(ifs,index_offset,index_count)){
        return nullopt;
    }

    ifs.seekg(-12,ios::end);
    std::streampos ed=ifs.tellg();

    vector<pair<string,uint64_t>> index;
    ifs.seekg(index_offset);

    while(ifs.tellg()<ed){
        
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

        uint64_t offset=0;
        ifs.read((char*)&offset,sizeof(offset));
        if(ifs.gcount()!=sizeof(offset)){
            break;
        }


        index.push_back({key,offset});
    }

    if(index.size()!=index_count){
        return nullopt;
    }
    
    
    uint64_t l=0,r=index_count;
    while(l<r){
        uint64_t mid=(l+r)/2;
        if(index[mid].first<=rkey){
            l=mid+1;
        }
        else r=mid;
    }

    uint64_t start=(l==0)?0:index[l-1].second;

    for(auto& [key,offset]:index){
        if(key<=rkey){
            start=offset;
        }
        else break;
    }
    
    ifs.seekg(start);
    while(ifs.tellg()<index_offset){

        uint32_t lkey=0;
        uint32_t lvalue=0;
        uint32_t crc = 0xFFFFFFFF;
        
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
            return nullopt;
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

bool SSTable::ReadFooter(std::ifstream& ifs,uint64_t& index_offset,uint32_t& index_count)const{
    
    ifs.seekg(0,ios::end);
    std::streampos size=ifs.tellg();
    if(size<12){
        return false;
    }

    ifs.seekg(-12,ios::end);
    ifs.read((char*)&index_offset,sizeof(index_offset));
    if(ifs.gcount()!=sizeof(index_offset)){
        return false;
    }

    ifs.read((char*)&index_count,sizeof(index_count));
    if(ifs.gcount()!=sizeof(index_count)){
        return false;
    }

    ifs.seekg(0);

    return true;
}