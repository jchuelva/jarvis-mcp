#include "jarvis_tools.h"
#include <cassert>
#include <iostream>
int main(){
 assert(jarvis::field("<title><![CDATA[El tiempo]]></title>","title")=="El tiempo");
 assert(jarvis::field("<title>A &amp; B</title>","title")=="A & B");
 assert(jarvis::news("Fuengirola").find("A & B - Medio")!=std::string::npos);
 assert(jarvis::weather("Sevilla").find("temperature_2m")!=std::string::npos);
 bool rejected=false;try{jarvis::weather("Barcelona");}catch(...){rejected=true;}assert(rejected);
 jarvis::RegisterTools(); std::cout<<"Pruebas de lógica y compilación con simulación: OK\n";
}
