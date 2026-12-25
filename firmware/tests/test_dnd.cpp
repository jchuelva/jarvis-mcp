#include "jarvis_tools.h"
#include <cassert>
#include <iostream>
int main(){
    using namespace jarvis_dnd;
    using jarvis::football_detail::timestamp;
    auto s=current();
    assert(s.enabled&&s.start==23*60&&s.end==8*60);
    assert(!contains(s,22*60+59));assert(contains(s,23*60));assert(contains(s,0));
    assert(contains(s,7*60+59));assert(!contains(s,8*60));
    assert(contains(s,-1)); // fail quiet if not synchronized
    assert(!contains(Schedule{1380,480,false},-1));
    assert(contains(Schedule{8*60,9*60,true},8*60));assert(!contains(Schedule{8*60,9*60,true},9*60));
    assert(jarvis_clock::madrid_minute(timestamp("2026-12-25T22:00Z"))==23*60);
    assert(jarvis_clock::madrid_minute(timestamp("2026-12-26T07:00Z"))==8*60);
    assert(jarvis_clock::madrid_minute(timestamp("2027-07-04T21:00Z"))==23*60);
    assert(jarvis_clock::madrid_minute(timestamp("2027-07-05T06:00Z"))==8*60);
    assert(jarvis_clock::madrid_minute(timestamp("2027-03-28T00:59Z"))==119);
    assert(jarvis_clock::madrid_minute(timestamp("2027-03-28T01:00Z"))==180);
    assert(jarvis_clock::madrid_minute(timestamp("2027-10-31T00:59Z"))==179);
    assert(jarvis_clock::madrid_minute(timestamp("2027-10-31T01:00Z"))==120);
    assert(active()); // no time until OTA synchronization
    auto result=configure("22:00","mantener");
    assert(result.find("22:00")!=std::string::npos);
    s=current();assert(s.start==22*60&&s.end==8*60&&s.enabled);
    assert(decode(load()).start==22*60);
    bool reject=false;try{configure("22:00","22:00");}catch(...){reject=true;}assert(reject);
    reject=false;try{configure("24:00","08:00");}catch(...){reject=true;}assert(reject);
    assert(current().start==22*60);
    enable(false);assert(!active());assert(!decode(load()).enabled);
    enable(true);assert(active());assert(decode(load()).enabled);
    write_failed=true;reject=false;try{configure("21:30","08:00");}catch(...){reject=true;}assert(reject);
    assert(current().start==22*60);write_failed=false;
    assert(!jarvis_clock::synced.load());
    jarvis_clock::finish_sync(60);
    if(std::time(nullptr)>=1735689600LL)assert(jarvis_clock::utc_now()<=std::time(nullptr)-3599);
    jarvis::RegisterTools();
    std::cout<<"DND tests passed: default, midnight, exact boundaries, DST, persistence, manual setting, invalid clock and NVS failure\n";
}
