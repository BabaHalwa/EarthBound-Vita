#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
# Exercise the actual AutoWorker class with injected host storage/thread stubs.
from pathlib import Path
import subprocess
root=Path(__file__).resolve().parent.parent
source=(root/'vita-snes/frontend.cpp').read_text()
worker=source[source.index('class AutoWorker {'):source.index('bool environment(',source.index('class AutoWorker {'))]
out=root/'build-earthbound/test-auto';out.mkdir(parents=True,exist_ok=True)
head=r'''
#include <atomic>
#include <array>
#include <string>
#include <vector>
#include <map>
#include <thread>
#include <chrono>
#include <cassert>
#include <cstdio>
#include <mutex>
#include <cstdint>
#include "atomic_storage.h"
#include "state_container.h"
using SceUID=int;
using Thumbnail=std::array<uint16_t,2400>;
static std::atomic<bool> allow{true},block_write{false},writing{false};
static std::map<std::string,std::string> files;static std::mutex mu;static std::thread thread;
static int (*entry)(unsigned,void*)=nullptr;
int sceKernelCreateThread(const char*,int (*fn)(unsigned,void*),int,int,int,int,void*){entry=fn;return 1;}
int sceKernelStartThread(int,unsigned,void* arg){auto p=*static_cast<void**>(arg);thread=std::thread([p](){auto copy=p;entry(sizeof copy,&copy);});return 0;}
int sceKernelDelayThread(unsigned us){std::this_thread::sleep_for(std::chrono::microseconds(us));return 0;}
int sceKernelWaitThreadEnd(int,void*,void*){thread.join();return 0;}
int sceKernelDeleteThread(int){return 0;}
struct VitaStorage {
 bool write(const std::string& p,const void* d,size_t n){writing.store(true);while(block_write.load())std::this_thread::yield();std::lock_guard<std::mutex> l(mu);files[p]=std::string(static_cast<const char*>(d),n);return true;}
 int status(const std::string& p){std::lock_guard<std::mutex> l(mu);return files.count(p)?1:0;}
 void remove(const std::string& p){std::lock_guard<std::mutex> l(mu);files.erase(p);}
 bool rename(const std::string& a,const std::string& b){std::lock_guard<std::mutex> l(mu);auto i=files.find(a);if(i==files.end())return false;files[b]=i->second;files.erase(i);return true;}
};
std::string state_path(unsigned){return "auto";}
bool safe_auto_replace(size_t){return allow.load();}
bool encode_state(std::vector<uint8_t>& v){static unsigned count=0;v.assign(sizeof(eb::StateHeader)+128,uint8_t(++count));return true;}
bool capture_thumbnail(Thumbnail&){return false;}
bool atomic_file(const std::string&,const void*,size_t){return true;}
void store_timestamp(unsigned){}
'''
test=r'''
int wait(AutoWorker& worker){for(int i=0;i<1000;++i){int x=worker.poll();if(x)return x;std::this_thread::sleep_for(std::chrono::milliseconds(1));}return 0;}
int main(){
 AutoWorker w;assert(w.start());w.enable(true);assert(w.submit());assert(wait(w)==1);
 std::string old;{std::lock_guard<std::mutex> l(mu);old=files.at("auto");}
 allow=false;assert(w.submit());assert(wait(w)==-1);{std::lock_guard<std::mutex> l(mu);assert(files.at("auto")==old);}
 allow=true;writing=false;block_write=true;assert(w.submit());while(!writing.load())std::this_thread::yield();w.enable(false);block_write=false;assert(wait(w)==-1);
 {std::lock_guard<std::mutex> l(mu);assert(files.at("auto")==old);assert(!files.count("auto.tmp"));}
 w.enable(true);assert(w.submit());w.close();assert(w.poll()==1);{std::lock_guard<std::mutex> l(mu);assert(files.at("auto")!=old);assert(files.at("auto.bak")==old);}
 std::puts("AutoWorker: queue, incompatible checkpoint, cancellation and clean drain passed");
}
'''
(out/'test.cpp').write_text(head+worker+test)
subprocess.run(['c++','-std=c++17','-O1','-g','-pthread','-I'+str(root/'vita-snes'),str(out/'test.cpp'),'-lz','-o',str(out/'test')],check=True)
subprocess.run([str(out/'test')],check=True)
