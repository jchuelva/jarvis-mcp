#include "../../firmware/jarvis_inventory.h"
#include <cassert>
#include <iostream>
using namespace jarvis::inventory;
int main(){
    const std::string fixture="Interruptor Ámbar\tSala ejemplo\tLuz\nEnchufe Demo\tSala ejemplo\tEnchufe\nSensor X\tSin habitación asignada\tOtros\n";
    assert(lookup_data(fixture,"ambar").find("Interruptor Ámbar")!=std::string::npos);
    assert(lookup_data(fixture,"SALA EJEMPLO").find("2 coincidencias de 3")!=std::string::npos);
    assert(lookup_data(fixture,"todos").find("3 coincidencias de 3")!=std::string::npos);
    assert(lookup_data(fixture,"sin habitacion").find("Sensor X")!=std::string::npos);
    assert(lookup_data(fixture,"desconocido").find("No hay coincidencias")!=std::string::npos);
    assert(lookup_data(fixture,"encender").find("no se ha accionado nada")!=std::string::npos);
    assert(lookup_data("","todos").find("No hay inventario cargado")!=std::string::npos);
    try{lookup_data("corrupto","todos");assert(false);}catch(const std::runtime_error&){}
    assert(lookup("todos").find("No hay inventario cargado")!=std::string::npos);
    std::cout<<"Inventory: name, accent, room, all, no match, no action, empty and invalid slot OK\n";
}
