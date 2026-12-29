#pragma once
#include <array>
#include <cstdint>
#include <cstddef>
#include <string>
#include <stdexcept>
namespace jarvis::ilink {
enum class Op { Status, On, Off, Brightness, Color };
struct Request { Op op=Op::Status; uint8_t level=0,r=0,g=0,b=0; };
struct Packet { std::array<uint8_t,10> bytes{}; size_t len=0; };
inline Packet frame(Request req) {
    Packet p; auto& a=p.bytes;
    a[0]=0x55;a[1]=0xaa;a[2]=1;a[3]=8;p.len=7;
    switch(req.op) {
        case Op::Status:a[4]=0x15;a[5]=6;break;
        case Op::On:case Op::Off:a[4]=5;a[5]=req.op==Op::On;break;
        case Op::Brightness:if(!req.level)throw std::runtime_error("Brillo inválido");a[4]=1;a[5]=req.level;break;
        case Op::Color:a[2]=3;a[4]=2;a[5]=req.r;a[6]=req.g;a[7]=req.b;p.len=9;break;
    }
    unsigned sum=0;for(size_t i=0;i+1<p.len;++i)sum+=a[i];
    a[p.len-1]=uint8_t(0xff-sum);return p;
}
struct Status {bool on=false; uint8_t r=0,g=0,b=0,level=0;};
inline bool parse(const uint8_t* d,size_t n,Status& out) {
    if(n!=15||d[0]!=0x55||d[1]!=0xaa||d[2]!=9||d[3]!=0x88||d[4]!=0x15||d[11]>1)return false;
    unsigned sum=0;for(size_t i=0;i<n;++i)sum+=d[i];
    if((sum&255)!=255)return false;
    out={d[11]==1,d[5],d[6],d[7],d[10]};return true;
}
inline bool matches(Request q,Status s) {
    switch(q.op) {
        case Op::Status:return true;
        case Op::On:return s.on;
        case Op::Off:return !s.on;
        case Op::Brightness:return s.on&&int(s.level)-int(q.level)<=2&&int(q.level)-int(s.level)<=2;
        case Op::Color:return s.on&&s.r==q.r&&s.g==q.g&&s.b==q.b;
    }
    return false;
}
inline Request choose(const std::string& action,const std::string& value) {
    Request q;
    if(action=="estado")return q;
    if(action=="encender"||action=="apagar"){
        if(value!="confirmo")throw std::runtime_error("Pide confirmación al usuario.");
        q.op=action=="encender"?Op::On:Op::Off;return q;
    }
    if(value.rfind("confirmo:",0)!=0)throw std::runtime_error("Pide confirmación al usuario.");
    auto v=value.substr(9);
    if(action=="brillo"){
        if(v.empty()||v.size()>3)throw std::runtime_error("Brillo de 1 a 100.");
        unsigned pct=0;for(char c:v){if(c<'0'||c>'9')throw std::runtime_error("Brillo de 1 a 100.");pct=pct*10+(c-'0');}
        if(pct<1||pct>100)throw std::runtime_error("Brillo de 1 a 100.");
        q.op=Op::Brightness;q.level=(pct*255+50)/100;return q;
    }
    if(action=="color"){
        q.op=Op::Color;
        if(v=="rojo"){q.r=255;}
        else if(v=="verde"){q.g=255;}
        else if(v=="azul"){q.b=255;}
        else if(v=="amarillo"){q.r=q.g=255;}
        else if(v=="cian"){q.g=q.b=255;}
        else if(v=="magenta"){q.r=q.b=255;}
        else if(v=="blanco"){q.r=q.g=q.b=255;}
        else throw std::runtime_error("Color RGB no admitido.");
        return q;
    }
    throw std::runtime_error("Orden iLink no admitida.");
}
}
