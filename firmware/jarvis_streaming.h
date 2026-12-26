#pragma once
// Weekly premiere calendars, without API keys. Distinguish editorial movie dates
// from TVmaze episode premieres and from verified regional catalogue availability.
#include <algorithm>
#include <cstdint>
#include <ctime>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
namespace jarvis {
inline std::string get(const std::string&,size_t,bool);
namespace streaming {
using namespace football_detail;
inline const std::string& provider_label(const std::string& requested) {
    static const std::vector<std::pair<std::string,std::string>> aliases={
        {"todas","todas"},{"todos","todas"},{"netflix","Netflix"},
        {"hbo","HBO Max"},{"hbomax","HBO Max"},{"max","HBO Max"},
        {"disney","Disney+"},{"disneyplus","Disney+"},{"peacock","Peacock"},
        {"prime","Prime Video"},{"primevideo","Prime Video"},{"amazonprimevideo","Prime Video"},
        {"apple","Apple TV+"},{"appletv","Apple TV+"},{"appletvplus","Apple TV+"}};
    auto key=club_key(requested);
    for(auto& x:aliases)if(key==x.first)return x.second;
    throw std::runtime_error("Plataforma: todas, Netflix, HBO Max, Disney+, Peacock, Prime Video o Apple TV+.");
}
struct Span {int64_t start,end;}; // UTC timestamps at midnight, civil-date comparison only.
inline Span week(int64_t utc,int offset_weeks){
    if(utc<1735689600LL||utc>=4133980800LL||offset_weeks<0||offset_weeks>1)
        throw std::runtime_error("Reloj no sincronizado o semana no válida.");
    int64_t day=(utc+jarvis_clock::madrid_offset(utc))/86400;
    int64_t monday=day-(day+3)%7+7*offset_weeks;
    return {monday*86400,(monday+6)*86400};
}
inline std::string iso(int64_t when){
    std::time_t t=static_cast<std::time_t>(when);std::tm tm{};if(!gmtime_r(&t,&tm))throw std::runtime_error("Fecha inválida.");
    char buf[16]{};std::strftime(buf,sizeof(buf),"%Y-%m-%d",&tm);return buf;
}
inline int64_t date_value(const std::string& s){return s.size()==10?timestamp(s+"T00:00Z"):-1;}
struct Premiere {std::string date,platform,title,territory,kind;int season=0;};
struct Result {std::vector<Premiere> events;int total=0;std::string note;};
inline Result snapshot(const std::string& body,const std::string& platform,Span period,int64_t now,bool movies){
    if(body.empty()||body.size()>24000)throw std::runtime_error("Calendario demasiado grande o vacío.");
    auto p=sports_detail::parse(body);const auto* root=p.get();
    const auto* generation=obj(root,"generated_at");
    if(cJSON_GetNumberValue(obj(root,"schema"))!=1||!cJSON_IsNumber(generation)||
       cJSON_GetNumberValue(generation)>now+300||cJSON_GetNumberValue(generation)<now-18*3600)
        throw std::runtime_error("Calendario sin actualizar (máximo 18 horas). No inventes estrenos.");
    auto first=date_value(val(root,"from")),last=date_value(val(root,"through"));
    if(first<0||last<0||first>period.start||last<period.end)
        throw std::runtime_error("El calendario no cubre toda la semana solicitada.");
    auto source=val(root,"source");
    if(movies){
        if(source!="Decine21 - Estrenos Películas"||!cJSON_IsObject(obj(root,"coverage")))
            throw std::runtime_error("Fuente de películas no validada.");
        if(platform!="todas"&&platform!="Peacock"&&!cJSON_IsObject(obj(obj(root,"coverage"),platform.c_str())))
            throw std::runtime_error("Fuente sin cobertura de esa plataforma.");
    }else if(source!="TVmaze web episode schedule"||cJSON_GetNumberValue(obj(root,"complete_days"))!=14){
        throw std::runtime_error("Fuente de series no validada.");
    }
    auto arr=obj(root,"events");if(!cJSON_IsArray(arr))throw std::runtime_error("Formato de calendario incorrecto.");
    Result r;
    for(int i=0;i<cJSON_GetArraySize(arr);++i){
        auto e=at(arr,i);Premiere row;row.date=val(e,"date");row.platform=val(e,"platform");row.title=cinema::clean(val(e,"title"),180);row.territory=val(e,"territory");row.kind=val(e,"kind");
        auto day=date_value(row.date);if(day<first||day>last||row.title.empty())throw std::runtime_error("Ficha de estreno inválida.");
        if(day<period.start||day>period.end||(platform!="todas"&&row.platform!=platform))continue;
        if(movies){if(row.kind!="movie"||row.territory!="ES_editorial")throw std::runtime_error("Tipo de ficha de película inválido.");}
        else{
            auto s=obj(e,"season");if(!cJSON_IsNumber(s))throw std::runtime_error("Temporada inválida.");
            row.season=s->valueint;if(row.season<1||row.season>2100|| (row.kind!="new_series"&&row.kind!="new_season"))throw std::runtime_error("Temporada inválida.");
            if(row.territory!="ES"&&row.territory!="US"&&row.territory!="international_unverified")throw std::runtime_error("Territorio inválido.");
        }
        ++r.total;
        if(r.events.size()<18)r.events.push_back(std::move(row));
    }
    std::sort(r.events.begin(),r.events.end(),[](auto& a,auto& b){return a.date<b.date||(a.date==b.date&&a.platform<b.platform);});
    if(movies){r.note="Decine21: agenda editorial española de películas, selección parcial, no catálogo oficial ni garantía de disponibilidad. No cubre películas de Peacock.";
        if(platform!="todas"&&platform!="Peacock"){
            auto cv=obj(obj(root,"coverage"),platform.c_str());int count=cJSON_GetNumberValue(obj(cv,"undated"));if(count>0)r.note+=" Hay "+std::to_string(count)+" fichas sin fecha que se han omitido.";
        }
    }else r.note="TVmaze (tvmaze.com, CC BY-SA 4.0): estrenos de primera temporada o primera entrega de una nueva temporada, no todo el catálogo ni cada episodio. Internacional: España no confirmada; US: EE. UU.";
    return r;
}
inline std::string render(const Result& r,bool movie){
    std::string out=r.note+"\n";
    if(r.events.empty())return out+"La fuente no tiene estrenos fechados publicados para esta selección; no significa que no haya estrenos.\n";
    for(auto& e:r.events){
        out+=e.date+" | "+e.platform+" | "+e.title;
        if(movie)out+=" | Película | agenda española";
        else {out+=(e.kind=="new_series"?" | Serie nueva":" | Temporada "+std::to_string(e.season));out+=(e.territory=="ES"?" | España":e.territory=="US"?" | EE. UU.":" | Internacional (España no confirmada)");}
        out+="\n";
    }
    if(r.total>static_cast<int>(r.events.size()))out+="Mostrando primeros "+std::to_string(r.events.size())+" de "+std::to_string(r.total)+" estrenos de esta fuente; consulta por plataforma para más.\n";
    return out;
}
inline std::string premieres(const std::string& requested,const std::string& type,int next){
    auto platform=provider_label(requested);if(type!="todos"&&type!="peliculas"&&type!="series")throw std::runtime_error("Tipo: todos, peliculas o series.");
    auto now=jarvis_clock::utc_now();auto period=week(now,next);
    std::string out="Semana del "+iso(period.start)+" al "+iso(period.end)+" (lunes a domingo, España peninsular). "
        "Solo datos de fuentes publicadas; no inventes títulos, fechas, notas IMDb ni disponibilidad.\n";
    if(type!="peliculas"){
        try{out+=render(snapshot(get("https://raw.githubusercontent.com/jchuelva/jarvis-mcp/main/data/streaming-premieres.json",24000,false),platform,period,now,false),false);}
        catch(const std::exception&){out+="No se pudo verificar el calendario de series de TVmaze para esa semana.\n";}
    }
    if(type!="series"){
        if(platform=="Peacock")out+="No hay fuente de películas de Peacock verificada todavía.\n";
        else try{out+=render(snapshot(get("https://raw.githubusercontent.com/jchuelva/jarvis-mcp/main/data/streaming-films.json",24000,false),platform,period,now,true),true);}
        catch(const std::exception&){out+="No se pudo verificar el calendario español de películas para esa semana.\n";}
    }
    return out;
}
// Free series details backup, separately identified from IMDb. Never pass the
// TVmaze audience rating off as an IMDb rating.
inline std::string tvmaze_show(const std::string& title){
    if(title.empty()||title.size()>160)throw std::runtime_error("Indica el título de la serie.");
    auto body=get("https://api.tvmaze.com/singlesearch/shows?q="+cinema::url_encode(title),16000,false);
    auto p=sports_detail::parse(body);auto root=p.get();auto name=cinema::clean(val(root,"name"));
    auto id=obj(root,"id");if(name.empty()||!cJSON_IsNumber(id)||id->valueint<=0)throw std::runtime_error("No se encontró una serie válida en TVmaze.");
    std::string out="TVmaze (tvmaze.com, CC BY-SA 4.0), coincidencia de búsqueda: "+name+" | ID TVmaze: "+std::to_string(id->valueint)+". Confirma el título y año si es ambiguo. ";
    auto premiered=val(root,"premiered");if(date_value(premiered)>=0)out+="Estreno original: "+premiered+". ";
    auto status=cinema::clean(val(root,"status"),48);if(!status.empty())out+="Estado: "+status+". ";
    auto genres=obj(root,"genres");if(cJSON_IsArray(genres)){out+="Géneros: ";for(int i=0;i<cJSON_GetArraySize(genres)&&i<6;++i)out+=cinema::clean(str(at(genres,i)),48)+"; ";}
    auto rating=obj(obj(root,"rating"),"average");if(cJSON_IsNumber(rating)&&cJSON_GetNumberValue(rating)>=0&&cJSON_GetNumberValue(rating)<=10)out+="Nota de TVmaze (NO IMDb): "+sports_detail::number(rating)+"/10. ";
    else out+="TVmaze sin nota disponible. ";
    auto imdb=val(obj(root,"externals"),"imdb");if(cinema::valid_id(imdb,"tt"))out+="Identificador IMDb: "+imdb+". No equivale a una nota IMDb. ";
    return out+"No confirma catálogo en España. No inventes nota IMDb ni reparto.";
}
inline std::string tvmaze_cast(int id){
    if(id<=0||id>10000000)throw std::runtime_error("Necesitas el ID de TVmaze confirmado buscando primero la serie.");
    auto p=sports_detail::parse(get("https://api.tvmaze.com/shows/"+std::to_string(id)+"/cast",24000,false));auto root=p.get();
    if(!cJSON_IsArray(root))throw std::runtime_error("Reparto no disponible en TVmaze.");
    std::string out="Reparto según TVmaze (tvmaze.com, CC BY-SA 4.0), no IMDb. ";int n=0;
    for(int i=0;i<cJSON_GetArraySize(root)&&n<15;++i){auto row=at(root,i);auto actor=cinema::clean(val(obj(row,"person"),"name"));auto character=cinema::clean(val(obj(row,"character"),"name"));if(actor.empty())continue;out+=actor+(character.empty()?"":" ("+character+")")+"; ";++n;}
    if(!n) { throw std::runtime_error("TVmaze no tiene reparto publicado."); }
    return out;
}
} // namespace streaming
} // namespace jarvis
