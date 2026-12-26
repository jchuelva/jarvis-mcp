#include "jarvis_voice.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>
std::vector<int16_t> tone(int hz){std::vector<int16_t> p(24000);for(int i=0;i<24000;i++)p[i]=static_cast<int16_t>(12000*std::sin(2*3.141592653589793*hz*i/24000));return p;}
double e(const std::vector<int16_t>& p){double v=0;for(size_t i=1000;i<p.size();i++)v+=double(p[i])*p[i];return v;}
int main(){jarvis_voice::Filter f;auto a=tone(160),b=tone(4000),nat=b;f.process(nat,24000,0);assert(nat==b);auto a0=e(a),b0=e(b);f.process(a,24000,1);f.reset();f.process(b,24000,1);assert(a.size()==24000&&b.size()==24000);assert(e(a)/a0>.85&&e(b)/b0<.8);std::cout<<"Low frequency energy "<<e(a)/a0<<"; High frequency energy "<<e(b)/b0<<"; preserves length and natural mode\n";}
