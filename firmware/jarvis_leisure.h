#pragma once
#include <cstdio>
#include <mutex>
#include <string>
#include <stdexcept>
#include <vector>
#include <esp_timer.h>
namespace jarvis {
namespace leisure {
using namespace football_detail;
struct Category {std::string value,label;int radius;std::vector<std::string> filters;};
inline Category category(const std::string& value){
    auto k=club_key(value);
    if(k=="musica"||k=="musicaendirecto"||k=="baresconmusica")return {"musica","lugares con música en directo",5000,{"[\"live_music\"=\"yes\"]","[\"amenity\"=\"music_venue\"]"}};
    if(k=="conciertos")return {"conciertos","salas de conciertos y teatros",5000,{"[\"amenity\"=\"music_venue\"]","[\"amenity\"=\"theatre\"]"}};
    if(k=="museos")return {"museos","museos",5000,{"[\"tourism\"=\"museum\"]"}};
    if(k=="exposiciones"||k=="galerias")return {"exposiciones","galerías y centros de exposición",5000,{"[\"tourism\"=\"gallery\"]","[\"amenity\"=\"exhibition_centre\"]"}};
    if(k=="karts"||k=="karting")return {"karting","pistas de karting",20000,{"[\"sport\"=\"karting\"]"}};
    if(k=="souvenirs"||k=="recuerdos"||k=="regalos")return {"recuerdos","tiendas de recuerdos y regalos",5000,{"[\"shop\"~\"^(gift|souvenir)$\"]"}};
    if(k=="cine"||k=="cines")return {"cine","cines",5000,{"[\"amenity\"=\"cinema\"]"}};
    if(k=="bares"||k=="pubs")return {"bares","bares y pubs",3500,{"[\"amenity\"~\"^(bar|pub)$\"]"}};
    if(k=="restaurantes")return {"restaurantes","restaurantes",3500,{"[\"amenity\"=\"restaurant\"]"}};
    throw std::runtime_error("Categoría: musica, conciertos, museos, exposiciones, karting, recuerdos, cine, bares o restaurantes.");
}
inline std::string trim(std::string s){
    auto f=s.find_first_not_of(" \t\r\n");if(f==std::string::npos)return {};
    auto l=s.find_last_not_of(" \t\r\n");return s.substr(f,l-f+1);
}
struct Location {std::string name,country;double lat,lon;};
inline Location geocode(const std::string& city){
    auto j=sports_detail::parse(get("https://geocoding-api.open-meteo.com/v1/search?name="+cinema::url_encode(city)+"&count=5&language=es&format=json",16000,false));
    auto arr=obj(j.get(),"results");
    if(!cJSON_IsArray(arr)||cJSON_GetArraySize(arr)==0)throw std::runtime_error("No se encontró la ciudad; indica nombre y país.");
    const auto target=club_key(trim(city.substr(0,city.find(','))));
    std::vector<Location> matches;
    for(int i=0;i<cJSON_GetArraySize(arr);++i){
        auto row=at(arr,i);
        auto n=cinema::clean(val(row,"name"),80),country=cinema::clean(val(row,"country"),80);
        auto la=obj(row,"latitude"),lo=obj(row,"longitude");
        if(n.empty()||country.empty()||!cJSON_IsNumber(la)||!cJSON_IsNumber(lo))continue;
        if(club_key(n)!=target)continue;
        double lat=cJSON_GetNumberValue(la),lon=cJSON_GetNumberValue(lo);
        if(lat<-90||lat>90||lon<-180||lon>180)continue;
        matches.push_back({n,country,lat,lon});
    }
    if(matches.size()!=1)throw std::runtime_error("Ciudad ambigua o no identificada exactamente; indica ciudad y país. No adivines ubicación.");
    return matches[0];
}
inline std::string query(const Location& location,const Category& cat){
    char pos[96];std::snprintf(pos,sizeof(pos),"(around:%d,%.5f,%.5f)",cat.radius,location.lat,location.lon);
    std::string q="[out:json][timeout:5];(";
    for(auto& f:cat.filters)q+="nwr"+std::string(pos)+f+"[\"name\"];";
    q+=");out tags 15;";
    return q;
}
inline std::string render(const std::string& data,const Location& location,const Category& cat){
    auto j=sports_detail::parse(data);
    auto arr=obj(j.get(),"elements");
    if(!cJSON_IsArray(arr)||!val(j.get(),"remark").empty())throw std::runtime_error("Mapa no disponible o incompleto.");
    std::string out="OpenStreetMap, datos de colaboradores (ODbL): "+cat.label+" cerca de "+location.name+", "+location.country+" (radio "+std::to_string(cat.radius/1000)+" km desde el centro, no desde tu posición exacta). No es agenda de eventos ni confirma horarios, precios, disponibilidad u ofertas actuales. Selección sin ranking.\n";
    std::vector<std::string> seen;
    for(int i=0;i<cJSON_GetArraySize(arr)&&seen.size()<6;++i){
        auto tags=obj(at(arr,i),"tags");
        auto title=cinema::clean(val(tags,"name"),100);
        if(title.empty())continue;
        auto normalized=club_key(title);
        if(std::find(seen.begin(),seen.end(),normalized)!=seen.end())continue;
        seen.push_back(normalized);
        out+=title;
        auto street=cinema::clean(val(tags,"addr:street"),100),number=cinema::clean(val(tags,"addr:housenumber"),16);
        if(!street.empty())out+=" | "+street+(number.empty()?"":" "+number);
        auto hours=cinema::clean(val(tags,"opening_hours"),100);
        if(!hours.empty())out+=" | horario publicado en mapa (sin verificar): "+hours;
        auto genre=cinema::clean(val(tags,"music_genre"),60);
        if(!genre.empty())out+=" | género musical en mapa: "+genre;
        out+="\n";
    }
    if(seen.empty())out+="No se encontraron establecimientos con esa etiqueta en esta consulta. No significa que no existan.";
    return out;
}
inline std::string venues(const std::string& requested){
    auto cat=category(requested);
    std::string city;
    {std::lock_guard<std::mutex> g(omdb::mutex());city=omdb::read_nvs("city",121);}
    if(city.empty())throw std::runtime_error("Indica primero la ciudad en la que estás, por ejemplo 'Estoy en Sevilla, España'.");
    static std::mutex guard;std::lock_guard<std::mutex> g(guard);
    static int64_t last=0,cache_time=0;
    static std::string cache_key,cache;
    const auto id=city+"|"+cat.value; auto now=esp_timer_get_time();
    if(cache_key==id&&now-cache_time<20LL*60*1000000&&!cache.empty())return cache;
    if(last&&now-last<60LL*1000000)throw std::runtime_error("Espera un minuto antes de otra consulta de ocio (límite de la fuente pública).");
    last=now;
    auto loc=geocode(city);
    auto data=get("https://overpass-api.de/api/interpreter?data="+cinema::url_encode(query(loc,cat)),24000,false);
    cache=render(data,loc,cat);cache_key=id;cache_time=esp_timer_get_time();
    return cache;
}
} // namespace leisure
} // namespace jarvis
