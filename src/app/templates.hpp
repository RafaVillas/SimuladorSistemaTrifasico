#pragma once
#include "radial/editing.hpp"
#include <set>
namespace radial::editing {
// Synthetic campus at 12 kV. Bus numbers are independent of the drawing.
inline Json campus() {
    Json net = {{"schema_version", 3},
                {"name", "Parque industrial · 12 kV"},
                {"source", {{"v_ll", 12000}, {"frequency_hz", 50}}},
                {"buses", Json::array()},
                {"segments", Json::array()},
                {"loads", Json::array()},
                {"banks", Json::array()},
                {"transformers", Json::array()}};
    net["buses"].push_back({{"id", 0}, {"name", "Subestación principal"}, {"v_ll", 12000}});
    int next = 0;
    auto span = [&](int from, const std::string &name, bool transformer = false) {
        int b = ++next;
        std::string tag = std::to_string(b);
        net["buses"].push_back({{"id", b}, {"name", name}, {"v_ll", transformer ? 400 : 12000}});
        if (transformer) {
            net["transformers"].push_back({{"id", "T" + tag},
                                           {"name", name},
                                           {"from_bus", from},
                                           {"to_bus", b},
                                           {"kva", 250},
                                           {"group", "Dyn11"},
                                           {"uk_pct", 5},
                                           {"pcu_w", 3100},
                                           {"i0_pct", 1.2},
                                           {"p0_w", 490}});
        } else {
            auto e = newSegment(b);
            e["from_bus"] = from;
            e["length_km"] = .32 + .17 * (b % 6);
            e["id"] = "L" + tag;
            e["name"] = name;
            net["segments"].push_back(e);
        }
        return b;
    };
    auto load = [&](int b, double kw) {
        std::string tag = std::to_string(b);
        Json d = {{"id", "C" + tag}, {"name", "Consumo " + tag}, {"bus", b}, {"kind", "Y"}, {"model", "CP"}};
        for (auto p : {"a", "b", "c"})
            d["pq"][p] = {1000. * kw / 3, 120. * kw};
        net["loads"].push_back(d);
    };
    int i = 0;
    for (std::string zone : {"Norte", "Talleres", "Logística", "Procesos", "Servicios"}) {
        int a = span(0, zone);
        int b = span(a, "Patio " + zone);
        int c = span(b, "Nave " + zone);
        int low = span(c, "BT " + zone, true);
        load(low, 88 + 13 * i);
        load(a, 65 + 11 * i);
        if (i % 2 == 0) {
            int other = span(i == 2 ? a : b, "Anexo " + zone);
            load(other, 52 + 7 * i);
            if (i != 2)
                load(span(other, "Bodega " + zone), 60);
        }
        if (i % 2 == 1)
            net["banks"].push_back({{"id", "BC" + std::to_string(i)},
                                    {"name", "Banco " + zone},
                                    {"bus", low},
                                    {"mode", "kvar"},
                                    {"value", 24.},
                                    {"connection", "D"}});
        ++i;
    }
    return net;
}
struct Template {
    std::string kind;
    Json equipment;
    double primary{}, secondary{};
    Json encode() const {
        return {{"kind", kind}, {"equipment", equipment}, {"primary", primary}, {"secondary", secondary}};
    }
    static Template decode(const Json &j) {
        Template r{j.at("kind"), j.at("equipment"), j.at("primary"), j.at("secondary")};
        if (!std::set<std::string>{"segments", "transformers", "loads", "banks", "faults"}.contains(r.kind) ||
            !r.equipment.at("name").is_string() || !r.equipment.at("id").is_string() || r.primary <= 0)
            throw NetworkError("Plantilla inválida.");
        return r;
    }
    // A repeat never takes the original bus IDs or any children with it.
    std::string append(Json &net, int target, double level) const {
        if (level != primary)
            throw NetworkError("Nivel de tensión incompatible con la plantilla. Elige otra barra.");
        auto d = equipment;
        auto &devices = net.at(kind);
        auto id = uniqueId(devices, kind == "segments"       ? "L"
                                    : kind == "transformers" ? "T"
                                    : kind == "banks"        ? "BC"
                                    : kind == "loads"        ? "C"
                                                             : "F");
        auto old = d.at("id").get<std::string>();
        auto name = d.at("name").get<std::string>();
        auto suffix = " · " + old;
        if (name.ends_with(suffix))
            name.resize(name.size() - suffix.size());
        d["name"] = name == old ? id : name + " · " + id;
        d["id"] = id;
        if (kind == "segments" || kind == "transformers") {
            int k = 0;
            for (auto &b : net.at("buses"))
                k = std::max(k, b.at("id").get<int>() + 1);
            net["buses"].push_back({{"id", k}, {"name", "Barra " + std::to_string(k)}, {"v_ll", secondary}});
            d["from_bus"] = target;
            d["to_bus"] = k;
        } else
            d["bus"] = target;
        devices.push_back(d);
        return kind + "/" + id;
    }
};
} // namespace radial::editing
