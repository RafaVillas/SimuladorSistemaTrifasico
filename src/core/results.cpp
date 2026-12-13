#include "radial/core.hpp"
#include <algorithm>
#include <cmath>

namespace radial {
Solution solveNetwork(const Json& network) {
    Solution s;
    s.topology = buildTopology(network);
    // Iteración de admitancias equivalentes. Se verifica con la tensión
    // obtenida en los bornes reales de cada rama, incluido el neutro local.
    NodalResult nodal;
    for(;;){
        nodal=solveTopology(s.topology);
        ++s.iterations;
        double residual=0;
        std::vector<Complex> updates;
        for(const auto& load:s.topology.nonlinear){
            const auto& b=s.topology.branches[load.branch];
            auto u=nodal.voltages.at(b.u)-nodal.voltages.at(b.v);
            double v=std::abs(u)/load.volts;
            if(v<1e-5)throw NetworkError(b.id+": tensión insuficiente para I/PQ/ZIP.");
            auto f=[v](const auto& k){return k[0]*v*v+k[1]*v+k[2];};
            Complex target(load.nominal.real()*f(load.p),load.nominal.imag()*f(load.q));
            Complex actual=u*std::conj(nodal.currents.at(b.id));
            residual=std::max(residual,std::abs(actual-target)/std::max(1.,std::abs(target)));
            updates.push_back(1./(.35/b.z+.65*std::conj(target)/std::norm(u)));
        }
        if(residual<1e-9)break;
        if(s.iterations>=100)throw NetworkError("No convergió la carga I/PQ/ZIP en 100 iteraciones. Revise demanda y tensión.");
        for(size_t k=0;k<updates.size();++k)s.topology.branches[s.topology.nonlinear[k].branch].z=updates[k];
    }
    s.voltages = std::move(nodal.voltages);
    s.branchCurrents = std::move(nodal.currents);
    s.diagnostics.conditionNumber = nodal.conditionNumber;
    s.diagnostics.matrixRelative = nodal.matrixRelative;
    const auto& n = s.topology.network;
    for (const auto& l : n["loads"]) s.loadPowers[l["id"].get<std::string>()] = {};
    for (const auto& l : n["banks"]) s.bankPowers[l["id"].get<std::string>()] = {};
    for (const auto& l : n["segments"]) {
        auto id=l["id"].get<std::string>();
        s.segmentPowers[id]={};
        auto& link=s.lineFlows[id];
        link.from=l["from_bus"];
        link.to=l["to_bus"];
    }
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
        if(b.kind!="tx_h"&&b.kind!="tx_l") s.diagnostics.voltageDropMax = std::max(s.diagnostics.voltageDropMax, std::abs(u - b.z * i));
        if (b.kind == "source") s.sourceLossPower += power;
        else {
            networkOutgoing[b.u] += i; networkOutgoing[b.v] -= i;
            networkPower += power;
            networkMagnitudes += std::abs(power);
        }
        if(b.kind.starts_with("tx_"))s.transformerLosses[b.owner]+=power;
        if(b.kind=="tx_l")s.transformerOutput[b.owner]-=power;
        if (b.kind == "load") s.loadPowers[b.owner] += power;
        else if (b.kind == "bank") s.bankPowers[b.owner] += power;
        else if (b.kind == "line") {
            auto& link=s.lineFlows.at(b.owner);
            auto& lane=link.conductors[b.phase];
            lane={s.voltages.at(b.u)*std::conj(i),s.voltages.at(b.v)*std::conj(i),b.z*std::norm(i)};
            link.total.add(lane);
            s.segmentPowers[b.owner] += power;
        }
        else if (b.kind == "fault") s.faultPowers[b.owner] += power;
        else if (b.kind == "earth") s.earthPower += power;
    }
    for(const auto& [id,link]:s.lineFlows){
        auto& f=link.total;
        double scale=std::max({1.,std::abs(f.sending),std::abs(f.receiving),std::abs(f.loss)});
        if(std::abs(f.sending-f.receiving-f.loss)>1e-8*scale)
            throw NetworkError(id+": balance complejo de línea fuera de tolerancia.");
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
