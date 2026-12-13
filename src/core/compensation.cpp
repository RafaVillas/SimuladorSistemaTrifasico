#include "radial/core.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <set>

namespace radial {
Suggestion suggestBank(const Json& network, int bus, const std::string& connection,
                       double targetPf, const std::string& neutral) {
    if (!std::isfinite(targetPf) || targetPf <= 0. || targetPf > 1.) throw NetworkError("FP objetivo debe estar en (0,1].");
    if (connection != "Y" && connection != "D") throw NetworkError("Banco sugerido debe ser Y o D.");
    if (neutral != "bus" && neutral != "floating") throw NetworkError("Neutro de banco invalido.");
    Suggestion result;
    result.before = solveNetwork(network);
    result.network = result.before.topology.network;
    result.targetPf = targetPf;
    double local=0;
    if(result.network.contains("buses")){
        for(auto& b:result.network["buses"]) if(b["id"]==bus)local=b["v_ll"];
    }else{
        if(bus==0)local=result.network["source"]["v_ll"];
        for(auto& e:result.network["segments"])if(e["to_bus"]==bus)local=result.network["source"]["v_ll"];
    }
    if(!local)throw NetworkError("Barra inexistente.");
    auto s = result.before.sourcePower;
    result.requestedQ = std::max(0., s.imag() - std::max(0., s.real()) * std::tan(std::acos(targetPf)));
    result.achievedPf = powerFactor(s);
    if (result.requestedQ <= 1e-8) {
        result.after = result.before;
        result.bank = nullptr;
        result.note = "No se requiere un banco adicional para el objetivo en atraso. Si el origen es capacitivo, agregar C no corrige el exceso.";
        return result;
    }
    Complex phase[3];
    for (int k = 0; k < 3; ++k) phase[k] = result.before.voltages.at(std::to_string(bus) + ":" + char('a' + k));
    double voltageSquared = 0.;
    if (connection == "D") for (int k = 0; k < 3; ++k) voltageSquared += std::norm(phase[k] - phase[(k + 1) % 3]);
    else {
        Complex star;
        auto node = std::to_string(bus) + ":n";
        if (neutral == "bus" && result.network["conductors"] == 4) {
            if (!result.before.voltages.contains(node)) throw NetworkError("No existe neutro local determinado para dimensionar Y. Selecciona Y flotante o D.");
            star = result.before.voltages.at(node);
        } else star = (phase[0] + phase[1] + phase[2]) / 3.;
        for (auto v : phase) voltageSquared += std::norm(v - star);
    }
    if (voltageSquared <= 1e-16) throw NetworkError("Tension nula en el banco; no se puede dimensionar.");
    double omega = 2 * std::numbers::pi * result.network["source"]["frequency_hz"].get<double>();
    result.capacitanceUf = result.requestedQ / (omega * voltageSquared) * 1e6;
    std::set<std::string> ids;
    for (const auto& b : result.network["banks"]) ids.insert(b["id"]);
    std::string id = "suggested";
    for (int k = 2; ids.contains(id); ++k) id = "suggested" + std::to_string(k);
    result.bank = {{"id", id}, {"name", "Banco sugerido"}, {"bus", bus}, {"connection", connection},
                   {"neutral", neutral}, {"enabled", true}, {"mode", "uf"}, {"value", result.capacitanceUf},
                   {"multiplier", 1.}, {"v_nom_ll", local}};
    result.network["banks"].push_back(result.bank);
    result.after = solveNetwork(result.network);
    result.actualQ = -result.after.bankPowers.at(id).imag();
    result.achievedPf = powerFactor(result.after.sourcePower);
    result.note = "Estimacion desde Q en barra0 y tensiones previas. Se resolvio de nuevo la red; el FP efectivo puede diferir del objetivo por el cambio de tensiones y perdidas.";
    return result;
}
}
