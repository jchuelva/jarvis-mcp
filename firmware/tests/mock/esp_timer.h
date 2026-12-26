#pragma once
inline long long fake_timer_us=0;
inline long long esp_timer_get_time(){return fake_timer_us;}
