#pragma once
extern "C" {
struct cJSON { cJSON *next,*prev,*child; int type; char* valuestring; int valueint; double valuedouble; char* string; };
cJSON* cJSON_ParseWithOpts(const char*,const char**,int);
void cJSON_Delete(cJSON*);
cJSON* cJSON_GetObjectItemCaseSensitive(const cJSON*,const char*);
cJSON* cJSON_GetArrayItem(const cJSON*,int);
int cJSON_GetArraySize(const cJSON*);
int cJSON_IsArray(const cJSON*);
int cJSON_IsObject(const cJSON*);
int cJSON_IsString(const cJSON*);
int cJSON_IsNumber(const cJSON*);
}
