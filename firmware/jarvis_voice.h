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
// Smooth, zero-lookahead darkening EQ. No granular delay or pitch/time shifting.
// Keeps exactly one output sample per input sample and avoids periodic artifacts.
struct Filter {
    int32_t low_q8=0;bool running=false;
    void reset(){running=false;low_q8=0;}
    void process(std::vector<int16_t>& pcm,int rate,int voice_mode){
        if(!voice_mode||rate<16000||rate>48000){reset();return;}
        if(pcm.empty())return;
        if(!running){low_q8=static_cast<int32_t>(pcm.front())*256;running=true;}
        // About 850 Hz low-pass at 24 kHz. Blend with original so speech stays clear.
        const int alpha=std::clamp(1152000/rate,20,72);
        int blend=voice_mode==2?170:76, gain=256;
        if(voice_mode==3){
            auto elapsed=static_cast<uint32_t>(esp_timer_get_time()/1000)-demo_start.load();
            auto t=std::min<uint32_t>(elapsed,12000);
            blend=76+static_cast<int>(t)*114/12000;
            gain=256-static_cast<int>(t)*40/12000;
        }
        for(auto& x:pcm){
            const int32_t input=static_cast<int32_t>(x)*256;
            low_q8+=(input-low_q8)*alpha/256;
            int32_t mixed=(static_cast<int32_t>(x)*(256-blend)+(low_q8/256)*blend)/256;
            mixed=mixed*gain/256;
            x=static_cast<int16_t>(std::clamp<int32_t>(mixed,-32768,32767));
        }
    }
};
}
