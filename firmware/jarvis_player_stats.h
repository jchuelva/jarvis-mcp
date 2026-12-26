#pragma once
namespace jarvis {
namespace players {
using namespace sports_detail;
inline void check_season(const std::string& raw,int year){
    auto p=parse(raw);if(integer(obj(p.get(),"year"))!=year)throw std::runtime_error("La fuente no tiene la temporada solicitada.");
}
inline std::string scorers(int year){
    year=season(year,true);
    Field rows("leaders",'['),meta("season",'{',true);
    std::string result;int n=0;
    fetch("https://site.api.espn.com/apis/site/v2/sports/soccer/esp.1/statistics",rows,meta,[&](const std::string& raw){
        auto p=parse(raw);auto a=obj(p.get(),"athlete");auto name=val(a,"displayName"),team=label(obj(a,"team")),goals=number(obj(p.get(),"value"));
        auto display=val(p.get(),"displayValue");
        // Verify that the first category actually contains goals, not assists etc.
        if(display.find("Goals:")==std::string::npos)throw std::runtime_error("No se pudo identificar la lista de goleadores.");
        if(!name.empty()&&!goals.empty()&&n<20){result+=std::to_string(++n)+". "+name+" "+team+" "+goals+" goles\n";}
    },[&](const std::string& raw){check_season(raw,year);});
    if(!n)throw std::runtime_error("No hay goleadores disponibles.");
    return "ESPN, máximos goleadores de LaLiga "+std::to_string(year)+"/"+std::to_string(year+1)+":\n"+result;
}
inline std::string club_id(int year,const std::string& club){
    Field rows("entries",'['),meta("season",'{',true);
    std::string id;
    fetch(league_url(year),rows,meta,[&](const std::string& raw){
        auto p=parse(raw);auto t=obj(p.get(),"team");
        auto wanted=liga_detail::canonical(club);
        for(auto k:{"displayName","shortDisplayName","name","abbreviation"}){
            auto label=val(t,k);
            if(!label.empty()&&liga_detail::canonical(label)==wanted)id=val(t,"id");
        }
    },[&](const std::string& raw){check_season(raw,year);});
    if(id.empty()||id.size()>8||id.find_first_not_of("0123456789")!=std::string::npos)throw std::runtime_error("Equipo no localizado en ESPN.");
    return id;
}
inline std::string team_players(int year,const std::string& club,const std::string& metric){
    year=season(year,true);
    std::string field;
    if(metric=="goles")field="totalGoals";
    else if(metric=="asistencias")field="goalAssists";
    else if(metric=="tiros")field="totalShots";
    else if(metric=="tiros a puerta")field="shotsOnTarget";
    else if(metric=="faltas cometidas")field="foulsCommitted";
    else if(metric=="faltas recibidas")field="foulsSuffered";
    else throw std::runtime_error("Métricas: goles, asistencias, tiros, tiros a puerta, faltas cometidas, faltas recibidas.");
    auto id=club_id(year,club);
    Field rows("athletes",'[',true),meta("season",'{',true);
    struct Row{std::string name;double value;};std::vector<Row> list;
    fetch("https://site.api.espn.com/apis/site/v2/sports/soccer/esp.1/teams/"+id+"/roster?season="+std::to_string(year),rows,meta,[&](const std::string& raw){
        auto p=parse(raw);auto a=p.get();auto name=val(a,"displayName");
        auto cats=obj(obj(obj(a,"statistics"),"splits"),"categories");
        for(int i=0;i<cJSON_GetArraySize(cats);++i){
            auto x=stat(at(cats,i),field);auto v=number(x);
            if(!name.empty()&&!v.empty()&&list.size()<60){list.push_back({name,std::stod(v)});break;}
        }
    },[&](const std::string& raw){check_season(raw,year);});
    if(list.empty())throw std::runtime_error("ESPN no ofrece esta estadística individual.");
    std::sort(list.begin(),list.end(),[](auto& a,auto& b){return a.value>b.value;});
    std::string r="ESPN, "+club+", "+metric+", temporada "+std::to_string(year)+"/"+std::to_string(year+1)+". Totales publicados por jugador, no medias.\n";
    for(size_t i=0;i<std::min<size_t>(15,list.size());++i)r+=std::to_string(i+1)+". "+list[i].name+": "+liga_detail::dec(list[i].value)+"\n";
    return r;
}
}
}
