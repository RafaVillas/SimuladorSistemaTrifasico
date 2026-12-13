#include "radial/core.hpp"
#include <cmath>
#include <limits>
#include <numbers>
#include <set>

namespace radial {
namespace {
double number(const Json& j, const std::string& label, double minimum = -INFINITY,
              bool strict = false) {
    if (!j.is_number() || j.is_boolean()) throw NetworkError(label + ": se requiere un numero.");
    double x = j.get<double>();
    if (!std::isfinite(x)) throw NetworkError(label + ": debe ser finito.");
    if (strict ? x <= minimum : x < minimum)
        throw NetworkError(label + ": valor fuera del intervalo permitido.");
    return x;
}
void boolean(Json& d, const char* key, bool fallback, const std::string& label) {
    if (!d.contains(key)) d[key] = fallback;
    if (!d[key].is_boolean()) throw NetworkError(label + ": " + key + " debe ser true o false.");
}
void object(Json& d, const char* key) {
    if (!d.contains(key)) d[key] = Json::object();
    if (!d[key].is_object()) throw NetworkError(std::string(key) + ": se requiere un objeto.");
}
void defaultNumber(Json& d, const char* key, double fallback, double min = -INFINITY,
                   bool strict = false) {
    if (!d.contains(key)) d[key] = fallback;
    d[key] = number(d[key], key, min, strict);
}
void text(Json& d, const char* key, const std::string& fallback) {
    if (!d.contains(key)) d[key] = fallback;
    if (!d[key].is_string()) throw NetworkError(std::string(key) + ": se requiere texto.");
}
std::string identifier(const Json& d, std::set<std::string>& seen) {
    if (!d.contains("id") || !d["id"].is_string()) throw NetworkError("Dispositivo sin identificador id.");
    auto id = d["id"].get<std::string>();
    if (id.empty() || id.find_first_of(":<>\"'") != std::string::npos)
        throw NetworkError("Identificador vacio o con caracteres reservados: " + id);
    if (!seen.insert(id).second) throw NetworkError("Identificador repetido: " + id);
    return id;
}
void passivePair(const Json& pair, const std::string& label) {
    auto z = pairComplex(pair);
    if (z.real() < 0) throw NetworkError(label + ": no se admiten resistencias/potencias activas negativas.");
}
}

Complex pairComplex(const Json& j) {
    if (!j.is_array() || j.size() != 2) throw NetworkError("Se requiere un par [real, imaginaria].");
    return {number(j[0], "Parte real"), number(j[1], "Parte imaginaria")};
}
Complex polarDegrees(double magnitude, double degrees) {
    if (!std::isfinite(magnitude) || !std::isfinite(degrees)) throw NetworkError("Fasor no finito.");
    return std::polar(magnitude, degrees * std::numbers::pi / 180.);
}
double powerFactor(Complex power) {
    return std::abs(power) > 1e-8 ? std::abs(power.real()) / std::abs(power)
                                : std::numeric_limits<double>::quiet_NaN();
}
std::vector<std::string> branchKeys(const Json& d) {
    try {
        auto connection = d.value("kind", d.value("connection", std::string{}));
        if (connection == "Y") return {"a", "b", "c"};
        if (connection == "D") return {"ab", "bc", "ca"};
        auto p = d.value("phases", connection == "LN" ? std::string("a") : std::string("ab"));
        if (connection == "LN" && (p == "a" || p == "b" || p == "c")) return {p};
        if (connection == "LL" && (p == "ab" || p == "bc" || p == "ca" || p == "ba" || p == "cb" || p == "ac")) return {p};
        throw NetworkError("Conexion/fases de carga invalidas.");
    } catch (const Json::exception& e) { throw NetworkError(std::string("Tipo invalido en carga: ") + e.what()); }
}

Json validateNetwork(const Json& input) {
    try {
        if (!input.is_object()) throw NetworkError("La red debe ser un objeto JSON.");
        Json n = input;
        if (n.contains("schema_version") && (!n.at("schema_version").is_number_integer() ||
            n.at("schema_version") < 1 || n.at("schema_version") > 3))
            throw NetworkError("schema_version debe ser un entero de 1 a 3.");
        if (n.contains("layout")) {
            if (!n["layout"].is_object()) throw NetworkError("Disposición inválida.");
            for (const auto &xy : n["layout"])
                if (std::abs(pairComplex(xy)) > 1e8) throw NetworkError("Posición fuera del lienzo.");
        }
        auto version = n.value("schema_version", 1);
        bool explicitBuses=n.contains("buses");
        n["schema_version"] = explicitBuses ? 3 : 2;
        text(n, "name", "Red trifasica");
        text(n, "description", "Ejemplo didactico de impedancias constantes.");
        if (!n.contains("source") || !n["source"].is_object()) throw NetworkError("Falta la fuente.");
        auto& s = n["source"];
        if (!s.contains("v_ll")) throw NetworkError("Falta source.v_ll.");
        s["v_ll"] = number(s["v_ll"], "Tension nominal de linea", 0, true);
        defaultNumber(s, "frequency_hz", 50, 0, true);
        defaultNumber(s, "angle_deg", 0);
        text(s, "sequence", "abc");
        if (s["sequence"] != "abc" && s["sequence"] != "acb") throw NetworkError("Secuencia debe ser abc o acb.");
        boolean(s, "unbalanced", false, "Fuente");
        object(s, "phases");
        object(s, "z");
        int sign = s["sequence"] == "abc" ? 1 : -1;
        const int shifts[]{0, -120, 120};
        for (int k = 0; k < 3; ++k) {
            std::string p(1, static_cast<char>('a' + k));
            if (!s["phases"].contains(p)) {
                if (s["unbalanced"].get<bool>()) throw NetworkError("Falta fuente individual " + p);
                s["phases"][p] = {{"magnitude_v", s["v_ll"].get<double>() / std::sqrt(3.)},
                                    {"angle_deg", s["angle_deg"].get<double>() + sign * shifts[k]}};
            }
            auto& ph = s["phases"][p];
            if (!ph.is_object()) throw NetworkError("Fuente individual invalida.");
            if (!ph.contains("magnitude_v") || !ph.contains("angle_deg")) {
                if (s["unbalanced"].get<bool>()) throw NetworkError("Fuente individual sin magnitud/angulo.");
                ph = {{"magnitude_v", s["v_ll"].get<double>() / std::sqrt(3.)},
                      {"angle_deg", s["angle_deg"].get<double>() + sign * shifts[k]}};
            }
            ph["magnitude_v"] = number(ph["magnitude_v"], "Magnitud de fuente", 0, true);
            ph["angle_deg"] = number(ph["angle_deg"], "Angulo de fuente");
            if (!s["z"].contains(p)) s["z"][p] = {0., 0.};
            passivePair(s["z"][p], "Impedancia de fuente");
        }
        if (!n.contains("conductors")) n["conductors"] = 4;
        if (!n["conductors"].is_number_integer() || (n["conductors"] != 3 && n["conductors"] != 4))
            throw NetworkError("Se requieren tres o cuatro conductores.");
        defaultNumber(n, "demand_multiplier", 1, 0);
        if (!n.contains("earth_return_z")) n["earth_return_z"] = {0., 0.};
        passivePair(n["earth_return_z"], "Retorno de tierra");
        if (!n.contains("segments")) n["segments"]=Json::array();
        if (!n.contains("transformers")) n["transformers"]=Json::array();
        if (!n["segments"].is_array() || !n["transformers"].is_array()) throw NetworkError("Se requieren listas de líneas y transformadores.");
        if(!explicitBuses && (!n["transformers"].empty() || n["segments"].empty() || version==3))
            throw NetworkError("Declare las barras de la red.");
        std::map<int,double> volts;
        std::map<int,int> parent;
        std::set<std::string> seen;
        auto busId=[](const Json& v)->int{
            if(!v.is_number_integer() || v<0 || v>1000000000) throw NetworkError("Número de barra inválido.");
            return v.get<int>();
        };
        if(explicitBuses){
            if(!n["buses"].is_array()) throw NetworkError("Lista de barras inválida.");
            for(auto& b:n["buses"]){
                int k=busId(b.at("id"));
                text(b,"name","Barra "+std::to_string(k));
                if(!volts.emplace(k,number(b.at("v_ll"),"Tensión nominal de barra",0,true)).second)
                    throw NetworkError("Barra repetida B"+std::to_string(k));
            }
            if(!volts.contains(0)) throw NetworkError("Falta la barra de origen B0.");
        }else{
            volts[0]=s["v_ll"];
            for(auto& e:n["segments"])volts[busId(e.at("to_bus"))]=s["v_ll"];
        }
        auto connect=[&](Json& e,bool transformer){
            int a=busId(e.at("from_bus")), b=busId(e.at("to_bus"));
            if(!volts.contains(a)||!volts.contains(b)) throw NetworkError("Extremo de línea o transformador inexistente.");
            if(b==0||a==b||!parent.emplace(b,a).second) throw NetworkError("Cada barra requiere una sola alimentación radial desde B0.");
            if(!transformer && volts.at(a)!=volts.at(b)) throw NetworkError("Use un transformador para cambiar el nivel de tensión.");
        };
        for (auto& segment : n["segments"]) {
            auto id = identifier(segment, seen);
            connect(segment,false);
            text(segment, "name", id);
            defaultNumber(segment, "length_km", .1, 0, true);
            text(segment, "impedance_unit", "ohm");
            if (segment["impedance_unit"] != "ohm" && segment["impedance_unit"] != "ohm/km") throw NetworkError("Unidad de tramo invalida.");
            if (!segment.contains("z") || !segment["z"].is_object()) throw NetworkError("Faltan impedancias del tramo.");
            for (auto p : {"a", "b", "c"}) {
                if (!segment["z"].contains(p)) throw NetworkError("Falta impedancia de fase en tramo.");
                passivePair(segment["z"][p], "Impedancia de linea");
            }
            if (segment.contains("ampacity_a")) {
                object(segment, "ampacity_a");
                for (auto &[phase, limit] : segment["ampacity_a"].items()) {
                    if (phase.size()!=1 || std::string("abcn").find(phase)==std::string::npos)
                        throw NetworkError(id + ": conductor inválido en ampacity_a.");
                    limit = number(limit, id + ": ampacity_a." + phase, 0, true);
                }
            }
            text(segment, "neutral_mode", "finite");
            auto mode = segment["neutral_mode"].get<std::string>();
            if (mode != "finite" && mode != "ideal" && mode != "open") throw NetworkError("Modo de neutro invalido.");
            if (!segment.contains("neutral_z")) segment["neutral_z"] = {0., 0.};
            passivePair(segment["neutral_z"], "Impedancia de neutro");
        }
        if(!explicitBuses){
            int index=0;
            for(const auto& e:n["segments"]){
                if(e["from_bus"]!=index || e["to_bus"]!=index+1 || index>=5){
                    for(auto [k,v]:volts)n["buses"].push_back({{"id",k},{"name","Barra "+std::to_string(k)},{"v_ll",v}});
                    n["schema_version"]=3;
                    break;
                }
                ++index;
            }
        }
        for(auto& t:n["transformers"]){
            auto id=identifier(t,seen);
            text(t,"name",id);
            connect(t,true);
            text(t,"group","Dyn11");
            if(t["group"]!="Dyn11" && t["group"]!="Dyn1" && t["group"]!="YNyn0")
                throw NetworkError(id+": grupo no admitido.");
            defaultNumber(t,"kva",500,0,true);
            defaultNumber(t,"uk_pct",5,0);
            defaultNumber(t,"pcu_w",0,0);
            defaultNumber(t,"p0_w",0,0);
            defaultNumber(t,"i0_pct",0,0);
            defaultNumber(t,"tap_pct",0,-100,true);
            defaultNumber(t,"ground_ohm",0,0);
            double sn=t["kva"].get<double>()*1000.;
            if(t["pcu_w"].get<double>()>sn*t["uk_pct"].get<double>()/100. ||
               t["p0_w"].get<double>()>sn*t["i0_pct"].get<double>()/100.)
                throw NetworkError(id+": ensayos incompatibles. Compruebe Pcc, uk, P0 e I0.");
        }
        std::set<int> reached{0};
        for(auto [bus,v]:volts){
            std::set<int> path;
            for(int k=bus;!reached.contains(k);k=parent.at(k)){
                if(!path.insert(k).second || !parent.contains(k))
                    throw NetworkError("Ciclo o barra sin alimentación en B"+std::to_string(k));
            }
            reached.insert(path.begin(),path.end());
        }
        for (auto category : {"loads", "banks", "faults"}) {
            if (!n.contains(category)) n[category] = Json::array();
            if (!n[category].is_array()) throw NetworkError(std::string(category) + ": se requiere una lista.");
            seen.clear();
            for (auto& d : n[category]) {
                if (!d.is_object()) throw NetworkError("Dispositivo invalido.");
                auto id = identifier(d, seen);
                text(d, "name", id);
                if (!d.contains("bus") || !d["bus"].is_number_integer() || !volts.contains(busId(d["bus"])))
                    throw NetworkError(id + ": barra fuera del alimentador.");
                boolean(d, "enabled", true, id);
                defaultNumber(d, "multiplier", 1, 0);
                if (std::string(category) == "loads") {
                    text(d, "kind", "Y"); text(d, "model", "Z"); text(d, "neutral", "bus");
                    text(d, "phases", d["kind"] == "LN" ? "a" : "ab");
                    auto keys = branchKeys(d);
                    auto m=d["model"].get<std::string>();
                    if(m!="Z" && m!="PQ" && m!="CP" && m!="I" && m!="ZIP") throw NetworkError(id+": modelo desconocido.");
                    if(m=="ZIP" || d.contains("zip_p") || d.contains("zip_q")){
                        for(auto key:{"zip_p","zip_q"}){
                            if(m!="ZIP" && !d.contains(key)) continue;
                            const auto& f=d.at(key);
                            if(!f.is_array()||f.size()!=3||std::abs(number(f[0],key,0)+number(f[1],key,0)+number(f[2],key,0)-1)>1e-9)
                                throw NetworkError(id+": los pesos Z, I y P deben sumar 1.");
                        }
                    }
                    if (d["neutral"] != "bus" && d["neutral"] != "floating") throw NetworkError(id + ": conexion de neutro invalida.");
                    object(d, "branch_multipliers"); object(d, "z"); object(d, "pq");
                    // El formulario también lee los parámetros de modelos inactivos.
                    for (auto field : {"z", "pq"})
                        for (const auto &pair : d[field]) passivePair(pair, id);
                    for (const auto &weight : d["branch_multipliers"])
                        number(weight, id + ": factor de rama", 0);
                    for (const auto& key : keys) {
                        if (!d["branch_multipliers"].contains(key)) d["branch_multipliers"][key] = 1.;
                        d["branch_multipliers"][key] = number(d["branch_multipliers"][key], "Multiplicador de rama", 0);
                        auto field = d["model"] == "Z" ? "z" : "pq";
                        if (!d[field].contains(key)) throw NetworkError(id + ": falta parametro de rama " + key);
                        passivePair(d[field][key], id);
                        if (d["model"] == "Z" && pairComplex(d[field][key]) == Complex{}) throw NetworkError(id + ": Z=0 es una falla, no una carga; usa el menu de fallas.");
                    }
                    if (m == "PQ" && !d.contains("v_nom"))
                        throw NetworkError(id + ": falta tensión nominal por rama.");
                    defaultNumber(d, "v_nom", volts.at(d["bus"]) /
                        (d["kind"]=="Y" || d["kind"]=="LN" ? std::sqrt(3.) : 1.), 0, true);
                } else if (std::string(category) == "banks") {
                    text(d, "connection", "Y"); text(d, "neutral", "bus"); text(d, "mode", "uf");
                    if (d["connection"] != "Y" && d["connection"] != "D") throw NetworkError(id + ": banco debe ser Y o D.");
                    if (d["neutral"] != "bus" && d["neutral"] != "floating") throw NetworkError(id + ": neutro de banco invalido.");
                    if (d["mode"] != "uf" && d["mode"] != "kvar") throw NetworkError(id + ": banco debe ingresarse en uf o kvar.");
                    defaultNumber(d, "value", 0, 0); defaultNumber(d, "v_nom_ll", volts.at(d["bus"]), 0, true);
                } else {
                    text(d, "kind", "LG"); text(d, "phases", "a");
                    if (!d.contains("z")) d["z"] = {0., 0.};
                    passivePair(d["z"], "Impedancia de falla");
                    auto kind = d["kind"].get<std::string>(), phases = d["phases"].get<std::string>();
                    std::set<char> phasesSet(phases.begin(), phases.end());
                    bool letters = phases.find_first_not_of("abc") == std::string::npos;
                    bool valid = (kind == "LG" && phases.size() == 1) || ((kind == "LL" || kind == "LLG") && phases.size() == 2) || (kind == "3LG" && phases.size() == 3);
                    if (!letters || !valid || phasesSet.size() != phases.size()) throw NetworkError(id + ": tipo o fases de falla invalidas.");
                }
            }
        }
        return n;
    } catch (const Json::exception& e) { throw NetworkError(std::string("Configuracion JSON invalida: ") + e.what()); }
}
}
