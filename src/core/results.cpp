#include "radial/core.hpp"
#include <algorithm>
#include <cmath>

namespace radial {
Solution solveNetwork(const Json& network) {
    Solution s;
    s.topology = buildTopology(network);
    auto nodal = solveTopology(s.topology);
    s.voltages = std::move(nodal.voltages);
    s.branchCurrents = std::move(nodal.currents);
    s.diagnostics.conditionNumber = nodal.conditionNumber;
    s.diagnostics.matrixRelative = nodal.matrixRelative;
    const auto& n = s.topology.network;
    for (const auto& l : n["loads"]) s.loadPowers[l["id"].get<std::string>()] = {};
    for (const auto& l : n["banks"]) s.bankPowers[l["id"].get<std::string>()] = {};
    for (const auto& l : n["segments"]) s.segmentPowers[l["id"].get<std::string>()] = {};
    for (const auto& l : n["faults"]) s.faultPowers[l["id"].get<std::string>()] = {};
    std::map<std::string, Complex> outgoing, networkOutgoing;
    for (const auto& [id, node] : s.topology.nodes) outgoing[id] = {};
    Complex totalPower{}, networkPower{};
    double sumMagnitudes = 0., networkMagnitudes = 0., maxI = 1., maxV = 1.;
    for (const auto& [id, v] : s.voltages) maxV = std::max(maxV, std::abs(v));
    for (const auto& b : s.topology.branches) {
        auto i = s.branchCurrents.at(b.id);
        auto u = s.voltages.at(b.u) - s.voltages.at(b.v);
        auto power = u * std::conj(i);
        s.branchPowers[b.id] = power;
        outgoing[b.u] += i; outgoing[b.v] -= i;
        totalPower += power; sumMagnitudes += std::abs(power); maxI = std::max(maxI, std::abs(i));
        s.diagnostics.voltageDropMax = std::max(s.diagnostics.voltageDropMax, std::abs(u - b.z * i));
        if (b.kind == "source") s.sourceLossPower += power;
        else {
            networkOutgoing[b.u] += i; networkOutgoing[b.v] -= i;
            networkPower += power;
            networkMagnitudes += std::abs(power);
        }
        if (b.kind == "load") s.loadPowers[b.owner] += power;
        else if (b.kind == "bank") s.bankPowers[b.owner] += power;
        else if (b.kind == "line") s.segmentPowers[b.owner] += power;
        else if (b.kind == "fault") s.faultPowers[b.owner] += power;
        else if (b.kind == "earth") s.earthPower += power;
    }
    // La fuente interna y la barra0 son ámbitos diferentes cuando hay Zs.
    for (const auto& [id, v] : s.topology.knownVoltages) s.idealSourcePower += v * std::conj(outgoing.at(id));
    for (const auto& p : {"a", "b", "c", "n"}) {
        auto id = std::string("0:") + p;
        s.sourcePower += s.voltages.at(id) * std::conj(networkOutgoing[id]);
    }
    for (const auto& [id, i] : outgoing)
        if (!s.topology.knownVoltages.contains(id)) s.diagnostics.kclMax = std::max(s.diagnostics.kclMax, std::abs(i));
    s.diagnostics.kclRelative = s.diagnostics.kclMax / maxI;
    s.diagnostics.voltageDropRelative = s.diagnostics.voltageDropMax / maxV;
    s.diagnostics.powerError = std::max(std::abs(s.idealSourcePower - totalPower), std::abs(s.sourcePower - networkPower));
    auto idealRelative = std::abs(s.idealSourcePower - totalPower) / std::max({1., std::abs(s.idealSourcePower), sumMagnitudes});
    auto originRelative = std::abs(s.sourcePower - networkPower) / std::max({1., std::abs(s.sourcePower), networkMagnitudes});
    s.diagnostics.powerRelative = std::max(idealRelative, originRelative);
    if (std::max({s.diagnostics.kclRelative, s.diagnostics.powerRelative, s.diagnostics.voltageDropRelative}) > 1e-8)
        throw NetworkError("La solucion no cumple LCK, caidas o balance complejo dentro de 1e-8.");
    return s;
}
}
