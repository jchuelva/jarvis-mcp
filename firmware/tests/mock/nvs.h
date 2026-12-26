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
#include <string>
#include <cstring>
inline std::string stored_text;
inline int nvs_get_str(nvs_handle_t,const char*,char* x,size_t* n){if(stored_text.empty())return 1;if(!x){*n=stored_text.size()+1;return 0;}if(*n<stored_text.size()+1)return 1;memcpy(x,stored_text.c_str(),stored_text.size()+1);*n=stored_text.size()+1;return 0;}
inline int nvs_set_str(nvs_handle_t,const char*,const char* x){if(write_failed)return 1;stored_text=x;return 0;}
