#pragma once
#include "jarvis_clock.h"
#include "jarvis_dnd.h"
#include <algorithm>
#include <array>
#include <mutex>
#include <string>
#include <esp_timer.h>
#include <nvs.h>
namespace jarvis_alarms {
inline int64_t next_minute(int64_t now,int minute){
    if(now<0)throw std::runtime_error("Hora sin sincronizar. Conecta JARVIS a Internet.");
    for(int64_t t=(now/60+1)*60;t<=now+27*3600;t+=60)
        if(jarvis_clock::madrid_minute(t)==minute)return t/60;
    // DST jump: nonexistent local time, choose first valid minute after the jump.
    for(int64_t t=(now/60+1)*60;t<=now+27*3600;t+=60){
        int x=jarvis_clock::madrid_minute(t-60),y=jarvis_clock::madrid_minute(t);
        if(y>x+1&&minute>x&&minute<y)return t/60;
    }
    throw std::runtime_error("No se pudo calcular la alarma.");
}
inline int32_t load(){nvs_handle_t h;int32_t v=0;if(nvs_open("jarvis_alarm",NVS_READONLY,&h)==ESP_OK){nvs_get_i32(h,"due",&v);nvs_close(h);}return v>0?v:0;}
inline void save(int32_t v){
    nvs_handle_t h;if(nvs_open("jarvis_alarm",NVS_READWRITE,&h)!=ESP_OK)throw std::runtime_error("No se pudo guardar la alarma.");
    auto s=nvs_set_i32(h,"due",v);if(s==ESP_OK)s=nvs_commit(h);nvs_close(h);
    if(s!=ESP_OK)throw std::runtime_error("No se pudo guardar la alarma.");
}
struct State {
    std::mutex lock;
    struct Timer {int64_t deadline=0; std::string name;};
    std::array<Timer,4> timers;
    int32_t alarm=load();
    int rings=0;int64_t next_ring=0;
};
inline State& state(){static State s;return s;}
inline std::string timer(int seconds,const std::string& name){
    if(seconds<1||seconds>86400||name.size()>80)throw std::runtime_error("Duración: entre 1 segundo y 24 horas; etiqueta hasta 80 bytes.");
    auto& s=state();std::lock_guard<std::mutex> g(s.lock);
    for(unsigned i=0;i<s.timers.size();i++)if(!s.timers[i].deadline){
        s.timers[i]={esp_timer_get_time()+static_cast<int64_t>(seconds)*1000000,name};
        return "Temporizador "+std::to_string(i+1)+" programado durante "+std::to_string(seconds)+" segundos. Sonará un aviso local.";
    }
    throw std::runtime_error("Hay cuatro temporizadores activos. Cancela uno primero.");
}
inline std::string alarm(const std::string& hhmm,int daily){
    auto minute=jarvis_dnd::parse_time(hhmm);auto due=next_minute(jarvis_clock::utc_now(),minute);
    auto& s=state();std::lock_guard<std::mutex> g(s.lock);
    int32_t v=static_cast<int32_t>(2*due+(daily?1:0));save(v);s.alarm=v;s.rings=0;
    return "Alarma "+hhmm+" "+(daily?"diaria":"para la próxima vez")+" (hora peninsular española), guardada. Sonará aunque esté activo No molestar. Sustituye la alarma anterior.";
}
inline std::string describe(){
    auto& s=state();std::lock_guard<std::mutex> g(s.lock);
    std::string r="Temporizadores activos:\n";int n=0;
    for(unsigned i=0;i<s.timers.size();i++)if(s.timers[i].deadline){
        auto remaining=std::max<int64_t>(0,(s.timers[i].deadline-esp_timer_get_time()+999999)/1000000);
        r+=std::to_string(i+1)+": "+s.timers[i].name+" - "+std::to_string(remaining)+" segundos\n";++n;
    }
    if(!n)r+="Ninguno.\n";
    if(s.alarm){int t=jarvis_clock::madrid_minute(static_cast<int64_t>(s.alarm/2)*60);r+="Alarma "+jarvis_dnd::format(t)+(s.alarm%2?" diaria.":" próxima vez.");}
    else r+="Sin alarma.";
    return r;
}
inline std::string cancel(int id){
    auto& s=state();std::lock_guard<std::mutex> g(s.lock);
    if(id==0){save(0);s.alarm=0;s.rings=0;return "Alarma cancelada.";}
    if(id>=1&&id<=4){s.timers[id-1]={};return "Temporizador "+std::to_string(id)+" cancelado.";}
    if(id==5){s.rings=0;return "Aviso silenciado.";}
    throw std::runtime_error("Número de temporizador 1-4; alarma 0; silenciar aviso 5.");
}
// Tick on existing main loop. Explicit alarms/timers ring independently of wake word.
inline bool tick(){
    auto& s=state();std::lock_guard<std::mutex> g(s.lock);
    const auto mono=esp_timer_get_time();bool due=false;
    for(auto& t:s.timers)if(t.deadline&&mono>=t.deadline){t={};due=true;}
    auto utc=jarvis_clock::utc_now();
    if(s.alarm&&utc>=0&&utc/60>=s.alarm/2){
        int32_t old=s.alarm;int32_t next=0;bool recent=utc/60-old/2<=5;
        if(old%2){
            int minute=jarvis_clock::madrid_minute(static_cast<int64_t>(old/2)*60);
            // After a DST fall-back avoid ringing a daily alarm twice on the same local date.
            int64_t base=utc;
            if(recent)base=static_cast<int64_t>(old/2)*60+2*3600;
            try {next=static_cast<int32_t>(2*next_minute(base,minute)+1);}catch(...){}
        }
        // Avoid replaying an alarm in RAM if a write fails; log the persistence error.
        s.alarm=next;try{save(next);}catch(...){ESP_LOGE("JARVIS_ALARM","Could not persist next alarm");}
        due=due||recent;
    }
    if(due){s.rings=3;s.next_ring=mono;}
    if(s.rings&&mono>=s.next_ring){--s.rings;s.next_ring=mono+4000000;return true;}
    return false;
}
}
