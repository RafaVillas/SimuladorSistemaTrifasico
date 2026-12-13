#pragma once
#include "radial/editing.hpp"
#include "radial/io.hpp"
#include <QtWidgets/QtWidgets>
using namespace radial;
using S = QString;
using Key = std::string;
inline S str(const Key &s) { return S::fromStdString(s); }
inline S txt(const Json &j, const Key &k) { return str(j.at(k).get<Key>()); }
inline S fmt(double x, int p = 1) { return S::number(std::abs(x)<0.5*std::pow(10.,-p) ? 0. : x, 'f', p); }
inline S id(int b) { return "B" + S::number(b); }
inline S uid(const Key &c, const Json &o) {
    return str(c) + "/" + (c == "buses" ? id(o.at("id")) : txt(o, "id"));
}
inline const std::vector<Key> groups = {"buses", "segments", "transformers", "loads", "banks", "faults"};
inline Json *findItem(Json &n, S key) {
    for (auto &c : groups)
        for (auto &o : n[c])
            if (uid(c, o) == key)
                return &o;
    return nullptr;
}
inline double volts(const Json &n, int bus) {
    for (auto &b : n.at("buses"))
        if (b["id"] == bus)
            return b["v_ll"];
    throw NetworkError("Barra inexistente");
}
inline Json upgrade(Json n) {
    n = validateNetwork(n);
    if (!n.contains("buses")) {
        auto add = [&](int k) {
            n["buses"].push_back(
                {{"id", k}, {"name", "Barra " + std::to_string(k)}, {"v_ll", n["source"]["v_ll"]}});
        };
        add(0);
        for (auto &e : n["segments"])
            add(e["to_bus"]);
    }
    n["schema_version"] = 3;
    return n;
}
inline S label(const Key &c) {
    if (c == "segments")
        return "Línea";
    if (c == "transformers")
        return "Transformador";
    if (c == "loads")
        return "Carga";
    if (c == "banks")
        return "Banco";
    if (c == "faults")
        return "Falla";
    return "Barra";
}
inline bool edge(const Key &c) { return c == "segments" || c == "transformers"; }
inline S unit(double v) {
    return v >= 1000 ? S::number(v / 1000, 'g', 5) + " kV" : S::number(v, 'g', 5) + " V";
}
inline S power(Complex v) { return fmt(v.real() / 1000) + " kW   " + fmt(v.imag() / 1000) + " kvar"; }
inline S connectionName(S k) {
    static const QMap<S, S> names{{"Y", "Estrella (Y)"},
                                  {"D", "Triángulo (Δ)"},
                                  {"LN", "Fase a neutro (LN)"},
                                  {"LL", "Entre fases (LL)"},
                                  {"LG", "Fase a tierra (LG)"},
                                  {"LLG", "Dos fases a tierra (LLG)"},
                                  {"3LG", "Trifásica a tierra (3LG)"},
                                  {"finite", "Con impedancia"},
                                  {"open", "Abierto"},
                                  {"ideal", "Ideal"},
                                  {"bus", "Conectado a barra"},
                                  {"floating", "Flotante"}};
    return names.value(k, k);
}
inline S busText(const Json &b) {
    return id(b.at("id")) + " · " + txt(b, "name") + " · " + unit(b.at("v_ll"));
}
