#include "jarvis_tools.h"
#include <cassert>
#include <cmath>
#include <iostream>
int main(){
    using namespace jarvis;
    auto p=sports_detail::parse(R"({"id":"tt0062622","primaryTitle":"2001: A Space Odyssey","startYear":1968,"type":"movie","rating":{"aggregateRating":8.3,"voteCount":123}})");
    assert(cinema::film(p.get()).find("8.3/10")!=std::string::npos);
    assert(cinema::url_encode("Cine español")=="Cine%20espa%C3%B1ol");
    assert(cinema::history("registrar","Prueba",2020,"pelicula",8).find("Guardado")!=std::string::npos);
    assert(cinema::history("listar","",0,"pelicula",0).find("Prueba")!=std::string::npos);
    assert(cinema::history("registrar","Prueba",2020,"pelicula",9).find("9/10")!=std::string::npos);
    assert(cinema::history("borrar","Prueba",2020,"pelicula",0).find("Eliminado")!=std::string::npos);
    assert(cinema::history("listar","",0,"pelicula",0)=="Historial vacío.");
    jarvis_alarms::timer(3,"Prueba");
    assert(!jarvis_alarms::tick());
    fake_timer_us=3000000;assert(jarvis_alarms::tick());assert(!jarvis_alarms::tick());
    fake_timer_us=7000000;assert(jarvis_alarms::tick());
    fake_timer_us=11000000;assert(jarvis_alarms::tick());assert(!jarvis_alarms::tick());
    auto utc=jarvis_clock::civil_days(2026,12,26)*86400+10*3600;
    assert(jarvis_alarms::next_minute(utc,12*60)*60==utc+3600);
    jarvis_voice::Filter filter;std::vector<int16_t> pcm(24000);
    for(size_t i=0;i<pcm.size();i++)pcm[i]=static_cast<int16_t>(12000*std::sin(2*3.141592653589793*440*i/24000));
    auto original=pcm;filter.process(pcm,24000,1);assert(pcm.size()==original.size()&&pcm!=original);
    // Compare spectral peak in downshifted region to original tone.
    auto energy=[&](int hz){double a=0,b=0;for(size_t i=4000;i<pcm.size();i++){double t=2*3.141592653589793*hz*i/24000;a+=pcm[i]*std::sin(t);b+=pcm[i]*std::cos(t);}return a*a+b*b;};
    double low=0;for(int f=365;f<=420;f++)low=std::max(low,energy(f));
    assert(low>energy(440));
    filter.process(original,24000,0);
    std::cout<<"v0.10: cine, historial, alarma/temporizador, voz grave: pruebas OK\n";
}
