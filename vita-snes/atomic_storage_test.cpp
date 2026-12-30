// SPDX-License-Identifier: GPL-2.0-only
#include "atomic_storage.h"
#include <map>
#include <cassert>
#include <string>
#include <cstdio>
struct Fake {
    std::map<std::string,std::string> files; int writes=0,rename_calls=0,fail_rename=0;bool fail_write=false,fail_stat=false;
    bool write(const std::string& p,const void* d,size_t n){++writes;if(fail_write)return false;files[p]=std::string(static_cast<const char*>(d),n);return true;}
    int status(const std::string& p){return fail_stat?-1:files.count(p)?1:0;}
    void remove(const std::string& p){files.erase(p);}
    bool rename(const std::string& a,const std::string& b){if(++rename_calls==fail_rename)return false;auto i=files.find(a);if(i==files.end())return false;files[b]=i->second;files.erase(i);return true;}
};
int main(){
    Fake f;f.files["s"]="old";f.fail_write=true;assert(!eb::atomic_replace("s","new",3,f));assert(f.files["s"]=="old");
    f.fail_write=false;f.fail_stat=true;assert(!eb::atomic_replace("s","new",3,f));assert(f.files["s"]=="old");
    f.fail_stat=false;f.fail_rename=1;assert(!eb::atomic_replace("s","new",3,f));assert(f.files["s"]=="old");
    f.rename_calls=0;f.fail_rename=2;assert(!eb::atomic_replace("s","new",3,f));assert(f.files["s"]=="old");
    f.rename_calls=0;f.fail_rename=0;assert(eb::atomic_replace("s","new",3,f));assert(f.files["s"]=="new"&&f.files["s.bak"]=="old");
    std::puts("atomic storage failure and rollback tests passed");
}
