#include "jarvis_tools.h"
#include <iostream>
#include <cassert>
int main(){
    using namespace jarvis::football_detail;
    auto now=timestamp("2026-12-25T20:00Z");
    assert(now>0);
    assert(timestamp("2026-02-30T18:00Z")==-1);
    assert(timestamp("2026-12-25T20:00:00.000Z")==now);
    assert(date_text(timestamp("2027-01-04T20:00Z"),false,true)=="04/01/2027 21:00");
    assert(date_text(timestamp("2027-07-04T20:00Z"),false,true)=="04/07/2027 22:00");
    assert(madrid_offset(timestamp("2027-03-28T00:59Z"))==3600);
    assert(madrid_offset(timestamp("2027-03-28T01:00Z"))==7200);
    assert(madrid_offset(timestamp("2027-10-31T00:59Z"))==7200);
    assert(madrid_offset(timestamp("2027-10-31T01:00Z"))==3600);
    std::string event=R"({"id":"123","date":"2027-01-04T20:00Z","timeValid":true,"league":{"name":"Spanish LALIGA"},"name":"escaped [} \" string","competitions":[{"status":{"type":{"state":"pre","name":"STATUS_SCHEDULED","completed":false}},"competitors":[{"homeAway":"away","team":{"id":"243","displayName":"Sevilla"}},{"homeAway":"home","team":{"id":"244","displayName":"Real Betis"}}]}]})";
    Fixture f{};
    assert(read_fixture(event,"243",false,now,f));
    assert(f.home=="Real Betis"&&f.away=="Sevilla FC"&&f.league=="LaLiga"&&f.time_valid);
    assert(!read_fixture(event,"164",false,now,f));
    auto unknown=event;unknown.replace(unknown.find("true"),4,"false");
    assert(read_fixture(unknown,"244",false,now,f)&&!f.time_valid);
    auto post=event;post.replace(post.find("STATUS_SCHEDULED"),16,"STATUS_POSTPONED");
    assert(!read_fixture(post,"243",false,now,f));
    auto past=event;past.replace(past.find("2027-01-04"),10,"2026-12-20");
    assert(!read_fixture(past,"243",false,now,f));
    std::string payload="{\"other\":{\"events\":[{\"id\":\"wrong\"}]},\"escaped\":\"events\",\"events\" : [ "+event+", "+unknown+" ],\"trailing\":true}";
    Events reader;int matches=0;
    for(char c:payload)reader.feed(c,[&](auto& piece){Fixture x{};assert(read_fixture(piece,"243",false,now,x));++matches;});
    assert(reader.done()&&matches==2);
    Events empty;for(char c:std::string("{\"events\": []}"))empty.feed(c,[&](auto&){assert(false);});
    assert(empty.done());
    Events truncated;for(char c:std::string("{\"events\": [ {"))truncated.feed(c,[&](auto&){assert(false);});
    assert(!truncated.done());
    assert(query("243",false,now).find("all/teams/243/schedule?fixture=true")!=std::string::npos);
    assert(query("",true,now).find("20261225-20270108")!=std::string::npos);
    assert(jarvis::news("Fuengirola").find("A & B")!=std::string::npos);
    assert(jarvis::weather("Sevilla").find("temperature_2m")!=std::string::npos);
    jarvis::RegisterTools();
    std::cout<<"All calendar parser, Madrid timezone and prior MCP tests passed\n";
}
