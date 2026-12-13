#include "radial/core.hpp"
#include <cmath>
#include <numbers>

namespace radial {
Topology buildTopology(const Json& input) {
    Topology t;
    t.network = validateNetwork(input);
    const auto& n = t.network;
    auto addNode = [&](const std::string& id, int bus, const std::string& phase,
                       const std::string& kind = "bus", const std::string& owner = "") {
        t.nodes.try_emplace(id, Node{id, bus, phase, kind, owner});
        return id;
    };
    auto busNode = [&](int bus, const std::string& phase) { return addNode(std::to_string(bus) + ":" + phase, bus, phase); };
    auto branch = [&](const std::string& id, const std::string& u, const std::string& v,
                      Complex z, const std::string& kind, const std::string& owner, const std::string& phase) {
        if (!std::isfinite(z.real()) || !std::isfinite(z.imag())) throw NetworkError(id + ": impedancia efectiva no finita.");
        if ((kind == "load" || kind == "bank") && z == Complex{})
            throw NetworkError(id + ": impedancia efectiva nula por escala numerica. Revisa valores nominales y multiplicadores; no se convierte la carga en una falla ideal.");
        t.branches.push_back(Branch{id, u, v, kind, owner, phase, z});
    };
    t.knownVoltages[busNode(0, "n")] = 0.;
    const auto& source = n["source"];
    int sign = source["sequence"] == "abc" ? 1 : -1;
    const int shifts[]{0, -120, 120};
    for (int k = 0; k < 3; ++k) {
        std::string p(1, static_cast<char>('a' + k));
        auto bus = busNode(0, p);
        Complex e = source["unbalanced"].get<bool>()
            ? polarDegrees(source["phases"][p]["magnitude_v"], source["phases"][p]["angle_deg"])
            : polarDegrees(source["v_ll"].get<double>() / std::sqrt(3.), source["angle_deg"].get<double>() + sign * shifts[k]);
        auto z = pairComplex(source["z"][p]);
        if (z == Complex{}) t.knownVoltages[bus] = e;
        else {
            auto internal = addNode("E:" + p, 0, p, "source", "source");
            t.knownVoltages[internal] = e;
            branch("source:" + p, internal, bus, z, "source", "source", p);
        }
    }
    for (const auto& s : n["segments"]) {
        auto id = s["id"].get<std::string>();
        int from = s["from_bus"], to = s["to_bus"];
        double scale = s["impedance_unit"] == "ohm/km" ? s["length_km"].get<double>() : 1.;
        for (const auto& p : {"a", "b", "c"}) {
            auto base = pairComplex(s["z"][p]);
            auto effective = base * scale;
            if (base != Complex{} && effective == Complex{}) throw NetworkError(id + ": impedancia de linea bajo el rango numerico.");
            branch("line:" + id + ":" + p, busNode(from, p), busNode(to, p), effective, "line", id, p);
        }
        if (n["conductors"] == 4 && s["neutral_mode"] != "open") {
            Complex z = s["neutral_mode"] == "ideal" ? Complex{} : pairComplex(s["neutral_z"]) * scale;
            branch("line:" + id + ":n", busNode(from, "n"), busNode(to, "n"), z, "line", id, "n");
        }
    }
    // Modelo por bobinas: fuga en serie, excitación en paralelo y
    // dos puertos ideales acoplados. La relación corresponde a cada bobina.
    std::map<int,double> rated;
    if(n.contains("buses"))for(const auto& b:n["buses"])rated[b["id"]]=b["v_ll"];
    for(const auto& tx:n["transformers"]){
        int h=tx["from_bus"], l=tx["to_bus"];
        std::string id=tx["id"],group=tx["group"],prefix="tx:"+id+":";
        bool delta=group!="YNyn0";
        double vh=rated.at(h)/(delta?1.:std::sqrt(3.)), vl=rated.at(l)/std::sqrt(3.);
        double ratio=vh/vl*(1.+tx["tap_pct"].get<double>()/100.);
        double sn=tx["kva"].get<double>()*1000.;
        double r=tx["pcu_w"].get<double>()/sn, z=tx["uk_pct"].get<double>()/100.;
        double g=tx["p0_w"].get<double>()/sn, y=tx["i0_pct"].get<double>()/100.;
        double base=3.*vh*vh/sn;
        Complex leakage=base*Complex(r,std::sqrt(std::max(0.,z*z-r*r)));
        Complex magnet=Complex(g,-std::sqrt(std::max(0.,y*y-g*g)))/base;
        auto neutral=busNode(l,"n");
        branch(prefix+"neutral",neutral,"0:n",Complex(tx["ground_ohm"].get<double>(),0),"tx_ground",id,"n");
        for(int k=0;k<3;k++){
            std::string phase(1,"abc"[k]),other(1,"abc"[(k+(group=="Dyn1"?2:1))%3]);
            auto u=busNode(h,phase), v=busNode(h,delta?other:"n");
            if(magnet!=Complex{}) branch(prefix+"mag:"+phase,u,v,1./magnet,"tx_mag",id,phase);
            if(leakage!=Complex{}){
                auto x=addNode(prefix+"coil:"+phase,h,phase,"coil",id);
                branch(prefix+"leak:"+phase,u,x,leakage,"tx_leak",id,phase);
                u=x;
            }
            auto a=prefix+"h:"+phase,b=prefix+"l:"+phase;
            branch(a,u,v,{},"tx_h",id,phase);
            branch(b,busNode(l,phase),neutral,{},"tx_l",id,phase);
            t.couplings.push_back({a,b,ratio});
        }
    }
    auto endpoints = [&](const Json& d, const std::string& key, const std::string& category) {
        int bus = d["bus"];
        std::string id = d["id"], connection = d.value("kind", d.value("connection", std::string{}));
        auto u = busNode(bus, key.substr(0, 1));
        if (connection == "D" || connection == "LL") return std::pair{u, busNode(bus, key.substr(1, 1))};
        if (connection == "LN" && n["conductors"] == 3) throw NetworkError(id + ": LN activa requiere cuatro conductores.");
        if (connection == "LN" || (d["neutral"] == "bus" && n["conductors"] == 4)) return std::pair{u, busNode(bus, "n")};
        auto v = addNode(category + ":" + id + ":n", bus, "n", "star", id);
        return std::pair{u, v};
    };
    for (const auto& d : n["loads"]) {
        auto id = d["id"].get<std::string>();
        double factor = n["demand_multiplier"].get<double>() * d["multiplier"].get<double>();
        for (const auto& key : branchKeys(d)) {
            double m = factor * d["branch_multipliers"][key].get<double>();
            if (!d["enabled"].get<bool>() || m == 0.) continue;
            if (!std::isfinite(m)) throw NetworkError(id + ": multiplicador efectivo no finito.");
            Complex base;
            if (d["model"] == "Z") base = pairComplex(d["z"][key]);
            else {
                auto snom = pairComplex(d["pq"][key]);
                if (snom == Complex{}) continue;
                double vnom = d["v_nom"];
                base = vnom * vnom / std::conj(snom);
            }
            auto [u, v] = endpoints(d, key, "load");
            branch("load:" + id + ":" + key, u, v, base / m, "load", id, key);
            if(d["model"]=="I"||d["model"]=="CP"||d["model"]=="ZIP"){
                std::vector<double> weights=d["model"]=="I"?std::vector<double>{0,1,0}:std::vector<double>{0,0,1};
                auto q=weights;
                if(d["model"]=="ZIP"){weights=d["zip_p"].get<std::vector<double>>();q=d["zip_q"].get<std::vector<double>>();}
                t.nonlinear.push_back({t.branches.size()-1,pairComplex(d["pq"][key])*m,d["v_nom"],weights,q});
            }
        }
    }
    double omega = 2 * std::numbers::pi * source["frequency_hz"].get<double>();
    for (const auto& d : n["banks"]) {
        if (!d["enabled"].get<bool>()) continue;
        double value = d["value"].get<double>() * d["multiplier"].get<double>();
        double cap = value * 1e-6;
        if (d["mode"] == "kvar") {
            double vll = d["v_nom_ll"];
            cap = value * 1000 / (omega * vll * vll * (d["connection"] == "Y" ? 1. : 3.));
        }
        if (cap == 0.) continue;
        if (!std::isfinite(cap) || cap < 0.) throw NetworkError("Capacitancia efectiva invalida.");
        std::string id = d["id"];
        for (const auto& key : branchKeys(d)) {
            auto [u, v] = endpoints(d, key, "bank");
            branch("bank:" + id + ":" + key, u, v, Complex(0, -1 / (omega * cap)), "bank", id, key);
        }
    }
    bool groundFault = false;
    for (const auto& f : n["faults"]) {
        if (!f["enabled"].get<bool>()) continue;
        int bus = f["bus"];
        std::string kind = f["kind"], phases = f["phases"], id = f["id"];
        Complex z = pairComplex(f["z"]);
        if (kind == "LL") {
            branch("fault:" + id + ":" + phases, busNode(bus, phases.substr(0, 1)), busNode(bus, phases.substr(1, 1)), z, "fault", id, phases);
            continue;
        }
        groundFault = true;
        addNode("earth", -1, "g", "earth", "earth");
        if (kind == "LG") branch("fault:" + id + ":" + phases, busNode(bus, phases), "earth", z, "fault", id, phases);
        else {
            auto point = addNode("fault:" + id + ":point", bus, "g", "fault", id);
            for (char phase : phases) {
                std::string p(1, phase);
                branch("fault:" + id + ":" + p, busNode(bus, p), point, {}, "fault", id, p);
            }
            branch("fault:" + id + ":ground", point, "earth", z, "fault", id, "g");
        }
    }
    if (groundFault) branch("earth:return", "earth", "0:n", pairComplex(n["earth_return_z"]), "earth", "earth", "g");
    return t;
}
}
