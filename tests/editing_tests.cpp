#include "radial/core.hpp"
#include "radial/io.hpp"
#include "radial/editing.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
int main(){int passed=0;auto check=[&](bool p,const char* m){if(!p)throw std::runtime_error(m);++passed;};auto close=[&](radial::Complex a,radial::Complex b,const char* m){check(std::abs(a-b)<1e-8*std::max(1.,std::abs(b)),m);};
    try{auto net=radial::validateNetwork(radial::exampleNetwork(0));auto original=net.dump();
        auto l=radial::editing::newLoad(net);check(l["id"]!="l1","id de nueva carga no colisiona");net["loads"].push_back(l);check(std::isfinite(radial::solveNetwork(net).sourcePower.real()),"nueva carga resoluble");
        auto bank=radial::editing::newBank(net);net["banks"].push_back(bank);auto fault=radial::editing::newFault(net);net["faults"].push_back(fault);check(std::isfinite(radial::solveNetwork(net).sourcePower.real()),"nuevos dispositivos resolubles");
        auto network=radial::validateNetwork(radial::exampleNetwork(0));auto copy=network.dump();auto eff=radial::editing::effective(network,2.,3.);check(network.dump()==copy,"los controles no mutan la red base");check(eff["demand_multiplier"]==2.,"demanda aplicada");
        for(auto& s:network["segments"]){for(auto p:{"a","b","c"})s["z"][p]={0.,0.};s["neutral_mode"]="ideal";}auto sol=radial::solveNetwork(network);auto doubled=radial::solveNetwork(radial::editing::effective(network,2.,1.));close(doubled.sourcePower,sol.sourcePower*2.,"demanda escala admitancias a tensión fija");
        auto off=radial::solveNetwork(radial::editing::effective(network,0.,1.));check(std::abs(off.sourcePower)<1e-7,"demanda nula abre cargas");
        network["banks"].push_back(radial::editing::newBank(network));auto c1=radial::solveNetwork(network),c2=radial::solveNetwork(radial::editing::effective(network,1.,2.));auto id=network["banks"][0]["id"].get<std::string>();close(c2.bankPowers.at(id),2.*c1.bankPowers.at(id),"capacidad escala susceptancia a tensión fija");
        close(radial::pairComplex(radial::editing::apparentPower(1000.,.8,false)),{800.,600.},"VA a PQ inductiva");close(radial::pairComplex(radial::editing::apparentPower(1000.,.8,true)),{800.,-600.},"VA a PQ capacitiva");
        check(std::abs(radial::editing::nominalVoltage(380.,"Y")-380./std::sqrt(3.))<1e-12,"nominal Y por rama");check(radial::editing::nominalVoltage(380.,"D")==380.,"nominal delta por rama");
        bool rejected=false;try{radial::editing::apparentPower(10.,1.2,false);}catch(const radial::NetworkError&){rejected=true;}check(rejected,"rechaza FP inválido");
        auto segment=radial::editing::newSegment(2);check(segment["from_bus"]==1&&segment["to_bus"]==2,"nuevo tramo radial");
        check(!original.empty(),"caso base disponible");std::cout<<"Edición: "<<passed<<" comprobaciones aprobadas\n";return 0;
    }catch(const std::exception& e){std::cerr<<"Fallo de edición: "<<e.what()<<'\n';return 1;}}
