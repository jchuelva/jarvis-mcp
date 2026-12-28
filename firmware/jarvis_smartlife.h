#pragma once
#include <esp_http_client.h>
#include <cJSON.h>
#include <string>
#include <memory>
#include <stdexcept>
#include <algorithm>
namespace jarvis { namespace smartlife {
constexpr size_t CAP=4096;
struct Slot { char start[24]; char data[CAP]; char end[24]; };
static_assert(sizeof(Slot)==CAP+48);
static const volatile Slot slot={"JARVIS_SMART_V18_START",{},"JARVIS_SMART_V18_END"};
inline std::string read_config(){
    std::string s;for(size_t i=0;i<CAP;++i){char c=slot.data[i];if(c==0)return s;s+=c;}
    throw std::runtime_error("Configuración Smart Life inválida.");
}
struct Config {std::string url,token,name,ca;};
inline Config decode(std::string s){
    Config c;std::string* fields[]={&c.url,&c.token,&c.name};
    for(auto field:fields){auto at=s.find('\n');if(at==std::string::npos)throw std::runtime_error("Smart Life no configurado.");*field=s.substr(0,at);s.erase(0,at+1);}
    c.ca=s;
    if(c.url.rfind("https://",0)!=0||c.url.size()>80||c.url.find(":8787/v1/light")==std::string::npos||
       c.token.size()!=64||!std::all_of(c.token.begin(),c.token.end(),[](char x){return (x>='0'&&x<='9')||(x>='a'&&x<='f');})||
       c.name.empty()||c.ca.rfind("-----BEGIN CERTIFICATE-----",0)!=0||c.ca.find("-----END CERTIFICATE-----")==std::string::npos)
        throw std::runtime_error("Smart Life no configurado o configuración inválida.");
    return c;
}
inline void authorize(const Config& c,const std::string& name,const std::string& op,const std::string& consent){
    auto q=inventory::normalize(name);
    if(q.empty()||q!=inventory::normalize(c.name))throw std::runtime_error("Nombre no autorizado o ambiguo. Di el nombre exacto de la luz vinculada.");
    int matches=0;
    for(const auto& d:inventory::parse(inventory::read_slot())){
        if(inventory::normalize(d.name)==q){
            ++matches;auto t=inventory::normalize(d.type);
            if(t!="luz"&&t!="luz de techo")throw std::runtime_error("Dispositivo bloqueado. Solo luces dedicadas.");
        }
    }
    if(matches!=1)throw std::runtime_error("Nombre no único en el inventario.");
    if(op!="estado"&&op!="encender"&&op!="apagar")throw std::runtime_error("Operación no autorizada.");
    if(op!="estado"&&consent!="confirmo")throw std::runtime_error("Pide confirmación explícita de la orden antes de ejecutar.");
}
struct Reply {std::string body;bool overflow=false;};
inline esp_err_t event(esp_http_client_event_t* e){
    auto* r=static_cast<Reply*>(e->user_data);
    if(e->event_id==HTTP_EVENT_ON_DATA&&r&&e->data_len>0){
        if(r->body.size()+size_t(e->data_len)>1024){r->overflow=true;return ESP_FAIL;}
        r->body.append(static_cast<const char*>(e->data),size_t(e->data_len));
    }
    return ESP_OK;
}
inline std::string interpret(const std::string& response,const std::string& op,const std::string& name){
    std::unique_ptr<cJSON,decltype(&cJSON_Delete)> p(cJSON_ParseWithOpts(response.c_str(),nullptr,1),cJSON_Delete);
    if(!p||!cJSON_IsObject(p.get()))throw std::runtime_error("Respuesta inválida del puente. No puedo confirmar el estado.");
    auto ok=cJSON_GetObjectItemCaseSensitive(p.get(),"ok"),confirmed=cJSON_GetObjectItemCaseSensitive(p.get(),"confirmed"),on=cJSON_GetObjectItemCaseSensitive(p.get(),"on");
    if(!cJSON_IsTrue(ok)||!cJSON_IsTrue(confirmed)||!cJSON_IsBool(on))
        throw std::runtime_error("Smart Life no ha confirmado el estado. No repitas automáticamente; comprueba la luz.");
    bool state=cJSON_IsTrue(on);
    if((op=="encender"&&!state)||(op=="apagar"&&state))throw std::runtime_error("La lectura posterior no coincide con la orden.");
    return name+": "+(state?"encendida":"apagada")+". Estado reportado por la API oficial de Tuya"+(op=="estado"?std::string("."):std::string(" tras la orden; lectura posterior coincidente."));
}
inline std::string request(const std::string& name,const std::string& op,const std::string& consent){
    auto c=decode(read_config());authorize(c,name,op,consent);
    Reply r;esp_http_client_config_t cfg{};
    cfg.url=c.url.c_str();cfg.cert_pem=c.ca.c_str();cfg.event_handler=event;cfg.user_data=&r;
    cfg.timeout_ms=22000;cfg.disable_auto_redirect=true;cfg.method=HTTP_METHOD_POST;
    auto h=esp_http_client_init(&cfg);
    if(!h)throw std::runtime_error("No se pudo iniciar HTTPS del puente.");
    struct Guard{esp_http_client_handle_t h;~Guard(){esp_http_client_cleanup(h);}} guard{h};
    auto auth="Bearer "+c.token;auto body="{\"op\":\""+op+"\"}";
    if(esp_http_client_set_header(h,"Authorization",auth.c_str())!=ESP_OK||
       esp_http_client_set_header(h,"Content-Type","application/json")!=ESP_OK||
       esp_http_client_set_post_field(h,body.data(),body.size())!=ESP_OK)
        throw std::runtime_error("No se pudo preparar la consulta.");
    auto err=esp_http_client_perform(h);
    if(err!=ESP_OK||r.overflow||esp_http_client_get_status_code(h)!=200)
        throw std::runtime_error("Puente HTTPS no disponible o fallo. No puedo confirmar la orden; comprueba la luz.");
    return interpret(r.body,op,c.name);
}
}} // namespace
