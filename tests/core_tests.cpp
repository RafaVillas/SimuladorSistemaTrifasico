#include "radial/core.hpp"
#include <cmath>
#include <functional>
#include <iostream>
#include <limits>
#include <numbers>
#include <string>

using namespace radial;
namespace {
int checks = 0;
void require(bool value, const std::string& label) {
    ++checks;
    if (!value) throw std::runtime_error(label);
}
void close(Complex actual, Complex expected, const std::string& label, double tolerance = 1e-8) {
    require(std::abs(actual - expected) <= tolerance + 1e-9 * std::abs(expected), label);
}
void rejects(const std::function<void()>& f, const std::string& label) {
    bool threw = false;
    try { f(); } catch (const NetworkError&) { threw = true; }
    require(threw, label);
}
Json pair(Complex z) { return Json::array({z.real(), z.imag()}); }
Json base(Complex line = {.15, .12}, Complex load = {10, 6}) {
    Json n = {{"schema_version", 2}, {"name", "Analitico"},
        {"source", {{"v_ll", 380.}, {"frequency_hz", 50.}, {"sequence", "abc"}, {"angle_deg", 0.}}},
        {"conductors", 4}, {"demand_multiplier", 1.}, {"earth_return_z", {0., 0.}},
        {"segments", Json::array({{{"id", "s1"}, {"from_bus", 0}, {"to_bus", 1}, {"length_km", .2},
            {"impedance_unit", "ohm"}, {"z", {{"a", pair(line)}, {"b", pair(line)}, {"c", pair(line)}}},
            {"neutral_mode", "finite"}, {"neutral_z", {.2, .1}}}})},
        {"loads", Json::array({{{"id", "l1"}, {"bus", 1}, {"kind", "Y"}, {"enabled", true},
            {"neutral", "bus"}, {"model", "Z"}, {"multiplier", 1.},
            {"z", {{"a", pair(load)}, {"b", pair(load)}, {"c", pair(load)}}}}})},
        {"banks", Json::array()}, {"faults", Json::array()}};
    return n;
}
void conservation(const Solution& s) {
    Complex load{}, bank{}, line{}, fault{};
    for (auto [id, v] : s.loadPowers) load += v;
    for (auto [id, v] : s.bankPowers) bank += v;
    for (auto [id, v] : s.segmentPowers) line += v;
    for (auto [id, v] : s.faultPowers) fault += v;
    close(s.sourcePower, load + bank + line + fault + s.earthPower, "Balance barra0");
    close(s.idealSourcePower, s.sourcePower + s.sourceLossPower, "Balance fuente interna");
    require(s.diagnostics.kclRelative < 1e-9, "Residual LCK");
    require(s.diagnostics.powerRelative < 1e-9, "Residual potencia");
    require(s.diagnostics.voltageDropRelative < 1e-10, "Residual caida");
    for (const auto& b : s.topology.branches) {
        auto i = s.branchCurrents.at(b.id);
        close(s.voltages.at(b.u) - s.voltages.at(b.v), b.z * i, "Caida rama " + b.id);
        close(s.branchPowers.at(b.id), std::norm(i) * b.z, "Potencia rama " + b.id);
    }
}
void balancedCases() {
    Complex zl{.15, .12}, zload{10, 6};
    for (double voltage : {380., 12000.}) for (const std::string sequence : {"abc", "acb"}) for (double angle : {-135., 0., 32.}) {
        auto n = base(zl, zload);
        n["source"]["v_ll"] = voltage; n["source"]["sequence"] = sequence; n["source"]["angle_deg"] = angle;
        auto s = solveNetwork(n);
        auto e = polarDegrees(voltage / std::sqrt(3.), angle);
        auto i = e / (zl + zload);
        auto u = zload * i;
        close(s.branchCurrents.at("line:s1:a"), i, "Serie balanceada I");
        close(s.voltages.at("1:a"), u, "Serie balanceada U");
        close(s.branchCurrents.at("line:s1:n"), {}, "Neutro balanceado");
        close(s.sourcePower, 3. * e * std::conj(i), "S con conjugacion");
        close(std::abs(s.voltages.at("1:a") - s.voltages.at("1:b")), std::sqrt(3.) * std::abs(u), "Magnitudes linea/fase");
        auto vab = s.voltages.at("1:a") - s.voltages.at("1:b");
        close(vab, polarDegrees(std::sqrt(3.), sequence == "abc" ? 30. : -30.) * u, "Angulo linea/fase");
        conservation(s);
    }
}
void yDeltaAndUnbalancedBranches() {
    auto y = base({.2, .1}, {20, 15});
    y["segments"][0]["neutral_mode"] = "ideal";
    auto delta = y;
    delta["loads"][0]["kind"] = "D";
    delta["loads"][0]["z"] = {{"ab", {60., 45.}}, {"bc", {60., 45.}}, {"ca", {60., 45.}}};
    auto a = solveNetwork(y), b = solveNetwork(delta);
    close(a.sourcePower, b.sourcePower, "Equivalencia Y D potencia");
    for (auto p : {"a", "b", "c"}) close(a.branchCurrents.at(std::string("line:s1:") + p), b.branchCurrents.at(std::string("line:s1:") + p), "Equivalencia I linea");
    close(std::abs(b.branchCurrents.at("line:s1:a")), std::sqrt(3.) * std::abs(b.branchCurrents.at("load:l1:ab")), "Ilinea sqrt3 Ibranch");
    delta["loads"][0]["z"]["ab"] = {18., -4.};
    auto u = solveNetwork(delta);
    close(u.branchCurrents.at("load:l1:ab"), (u.voltages.at("1:a") - u.voltages.at("1:b")) / Complex(18, -4), "Delta rama propia");
    close(u.branchCurrents.at("line:s1:a"), u.branchCurrents.at("load:l1:ab") - u.branchCurrents.at("load:l1:ca"), "Ia=Iab-Ica");
    close(u.branchCurrents.at("line:s1:b"), u.branchCurrents.at("load:l1:bc") - u.branchCurrents.at("load:l1:ab"), "Ib=Ibc-Iab");
    require(std::abs(std::abs(u.branchCurrents.at("line:s1:a")) - std::sqrt(3.) * std::abs(u.branchCurrents.at("load:l1:ab"))) > .01, "No imponer sqrt3 en desbalance");
    conservation(u);
}
void neutralCases() {
    auto n = base({.12, .08});
    n["loads"][0]["z"] = {{"a", {8., 4.}}, {"b", {18., 8.}}, {"c", {30., 12.}}};
    for (const std::string mode : {"ideal", "finite", "open"}) {
        n["segments"][0]["neutral_mode"] = mode;
        n["segments"][0]["neutral_z"] = {.3, .15};
        auto s = solveNetwork(n);
        Complex sumY{}, sumYE{};
        for (auto p : {"a", "b", "c"}) {
            auto yt = 1. / (Complex(.12, .08) + pairComplex(n["loads"][0]["z"][p]));
            sumY += yt; sumYE += yt * s.voltages.at(std::string("0:") + p);
        }
        Complex expected{};
        if (mode != "ideal") expected = sumYE / (sumY + (mode == "finite" ? 1. / Complex(.3, .15) : Complex{}));
        close(s.voltages.at("1:n"), expected, "Neutro por admitancias " + mode);
        if (mode == "open") require(!s.branchCurrents.contains("line:s1:n"), "Neutro abierto sin rama");
        else close(s.branchCurrents.at("line:s1:n"), mode == "ideal" ? -(s.branchCurrents.at("line:s1:a") + s.branchCurrents.at("line:s1:b") + s.branchCurrents.at("line:s1:c")) : -expected / Complex(.3, .15), "Corriente neutro");
        conservation(s);
    }
    n["conductors"] = 3;
    n["loads"][0]["neutral"] = "floating";
    auto s = solveNetwork(n);
    require(s.voltages.contains("load:l1:n"), "Estrella propia");
    require(!s.voltages.contains("1:n"), "No neutro ficticio");
    close(s.branchCurrents.at("line:s1:a") + s.branchCurrents.at("line:s1:b") + s.branchCurrents.at("line:s1:c"), {}, "Suma corrientes 3 hilos");
    conservation(s);
}
void pqBanksAndScaling() {
    auto n = base({0., 0.});
    n["segments"][0]["neutral_mode"] = "ideal";
    auto& l = n["loads"][0];
    l["model"] = "PQ"; l["v_nom"] = 380. / std::sqrt(3.);
    l["pq"] = {{"a", {2000., 1000.}}, {"b", {2000., 1000.}}, {"c", {2000., 1000.}}};
    auto a = solveNetwork(n);
    close(a.loadPowers.at("l1"), {6000, 3000}, "PQ nominal convierte Z");
    n["source"]["v_ll"] = 190.;
    auto b = solveNetwork(n);
    close(b.loadPowers.at("l1"), {1500, 750}, "P de Z cambia con V al cuadrado");
    n["demand_multiplier"] = 2.;
    n["loads"][0]["multiplier"] = 1.5;
    auto c = solveNetwork(n);
    close(c.loadPowers.at("l1"), {4500, 2250}, "Multiplicadores escalan admitancia");
    n["loads"][0]["branch_multipliers"] = {{"a", 0.}, {"b", .5}, {"c", 1.}};
    auto d = solveNetwork(n);
    require(!d.branchCurrents.contains("load:l1:a"), "Rama factor0 desaparece");
    close(d.loadPowers.at("l1"), {2250, 1125}, "Desbalance por ramas");
    n["loads"][0]["enabled"] = false;
    n["banks"] = Json::array({{{"id", "c1"}, {"bus", 1}, {"connection", "Y"}, {"neutral", "bus"}, {"mode", "uf"}, {"value", 40.}}});
    auto capY = solveNetwork(n);
    double omega = 2 * std::numbers::pi * 50.;
    close(capY.bankPowers.at("c1"), {0., -omega * 40e-6 * 190. * 190.}, "Q capacitiva Y negativa");
    n["banks"][0]["connection"] = "D";
    auto capD = solveNetwork(n);
    close(capD.bankPowers.at("c1"), 3. * capY.bankPowers.at("c1"), "Banco delta triple con igual C");
    n["banks"][0]["mode"] = "kvar"; n["banks"][0]["value"] = 2.; n["banks"][0]["v_nom_ll"] = 190.;
    auto nominalBank = solveNetwork(n);
    close(nominalBank.bankPowers.at("c1"), {0, -2000}, "Banco kvar total nominal");
    n["banks"][0]["enabled"] = false;
    auto off = solveNetwork(n);
    close(off.sourcePower, {}, "Todo desconectado");
    require(std::isnan(powerFactor(off.sourcePower)), "FP apagado indefinido");
    conservation(off);
    auto original = base();
    auto proposal = suggestBank(original, 1, "Y", .95);
    require(proposal.capacitanceUf > 0., "C sugerida positiva");
    require(proposal.achievedPf > powerFactor(proposal.before.sourcePower), "FP compensado mejora caso didactico");
    require(std::abs(proposal.achievedPf - .95) > 1e-6, "Objetivo no se impone");
    conservation(proposal.after);
}
void singlePhaseAndSourceUnbalance() {
    auto n = base();
    n["source"]["unbalanced"] = true;
    n["source"]["phases"] = {{"a", {{"magnitude_v", 220.}, {"angle_deg", 15.}}},
        {"b", {{"magnitude_v", 210.}, {"angle_deg", -107.}}}, {"c", {{"magnitude_v", 230.}, {"angle_deg", 133.}}}};
    n["loads"][0]["kind"] = "LN"; n["loads"][0]["phases"] = "a";
    auto s = solveNetwork(n);
    auto expected = polarDegrees(220., 15.) / (Complex(.15, .12) + Complex(10, 6) + Complex(.2, .1));
    close(s.branchCurrents.at("line:s1:a"), expected, "Monofasico con retorno neutro");
    close(s.branchCurrents.at("line:s1:n"), -expected, "Retorno monofasico");
    close(s.voltages.at("0:c"), polarDegrees(230., 133.), "Fuente individual absoluta");
    n["conductors"] = 3;
    rejects([&] { solveNetwork(n); }, "LN activa incompatible3");
    n["loads"][0]["enabled"] = false;
    conservation(solveNetwork(n));
}
void faults() {
    auto n = base({.8, .3});
    n["loads"] = Json::array();
    n["source"]["z"] = {{"a", {.12, .25}}, {"b", {.12, .25}}, {"c", {.12, .25}}};
    n["earth_return_z"] = {.5, .1};
    Complex zs{.12, .25}, zl{.8, .3}, zg{.5, .1};
    for (Complex zf : {Complex{}, Complex(.04, .02)}) {
        n["faults"] = Json::array({{{"id", "f1"}, {"bus", 1}, {"kind", "LG"}, {"phases", "a"}, {"z", pair(zf)}}});
        auto lg = solveNetwork(n);
        auto e = polarDegrees(380. / std::sqrt(3.), 0.);
        auto ia = e / (zs + zl + zf + zg);
        close(lg.branchCurrents.at("fault:f1:a"), ia, "LG analitica serie");
        close(lg.branchCurrents.at("earth:return"), ia, "Retorno tierra exacto");
        close(lg.voltages.at("earth"), zg * ia, "Elevacion de potencial tierra");
        close(lg.voltages.at("1:a") - lg.voltages.at("earth"), zf * ia, "Contacto falla0 o finito");
        require(std::abs(lg.voltages.at("1:a")) > 1., "Falla franca no fuerza tierra local a0 si retornofinito");
        conservation(lg);
        n["faults"][0]["kind"] = "LL"; n["faults"][0]["phases"] = "ab";
        auto ll = solveNetwork(n);
        auto eab = e - polarDegrees(380. / std::sqrt(3.), -120.);
        auto iab = eab / (2. * (zs + zl) + zf);
        close(ll.branchCurrents.at("fault:f1:ab"), iab, "LL analitica");
        close(ll.branchCurrents.at("line:s1:a"), iab, "LL Ia");
        close(ll.branchCurrents.at("line:s1:b"), -iab, "LL Ib");
        require(!ll.voltages.contains("earth"), "LL no conecta tierra");
        conservation(ll);
        n["faults"][0]["kind"] = "LLG";
        auto llg = solveNetwork(n);
        Complex e2 = polarDegrees(380. / std::sqrt(3.), -120.);
        auto zp = zs + zl;
        auto vpoint = (e / zp + e2 / zp) / (2. / zp + 1. / (zf + zg));
        close(llg.voltages.at("fault:f1:point"), vpoint, "LLG punto comun porLCK");
        close(llg.branchCurrents.at("fault:f1:a"), (e - vpoint) / zp, "LLG Ia independiente");
        close(llg.branchCurrents.at("earth:return"), vpoint / (zf + zg), "LLG corriente tierra");
        conservation(llg);
        n["faults"][0]["kind"] = "3LG"; n["faults"][0]["phases"] = "abc";
        auto three = solveNetwork(n);
        close(three.branchCurrents.at("fault:f1:a"), e / (zs + zl), "3LG balanceada analitica");
        close(three.branchCurrents.at("earth:return"), {}, "3LG balanceada sumasI0");
        conservation(three);
    }
    n["faults"][0]["enabled"] = false;
    auto off = solveNetwork(n);
    require(off.faultPowers.at("f1") == Complex{}, "Falla desactivada");
    close(off.sourcePower, {}, "Sin carga/falla consumo0");
    auto impossible = base({0, 0});
    impossible["faults"] = Json::array({{{"id", "bad"}, {"bus", 0}, {"kind", "LG"}, {"phases", "a"}, {"z", {0., 0.}}}});
    rejects([&] { solveNetwork(impossible); }, "Cortocircuito sobre fuente ideal rechaza");
}
void validation() {
    auto n = base();
    n["segments"][0]["z"]["a"] = {-1., 0.};
    rejects([&] { solveNetwork(n); }, "Resistencia negativa");
    n = base(); n["loads"][0]["z"]["a"] = {0., 0.};
    rejects([&] { solveNetwork(n); }, "CargaZ0 no se confunde con falla");
    n = base(); n["segments"][0]["from_bus"] = 2;
    rejects([&] { solveNetwork(n); }, "Topologia cadena invalida");
    n = base(); n["loads"][0]["z"] = nullptr;
    rejects([&] { solveNetwork(n); }, "TipoJSONnulo");
    n = base(); n["source"]["v_ll"] = std::numeric_limits<double>::infinity();
    rejects([&] { solveNetwork(n); }, "Valores no finitos");
    n = base(); n["source"]["unbalanced"] = "false";
    rejects([&] { solveNetwork(n); }, "BooleanoJSON real");
    n = base(); n["loads"] = Json::array(); n["segments"][0]["neutral_mode"] = "open";
    auto segment = n["segments"][0]; segment["id"] = "s2"; segment["from_bus"] = 1; segment["to_bus"] = 2; segment["neutral_mode"] = "finite";
    n["segments"].push_back(segment);
    rejects([&] { solveNetwork(n); }, "Isla neutro sin referencia");
}
}
int main() {
    try {
        balancedCases(); yDeltaAndUnbalancedBranches(); neutralCases(); pqBanksAndScaling(); singlePhaseAndSourceUnbalance(); faults(); validation();
        std::cout << "Core: " << checks << " comprobaciones aprobadas.\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Fallo tras " << checks << " comprobaciones: " << e.what() << '\n';
        return 1;
    }
}
