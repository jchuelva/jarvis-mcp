#pragma once
// Compact ESPN fixture reader: retain one event at a time, never the full schedule.
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace jarvis {
namespace football_detail {
inline const cJSON* obj(const cJSON* p,const char* k) {return p?cJSON_GetObjectItemCaseSensitive(p,k):nullptr;}
inline const cJSON* at(const cJSON* p,int i) {return cJSON_IsArray(p)?cJSON_GetArrayItem(p,i):nullptr;}
inline std::string str(const cJSON* p) {
    if(!cJSON_IsString(p))return {};
    const char* s=cJSON_GetStringValue(p);
    return s?std::string(s):std::string();
}
inline std::string val(const cJSON* p,const char* k){return str(obj(p,k));}
inline std::string label(const cJSON* p){
    auto s=val(p,"displayName");if(s.empty())s=val(p,"name");
    if(s.empty())s=val(p,"shortDisplayName");
    if(s.size()>120)return {};
    for(char ch:s)if(static_cast<unsigned char>(ch)<32)return {};
    return s;
}
inline int64_t days_from_civil(int y,int m,int d){
    y-=m<=2; const int era=(y>=0?y:y-399)/400;
    const unsigned yoe=static_cast<unsigned>(y-era*400);
    const unsigned doy=static_cast<unsigned>((153*(m+(m>2?-3:9))+2)/5+d-1);
    return static_cast<int64_t>(era)*146097+yoe*365+yoe/4-yoe/100+doy-719468;
}
inline bool leap(int y){return y%4==0&&(y%100!=0||y%400==0);}
inline int64_t timestamp(const std::string& s){
    if(s.size()<17||s.size()>32||s[4]!='-'||s[7]!='-'||s[10]!='T'||s[13]!=':'||s.back()!='Z')return -1;
    for(int i:{0,1,2,3,5,6,8,9,11,12,14,15})if(!std::isdigit(static_cast<unsigned char>(s[i])))return -1;
    auto num=[&](int p,int n){return std::stoi(s.substr(p,n));};
    int y=num(0,4),m=num(5,2),d=num(8,2),h=num(11,2),min=num(14,2),sec=0;
    if(s.size()>17){
        if(s.size()<20||s[16]!=':'||!std::isdigit(static_cast<unsigned char>(s[17]))||!std::isdigit(static_cast<unsigned char>(s[18])))return -1;
        sec=num(17,2);
        if(s.size()>20){
            if(s[19]!='.')return -1;
            for(size_t i=20;i+1<s.size();++i)if(!std::isdigit(static_cast<unsigned char>(s[i])))return -1;
        }
    }
    static const int lengths[]={31,28,31,30,31,30,31,31,30,31,30,31};
    if(y<2000||y>2100||m<1||m>12||d<1||d>lengths[m-1]+(m==2&&leap(y))||h>23||min>59||sec>59)return -1;
    return days_from_civil(y,m,d)*86400+h*3600+min*60+sec;
}
inline int madrid_offset(int64_t utc){
    // EU daylight-saving rule: last Sunday of March/October, 01:00 UTC.
    std::time_t t=static_cast<std::time_t>(utc);std::tm tm{};
    if(!gmtime_r(&t,&tm))throw std::runtime_error("Fecha deportiva inválida.");
    int y=tm.tm_year+1900;
    auto boundary=[&](int m){
        int64_t d=days_from_civil(y,m,31);
        int weekday=static_cast<int>((d+4)%7); // 1970-01-01 was Thursday
        return (d-weekday)*86400+3600;
    };
    return utc>=boundary(3)&&utc<boundary(10)?7200:3600;
}
inline std::string date_text(int64_t utc,bool compact,bool with_time){
    std::time_t local=static_cast<std::time_t>(utc+madrid_offset(utc));
    std::tm tm{}; if(!gmtime_r(&local,&tm))throw std::runtime_error("Fecha deportiva inválida.");
    char b[40]{};
    std::strftime(b,sizeof(b),compact?"%Y%m%d":(with_time?"%d/%m/%Y %H:%M":"%d/%m/%Y"),&tm);
    return b;
}
struct Fixture {int64_t when;std::string id,home,away,league;bool time_valid;};
inline std::string translate(std::string s){
    if(s=="Spain")return "España";
    if(s=="Sevilla")return "Sevilla FC";
    if(s=="Spanish LALIGA"||s=="Spanish LaLiga")return "LaLiga";
    if(s=="Spanish Copa del Rey")return "Copa del Rey";
    if(s=="International Friendly")return "Amistoso internacional";
    if(s=="UEFA Nations League")return "Liga de Naciones";
    if(s=="UEFA Champions League")return "Liga de Campeones";
    if(s=="UEFA Europa League")return "Liga Europa";
    return s;
}
inline bool read_fixture(const std::string& json,const std::string& teamid,bool liga,int64_t now,Fixture& f){
    std::unique_ptr<cJSON,decltype(&cJSON_Delete)> event(cJSON_Parse(json.c_str()),cJSON_Delete);
    if(!event||!cJSON_IsObject(event.get()))throw std::runtime_error("No se pudo interpretar un partido.");
    const auto* e=event.get();
    const auto* c=at(obj(e,"competitions"),0);
    if(!c)return false;
    auto status=obj(obj(c,"status"),"type");
    if(!status)status=obj(obj(e,"status"),"type");
    if(val(status,"state")!="pre"||cJSON_IsTrue(obj(status,"completed")))return false;
    const auto status_name=val(status,"name");
    if(!status_name.empty()&&status_name!="STATUS_SCHEDULED"&&status_name!="STATUS_TBD"&&status_name!="STATUS_TIME_TBD")return false;
    f.id=val(e,"id"); if(f.id.empty()||f.id.size()>40)return false;
    auto d=val(e,"date");if(d.empty())d=val(c,"date");
    f.when=timestamp(d);if(f.when<0)return false;
    auto tv=obj(e,"timeValid");if(!tv)tv=obj(c,"timeValid");
    f.time_valid=cJSON_IsTrue(tv)&&status_name!="STATUS_TBD"&&status_name!="STATUS_TIME_TBD";
    if(f.time_valid&&f.when<now)return false;
    if(!f.time_valid&&date_text(f.when,true,false)<date_text(now,true,false))return false;
    auto competitors=obj(c,"competitors");
    if(cJSON_GetArraySize(competitors)!=2)return false;
    bool found=teamid.empty();
    for(int i=0;i<2;++i){
        auto side=at(competitors,i), team=obj(side,"team");
        auto id=val(team,"id");if(id.empty())id=val(side,"id");
        found=found||id==teamid;
        auto name=translate(label(team));
        if(name.empty())return false;
        auto ha=val(side,"homeAway");
        if(ha=="home")f.home=name;
        else if(ha=="away")f.away=name;
        else return false;
    }
    if(!found||f.home.empty()||f.away.empty())return false;
    f.league=liga?"LaLiga":translate(label(obj(e,"league")));
    if(f.league.empty())f.league=translate(label(obj(c,"league")));
    if(f.league.empty())f.league=translate(label(at(obj(e,"leagues"),0)));
    return true;
}

// Find the top-level events array using JSON lexical state. Keep each event
// bounded and read chunk-by-chunk; no assumptions about field order.
class Events {
    enum Phase {Seek,Colon,Array,Items,Done} phase=Seek;
    int depth=0, object_depth=0;
    bool quoted=false, escape=false, is_key=false;
    char last=0;
    std::string token, piece;
public:
    bool done()const{return phase==Done;}
    template<class F> void feed(char ch,F consume){
        if(phase==Done)return;
        if(phase==Colon||phase==Array){
            if(std::isspace(static_cast<unsigned char>(ch)))return;
            if(phase==Colon&&ch==':'){phase=Array;return;}
            if(phase==Array&&ch=='['){phase=Items;return;}
            throw std::runtime_error("Formato de calendario inesperado.");
        }
        if(phase==Seek){
            if(quoted){
                if(escape){escape=false;if(is_key&&token.size()<16)token+=ch;return;}
                if(ch=='\\'){escape=true;return;}
                if(ch=='"'){
                    quoted=false;
                    if(is_key&&token=="events")phase=Colon;
                    last='"';return;
                }
                if(is_key&&token.size()<16)token+=ch;
                return;
            }
            if(ch=='"'){quoted=true;is_key=depth==1&&(last=='{'||last==',');token.clear();return;}
            if(ch=='{'||ch=='[')++depth;
            if(ch=='}'||ch==']')--depth;
            if(!std::isspace(static_cast<unsigned char>(ch)))last=ch;
            return;
        }
        if(object_depth==0){
            if(ch==']'){phase=Done;return;}
            if(ch==','||std::isspace(static_cast<unsigned char>(ch)))return;
            if(ch!='{')throw std::runtime_error("Partido deportivo inválido.");
            piece.clear();quoted=false;escape=false;object_depth=1;piece+=ch;return;
        }
        if(piece.size()>=32768)throw std::runtime_error("Ficha deportiva demasiado grande.");
        piece+=ch;
        if(quoted){if(escape)escape=false;else if(ch=='\\')escape=true;else if(ch=='"')quoted=false;return;}
        if(ch=='"'){quoted=true;return;}
        if(ch=='{')++object_depth;
        if(ch=='}'&&--object_depth==0){consume(piece);piece.clear();}
    }
};
inline std::string query(const std::string& teamid,bool liga,int64_t now){
    std::string root="https://site.api.espn.com/apis/site/v2/sports/soccer/";
    if(liga)return root+"esp.1/scoreboard?dates="+date_text(now,true,false)+"-"+date_text(now+14LL*86400,true,false);
    return root+"all/teams/"+teamid+"/schedule?fixture=true&lang=es&region=es";
}
inline std::string club_key(std::string s){
    for(auto x:std::vector<std::pair<std::string,std::string>>{{"á","a"},{"é","e"},{"í","i"},{"ó","o"},{"ú","u"},{"ñ","n"},{"Á","a"},{"É","e"},{"Í","i"},{"Ó","o"},{"Ú","u"},{"Ñ","n"},{"ü","u"},{"Ü","u"}}){
        size_t p=0;while((p=s.find(x.first,p))!=std::string::npos){s.replace(p,x.first.size(),x.second);p+=x.second.size();}
    }
    std::string out;for(unsigned char c:s)if(std::isalnum(c))out+=static_cast<char>(std::tolower(c));
    if(out=="barca"||out=="fcbarcelona")return "barcelona";
    if(out=="atleti"||out=="atletico"||out=="atleticomadrid")return "atleticodemadrid";
    if(out.size()>4&&(out.substr(out.size()-2)=="fc"||out.substr(out.size()-2)=="cf"))out.resize(out.size()-2);
    return out;
}
inline std::string cached_calendar(const std::string& team,bool all,int64_t now){
    auto http=Board::GetInstance().GetNetwork()->CreateHttp(3);
    if(!http)throw std::runtime_error("No hay conexión disponible.");
    http->SetTimeout(3500);http->SetHeader("Accept-Encoding","identity");
    auto deadline=esp_timer_get_time()+12000000;
    if(!http->Open("GET","https://raw.githubusercontent.com/jchuelva/jarvis-mcp/main/data/laliga.json"))
        throw std::runtime_error("Calendario general no disponible.");
    std::string header,id,target=team;Events reader;bool verified=false;
    std::vector<Fixture> fixtures;
    try{
        if(http->GetStatusCode()!=200)throw std::runtime_error("Calendario general no disponible.");
        char b[1024];size_t total=0;
        while(!reader.done()&&total<100000&&esp_timer_get_time()<deadline){
            int n=http->Read(b,sizeof(b));if(n<=0)break;
            total+=n;
            for(int i=0;i<n&&!reader.done();++i){
                char ch=b[i];
                if(!verified){
                    if(header.size()>=8192)throw std::runtime_error("Cabecera de calendario inválida.");
                    header+=ch;
                    const std::string key=",\"events\":[";
                    if(header.size()>=key.size()&&header.compare(header.size()-key.size(),key.size(),key)==0){
                        auto json=header.substr(0,header.size()-key.size())+"}";
                        std::unique_ptr<cJSON,decltype(&cJSON_Delete)> p(cJSON_Parse(json.c_str()),cJSON_Delete);
                        if(!p||!cJSON_IsTrue(obj(p.get(),"complete"))||
                           cJSON_GetNumberValue(obj(p.get(),"schema"))!=1)
                            throw std::runtime_error("Calendario no verificado.");
                        auto gen=obj(p.get(),"generated_at");
                        if(!cJSON_IsNumber(gen)||cJSON_GetNumberValue(gen)>now+300||cJSON_GetNumberValue(gen)<now-12*3600)
                            throw std::runtime_error("Calendario desactualizado. No inventes el próximo partido.");
                        auto teams=obj(p.get(),"teams");
                        if(cJSON_GetArraySize(teams)!=20)throw std::runtime_error("Calendario incompleto.");
                        if(!all){
                            auto wanted=club_key(team);
                            for(int j=0;j<cJSON_GetArraySize(teams);++j){
                                auto t=at(teams,j);
                                for(auto k:{"name","short","abbreviation"}){
                                    auto v=val(t,k);
                                    if(!v.empty()&&club_key(v)==wanted){
                                        auto next=val(t,"id");if(!id.empty()&&id!=next)throw std::runtime_error("Nombre de equipo ambiguo.");
                                        id=next;target=val(t,"name");
                                    }
                                }
                            }
                            if(id.empty())throw std::runtime_error("Equipo no localizado en Primera División.");
                        }
                        verified=true;header.clear();
                    }
                }
                reader.feed(ch,[&](const std::string& raw){
                    if(!verified)throw std::runtime_error("Calendario sin cabecera verificada.");
                    Fixture f{};
                    if(!read_fixture(raw,id,true,now,f))return;
                    if(all&&f.when>now+14LL*86400)return;
                    fixtures.push_back(std::move(f));
                    std::sort(fixtures.begin(),fixtures.end(),[](auto& a,auto& b){return a.when<b.when;});
                    if(fixtures.size()>(all?12U:5U))fixtures.pop_back();
                });
            }
        }
        if(!verified||!reader.done())throw std::runtime_error("Calendario incompleto.");
    }catch(...){http->Close();throw;}
    http->Close();
    std::string result="Fuente: ESPN, calendarios de 20 clubes contrastados y actualizados en GitHub. Hora peninsular española. "+(all?std::string("Próximos partidos de LaLiga (14 días):"):target+" - próximos partidos de Primera División:")+"\n";
    if(fixtures.empty())return result+"No hay partidos próximos publicados en el periodo consultado.";
    for(auto& f:fixtures)result+=date_text(f.when,false,f.time_valid)+(f.time_valid?"":" (hora pendiente)")+": "+f.home+" - "+f.away+"\n";
    return result;
}

} // namespace football_detail

inline std::string football(const std::string& team){
    using namespace football_detail;
    std::string id, target;bool liga=false;
    if(team=="Sevilla"||team=="Sevilla FC"||team=="sevilla"){id="243";target="Sevilla FC";}
    else if(team=="Betis"||team=="Real Betis"||team=="betis"){id="244";target="Real Betis";}
    else if(team=="España"||team=="Espana"||team=="Selección española"||team=="seleccion"){id="164";target="España";}
    else if(team=="LaLiga"||team=="Liga"||team=="liga"){liga=true;target="LaLiga";}
    else target=team;
    int64_t now=jarvis_clock::utc_now();
    if(now<1735689600LL)throw std::runtime_error("El reloj del robot aún no está sincronizado.");
    if(!liga&&id.empty())return cached_calendar(team,false,now);
    if(liga){
        try{return cached_calendar(team,true,now);}
        catch(const std::exception& e){ESP_LOGW("JARVIS_FUTBOL","Cache unavailable: %s",e.what());}
    }
    std::vector<Fixture> fixtures;
    const size_t max_count=liga?12:5;
    auto merge=[&](std::vector<Fixture>& dest,Fixture f){
        for(const auto& item:dest)if(item.id==f.id)return;
        dest.push_back(std::move(f));
        std::sort(dest.begin(),dest.end(),[](const auto& a,const auto& b){return a.when<b.when;});
        if(dest.size()>max_count)dest.pop_back();
    };
    auto retrieve=[&](const std::string& url)->bool {
        auto http=Board::GetInstance().GetNetwork()->CreateHttp(3);
        if(!http)throw std::runtime_error("No hay conexión disponible.");
        http->SetTimeout(3500);http->SetHeader("Accept-Encoding","identity");
        auto deadline=esp_timer_get_time()+12000000;
        if(!http->Open("GET",url))return false;
        std::vector<Fixture> temp;
        Events reader;
        try {
            if(http->GetStatusCode()!=200){http->Close();return false;}
            char buf[1024];size_t total=0;
            auto consume=[&](const std::string& piece){
                Fixture f{};
                if(read_fixture(piece,id,liga,now,f))merge(temp,std::move(f));
            };
            while(!reader.done()&&total<1024*1024&&esp_timer_get_time()<deadline){
                int n=http->Read(buf,sizeof(buf));if(n<=0)break;
                total+=static_cast<size_t>(n);
                for(int i=0;i<n&&!reader.done();++i)reader.feed(buf[i],consume);
            }
            if(!reader.done()){http->Close();return false;}
        }catch(...){http->Close();throw;}
        http->Close();
        for(auto& f:temp)merge(fixtures,std::move(f));
        return true;
    };
    if(!liga) {
        if(!retrieve(query(id,false,now)))throw std::runtime_error("Calendario del equipo no disponible.");
    } else {
        const std::string url=query("",true,now);
        // Some ESPN scoreboard deployments reject the multi-parameter query.
        // Try simplest URL, then a limited query and two shorter windows.
        if(!retrieve(url)&&!retrieve(url+"&limit=50")){
            auto root=std::string("https://site.api.espn.com/apis/site/v2/sports/soccer/esp.1/scoreboard?dates=");
            auto first=root+date_text(now,true,false)+"-"+date_text(now+7LL*86400,true,false);
            auto second=root+date_text(now+8LL*86400,true,false)+"-"+date_text(now+14LL*86400,true,false);
            if(!retrieve(first)||!retrieve(second))
                throw std::runtime_error("Calendario de LaLiga no disponible o incompleto.");
        }
    }
    ESP_LOGI("JARVIS_FUTBOL","Calendar retrieved: %u future fixtures",static_cast<unsigned>(fixtures.size()));
    std::string result="Fuente: ESPN. Horas de España peninsular. Calendario de "+target+". ";
    if(liga)result+="Hasta 12 próximos partidos en los siguientes 14 días. ";
    if(fixtures.empty())return result+"La fuente no devuelve próximos partidos programados; no significa que no haya competiciones previstas.";
    result+="Responde solo con estos datos, no inventes fechas, horarios ni competiciones. Un horario pendiente no es una hora confirmada.\n";
    for(const auto& f:fixtures){
        result+=date_text(f.when,false,f.time_valid);
        if(!f.time_valid)result+=" (hora pendiente de confirmación)";
        result+=": "+f.home+" - "+f.away;
        if(!f.league.empty())result+=" ("+f.league+")";
        result+="\n";
    }
    return result;
}
} // namespace jarvis
