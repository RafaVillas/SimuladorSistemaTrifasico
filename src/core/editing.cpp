#include "radial/editing.hpp"
#include <cmath>
#include <algorithm>
namespace radial::editing {
std::string uniqueId(const Json& devices, const std::string& prefix) {
    for(int i=1;;++i) { auto id=prefix+std::to_string(i); bool found=false;
        for(const auto& d:devices) if(d.value("id","")==id) found=true;
        if(!found) return id;
    }
}
double nominalVoltage(double v, const std::string& kind) {
    return kind=="Y"||kind=="LN" ? v/std::sqrt(3.) : v;
}
Json apparentPower(double va, double pf, bool capacitive) {
    if(va<0||pf<0||pf>1||!std::isfinite(va)||!std::isfinite(pf))
        throw NetworkError("VA y FP nominales incompatibles.");
    return Json::array({va*pf, (capacitive?-1.:1.)*va*std::sqrt(std::max(0.,1.-pf*pf))});
}
Json newLoad(const Json& n) {
    auto id=uniqueId(n.at("loads"),"l");
    return {{"id",id},{"name","Carga "+id},{"bus",n.at("segments").size()},{"kind","Y"},
        {"enabled",true},{"neutral",n.value("conductors",4)==4?"bus":"floating"},{"phases","a"},
        {"model","Z"},{"z",{{"a",{12.,8.}},{"b",{12.,8.}},{"c",{12.,8.}}}},
        {"pq",{{"a",{2000.,1000.}},{"b",{2000.,1000.}},{"c",{2000.,1000.}}}},
        {"v_nom",nominalVoltage(n.at("source").at("v_ll"),"Y")},{"multiplier",1.}};
}
Json newBank(const Json& n) {
    auto id=uniqueId(n.at("banks"),"c");
    return {{"id",id},{"name","Banco "+id},{"bus",n.at("segments").size()},{"connection","Y"},
        {"neutral",n.value("conductors",4)==4?"bus":"floating"},{"enabled",true},{"mode","uf"},
        {"value",50.},{"v_nom_ll",n.at("source").at("v_ll")},{"multiplier",1.}};
}
Json newFault(const Json& n) {
    auto id=uniqueId(n.value("faults",Json::array()),"f");
    return {{"id",id},{"name","Falla "+id},{"bus",n.at("segments").size()},{"kind","LG"},
            {"phases","a"},{"enabled",true},{"z",{.1,0.}}};
}
Json newSegment(int i) {
    return {{"id","s"+std::to_string(i)},{"name","Tramo "+std::to_string(i)},
        {"from_bus",i-1},{"to_bus",i},{"length_km",.1},{"impedance_unit","ohm/km"},
        {"z",{{"a",{.3,.2}},{"b",{.3,.2}},{"c",{.3,.2}}}},
        {"neutral_mode","finite"},{"neutral_z",{.5,.2}}};
}
Json effective(const Json& n,double demand,double capacitors) {
    auto result=n;
    result["demand_multiplier"]=n.value("demand_multiplier",1.)*demand;
    for(auto& bank: result["banks"]) bank["multiplier"]=bank.value("multiplier",1.)*capacitors;
    return result;
}
}
