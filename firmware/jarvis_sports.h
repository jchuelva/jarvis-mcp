#pragma once
// Streaming sports data: only one row in RAM, never a full ESPN response.
#include <cmath>
#include <functional>
#include <set>
namespace jarvis {
namespace sports_detail {
using football_detail::obj;
using football_detail::val;
using football_detail::str;
using football_detail::label;
using football_detail::at;
using football_detail::date_text;
using football_detail::timestamp;
using Json=std::unique_ptr<cJSON,decltype(&cJSON_Delete)>;
inline Json parse(const std::string& s){
    Json p(cJSON_Parse(s.c_str()),cJSON_Delete);
    if(!p)throw std::runtime_error("Datos deportivos inválidos.");
    return p;
}
// Capture a named array one object at a time; alternatively a single metadata
// object or string. Only match actual JSON keys, not text inside values.
class Field {
    enum Phase {Seek,Colon,Open,Items,Capture,Done} phase=Seek;
    std::string key,stack,token,piece,nesting;
    char kind,last=0;
    bool quoted=false,escaped=false,is_key=false;
    bool root_only;
public:
    Field(std::string k,char type,bool root=false):key(std::move(k)),kind(type),root_only(root){}
    bool done()const{return phase==Done;}
    template<class F> void feed(char c,F consume){
        if(done())return;
        if(phase==Seek){
            if(quoted){
                if(escaped){escaped=false;if(is_key&&token.size()<=key.size())token+=c;return;}
                if(c=='\\'){escaped=true;return;}
                if(c=='"'){quoted=false;if(is_key&&token==key)phase=Colon;last='"';return;}
                if(is_key&&token.size()<=key.size())token+=c;
                return;
            }
            if(c=='"'){
                quoted=true;is_key=!stack.empty()&&stack.back()=='{'&&(last=='{'||last==',')&&(!root_only||stack.size()==1);
                token.clear();return;
            }
            if(c=='{'||c=='['){if(stack.size()>=128)throw std::runtime_error("JSON demasiado anidado.");stack+=c;}
            else if(c=='}'||c==']'){
                if(stack.empty()||stack.back()!=(c=='}'?'{':'['))throw std::runtime_error("JSON deportivo inválido.");
                stack.pop_back();
            }
            if(!std::isspace(static_cast<unsigned char>(c)))last=c;
            return;
        }
        if(phase==Colon||phase==Open){
            if(std::isspace(static_cast<unsigned char>(c)))return;
            if(phase==Colon&&c==':'){phase=Open;return;}
            if(phase!=Open||c!=kind)throw std::runtime_error("Formato deportivo inesperado.");
            if(kind=='['){phase=Items;return;}
            piece=std::string(1,c);nesting.clear();quoted=c=='"';escaped=false;if(c=='{')nesting="{";
            phase=Capture;return;
        }
        if(phase==Items){
            if(c==']'){phase=Done;return;}
            if(c==','||std::isspace(static_cast<unsigned char>(c)))return;
            if(c!='{')throw std::runtime_error("Registro deportivo inválido.");
            piece="{";nesting="{";quoted=escaped=false;phase=Capture;return;
        }
        if(piece.size()>=32768)throw std::runtime_error("Registro deportivo demasiado grande.");
        piece+=c;
        if(quoted){
            if(escaped)escaped=false;
            else if(c=='\\')escaped=true;
            else if(c=='"'){quoted=false;if(kind=='"'){consume(piece);piece.clear();phase=Done;}}
            return;
        }
        if(c=='"'){quoted=true;return;}
        if(c=='{'||c=='['){if(nesting.size()>=128)throw std::runtime_error("Registro demasiado anidado.");nesting+=c;}
        else if(c=='}'||c==']'){
            if(nesting.empty()||nesting.back()!=(c=='}'?'{':'['))throw std::runtime_error("Registro deportivo inválido.");
            nesting.pop_back();
            if(nesting.empty()){consume(piece);piece.clear();phase=kind=='['?Items:Done;}
        }
    }
};
inline void fetch(const std::string& url,Field& rows,Field& metadata,
                  const std::function<void(const std::string&)>& row,
                  const std::function<void(const std::string&)>& meta){
    auto http=Board::GetInstance().GetNetwork()->CreateHttp(3);
    if(!http)throw std::runtime_error("No hay conexión disponible.");
    http->SetTimeout(3500);
    http->SetHeader("Accept-Encoding","identity");
    auto deadline=esp_timer_get_time()+12000000;
    if(!http->Open("GET",url))throw std::runtime_error("No se pudo consultar la fuente deportiva.");
    try{
        if(http->GetStatusCode()!=200)throw std::runtime_error("Fuente deportiva no disponible.");
        char buf[1024];size_t total=0;
        while((!rows.done()||!metadata.done())&&total<1024*1024&&esp_timer_get_time()<deadline){
            int n=http->Read(buf,sizeof(buf));if(n<0)throw std::runtime_error("Error leyendo datos deportivos.");
            if(n==0)break;
            total+=static_cast<size_t>(n);
            for(int i=0;i<n&&(!rows.done()||!metadata.done());++i){metadata.feed(buf[i],meta);rows.feed(buf[i],row);}
        }
        if(!rows.done()||!metadata.done())throw std::runtime_error("Datos de esa temporada no disponibles o incompletos.");
    }catch(...){http->Close();throw;}
    http->Close();
}
inline std::string number(const cJSON* p){
    std::string s=str(p);
    if(cJSON_IsNumber(p)){
        double x=cJSON_GetNumberValue(p);
        if(!std::isfinite(x)||std::abs(x)>1000000)return {};
        char b[32];std::snprintf(b,sizeof(b),"%.10g",x);s=b;
    }
    if(s.empty()||s.size()>16)return {};
    auto i=s[0]=='-'?1U:0U;bool dot=false,digit=false;
    for(;i<s.size();++i){
        if(s[i]=='.'&&!dot){dot=true;continue;}
        if(!std::isdigit(static_cast<unsigned char>(s[i])))return {};
        digit=true;
    }
    return digit?s:std::string();
}
inline int integer(const cJSON* p){
    auto s=number(p);if(s.empty()||s.find('.')!=std::string::npos||s.size()>8)return -1;return std::stoi(s);
}
inline const cJSON* stat(const cJSON* p,const std::string& name){
    auto a=obj(p,"stats");
    for(int i=0;i<cJSON_GetArraySize(a);++i){
        auto x=at(a,i);if(val(x,"name")==name||val(x,"type")==name){
            auto v=obj(x,"value");return v?v:obj(x,"displayValue");
        }
    }
    return nullptr;
}
struct Standing{int rank; std::string id,name,points,detail;};
inline Standing league_row(const std::string& raw){
    auto p=parse(raw);auto team=obj(p.get(),"team");
    int rank=integer(stat(p.get(),"rank"));if(rank<=0)rank=integer(obj(p.get(),"rank"));
    if(rank<=0)rank=integer(stat(p.get(),"position"));
    auto name=football_detail::translate(label(team));auto points=number(stat(p.get(),"points"));
    auto played=number(stat(p.get(),"gamesPlayed"));auto id=val(team,"id");
    if(name.empty()||points.empty()||id.empty())throw std::runtime_error("Clasificación de Liga incompleta.");
    return {rank,id,name,points,played.empty()?"":played+" PJ"};
}
inline Standing f1_row(const std::string& raw,bool teams){
    auto p=parse(raw);auto actor=obj(p.get(),teams?"Constructor":"Driver");
    auto name=teams?val(actor,"name"):val(actor,"givenName")+" "+val(actor,"familyName");
    auto id=val(actor,teams?"constructorId":"driverId");
    int rank=integer(obj(p.get(),"position"));auto pts=number(obj(p.get(),"points"));
    auto wins=number(obj(p.get(),"wins"));
    if(rank<=0||name.empty()||name==" "||name.size()>120||id.empty()||pts.empty())
        throw std::runtime_error("Clasificación F1 incompleta.");
    std::string detail;
    if(!teams){auto t=at(obj(p.get(),"Constructors"),0);detail=val(t,"name");}
    if(!wins.empty())detail+=(detail.empty()?"":", ")+wins+" victorias";
    return {rank,id,name,pts,detail};
}
inline void verify_table(std::vector<Standing>& rows,size_t min,size_t max,bool league=false){
    if(rows.size()<min||rows.size()>max)throw std::runtime_error("Clasificación sin datos suficientes.");
    std::set<std::string> ids;
    // ESPN standings may provide ordering but omit explicit rank. Do not mix
    // inferred and published ranks. Its ordered, full list is the table order.
    bool no_ranks=std::all_of(rows.begin(),rows.end(),[](const auto& r){return r.rank<=0;});
    if(league&&no_ranks){
        for(size_t i=0;i<rows.size();++i){
            if(i&&std::stod(rows[i-1].points)<std::stod(rows[i].points))
                throw std::runtime_error("La fuente no publicó posiciones ni orden coherente.");
            rows[i].rank=static_cast<int>(i+1);
        }
    }
    std::sort(rows.begin(),rows.end(),[](const auto& a,const auto& b){return a.rank<b.rank;});
    int last=0;
    for(auto& r:rows){
        if(r.rank<=0||r.rank<last||r.rank>static_cast<int>(rows.size())||!ids.insert(r.id).second)
            throw std::runtime_error("Orden de clasificación inconsistente.");
        if(league&&r.rank!=last+1)throw std::runtime_error("Posiciones de Liga incompletas.");
        last=r.rank;
    }
}
inline std::string table_text(const std::vector<Standing>& rows){
    std::string out;
    for(auto& r:rows)out+=std::to_string(r.rank)+". "+r.name+": "+r.points+" puntos"+(r.detail.empty()?"":" ("+r.detail+")")+"\n";
    return out;
}
inline int64_t now(){
    auto t=jarvis_clock::utc_now();if(t<1735689600LL)throw std::runtime_error("Reloj todavía sin sincronizar.");return t;
}
inline int current_year(bool league){
    auto local=date_text(now(),true,false);
    int y=std::stoi(local.substr(0,4));if(league&&std::stoi(local.substr(4,2))<7)--y;return y;
}
inline int season(int year,bool league){
    if(year==0)return current_year(league);
    if(year<1950||year>2100)throw std::runtime_error("Temporada inválida.");
    return year;
}
inline std::string league_url(int year){return "https://site.api.espn.com/apis/v2/sports/soccer/esp.1/standings?season="+std::to_string(year);}
inline std::string f1_url(int year,const std::string& path){return "https://api.jolpi.ca/ergast/f1/"+std::to_string(year)+"/"+path+"/?limit=100";}
inline std::string league(int year){
    year=season(year,true);
    Field records("entries",'['),meta("season",'{',true);std::vector<Standing> rows;
    fetch(league_url(year),records,meta,[&](const auto& s){if(rows.size()>=20)throw std::runtime_error("Tabla de Liga inesperada.");rows.push_back(league_row(s));},
        [&](const auto& s){auto p=parse(s);if(integer(obj(p.get(),"year"))!=year)throw std::runtime_error("ESPN devolvió otra temporada.");});
    verify_table(rows,20,20,true);
    return "Fuente ESPN, Primera División española, temporada "+std::to_string(year)+"/"+std::to_string(year+1)+". Datos consultados ahora. No inventes ni cambies los puntos.\n"+table_text(rows);
}
inline void check_f1_year(const std::string& s,int year){
    auto p=parse(s);if(integer(p.get())!=year)throw std::runtime_error("Jolpica devolvió otra temporada.");
}
inline std::string f1_standings(int year,bool teams){
    year=season(year,false);
    Field records(teams?"ConstructorStandings":"DriverStandings",'['),meta("season",'"');
    std::vector<Standing> rows;
    fetch(f1_url(year,teams?"constructorstandings":"driverstandings"),records,meta,[&](const auto& s){if(rows.size()>=50)throw std::runtime_error("Tabla F1 inesperada.");rows.push_back(f1_row(s,teams));},[&](const auto& s){check_f1_year(s,year);});
    verify_table(rows,1,teams?20:50);
    return "Fuente Jolpica F1. Campeonato de "+std::string(teams?"constructores":"pilotos")+" "+std::to_string(year)+". Puntos publicados por la fuente, no estimaciones.\n"+table_text(rows);
}
struct Race{int round;int64_t when;bool timed;std::string date,name,place;};
inline Race race_row(const std::string& raw,int year){
    auto p=parse(raw);if(integer(obj(p.get(),"season"))!=year)throw std::runtime_error("Carrera de otra temporada.");
    auto date=val(p.get(),"date"),time=val(p.get(),"time"),name=val(p.get(),"raceName");
    if(date.size()!=10||name.empty()||name.size()>120)throw std::runtime_error("Fecha F1 inválida.");
    auto when=timestamp(date+"T"+(time.empty()?"12:00Z":time));if(when<0)throw std::runtime_error("Horario F1 inválido.");
    auto round=integer(obj(p.get(),"round"));if(round<1||round>40)throw std::runtime_error("Número de GP inválido.");
    return {round,when,!time.empty(),date,name,val(obj(obj(p.get(),"Circuit"),"Location"),"country")};
}
inline std::vector<Race> races(int year){
    Field records("Races",'['),meta("season",'"');std::vector<Race> rows;
    fetch(f1_url(year,"races"),records,meta,[&](const auto& s){if(rows.size()>=40)throw std::runtime_error("Calendario F1 inesperado.");rows.push_back(race_row(s,year));},[&](const auto& s){check_f1_year(s,year);});
    std::sort(rows.begin(),rows.end(),[](const auto& a,const auto& b){return a.round<b.round;});
    for(size_t i=0;i<rows.size();++i)if(rows[i].round!=static_cast<int>(i+1))throw std::runtime_error("Calendario F1 incompleto.");
    return rows;
}
inline bool upcoming(const Race& r,int64_t utc){
    if(r.timed)return r.when>=utc;
    auto d=r.date;d.erase(std::remove(d.begin(),d.end(),'-'),d.end());return d>=date_text(utc,true,false);
}
inline std::string f1_calendar(int requested,bool next){
    int year=season(requested,false);auto rows=races(year);int64_t t=now();
    if(requested==0&&next&&!std::any_of(rows.begin(),rows.end(),[&](auto& r){return upcoming(r,t);})){
        ++year;rows=races(year);
    }
    std::string out="Fuente Jolpica F1. Calendario de Grandes Premios "+std::to_string(year)+". Hora peninsular española; solo horario publicado de la carrera principal.\n";
    int count=0;
    for(auto& r:rows){
        if(next&&!upcoming(r,t))continue;
        out+=std::to_string(r.round)+". "+r.name+" ("+r.place+"): "+date_text(r.when,false,r.timed)+(r.timed?"":"; hora pendiente")+"\n";
        ++count;if(next)break;
    }
    if(count==0)out+="No hay carreras "+std::string(next?"futuras ":"")+"publicadas en esa temporada.";
    return out;
}
} // namespace sports_detail
} // namespace jarvis
