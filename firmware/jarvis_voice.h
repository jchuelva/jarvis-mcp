#pragma once
#include <atomic>
#include <array>
#include <cstdint>
#include <vector>
#include <algorithm>
#include <mutex>
#include <stdexcept>
#include <nvs.h>
#include <esp_timer.h>
namespace jarvis_voice {
inline int load(){nvs_handle_t h;int32_t v=1;if(nvs_open("jarvis_voice",NVS_READONLY,&h)==ESP_OK){nvs_get_i32(h,"grave",&v);nvs_close(h);}return v==0?0:1;}
inline std::atomic<int>& mode(){static std::atomic<int> v{load()};return v;}
inline void set(int v){
    if(v!=0&&v!=1)throw std::runtime_error("Modo de voz: 0 natural o 1 grave.");
    static std::mutex m;std::lock_guard<std::mutex> l(m);
    nvs_handle_t h;if(nvs_open("jarvis_voice",NVS_READWRITE,&h)!=ESP_OK)throw std::runtime_error("No se pudo guardar la voz.");
    auto s=nvs_set_i32(h,"grave",v);if(s==ESP_OK)s=nvs_commit(h);nvs_close(h);
    if(s!=ESP_OK)throw std::runtime_error("No se pudo guardar la voz.");
    mode().store(v);
}
inline std::atomic<int> demo_mode{0};
inline std::atomic<uint32_t> demo_start{0};
inline void demo(int v){if(v!=2&&v!=3)throw std::runtime_error("Demostración: 2 oscura, 3 desconexión.");demo_start.store(static_cast<uint32_t>(esp_timer_get_time()/1000));demo_mode.store(v);}
inline int effective(){
    int v=demo_mode.load();if(v&&static_cast<uint32_t>(esp_timer_get_time()/1000)-demo_start.load()<24000)return v;
    return mode().load();
}
// Real-time two-head granular pitch shift, about -2 semitones, no length change.
// Slight high-frequency attenuation. Applied exclusively to speaking-state PCM.
struct Filter {
    std::array<int16_t,2048> ring{};unsigned pos=0,phase=0;int smooth=0;bool running=false;
    void reset(){running=false;phase=0;pos=0;smooth=0;}
    void process(std::vector<int16_t>& pcm,int rate,int voice_mode){
        if(!voice_mode||rate<16000||rate>48000){reset();return;}
        if(pcm.empty())return;
        if(!running){ring.fill(pcm.front());smooth=pcm.front();running=true;}
        const unsigned span=static_cast<unsigned>(rate*32/1000); // 32 ms
        unsigned depth=7209;
        if(voice_mode==2)depth=14000;
        if(voice_mode==3){
            auto elapsed=static_cast<uint32_t>(esp_timer_get_time()/1000)-demo_start.load();
            depth=7209+static_cast<unsigned>(std::min<uint32_t>(elapsed,12000))*19000/12000;
        }
        const unsigned step=std::max(1u,depth/span);
        for(auto& x:pcm){
            ring[pos]=x;
            auto sample=[&](unsigned p){
                unsigned d=(span*p)+8*65536u;
                unsigned i=(pos+2048-(d>>16))&2047u,j=(i+2047)&2047u;
                int frac=d&65535u;
                return (static_cast<int>(ring[i])*(65536-frac)+static_cast<int>(ring[j])*frac)/65536;
            };
            auto weight=[](unsigned p){return p<32768?p*2:(65535-p)*2;};
            unsigned b=(phase+32768)&65535u;
            // Triangular complementary crossfade; zero at each delay wrap.
            int64_t y=static_cast<int64_t>(sample(phase))*weight(phase)+static_cast<int64_t>(sample(b))*weight(b);
            int v=static_cast<int>(y/65536);
            smooth+=(v-smooth)*(voice_mode==2?1:3)/4;
            x=static_cast<int16_t>(std::clamp(smooth,-32768,32767));
            pos=(pos+1)&2047u;phase=(phase+step)&65535u;
        }
    }
};
}
