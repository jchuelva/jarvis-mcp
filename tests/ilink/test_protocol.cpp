#include "../../firmware/jarvis_ilink_protocol.h"
#include <cassert>
#include <string>
#include <cstdio>
using namespace jarvis::ilink;
std::string hex(Packet p){std::string r;char a[3];for(size_t i=0;i<p.len;i++){snprintf(a,3,"%02X",p.bytes[i]);r+=a;}return r;}
template<class T> void fails(T f){bool failed=false;try{f();}catch(const std::runtime_error&){failed=true;}assert(failed);}
int main(){
    assert(hex(frame(choose("estado","")))=="55AA01081506DC");
    assert(hex(frame(choose("encender","confirmo")))=="55AA01080501F1");
    assert(hex(frame(choose("apagar","confirmo")))=="55AA01080500F2");
    assert(hex(frame(choose("brillo","confirmo:50")))=="55AA0108018076");
    assert(hex(frame(choose("color","confirmo:azul")))=="55AA0308020000FFF4");
    assert(hex(frame(choose("brillo","confirmo:1")))=="55AA01080103F3");
    fails([]{choose("encender","");});fails([]{choose("brillo","confirmo:0");});
    fails([]{choose("brillo","confirmo:101");});fails([]{choose("brillo","confirmo:-1");});
    fails([]{choose("color","confirmo:random");});fails([]{choose("otro","confirmo:1");});
    // Synthetic response, based on the verified 15-byte frame format, no private data.
    uint8_t sample[]={0x55,0xaa,9,0x88,0x15,0,0,0xff,0,0xff,128,1,5,0xed,0};
    unsigned sum=0;for(int i=0;i<14;i++)sum+=sample[i];sample[14]=uint8_t(255-sum);
    Status s;assert(parse(sample,15,s));assert(s.on&&s.level==128&&s.b==255);
    assert(matches(choose("brillo","confirmo:50"),s));assert(matches(choose("color","confirmo:azul"),s));assert(!matches(choose("apagar","confirmo"),s));assert(!matches(choose("color","confirmo:rojo"),s));
    assert(!parse(sample,14,s));sample[14]^=1;assert(!parse(sample,15,s));
    assert(!matches(choose("color","confirmo:azul"),Status{false,0,0,255,128}));
    puts("iLink protocol fixtures: OK");
}
