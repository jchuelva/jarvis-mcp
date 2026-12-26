#include "jarvis_tools.h"
#include <cassert>
#include <iostream>
int main(){
    using namespace jarvis::sports_detail;
    const std::string a=R"({"team":{"id":"243","displayName":"Sevilla"},"stats":[{"name":"rank","value":4},{"name":"points","value":38},{"name":"gamesPlayed","value":20}]})";
    const std::string b=R"({"team":{"id":"244","displayName":"Real Betis"},"stats":[{"name":"rank","value":5},{"name":"points","value":37}]})";
    auto s=league_row(a);assert(s.name=="Sevilla FC"&&s.rank==4&&s.points=="38"&&s.detail=="20 PJ");
    std::string payload="{\"description\":\"entries \\\" \u007d\",\"children\":[{\"standings\":{\"entries\":["+a+","+b+"]}}],\"season\":{\"year\":2026}}";
    Field data("entries",'['),metadata("season",'{',true);int n=0;
    for(char c:payload){
        data.feed(c,[&](const auto& x){league_row(x);++n;});
        metadata.feed(c,[&](const auto& x){auto p=parse(x);assert(integer(obj(p.get(),"year"))==2026);});
    }
    assert(data.done()&&metadata.done()&&n==2);
    auto d=f1_row(R"({"position":"1","points":"208.5","wins":"5","Driver":{"driverId":"alonso","givenName":"Fernando","familyName":"Alonso"},"Constructors":[{"name":"Aston Martin"}]})",false);
    assert(d.points=="208.5"&&d.rank==1&&d.name=="Fernando Alonso");
    auto t=f1_row(R"({"position":"2","points":"333","wins":"4","Constructor":{"constructorId":"ferrari","name":"Ferrari"}})",true);
    assert(t.name=="Ferrari"&&t.points=="333");
    Field f("DriverStandings",'['),m("season",'"');
    int count=0;for(char c:std::string(R"({"MRData":{"StandingsTable":{"season":"2026","StandingsLists":[{"season":"2026","DriverStandings":[{"Driver":{"givenName":"A \" } ["}}]}]}}})")){
        f.feed(c,[&](const auto& raw){parse(raw);++count;});
        m.feed(c,[&](const auto& raw){check_f1_year(raw,2026);});
    }
    assert(f.done()&&m.done()&&count==1);
    auto r=race_row(R"({"season":"2027","round":"1","date":"2027-07-11","time":"13:00:00Z","raceName":"British Grand Prix","Circuit":{"Location":{"country":"UK"}}})",2027);
    assert(date_text(r.when,false,r.timed)=="11/07/2027 15:00");
    assert(upcoming(r,timestamp("2027-07-10T00:00Z")));
    assert(!upcoming(r,timestamp("2027-07-12T00:00Z")));
    auto no=race_row(R"({"season":"2027","round":"2","date":"2027-01-11","raceName":"Example"})",2027);
    assert(!no.timed&&date_text(no.when,false,false)=="11/01/2027");
    Field trunc("entries",'[');for(char c:std::string("{\"entries\":[{"))trunc.feed(c,[](auto&){assert(false);});assert(!trunc.done());
    bool rejected=false;try{league_row(R"({"team":{"displayName":"Sevilla","id":"243"},"stats":[]})");}catch(...){rejected=true;}assert(rejected);
    std::vector<Standing> rows={{2,"b","Betis","20",""},{1,"a","Sevilla","21",""}};
    verify_table(rows,2,2,true);assert(rows[0].name=="Sevilla");
    assert(league_url(2026).find("season=2026")!=std::string::npos);
    assert(f1_url(2026,"races").find("/2026/races/")!=std::string::npos);
    std::cout<<"Sports parser, points, standings and calendar tests passed\n";
}
