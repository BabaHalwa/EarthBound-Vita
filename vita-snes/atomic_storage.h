// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <string>
namespace eb {
// Operations must synchronously write/flush/close the temporary file.
// status returns 1 for present, 0 for absent, -1 for unknown/error.
template<class Ops> bool atomic_replace(const std::string& path,const void* data,size_t size,Ops& ops) {
    const auto tmp=path+".tmp", bak=path+".bak";
    if(!ops.write(tmp,data,size)){ops.remove(tmp);return false;}
    const int exists=ops.status(path);
    if(exists<0){ops.remove(tmp);return false;}
    if(exists){
        ops.remove(bak);
        if(!ops.rename(path,bak)){ops.remove(tmp);return false;}
    }
    if(!ops.rename(tmp,path)){if(exists)ops.rename(bak,path);return false;}
    return true;
}
}
