#pragma once
#include "jarvis_ilink_protocol.h"
#include "jarvis_inventory.h"
#include "jarvis_clock.h"
#include "nvs.h"
#include <atomic>
#include <cstring>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "host/ble_gap.h"
#include "host/ble_gatt.h"
#include "host/ble_hs_adv.h"
#include "host/ble_hs_id.h"
#include "host/util/util.h"
#include "os/os_mbuf.h"
namespace jarvis::ilink {
// Six bytes in normal display order, never supplied to public CI.
struct Slot {char start[24];uint8_t mac[6];char end[24];};
static_assert(sizeof(Slot)==54);
static const volatile Slot slot={"JARVIS_ILINK_V19_START",{},"JARVIS_ILINK_V19_END"};
inline bool target(uint8_t* out){
    bool any=false;for(int i=0;i<6;++i){out[5-i]=slot.mac[i];any|=slot.mac[i]!=0;}return any;
}
class Client {
    enum class Phase {Idle,Scan,Connect,Services,Chars,Descriptors,Subscribe,Prequery,Action,Postquery,Closing};
    Phase phase=Phase::Idle;
    std::atomic<bool> ready{false},busy{false},poison{false},initialized{false};
    uint16_t conn=BLE_HS_CONN_HANDLE_NONE, first=0,last=0,wr=0,note=0,chr_end=0,cccd=0;
    uint8_t own=0,addr[6]{};
    bool ack=false,got=false,success=false,scheduled=false,second=false;
    std::atomic<bool> acted{false},cancel_requested{false};
    ble_npl_event cancel_event{};
    Status status{};
    Request req{};
    SemaphoreHandle_t done=nullptr,cancel_ack=nullptr;
    static Client& self(){static Client c;return c;}
    static void host_task(void*){nimble_port_run();nimble_port_freertos_deinit();}
    static void synced(){auto& c=self();c.ready.store(ble_hs_util_ensure_addr(0)==0&&ble_hs_id_infer_auto(0,&c.own)==0);}
    static void reset(int){auto& c=self();c.ready.store(false);if(c.busy.load()){c.poison.store(true);c.success=false;c.signal();}}
    bool aborting()const{return poison.load()||cancel_requested.load();}
    static void cancel_on_host(ble_npl_event*){
        auto& c=self();
        if(c.phase==Phase::Scan){
            if(ble_gap_disc_cancel()==0)c.finish(false);
        }else if(c.phase==Phase::Connect){
            ble_gap_conn_cancel(); // wait for connect completion
        }else if(c.phase!=Phase::Idle&&c.phase!=Phase::Closing)c.finish(false);
        xSemaphoreGive(c.cancel_ack);
    }
    void signal(){phase=Phase::Idle; if(done)xSemaphoreGive(done);}
    void finish(bool ok){
        success=ok;auto old=phase;phase=Phase::Closing;
        if(conn!=BLE_HS_CONN_HANDLE_NONE){if(ble_gap_terminate(conn,BLE_ERR_REM_USER_CONN_TERM)!=0){poison.store(true);success=false;signal();}}
        else {if(old==Phase::Connect){ble_gap_conn_cancel();poison.store(true);}signal();}
    }
    static bool uuid(const ble_uuid_t* u,uint16_t v){return ble_uuid_u16(u)==v;}
    bool begin_write(const Packet& p,Phase next){
        phase=next;ack=false;got=false;
        if(aborting()){finish(false);return false;}
        if(ble_gattc_write_flat(conn,wr,p.bytes.data(),p.len,write_cb,this)!=0){finish(false);return false;}
        return true;
    }
    void query(Phase next){begin_write(frame(Request{}),next);}
    void advance(){
        if(aborting()){finish(false);return;}
        if(!ack||!got)return;
        if(phase==Phase::Prequery){
            if(req.op==Op::Status){finish(true);return;}
            if(scheduled&&(!status.on||matches(req,status))){finish(true);return;}
            // Never unexpectedly power on while changing brightness/color.
            if((req.op==Op::Brightness||req.op==Op::Color||req.op==Op::Combined)&&!status.on){finish(false);return;}
            acted.store(true);begin_write(frame(req),Phase::Action);
        }else if(phase==Phase::Postquery){finish(matches(req,status));}
    }
    static int write_cb(uint16_t h,const ble_gatt_error* e,ble_gatt_attr*,void* arg){
        auto& c=*static_cast<Client*>(arg);
        if(h!=c.conn||c.phase==Phase::Closing||c.phase==Phase::Idle)return 0;
        if(c.aborting()){c.finish(false);return 0;}
        if(e->status){c.finish(false);return 0;}
        switch(c.phase){
            case Phase::Subscribe:c.query(Phase::Prequery);break;
            case Phase::Action:
                if(c.req.op==Op::Combined&&!c.second){
                    c.second=true;c.begin_write(frame(Request{Op::Brightness,c.req.level}),Phase::Action);
                }else c.query(Phase::Postquery);
                break;
            case Phase::Prequery:case Phase::Postquery:c.ack=true;c.advance();break;
            default:c.finish(false);break;
        }
        return 0;
    }
    static int desc_cb(uint16_t h,const ble_gatt_error* e,uint16_t,const ble_gatt_dsc* d,void* arg){
        auto& c=*static_cast<Client*>(arg);
        if(h!=c.conn||c.phase!=Phase::Descriptors)return 0;
        if(c.aborting()){c.finish(false);return 0;}
        if(e->status==0&&d){if(uuid(&d->uuid.u,0x2902)){if(c.cccd){c.finish(false);return 0;}c.cccd=d->handle;}return 0;}
        if(e->status!=BLE_HS_EDONE||!c.cccd){c.finish(false);return 0;}
        c.phase=Phase::Subscribe;uint8_t cfg[]={1,0};
        if(ble_gattc_write_flat(c.conn,c.cccd,cfg,sizeof cfg,write_cb,&c)!=0)c.finish(false);
        return 0;
    }
    static int chr_cb(uint16_t h,const ble_gatt_error* e,const ble_gatt_chr* ch,void* arg){
        auto& c=*static_cast<Client*>(arg);
        if(h!=c.conn||c.phase!=Phase::Chars)return 0;
        if(c.aborting()){c.finish(false);return 0;}
        if(e->status==0&&ch){
            if(c.note&&c.chr_end==c.last&&ch->def_handle>c.note)c.chr_end=ch->def_handle-1;
            if(uuid(&ch->uuid.u,0xa040)){if(c.wr||!(ch->properties&BLE_GATT_CHR_PROP_WRITE)){c.finish(false);return 0;}c.wr=ch->val_handle;}
            if(uuid(&ch->uuid.u,0xa042)){if(c.note||!(ch->properties&BLE_GATT_CHR_PROP_NOTIFY)){c.finish(false);return 0;}c.note=ch->val_handle;c.chr_end=c.last;}
            return 0;
        }
        if(e->status!=BLE_HS_EDONE||!c.wr||!c.note||c.chr_end<=c.note){c.finish(false);return 0;}
        c.phase=Phase::Descriptors;
        if(ble_gattc_disc_all_dscs(c.conn,c.note,c.chr_end,desc_cb,&c)!=0)c.finish(false);
        return 0;
    }
    static int svc_cb(uint16_t h,const ble_gatt_error* e,const ble_gatt_svc* s,void* arg){
        auto& c=*static_cast<Client*>(arg);
        if(h!=c.conn||c.phase!=Phase::Services)return 0;
        if(c.aborting()){c.finish(false);return 0;}
        if(e->status==0&&s){if(c.first){c.finish(false);return 0;}c.first=s->start_handle;c.last=s->end_handle;return 0;}
        if(e->status!=BLE_HS_EDONE||!c.first||c.last<=c.first){c.finish(false);return 0;}
        c.phase=Phase::Chars;
        if(ble_gattc_disc_all_chrs(c.conn,c.first,c.last,chr_cb,&c)!=0)c.finish(false);
        return 0;
    }
    static int gap(ble_gap_event* e,void* arg){
        auto& c=*static_cast<Client*>(arg);
        switch(e->type){
            case BLE_GAP_EVENT_DISC:
                if(c.aborting()||c.phase!=Phase::Scan||std::memcmp(e->disc.addr.val,c.addr,6)!=0)break;
                {ble_hs_adv_fields f{};
                if(ble_hs_adv_parse_fields(&f,e->disc.data,e->disc.length_data)!=0)break;
                bool service=false;for(int i=0;i<f.num_uuids16;++i)service|=f.uuids16[i].value==0xa032;
                if(!service)break;
                auto a=e->disc.addr;
                c.phase=Phase::Connect;
                if(ble_gap_disc_cancel()!=0){c.poison.store(true);c.finish(false);}
                else if(ble_gap_connect(c.own,&a,5000,nullptr,gap,&c)!=0){c.phase=Phase::Scan;c.finish(false);}
                break;}
            case BLE_GAP_EVENT_DISC_COMPLETE:
                if(c.phase==Phase::Scan)c.finish(false);
                break;
            case BLE_GAP_EVENT_CONNECT:
                if(c.phase!=Phase::Connect){if(e->connect.status==0)ble_gap_terminate(e->connect.conn_handle,BLE_ERR_REM_USER_CONN_TERM);break;}
                if(e->connect.status!=0){c.phase=Phase::Scan;c.finish(false);break;}
                c.conn=e->connect.conn_handle;c.phase=Phase::Services;
                if(c.aborting()){c.finish(false);break;}
                {ble_uuid16_t id=BLE_UUID16_INIT(0xa032);
                if(ble_gattc_disc_svc_by_uuid(c.conn,&id.u,svc_cb,&c)!=0)c.finish(false);}
                break;
            case BLE_GAP_EVENT_NOTIFY_RX:
                if((c.phase==Phase::Prequery||c.phase==Phase::Postquery)&&e->notify_rx.conn_handle==c.conn&&e->notify_rx.attr_handle==c.note){
                    uint8_t raw[15];uint16_t size=OS_MBUF_PKTLEN(e->notify_rx.om);
                    if(size==sizeof raw&&os_mbuf_copydata(e->notify_rx.om,0,size,raw)==0&&parse(raw,size,c.status)){c.got=true;c.advance();}
                }
                break;
            case BLE_GAP_EVENT_DISCONNECT:
                if(e->disconnect.conn.conn_handle==c.conn){c.conn=BLE_HS_CONN_HANDLE_NONE;if(c.phase!=Phase::Closing)c.success=false;c.signal();}
                break;
            default:break;
        }
        return 0;
    }
    Status run(Request q,bool automatic){
        acted.store(false);
        if(poison.load()||busy.exchange(true))throw std::runtime_error("Bluetooth ocupado; no se ha repetido ninguna orden.");
        struct Guard{Client& c;~Guard(){if(!c.poison.load())c.busy.store(false);}} guard{*this};
        if(!target(addr))throw std::runtime_error("iLink no configurado.");
        if(!initialized.load()){
            done=xSemaphoreCreateBinary();cancel_ack=xSemaphoreCreateBinary();
            if(!done||!cancel_ack||nimble_port_init()!=ESP_OK){poison.store(true);throw std::runtime_error("No se pudo iniciar Bluetooth.");}
            ble_npl_event_init(&cancel_event,cancel_on_host,nullptr);
            ble_hs_cfg.sync_cb=synced;ble_hs_cfg.reset_cb=reset;
            nimble_port_freertos_init(host_task);initialized.store(true);
        }
        for(int i=0;i<50&&!ready.load();++i)vTaskDelay(pdMS_TO_TICKS(100));
        if(!ready.load()||poison.load())throw std::runtime_error("Bluetooth no disponible.");
        xSemaphoreTake(done,0);cancel_requested.store(false);conn=BLE_HS_CONN_HANDLE_NONE;first=last=wr=note=chr_end=cccd=0;
        success=false;got=ack=second=false;scheduled=automatic;req=q;phase=Phase::Scan;
        ble_gap_disc_params params{};params.passive=0;params.filter_duplicates=1;
        if(ble_gap_disc(own,4500,&params,gap,this)!=0){phase=Phase::Idle;throw std::runtime_error("No se pudo buscar iLink.");}
        if(xSemaphoreTake(done,pdMS_TO_TICKS(16000))!=pdTRUE){
            // Serialize cancellation on the BLE host and wait for actual closure.
            cancel_requested.store(true);
            xSemaphoreTake(cancel_ack,0);
            ble_npl_eventq_put(nimble_port_get_dflt_eventq(),&cancel_event);
            if(xSemaphoreTake(cancel_ack,pdMS_TO_TICKS(2000))!=pdTRUE||
               xSemaphoreTake(done,pdMS_TO_TICKS(3000))!=pdTRUE)poison.store(true);
            throw std::runtime_error("iLink sin confirmación. Comprueba la luz; no se ha repetido la orden.");

        }
        if(!success||poison.load())throw std::runtime_error("iLink no ha confirmado el estado. Comprueba la luz.");
        return status;
    }
public:
    static Status execute(Request q,bool automatic=false){return self().run(q,automatic);}
    static bool attempted(){return self().acted.load();}
};
// One lock serializes manual requests and the background scheduler.
inline SemaphoreHandle_t schedule_lock=nullptr;
inline int32_t current_key=-1;
enum class SlotState:uint8_t { Pending, Done, Uncertain };
inline SlotState slot_state=SlotState::Pending;
inline nvs_handle_t schedule_nvs=0;
inline bool storage_ok=false;
inline int32_t clock_key(){
    auto t=jarvis_clock::utc_now();if(t<0)return -1;
    auto offset=jarvis_clock::madrid_offset(t);
    return offset<0?-1:slot_key(t+offset);
}
inline bool save_slot(SlotState state){
    // Persist before a scheduled write; a reset cannot repeat an uncertain write.
    slot_state=state;
    storage_ok=storage_ok&&nvs_set_i32(schedule_nvs,"slot",current_key*4+int(state))==ESP_OK&&nvs_commit(schedule_nvs)==ESP_OK;
    return storage_ok;
}
inline bool refresh_slot(){
    int32_t k=clock_key();if(k<0||!storage_ok)return false;
    if(k<current_key)return false; // no stale clock rollback
    if(k!=current_key){current_key=k;return save_slot(SlotState::Pending);}
    return true;
}
inline void apply_pending(){
    const auto q=preset(current_key);
    if(slot_state==SlotState::Done)return;
    if(slot_state==SlotState::Uncertain){
        auto s=Client::execute(Request{});
        if(matches(q,s))save_slot(SlotState::Done);
        return; // never repeat an unconfirmed write
    }
    // Read before acting, and preserve the pending preset if the lamp is off.
    auto s=Client::execute(Request{});
    if(!s.on)return;
    if(matches(q,s)){save_slot(SlotState::Done);return;}
    if(!save_slot(SlotState::Uncertain))return;
    try {
        s=Client::execute(q,true);
        save_slot(!s.on?SlotState::Pending:SlotState::Done);
    }catch(...){if(!Client::attempted())save_slot(SlotState::Pending);}
}
inline void schedule_task(void*){
    for(;;){
        if(xSemaphoreTake(schedule_lock,0)==pdTRUE){
            try{if(refresh_slot())apply_pending();}catch(...){}
            xSemaphoreGive(schedule_lock);
        }
        vTaskDelay(pdMS_TO_TICKS(30000));
    }
}
inline void start_schedule(){
    schedule_lock=xSemaphoreCreateMutex();
    if(!schedule_lock)return;
    storage_ok=nvs_open("jarvis_ilink",NVS_READWRITE,&schedule_nvs)==ESP_OK;
    if(storage_ok){
        int32_t stored=0;auto e=nvs_get_i32(schedule_nvs,"slot",&stored);
        if(e==ESP_OK&&stored>0&&stored%4<=2){current_key=stored/4;slot_state=static_cast<SlotState>(stored%4);}
        else if(e!=ESP_ERR_NVS_NOT_FOUND)storage_ok=false;
    }
    if(storage_ok)xTaskCreate(schedule_task,"ilink_schedule",4096,nullptr,2,nullptr);
}
inline std::string request(const std::string& name,const std::string& op,const std::string& value){
    auto n=inventory::normalize(name);
    if(n!="luz del bano"&&n!="ilink")throw std::runtime_error("Solo está autorizada la luz iLink del baño.");
    auto q=choose(op,value);
    if(!schedule_lock||xSemaphoreTake(schedule_lock,0)!=pdTRUE)throw std::runtime_error("iLink ocupado. Vuelve a probar en unos segundos.");
    struct Unlock{~Unlock(){xSemaphoreGive(schedule_lock);}} unlock;
    bool clock_ok=refresh_slot();
    auto s=Client::execute(q);
    if(clock_ok&&(q.op==Op::Color||q.op==Op::Brightness||q.op==Op::Combined))save_slot(SlotState::Done);
    if(clock_ok&&q.op==Op::On&&slot_state==SlotState::Pending){
        apply_pending();s=Client::execute(Request{});
        if(!matches(preset(current_key),s))throw std::runtime_error("Luz encendida; ajuste horario no confirmado.");
    }
    std::string r=std::string("Luz iLink del baño: ")+(s.on?"encendida":"apagada")+". Estado reportado por la lámpara por Bluetooth.";
    if(s.on)r+=" Brillo "+std::to_string((unsigned(s.level)*100+127)/255)+"%; RGB "+std::to_string(s.r)+", "+std::to_string(s.g)+", "+std::to_string(s.b)+".";
    return r;
}
}
