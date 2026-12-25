#include "jarvis_battery.h"
#include <cassert>
#include <iostream>
int main(){
    using jarvis_battery::colour;
    assert(colour(0,100,false,true)==0);
    assert(colour(0,26,false,true)==0);
    assert(colour(0,25,false,true)==1);
    assert(colour(1,27,false,true)==1);
    assert(colour(1,28,false,true)==0);
    assert(colour(1,10,false,true)==2);
    assert(colour(2,12,false,true)==2);
    assert(colour(2,13,false,true)==1);
    assert(colour(2,0,true,false)==0);
    assert(colour(2,100,false,false)==0);
    assert(colour(1,-1,false,true)==1);
    std::cout<<"Battery lens colour and hysteresis tests passed\n";
}
