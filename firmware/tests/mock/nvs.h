#pragma once
#include <cstdint>
using nvs_handle_t=int;
inline constexpr int ESP_OK=0, NVS_READONLY=0, NVS_READWRITE=1;
inline bool has_value=false, write_failed=false; inline int32_t stored_value=0;
inline int nvs_open(const char*,int,nvs_handle_t* h){*h=1;return ESP_OK;}
inline int nvs_get_i32(nvs_handle_t,const char*,int32_t* x){if(!has_value)return 1;*x=stored_value;return ESP_OK;}
inline int nvs_set_i32(nvs_handle_t,const char*,int32_t x){if(write_failed)return 1;stored_value=x;has_value=true;return ESP_OK;}
inline int nvs_commit(nvs_handle_t){return ESP_OK;}
inline void nvs_close(nvs_handle_t){}
