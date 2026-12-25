#pragma once
#include "jarvis_clock.h"
#include <nvs.h>
#include <esp_log.h>
#include <atomic>
#include <cctype>
#include <cstdio>
#include <mutex>
#include <stdexcept>
#include <string>

namespace jarvis_dnd {
struct Schedule { int start=23*60; int end=8*60; bool enabled=true; };
constexpr uint32_t encode(Schedule s){
    return static_cast<uint32_t>(s.start)|(static_cast<uint32_t>(s.end)<<11)|(static_cast<uint32_t>(s.enabled)<<22);
}
inline Schedule decode(uint32_t raw){
    Schedule s{static_cast<int>(raw&2047u),static_cast<int>((raw>>11)&2047u),bool((raw>>22)&1u)};
    if(raw>>23||s.start>=1440||s.end>=1440||s.start==s.end)return {};
    return s;
}
inline uint32_t load(){
    nvs_handle_t h;
    int32_t raw=static_cast<int32_t>(encode({}));
    if(nvs_open("jarvis_dnd",NVS_READONLY,&h)==ESP_OK){
        int32_t stored;
        if(nvs_get_i32(h,"schedule",&stored)==ESP_OK)raw=stored;
        nvs_close(h);
    }
    return encode(decode(static_cast<uint32_t>(raw)));
}
inline std::atomic<uint32_t>& cache(){static std::atomic<uint32_t> c{load()};return c;}
inline std::mutex& write_lock(){static std::mutex m;return m;}
inline Schedule current(){return decode(cache().load(std::memory_order_acquire));}
inline bool contains(Schedule s,int minute){
    if(!s.enabled)return false;
    // If the clock isn't synchronized, err on the quiet side. Touch works.
    if(minute<0||minute>=1440)return true;
    if(s.start<s.end)return minute>=s.start&&minute<s.end;
    return minute>=s.start||minute<s.end;
}
inline bool active(){return contains(current(),jarvis_clock::madrid_minute(jarvis_clock::utc_now()));}
inline void persist(Schedule s){
    if(s.start<0||s.start>=1440||s.end<0||s.end>=1440||s.start==s.end)
        throw std::runtime_error("El comienzo y el final deben ser horas distintas entre 00:00 y 23:59.");
    const uint32_t raw=encode(s);
    if(raw==cache().load(std::memory_order_acquire))return;
    nvs_handle_t h;
    if(nvs_open("jarvis_dnd",NVS_READWRITE,&h)!=ESP_OK)
        throw std::runtime_error("No se pudo guardar el modo No molestar.");
    auto status=nvs_set_i32(h,"schedule",static_cast<int32_t>(raw));
    if(status==ESP_OK)status=nvs_commit(h);
    nvs_close(h);
    if(status!=ESP_OK)throw std::runtime_error("No se pudo guardar el modo No molestar; horario anterior conservado.");
    cache().store(raw,std::memory_order_release);
    ESP_LOGI("JARVIS_DND","Schedule saved: enabled=%d start=%d end=%d",s.enabled,s.start,s.end);
}
inline int parse_time(const std::string& t){
    if(t.size()!=5||t[2]!=':'||!std::isdigit(static_cast<unsigned char>(t[0]))||
       !std::isdigit(static_cast<unsigned char>(t[1]))||!std::isdigit(static_cast<unsigned char>(t[3]))||
       !std::isdigit(static_cast<unsigned char>(t[4])))
        throw std::runtime_error("Usa horas en formato HH:MM, por ejemplo 22:00.");
    const int h=(t[0]-'0')*10+t[1]-'0',m=(t[3]-'0')*10+t[4]-'0';
    if(h>23||m>59)throw std::runtime_error("Hora no válida.");
    return h*60+m;
}
inline std::string format(int minute){
    char b[24];std::snprintf(b,sizeof(b),"%02d:%02d",minute/60,minute%60);return b;
}
inline std::string describe(){
    const auto s=current();int minute=jarvis_clock::madrid_minute(jarvis_clock::utc_now());
    std::string out="Modo No molestar "+std::string(s.enabled?"habilitado":"deshabilitado")+
        ". Horario diario "+format(s.start)+" a "+format(s.end)+", hora peninsular española. ";
    if(minute<0)out+="Hora sin sincronizar. ";
    else out+="Hora actual "+format(minute)+". ";
    if(contains(s,minute))out+="Ahora solo se activa tocando la pantalla.";
    else out+="Ahora permite la activación diciendo YARVIS.";
    return out;
}
inline std::string configure(const std::string& start,const std::string& end){
    std::lock_guard<std::mutex> lock(write_lock());
    auto s=current();
    if(start!="mantener")s.start=parse_time(start);
    if(end!="mantener")s.end=parse_time(end);
    s.enabled=true;
    persist(s);return describe();
}
inline std::string enable(bool enabled){
    std::lock_guard<std::mutex> lock(write_lock());
    auto s=current();s.enabled=enabled;
    persist(s);return describe();
}
} // namespace jarvis_dnd
