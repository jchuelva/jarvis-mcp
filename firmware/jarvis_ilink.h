#pragma once
#include "jarvis_ilink_protocol.h"
#include "jarvis_inventory.h"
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
    bool ack=false,got=false,success=false;
    Status status{};
    Request req{};
    SemaphoreHandle_t done=nullptr;
    static Client& self(){static Client c;return c;}
    static void host_task(void*){nimble_port_run();nimble_port_freertos_deinit();}
    static void synced(){auto& c=self();c.ready.store(ble_hs_util_ensure_addr(0)==0&&ble_hs_id_infer_auto(0,&c.own)==0);}
    static void reset(int){auto& c=self();c.ready.store(false);if(c.busy.load()){c.poison.store(true);c.success=false;c.signal();}}
    void signal(){phase=Phase::Idle; if(done)xSemaphoreGive(done);}
    void finish(bool ok){
        success=ok;auto old=phase;phase=Phase::Closing;
        if(conn!=BLE_HS_CONN_HANDLE_NONE){if(ble_gap_terminate(conn,BLE_ERR_REM_USER_CONN_TERM)!=0){poison.store(true);success=false;signal();}}
        else {if(old==Phase::Connect){ble_gap_conn_cancel();poison.store(true);}signal();}
    }
    static bool uuid(const ble_uuid_t* u,uint16_t v){return ble_uuid_u16(u)==v;}
    bool begin_write(const Packet& p,Phase next){
        phase=next;ack=false;got=false;
        if(poison.load()){finish(false);return false;}
        if(ble_gattc_write_flat(conn,wr,p.bytes.data(),p.len,write_cb,this)!=0){finish(false);return false;}
        return true;
    }
    void query(Phase next){begin_write(frame(Request{}),next);}
    void advance(){
        if(poison.load()){finish(false);return;}
        if(!ack||!got)return;
        if(phase==Phase::Prequery){
            if(req.op==Op::Status){finish(true);return;}
            // Never unexpectedly power on while changing brightness/color.
            if((req.op==Op::Brightness||req.op==Op::Color)&&!status.on){finish(false);return;}
            begin_write(frame(req),Phase::Action);
        }else if(phase==Phase::Postquery){finish(matches(req,status));}
    }
    static int write_cb(uint16_t h,const ble_gatt_error* e,ble_gatt_attr*,void* arg){
        auto& c=*static_cast<Client*>(arg);
        if(h!=c.conn||c.phase==Phase::Closing||c.phase==Phase::Idle)return 0;
        if(c.poison.load()){c.finish(false);return 0;}
        if(e->status){c.finish(false);return 0;}
        switch(c.phase){
            case Phase::Subscribe:c.query(Phase::Prequery);break;
            case Phase::Action:c.query(Phase::Postquery);break;
            case Phase::Prequery:case Phase::Postquery:c.ack=true;c.advance();break;
            default:c.finish(false);break;
        }
        return 0;
    }
    static int desc_cb(uint16_t h,const ble_gatt_error* e,uint16_t,const ble_gatt_dsc* d,void* arg){
        auto& c=*static_cast<Client*>(arg);
        if(h!=c.conn||c.phase!=Phase::Descriptors)return 0;
        if(c.poison.load()){c.finish(false);return 0;}
        if(e->status==0&&d){if(uuid(&d->uuid.u,0x2902)){if(c.cccd){c.finish(false);return 0;}c.cccd=d->handle;}return 0;}
        if(e->status!=BLE_HS_EDONE||!c.cccd){c.finish(false);return 0;}
        c.phase=Phase::Subscribe;uint8_t cfg[]={1,0};
        if(ble_gattc_write_flat(c.conn,c.cccd,cfg,sizeof cfg,write_cb,&c)!=0)c.finish(false);
        return 0;
    }
    static int chr_cb(uint16_t h,const ble_gatt_error* e,const ble_gatt_chr* ch,void* arg){
        auto& c=*static_cast<Client*>(arg);
        if(h!=c.conn||c.phase!=Phase::Chars)return 0;
        if(c.poison.load()){c.finish(false);return 0;}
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
        if(c.poison.load()){c.finish(false);return 0;}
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
                if(c.poison.load()||c.phase!=Phase::Scan||std::memcmp(e->disc.addr.val,c.addr,6)!=0)break;
                {ble_hs_adv_fields f{};
                if(ble_hs_adv_parse_fields(&f,e->disc.data,e->disc.length_data)!=0)break;
                bool service=false;for(int i=0;i<f.num_uuids16;++i)service|=f.uuids16[i].value==0xa032;
                if(!service)break;
                auto a=e->disc.addr;
                c.phase=Phase::Connect;
                if(ble_gap_disc_cancel()!=0||ble_gap_connect(c.own,&a,5000,nullptr,gap,&c)!=0){c.poison.store(true);c.finish(false);}
                break;}
            case BLE_GAP_EVENT_DISC_COMPLETE:
                if(c.phase==Phase::Scan)c.finish(false);
                break;
            case BLE_GAP_EVENT_CONNECT:
                if(c.phase!=Phase::Connect){if(e->connect.status==0)ble_gap_terminate(e->connect.conn_handle,BLE_ERR_REM_USER_CONN_TERM);break;}
                if(e->connect.status!=0){c.phase=Phase::Scan;c.finish(false);break;}
                c.conn=e->connect.conn_handle;c.phase=Phase::Services;
                if(c.poison.load()){c.finish(false);break;}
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
    Status run(Request q){
        if(poison.load()||busy.exchange(true))throw std::runtime_error("Bluetooth ocupado; no se ha repetido ninguna orden.");
        struct Guard{Client& c;~Guard(){if(!c.poison.load())c.busy.store(false);}} guard{*this};
        if(!target(addr))throw std::runtime_error("iLink no configurado.");
        if(!initialized.load()){
            done=xSemaphoreCreateBinary();
            if(!done||nimble_port_init()!=ESP_OK){poison.store(true);throw std::runtime_error("No se pudo iniciar Bluetooth.");}
            ble_hs_cfg.sync_cb=synced;ble_hs_cfg.reset_cb=reset;
            nimble_port_freertos_init(host_task);initialized.store(true);
        }
        for(int i=0;i<50&&!ready.load();++i)vTaskDelay(pdMS_TO_TICKS(100));
        if(!ready.load()||poison.load())throw std::runtime_error("Bluetooth no disponible.");
        xSemaphoreTake(done,0);conn=BLE_HS_CONN_HANDLE_NONE;first=last=wr=note=chr_end=cccd=0;
        success=false;got=ack=false;req=q;phase=Phase::Scan;
        ble_gap_disc_params params{};params.passive=0;params.filter_duplicates=1;
        if(ble_gap_disc(own,4500,&params,gap,this)!=0){phase=Phase::Idle;throw std::runtime_error("No se pudo buscar iLink.");}
        if(xSemaphoreTake(done,pdMS_TO_TICKS(16000))!=pdTRUE){
            // Host may still own pending callback data. No reuse after timeout.
            // Stop scanning or connecting; if connected, request termination.
            poison.store(true);
            ble_gap_disc_cancel();ble_gap_conn_cancel();
            // The host may still be discovering a connection. Leave its state
            // untouched here; no further commands can be scheduled.
            throw std::runtime_error("iLink sin confirmación. Comprueba la luz; no repitas automáticamente. Reinicia JARVIS si sigue ocupado.");
        }
        if(!success||poison.load())throw std::runtime_error("iLink no ha confirmado el estado. Comprueba la luz.");
        return status;
    }
public:
    static Status execute(Request q){return self().run(q);}
};
inline std::string request(const std::string& name,const std::string& op,const std::string& value){
    auto n=inventory::normalize(name);
    if(n!="luz del bano"&&n!="ilink")throw std::runtime_error("Solo está autorizada la luz iLink del baño.");
    auto q=choose(op,value);auto s=Client::execute(q);
    std::string r=std::string("Luz iLink del baño: ")+(s.on?"encendida":"apagada")+". Estado reportado por la lámpara por Bluetooth.";
    if(s.on)r+=" Brillo "+std::to_string((unsigned(s.level)*100+127)/255)+"%; RGB "+std::to_string(s.r)+", "+std::to_string(s.g)+", "+std::to_string(s.b)+".";
    return r;
}
}
