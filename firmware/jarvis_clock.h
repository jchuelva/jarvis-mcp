#pragma once
#include <atomic>
#include <cstdint>
#include <ctime>

// XiaoZhi v2.4.2 sets the system clock to server timestamp plus a timezone
// offset. Preserve its existing display clock, but recover real UTC for
// scheduling and football filters. Only trust time after a successful sync.
namespace jarvis_clock {
inline std::atomic<int> server_offset_minutes{0};
inline std::atomic<bool> synced{false};
inline void begin_sync() { synced.store(false,std::memory_order_release); }
inline void finish_sync(int offset) {
    server_offset_minutes.store(offset,std::memory_order_relaxed);
    synced.store(true,std::memory_order_release);
}
inline int64_t utc_now(){
    if(!synced.load(std::memory_order_acquire))return -1;
    const int offset=server_offset_minutes.load(std::memory_order_relaxed);
    int64_t t=static_cast<int64_t>(std::time(nullptr))-static_cast<int64_t>(offset)*60;
    return t>=1735689600LL&&t<4133980800LL?t:-1; // 2025..2100
}
inline int64_t civil_days(int y,int m,int d) {
    y-=m<=2;
    const int era=(y>=0?y:y-399)/400;
    const unsigned yoe=static_cast<unsigned>(y-era*400);
    const unsigned doy=static_cast<unsigned>((153*(m+(m>2?-3:9))+2)/5+d-1);
    return static_cast<int64_t>(era)*146097+yoe*365+yoe/4-yoe/100+doy-719468;
}
inline int madrid_offset(int64_t utc) {
    std::time_t t=static_cast<std::time_t>(utc);
    std::tm tm{};
    if(!gmtime_r(&t,&tm))return -1;
    int y=tm.tm_year+1900;
    auto boundary=[&](int m) {
        const int64_t d=civil_days(y,m,31);
        return (d-(d+4)%7)*86400+3600;
    };
    return utc>=boundary(3)&&utc<boundary(10)?7200:3600;
}
inline int madrid_minute(int64_t utc){
    if(utc<1735689600LL||utc>=4133980800LL)return -1;
    int offset=madrid_offset(utc);if(offset<0)return -1;
    return static_cast<int>(((utc+offset)%86400)/60);
}
} // namespace jarvis_clock
