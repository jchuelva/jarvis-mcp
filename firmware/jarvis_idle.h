#pragma once
#include <atomic>
#include <cstdint>
#include <esp_timer.h>
// Main-task-only timer with atomic activity markers from audio/ASR callbacks.
namespace jarvis_idle {
inline constexpr uint32_t quiet_ms=8000, after_speech_ms=22000;
inline uint32_t now_ms(){return static_cast<uint32_t>(esp_timer_get_time()/1000);}
inline std::atomic<uint32_t> activity{0};
inline std::atomic<bool> closed{false};
inline std::atomic<bool> speaking{false};
inline void set_voice(bool v){speaking.store(v,std::memory_order_relaxed);activity.store(now_ms(),std::memory_order_relaxed);}
inline void mark_activity(){activity.store(now_ms(),std::memory_order_relaxed);}
struct Gate {
    bool armed=false,heard=false;
    uint32_t since=0,last_activity=0;
    bool tick(uint32_t now,bool ready,bool speaking,uint32_t last){
        if(!ready){armed=false;return false;}
        if(!armed){
            armed=true; since=now;last_activity=last;
            // A short syllable may have occurred before the first clock tick.
            heard=speaking||(last!=0&&now-last<=1000);
            return false;
        }
        if(speaking||last!=last_activity){heard=true;since=now;last_activity=last;return false;}
        if(now-since >= (heard?after_speech_ms:quiet_ms)){armed=false;return true;}
        return false;
    }
};
}
