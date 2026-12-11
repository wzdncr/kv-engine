


#include "kv_engine.h"

using std::ios;
using std::string;
using std::vector;
using std::map;
using std::optional;
using std::nullopt;
KVEngine::KVEngine(const string& path,const size_t& memtable_limit):wal_(path),path_(path),memtable_limit_(memtable_limit){

    std::ifstream ifs;
    ifs.open(Stempath()+".sstid",ios::binary|ios::in);
    
    uint64_t id;
    ifs.read((char*)&id,sizeof(id));
    if(ifs.gcount()==sizeof(id)&&id>=1&&id<10000){
        next_sst_id_=id;
    }

    LoadSSTables();

    vector<LogRecord> LR=wal_.Recover();
    for(auto& [type,key,value]:LR){
        if(type=='1'){
            active_[key]=string(1,ktypevalue)+value;
            
        }
        else if(type=='2'){
            active_[key]=string(1,ktypetomb)+value;
            
        }
    }

    
}

bool KVEngine::Put(const string& key,const string& value){

    std::lock_guard<std::mutex> lk(mtx_);

    if(flush_failed)return false;
    if(!wal_.AppendPut(key,value)){
        return false;
    }
    active_[key]=string(1,ktypevalue)+value;
    mem_bytes_+=key.size()+value.size()+8;
    if(!MaybeFlush()){
        flush_failed=true;
    }
    return true;
}

optional<string> KVEngine::Get(const string& key) const{

    std::lock_guard<std::mutex> lk(mtx_);

    optional<string> v=FindIn(active_,key);

    if(!v)v=FindIn(immutable_,key);
    if(!v)v=FindInSSTables(key);
    if(v){
        if((*v)=="")return nullopt;
        if((*v)[0]==ktypetomb)return nullopt;
        else return v->substr(1);
    }
    
    return nullopt;
    
}

bool KVEngine::Delete(const string& key){

    std::lock_guard<std::mutex> lk(mtx_);

    if(flush_failed)return false;
    if(!wal_.AppendDelete(key)){
        return false;
    }
    active_[key]=string(1,ktypetomb);
    mem_bytes_ += key.size() + 9;
    if(!MaybeFlush()){
        flush_failed=true;
    }
    return true;
}

size_t KVEngine::Size() const{

    std::lock_guard<std::mutex> lk(mtx_);

    size_t cnt=0;
    for(auto& [u,v]:active_){
        if(v=="")continue;
        if(v[0]=='1')cnt++;
    }
    return cnt;
}

optional<string> KVEngine::FindIn(const map<string,string>& mp,const string& key){
    auto it=mp.find(key);
    if(it!=mp.end()){
        return it->second;
    }
    return nullopt;
}

bool KVEngine::MaybeFlush(){
    if(!immutable_.empty()){
        if(!FlushImmutable())return false;
    }

    if(mem_bytes_<memtable_limit_){
        return true;
    }
    
    immutable_=std::move(active_);
    active_.clear();
    mem_bytes_=0;
    return FlushImmutable();
}

bool KVEngine::WriteSstfile(uint64_t id,const map<string,string>& data){

    string sst_final=Sspath(id);//文件名
    string sst_tmp=sst_final+".tmp";

    {
        string id_final=Stempath()+".sstid";
        string id_tmp=id_final+".tmp";

        uint64_t next_id=id+1;

        std::ofstream ofs;
        ofs.open(id_tmp,ios::binary|ios::trunc);
        if(!ofs){
            return false;
        }

        ofs.write((const char *)&next_id,sizeof(next_id));
        ofs.flush();
        if(!ofs){
            ofs.close();
            std::remove(id_tmp.c_str());
            return false;
        }
        ofs.close();

        std::remove(id_final.c_str());
        if(std::rename(id_tmp.c_str(),id_final.c_str())!=0){
            std::remove(id_tmp.c_str());
            return false;
        }
    }

    if(!sst.Write(sst_tmp,data)){
        std::remove(sst_tmp.c_str());
        return false;
    }

    if(std::rename(sst_tmp.c_str(),sst_final.c_str())!=0){
        std::remove(sst_tmp.c_str());
        return false;
    }

    return true;
}

bool KVEngine::FlushImmutable(){
    if(immutable_.empty())return true;

    uint64_t id=next_sst_id_;
    next_sst_id_=id+1;

    if(!WriteSstfile(id,immutable_))return false;

    immutable_.clear();
    return true;
}

void KVEngine::LoadSSTables(){
    for(size_t i=1;i<next_sst_id_;i++){
        
        auto v=sst.ReadAll(Sspath(i));
        for(auto& [key,value]:v){
            active_[key]=value;
            
        }
    }
}

string KVEngine::Sspath(uint64_t id) const{
    
    string temp=std::to_string(id);
    while(temp.size()<4){
        temp="0"+temp;
    }
    return Stempath()+"_sst_"+temp+".dat";
}

optional<string> KVEngine::FindInSSTables(const string& key)const{
    for(size_t i=next_sst_id_;i>1;i--){
        auto v=sst.Find(Sspath(i-1),key);
        if(v){
            return v;
        }
    }
    return nullopt;
}

string KVEngine::Stempath()const{
    size_t len=path_.size();
    size_t ep=len;
    for(size_t i=len;i>0;i--){
        if(path_[i-1]=='.'){
            ep=i-1;
            break;
        }
    }
    return path_.substr(0,ep);
}