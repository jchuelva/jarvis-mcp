#include "jarvis_idle.h"
#include <cassert>
#include <iostream>
int main(){
    using namespace jarvis_idle;
    Gate g;
    assert(!g.tick(1000,true,false,0));
    assert(!g.tick(8999,true,false,0));
    assert(g.tick(9000,true,false,0));
    assert(!g.tick(10000,false,false,0));
    assert(!g.tick(11000,true,false,0));
    assert(!g.tick(12000,true,true,12000));
    assert(!g.tick(15000,true,false,15000));
    assert(!g.tick(36999,true,false,15000));
    assert(g.tick(37000,true,false,15000));
    assert(!g.tick(40000,false,false,15000));
    assert(!g.tick(41000,true,false,15000));
    assert(!g.tick(48000,false,false,15000));
    assert(!g.tick(50000,true,false,15000));
    assert(!g.tick(57999,true,false,15000));
    assert(g.tick(58000,true,false,15000));
    // monotonic uint32 wrap
    Gate h; assert(!h.tick(0xfffff000,true,false,0));
    assert(h.tick(0xfffff000u+8000u,true,false,0));
    std::cout<<"Idle tests passed\n";
}
