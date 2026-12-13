#include "radial/io.hpp"
#include <cmath>
#include <array>

namespace radial {
namespace {
Json source(double vll = 380.) {
    Json result{{"v_ll",vll},{"frequency_hz",50.},{"sequence","abc"},
                {"angle_deg",0.},{"unbalanced",false},{"phases",Json::object()},{"z",Json::object()}};
    int index = 0;
    const std::array<double,3> angles{0.,-120.,120.};
    for (const auto& p : {"a","b","c"}) {
        result["phases"][p] = {{"magnitude_v",vll/std::sqrt(3.)},{"angle_deg",angles[index++]}};
        result["z"][p] = Json::array({0.,0.});
    }
    return result;
}
Json segment(int index, double length=.2, Complex z={.15,.12}, Complex neutral={.2,.1},
             const std::string& unit="ohm", const std::string& mode="finite") {
    Json result{{"id","s"+std::to_string(index)},{"name","Tramo "+std::to_string(index)},
                {"from_bus",index-1},{"to_bus",index},{"length_km",length},
                {"impedance_unit",unit},{"z",Json::object()}, {"neutral_mode",mode},
                {"neutral_z",Json::array({neutral.real(),neutral.imag()})}};
    for (const auto& p : {"a","b","c"}) result["z"][p] = Json::array({z.real(),z.imag()});
    return result;
}
Json load(const std::string& id,int bus,const std::string& kind="Y",Complex z={10.,6.},
          const std::string& neutral="bus",const std::string& phases="a",const std::string& name="") {
    Json result{{"id",id},{"name",name.empty()?id:name},{"bus",bus},{"kind",kind},
                {"enabled",true},{"neutral",neutral},{"phases",phases},{"model","Z"},
                {"z",Json::object()},{"pq",Json::object()},{"branch_multipliers",Json::object()},
                {"v_nom",(kind=="Y"||kind=="LN")?380/std::sqrt(3.):380.},{"multiplier",1.}};
    const auto keys = kind=="Y" ? std::vector<std::string>{"a","b","c"} :
                      kind=="D" ? std::vector<std::string>{"ab","bc","ca"} : std::vector<std::string>{phases};
    for(const auto& p:keys) {
        result["z"][p] = Json::array({z.real(),z.imag()});
        result["pq"][p] = Json::array({1000.,500.});
        result["branch_multipliers"][p] = 1.;
    }
    return result;
}
Json base(const std::string& name,const std::string& description,int conductors=4,double vll=380.) {
    return Json{{"schema_version",2},{"name",name},
                {"description",description+" Valores didácticos; no son datos medidos."},
                {"source",source(vll)},{"conductors",conductors},{"demand_multiplier",1.},
                {"earth_return_z",Json::array({0.,0.})},
                {"segments",Json::array()},{"loads",Json::array()},{"banks",Json::array()},
                {"faults",Json::array()},{"observations",Json::array()}};
}
}

std::vector<std::pair<std::string,Json>> exampleNetworks() {
    std::vector<std::pair<std::string,Json>> cases;
    auto add=[&](const Json& n){cases.emplace_back(n.at("name").get<std::string>(),n);};

    auto n=base("1 · Estrella balanceada","Una carga Y balanceada con línea serie no nula.");
    n["segments"]={segment(1)};
    n["loads"]={load("l1",1,"Y",{10.,6.},"bus","a","Carga Y balanceada")};
    n["observations"]={"Ia=Ea/(Zlínea+ZY) en este caso balanceado.","Vab=Va−Vb; las magnitudes √3 y los 30° sólo se afirman tras verificar balance."};
    add(n);

    auto y=base("2 · Equivalencia Y","Y balanceada equivalente a la variante Δ con ZΔ=3ZY.");
    y["segments"]={segment(1,.2,{.2,.1},{.2,.1},"ohm","ideal")};
    y["loads"]={load("l1",1,"Y",{20.,15.},"bus","a","Y: 20+j15 Ω por rama")};
    y["observations"]={"Guarda una comparación y cambia a Δ: coinciden tensiones de barras y corrientes de línea.","Las corrientes de rama Δ son distintas de las corrientes de línea."};
    add(y);
    auto delta=y;
    delta["name"]="2 · Equivalencia Δ";
    delta["description"]="Misma red, ZΔ=3ZY. Valores didácticos; no son datos medidos.";
    delta["loads"]={load("l1",1,"D",{60.,45.},"bus","a","Δ: 60+j45 Ω por rama")};
    add(delta);

    n=base("3 · Demanda distribuida · 12 kV","Tres tramos y cargas PQ nominales convertidas a impedancias constantes.",4,12000.);
    const std::array<double,3> lengths{.6,.8,1.};
    const std::array<Complex,3> powers{Complex{80000.,35000.},Complex{110000.,60000.},Complex{140000.,70000.}};
    for(int k=1;k<=3;++k) {
        n["segments"].push_back(segment(k,lengths[k-1],{.4,.35},{.65,.35},"ohm/km"));
        auto l=load("l"+std::to_string(k),k,"Y",{10.,6.},"bus","a","Carga de barra "+std::to_string(k));
        l["model"]="PQ";l["v_nom"]=12000/std::sqrt(3.);
        for(const auto& p:{"a","b","c"})l["pq"][p]=Json::array({powers[k-1].real(),powers[k-1].imag()});
        n["loads"].push_back(l);
    }
    n["observations"]={"P y Q nominales son por rama. La carga mantiene Z, no P constante.","Aumenta demanda y observa las sumas de caídas fasoriales en los tres tramos."};
    add(n);

    n=base("4 · Compensación reactiva","Carga inductiva Y y banco Δ de 4 kvar nominales.");
    n["segments"]={segment(1,.15,{.08,.06},{.1,.05})};
    n["loads"]={load("l1",1,"Y",{10.,7.5},"bus","a","Carga inductiva")};
    n["banks"]={Json{{"id","c1"},{"name","Banco Δ"},{"bus",1},{"connection","D"},
        {"neutral","floating"},{"enabled",true},{"mode","kvar"},{"value",4.},{"v_nom_ll",380.},{"multiplier",1.}}};
    n["observations"]={"El vector capacitivo apunta hacia Q<0 desde la punta de la potencia de cargas.","La Q efectiva depende de las tensiones reales. La sobrecompensación puede aumentar la corriente."};
    add(n);

    n=base("5 · Desbalance y neutro finito","Y desbalanceada con cuarto conductor de impedancia no nula.");
    n["segments"]={segment(1,.2,{.12,.08},{.3,.15})};
    auto l=load("l1",1,"Y",{10.,6.},"bus","a","Y desbalanceada");
    l["z"]={{"a",{8.,4.}},{"b",{18.,8.}},{"c",{30.,12.}}};
    n["loads"]={l};
    n["observations"]={"Compara neutro ideal, finito y abierto manteniendo las mismas cargas.","La caída fase−N incluye la diferencia entre la caída de fase y la del neutro."};
    add(n);

    n=base("6 · Tres conductores y estrella flotante","Y desbalanceada sin conexión al neutro de la fuente.",3);
    n["segments"]={segment(1,.2,{.12,.08},{.2,.1},"ohm","open")};
    l=load("l1",1,"Y",{10.,6.},"floating","a","Y de neutro flotante");
    l["z"]={{"a",{8.,4.}},{"b",{18.,8.}},{"c",{30.,12.}}};
    n["loads"]={l};
    n["observations"]={"Ia+Ib+Ic=0, pero las tensiones aplicadas a las ramas son diferentes.","Selecciona como referencia el centro estrella de l1, no un neutro común inexistente."};
    add(n);

    n=base("7 · Cargas mixtas en cuatro barras","Cargas LN, LL, Y y Δ distribuidas, con banco Y en barra 3.");
    const std::array<double,4> distances{.08,.1,.12,.1};
    for(int k=1;k<=4;++k)n["segments"].push_back(segment(k,distances[k-1],{.4,.3},{.7,.3},"ohm/km"));
    n["loads"]={load("l1",1,"LN",{12.,8.},"bus","a","Monofásica a−n"),
                 load("l2",2,"LL",{24.,10.},"bus","ab","Monofásica a−b"),
                 load("l3",3,"Y",{20.,10.},"bus","a","Trifásica Y"),
                 load("l4",4,"D",{60.,20.},"bus","a","Trifásica Δ")};
    n["loads"][3]["z"]["bc"]={75.,30.};
    n["banks"]={Json{{"id","c1"},{"name","Banco Y en barra 3"},{"bus",3},{"connection","Y"},
        {"neutral","bus"},{"enabled",true},{"mode","uf"},{"value",20.},{"v_nom_ll",380.},{"multiplier",1.}}};
    n["observations"]={"Cada dispositivo se conecta a su barra y sus ramas reales figuran en el esquema.","Las ramas Δ y LL no se conectan al neutro."};
    add(n);

    n=base("8 · Monofásico y caídas punta a punta","Cuatro cargas a−N sucesivas, con fase y retorno de neutro no ideales.");
    for(int k=1;k<=4;++k) {
        n["segments"].push_back(segment(k,.1,{.10,.06},{.15,.04}));
        n["loads"].push_back(load("l"+std::to_string(k),k,"LN",{18.+2*k,9.},"bus","a","Carga a−N "+std::to_string(k)));
    }
    n["banks"]={Json{{"id","c1"},{"name","Banco Y en barra 4"},{"bus",4},{"connection","Y"},
        {"neutral","bus"},{"enabled",false},{"mode","uf"},{"value",30.},{"v_nom_ll",380.},{"multiplier",1.}}};
    n["observations"]={"Usa fase a y referencia neutro local: une las puntas de U0,U1,… mediante cada caída compleja.","La identidad es U0=U4+Σ(Zfase Ifase−ZN IN), con las corrientes orientadas desde el origen.","Elige otra fase para ver el efecto del desplazamiento del neutro aunque esa fase no tenga carga LN."};
    add(n);

    const std::array<std::string,4> kinds{"LG","LL","LLG","3LG"};
    const std::array<std::string,4> names{"9 · Falla monofásica franca a tierra","10 · Falla bifásica entre a y b", "11 · Falla bifásica a tierra", "12 · Falla trifásica franca a tierra"};
    const std::array<std::string,4> phases{"a","ab","bc","abc"};
    for(std::size_t k=0;k<kinds.size();++k) {
        n=base(names[k],"Falla localizada en barra 2; la impedancia de fuente y las líneas limitan su corriente.");
        for(const auto& p:{"a","b","c"})n["source"]["z"][p]={.05,.10};
        n["earth_return_z"]={.10,.04};
        n["segments"]={segment(1,.1,{.08,.06},{.12,.04}),segment(2,.1,{.08,.06},{.12,.04})};
        n["loads"]={load("l1",1,"Y",{10.,6.},"bus","a","Carga previa a la falla")};
        n["faults"]={Json{{"id","f1"},{"name","Falla en barra 2"},{"bus",2},{"kind",kinds[k]},
                          {"phases",phases[k]},{"enabled",true},{"z",Json::array({0.,0.})}}};
        n["observations"]={"Desactiva la falla para recuperar el estado previo. Cambia barra, fase/par y Z de contacto.",
            "Zf=0 representa contacto franco, no corriente infinita: Z de fuente, línea y retorno permanecen.",
            "Tierra usa un retorno concentrado común hacia n0. No es una predicción de corriente de falla de una instalación real."};
        add(n);
    }
    return cases;
}

Json exampleNetwork(std::size_t index) {
    auto cases=exampleNetworks();
    if(index>=cases.size())throw NetworkError("Índice de experimento fuera de rango.");
    return cases[index].second;
}
}
