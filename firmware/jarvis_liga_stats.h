#pragma once
// Football-data.co.uk SP1 observed completed-match CSV. Bounded streaming,
// no credentials, no betting-odds parsing, no missing statistic treated as zero.
#include <array>
#include <cstring>
#include <map>
#include <limits>
namespace jarvis::liga_detail {
enum Metric {Goals,Corners,Fouls,Shots,OnTarget,Yellow,Red,MetricCount};
inline constexpr const char* labels[]={"goles","córners","faltas cometidas","tiros","tiros a puerta","amarillas","rojas"};
inline constexpr const char* home_cols[]={"FTHG","HC","HF","HS","HST","HY","HR"};
inline constexpr const char* away_cols[]={"FTAG","AC","AF","AS","AST","AY","AR"};
inline std::string trim(std::string s){
    auto a=s.find_first_not_of(" \t\r\n");if(a==std::string::npos)return {};
    return s.substr(a,s.find_last_not_of(" \t\r\n")-a+1);
}
inline std::vector<std::string> csv(const std::string& line){
    std::vector<std::string> out;std::string cell;bool quoted=false;
    for(size_t i=0;i<line.size();++i){
        char c=line[i];
        if(c=='"'){
            if(quoted&&i+1<line.size()&&line[i+1]=='"'){cell+='"';++i;}
            else quoted=!quoted;
        }else if(c==','&&!quoted){out.push_back(trim(cell));cell.clear();}
        else cell+=c;
    }
    if(quoted)throw std::runtime_error("Fila CSV incompleta.");
    out.push_back(trim(cell));return out;
}
inline int num(const std::string& s){
    if(s.empty()||s.size()>3)return -1;
    for(char c:s)if(c<'0'||c>'9')return -1;
    return std::stoi(s);
}
inline int date(const std::string& s,int season){
    int d=0,m=0,y=0;char tail=0;
    if(std::sscanf(s.c_str(),"%d/%d/%d%c",&d,&m,&y,&tail)!=3)return -1;
    if(y<100)y+=2000;
    if(y<2000||y>2100||m<1||m>12||d<1||d>31)return -1;
    char b[48];std::snprintf(b,sizeof(b),"%04d-%02d-%02dT12:00Z",y,m,d);
    if((y!=season&&y!=season+1)||football_detail::timestamp(b)<0)return -1;
    return y*10000+m*100+d;
}
inline std::string date_label(int d){
    char b[24];std::snprintf(b,sizeof(b),"%02d/%02d/%04d",d%100,d/100%100,d/10000);return b;
}
inline std::string normal(std::string s){
    const std::pair<const char*,const char*> replacements[]={{"á","a"},{"é","e"},{"í","i"},{"ó","o"},{"ú","u"},{"ü","u"},{"ñ","n"},{"Á","a"},{"É","e"},{"Í","i"},{"Ó","o"},{"Ú","u"},{"Ñ","n"}};
    for(auto& x:replacements){size_t i=0;while((i=s.find(x.first,i))!=std::string::npos){s.replace(i,std::strlen(x.first),x.second);++i;}}
    std::string out;for(unsigned char c:s)if(std::isalnum(c))out+=static_cast<char>(std::tolower(c));return out;
}
inline std::string canonical(const std::string& name){
    auto s=normal(name);
    static const std::pair<const char*,const char*> aliases[]={
        {"sevillafc","sevilla"},{"realbetis","betis"},{"betisbalompie","betis"},{"realbetisbalompie","betis"},
        {"athleticclub","athbilbao"},{"athleticbilbao","athbilbao"},{"athletic","athbilbao"},{"bilbao","athbilbao"},
        {"atleticodemadrid","athmadrid"},{"atleticomadrid","athmadrid"},{"atletico","athmadrid"},
        {"fcbarcelona","barcelona"},{"barca","barcelona"},{"realmadridcf","realmadrid"},
        {"realsociedad","sociedad"},{"celta","celta"},{"celtavigo","celta"},{"rccelta","celta"},
        {"rcdespanyol","espanol"},{"espanyol","espanol"},{"deportivoalaves","alaves"},
        {"realoviedo","oviedo"},{"unionsportivalaspalmas","laspalmas"},{"udlaspalmas","laspalmas"},
        {"rayovallecano","vallecano"},{"rayo","vallecano"},{"osasuna","osasuna"},{"caosasuna","osasuna"},
        {"realvalladolid","valladolid"},{"realmallorca","mallorca"},{"rcdmallorca","mallorca"},
        {"villarrealcf","villarreal"},{"gironafc","girona"},{"valenciacf","valencia"},{"getafecf","getafe"},
        {"elchecf","elche"},{"levanteud","levante"},{"deportivo","lacoruna"},{"deportivolacoruna","lacoruna"}
    };
    for(auto& a:aliases)if(s==a.first)return a.second;
    return s;
}
struct Match{
    int date=0;uint8_t home=0,away=0;
    std::array<int16_t,MetricCount> h{},a{};
};
struct Table{
    int year;std::vector<std::string> teams;std::vector<Match> matches;std::vector<std::string> header;
    std::map<std::string,size_t> cols;
    explicit Table(int y):year(y){matches.reserve(390);teams.reserve(20);}
    int find_team(const std::string& s)const{
        auto key=canonical(s);for(size_t i=0;i<teams.size();++i)if(canonical(teams[i])==key)return static_cast<int>(i);
        throw std::runtime_error("Equipo no encontrado en la temporada. Indica el nombre completo.");
    }
    uint8_t add_team(const std::string& s){
        if(s.empty()||s.size()>50)throw std::runtime_error("Equipo inválido en la fuente.");
        for(unsigned i=0;i<teams.size();++i)if(teams[i]==s)return static_cast<uint8_t>(i);
        if(teams.size()>=24)throw std::runtime_error("Demasiados equipos en la tabla de Liga.");
        teams.push_back(s);return static_cast<uint8_t>(teams.size()-1);
    }
    void row(std::string line){
        if(trim(line).empty())return;
        if(header.empty()){
            if(line.rfind("\xef\xbb\xbf",0)==0)line.erase(0,3);
            header=csv(line);for(size_t i=0;i<header.size();++i)cols.emplace(header[i],i);
            for(auto s:{"Div","Date","HomeTeam","AwayTeam","FTHG","FTAG"})
                if(!cols.count(s))throw std::runtime_error("La fuente no contiene columnas de resultados.");
            return;
        }
        auto cells=csv(line);
        auto field=[&](const char* k)->std::string{auto it=cols.find(k);return it!=cols.end()&&it->second<cells.size()?cells[it->second]:"";};
        if(field("Div").empty())return;
        if(field("Div")!="SP1")throw std::runtime_error("La fuente no corresponde a Primera División.");
        Match m;m.date=date(field("Date"),year);if(m.date<0)throw std::runtime_error("Fecha de partido inválida.");
        for(int i=0;i<MetricCount;++i){m.h[i]=num(field(home_cols[i]));m.a[i]=num(field(away_cols[i]));}
        if(m.h[Goals]<0||m.a[Goals]<0)return; // only completed games
        m.home=add_team(field("HomeTeam"));m.away=add_team(field("AwayTeam"));
        if(m.home==m.away||matches.size()>=400)throw std::runtime_error("Partido de Liga inválido.");
        for(auto& x:matches)if(x.home==m.home&&x.away==m.away)throw std::runtime_error("Partido duplicado en temporada.");
        matches.push_back(m);
    }
    void finish(){
        if(matches.empty()||teams.size()>20)throw std::runtime_error("No hay resultados válidos de esa temporada.");
        std::sort(matches.begin(),matches.end(),[](auto& a,auto& b){return a.date>b.date;});
    }
};
inline std::string url(int y){
    if(y<2000||y>2099)throw std::runtime_error("Temporada disponible desde 2000.");
    char code[8];std::snprintf(code,sizeof(code),"%02d%02d",y%100,(y+1)%100);
    return std::string("https://www.football-data.co.uk/mmz4281/")+code+"/SP1.csv";
}
inline Table fetch(int y){
    y=sports_detail::season(y,true);Table table(y);
    auto http=Board::GetInstance().GetNetwork()->CreateHttp(3);
    if(!http)throw std::runtime_error("Sin conexión a estadísticas.");
    http->SetTimeout(3500);http->SetHeader("Accept-Encoding","identity");
    auto deadline=esp_timer_get_time()+12000000;
    if(!http->Open("GET",url(y)))throw std::runtime_error("Fuente de resultados no disponible.");
    try{
        if(http->GetStatusCode()!=200)throw std::runtime_error("Temporada no disponible en Football-Data.");
        char buf[1024];std::string line;size_t total=0;bool complete=false;
        while(total<1024*1024&&esp_timer_get_time()<deadline){
            int n=http->Read(buf,sizeof(buf));if(n<0)throw std::runtime_error("Error leyendo resultados.");
            if(!n){complete=true;break;}
            total+=static_cast<size_t>(n);
            for(int i=0;i<n;++i){
                if(buf[i]=='\n'){table.row(std::move(line));line.clear();}
                else {if(line.size()>=8192)throw std::runtime_error("Fila demasiado grande.");line+=buf[i];}
            }
        }
        if(!complete)throw std::runtime_error("Datos de Liga incompletos.");
        if(!line.empty())table.row(std::move(line));
        table.finish();
    }catch(...){http->Close();throw;}
    http->Close();return table;
}
inline std::string source(const Table& t){return "Football-Data.co.uk, Primera División "+std::to_string(t.year)+"/"+std::to_string(t.year+1)+", resultados publicados hasta "+date_label(t.matches.front().date)+". No incluye datos en directo. ";}
inline std::string dec(double v){char b[32];std::snprintf(b,sizeof(b),"%.2f",v);return b;}
struct Sum{
    int value=0,n=0;
    void add(int v){if(v>=0){value+=v;++n;}}
    double mean()const{return n?static_cast<double>(value)/n:0;}
    std::string format()const{return n?std::to_string(value)+" total, "+dec(mean())+"/partido ("+std::to_string(n)+" partidos con dato)":"sin dato";}
};
struct Aggregate {
    std::array<Sum,MetricCount> own,opp;
    int games=0,win=0,draw=0,loss=0;
};
inline Aggregate aggregate(const Table& t,int team,int last,const std::string& venue){
    if(venue!="todos"&&venue!="casa"&&venue!="fuera")throw std::runtime_error("Ámbito: todos, casa o fuera.");
    Aggregate a;
    for(auto& m:t.matches){
        bool home=m.home==team,away=m.away==team;
        if(!(home||away)||(venue=="casa"&&!home)||(venue=="fuera"&&!away))continue;
        if(last>0&&a.games>=last)break;
        auto& us=home?m.h:m.a;auto& them=home?m.a:m.h;
        ++a.games;if(us[Goals]>them[Goals])++a.win;else if(us[Goals]==them[Goals])++a.draw;else ++a.loss;
        for(int i=0;i<MetricCount;++i){a.own[i].add(us[i]);a.opp[i].add(them[i]);}
    }
    return a;
}
inline std::string stats(const Table& t,int team,int last,const std::string& venue){
    auto a=aggregate(t,team,last,venue);
    if(!a.games)throw std::runtime_error("No hay partidos para ese filtro.");
    std::string s=t.teams[team]+" ("+venue+"), "+std::to_string(a.games)+" partidos: "+
        std::to_string(a.win)+" ganados, "+std::to_string(a.draw)+" empatados, "+std::to_string(a.loss)+" perdidos.\n";
    for(int i=0;i<MetricCount;++i)s+=std::string(labels[i])+": "+a.own[i].format()+"; rival: "+a.opp[i].format()+"\n";
    s+="Faltas del rival como indicador de faltas recibidas por el equipo (no recuento individual).\n";
    return s;
}
inline std::string result_line(const Table& t,const Match& m,bool detailed){
    std::string s=date_label(m.date)+" "+t.teams[m.home]+" "+std::to_string(m.h[Goals])+"-"+std::to_string(m.a[Goals])+" "+t.teams[m.away];
    if(detailed){for(int i=1;i<MetricCount;++i)if(m.h[i]>=0&&m.a[i]>=0)s+="; "+std::string(labels[i])+" "+std::to_string(m.h[i])+"-"+std::to_string(m.a[i]);}
    return s+"\n";
}
inline std::string results(const Table& t,const std::string& team,const std::string& rival,int count){
    int a=team=="todos"?-1:t.find_team(team);int b=rival.empty()||rival=="ninguno"?-1:t.find_team(rival);
    std::string s=source(t)+"Marcadores finales; estadísticas local-visitante.\n";int n=0;
    for(auto& m:t.matches){
        if(a>=0&&m.home!=a&&m.away!=a)continue;
        if(b>=0&&m.home!=b&&m.away!=b)continue;
        s+=result_line(t,m,a>=0);
        if(++n>=count)break;
    }
    if(!n)s+="Sin partidos publicados para esos equipos en esa temporada.";
    return s;
}
inline std::pair<int,bool> metric(const std::string& k){
    auto s=normal(k);if(s=="faltasrecibidas")return {Fouls,true};
    if(s=="corners"||s=="cornersafavor"||s=="saquesdeesquina")return {Corners,false};
    if(s=="faltas"||s=="faltascometidas")return {Fouls,false};
    if(s=="tiros"||s=="disparos")return {Shots,false};
    if(s=="tirosapuerta"||s=="disparosapuerta")return {OnTarget,false};
    if(s=="goles")return {Goals,false};
    if(s=="amarillas")return {Yellow,false};
    if(s=="rojas")return {Red,false};
    throw std::runtime_error("Métrica no disponible.");
}
inline std::string ranking(const Table& t,const std::string& key,int last,const std::string& venue,const std::string& order){
    auto [id,opp]=metric(key);
    if(order!="media"&&order!="total")throw std::runtime_error("Orden: media o total.");
    struct R{int team;Sum sum;};std::vector<R> rows;
    for(unsigned i=0;i<t.teams.size();++i){auto a=aggregate(t,i,last,venue);auto s=opp?a.opp[id]:a.own[id];if(s.n)rows.push_back({static_cast<int>(i),s});}
    std::sort(rows.begin(),rows.end(),[&](auto& a,auto& b){return order=="media"?a.sum.mean()>b.sum.mean():a.sum.value>b.sum.value;});
    if(rows.empty())throw std::runtime_error("Esa estadística no está publicada.");
    std::string out=source(t)+"Ranking por "+order+" de "+(opp?"faltas de los rivales (indicador de recibidas)":std::string(labels[id]))+". Ámbito "+venue+".\n";
    for(size_t i=0;i<rows.size();++i)out+=std::to_string(i+1)+". "+t.teams[rows[i].team]+": "+rows[i].sum.format()+"\n";
    return out;
}
inline std::array<double,3> poisson(double home,double away){
    std::array<double,3> p{};double ph=std::exp(-home);
    for(int i=0;i<25;++i){
        double pa=std::exp(-away);
        for(int j=0;j<25;++j){p[i>j?0:i==j?1:2]+=ph*pa;pa*=away/(j+1);}
        ph*=home/(i+1);
    }
    return p;
}
inline std::string forecast(const Table& t,int h,int a,int last){
    if(h==a)throw std::runtime_error("Indica dos equipos distintos.");
    auto home=aggregate(t,h,last,"casa"),away=aggregate(t,a,last,"fuera");
    std::string out=source(t)+"Comparación como local "+t.teams[h]+" y visitante "+t.teams[a]+". Modelo orientativo, sin cuotas, bajas ni alineaciones, no garantiza resultados.\n";
    for(int i=0;i<MetricCount;++i){
        if(home.own[i].n>=3&&away.opp[i].n>=3&&away.own[i].n>=3&&home.opp[i].n>=3){
            double x=(home.own[i].mean()+away.opp[i].mean())/2,y=(away.own[i].mean()+home.opp[i].mean())/2;
            out+=std::string(labels[i])+": estimación local "+dec(x)+", visitante "+dec(y)+", total "+dec(x+y)+".\n";
            if(i==Goals&&home.games>=5&&away.games>=5){auto p=poisson(x,y);out+="Modelo Poisson básico no calibrado 1/X/2: "+dec(p[0]*100)+"% / "+dec(p[1]*100)+"% / "+dec(p[2]*100)+"%.\n";}
        }
    }
    out+="Muestra: "+std::to_string(home.games)+" partidos en casa y "+std::to_string(away.games)+" fuera. Si hay poca muestra no hagas una predicción tajante.";
    return out;
}
} // namespace jarvis::liga_detail
