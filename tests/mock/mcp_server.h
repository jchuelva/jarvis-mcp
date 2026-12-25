#pragma once
#include <functional>
#include <variant>
#include <stdexcept>
#include <initializer_list>
extern "C" {
struct cJSON;
cJSON* cJSON_Parse(const char*);
void cJSON_Delete(cJSON*);
cJSON* cJSON_GetObjectItem(const cJSON*,const char*);
cJSON* cJSON_GetObjectItemCaseSensitive(const cJSON*,const char*);
cJSON* cJSON_GetArrayItem(const cJSON*,int);
int cJSON_GetArraySize(const cJSON*);
int cJSON_IsArray(const cJSON*);
int cJSON_IsObject(const cJSON*);
int cJSON_IsNumber(const cJSON*);
double cJSON_GetNumberValue(const cJSON*);
int cJSON_IsString(const cJSON*);
int cJSON_IsTrue(const cJSON*);
char* cJSON_GetStringValue(const cJSON*);
}
using ReturnValue=std::variant<int,std::string>;
enum T{kPropertyTypeString,kPropertyTypeInteger};
struct Property{Property(const char*,T){} Property(const char*,T,int,int){} template<class V> V value() const{return V{};}};
struct PropertyList{PropertyList()=default;PropertyList(std::initializer_list<Property>){} Property operator[](const char*)const{return Property("",kPropertyTypeString);}};
struct McpServer{static McpServer& GetInstance(){static McpServer m;return m;}void AddTool(const char*,const char*,PropertyList,std::function<ReturnValue(const PropertyList&)>){}};
