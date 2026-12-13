#include "radial/editing.hpp"
#include "radial/io.hpp"
#include <cmath>
#include <iostream>
using namespace radial;
void check(bool ok, const char *label) {
    if (!ok)
        throw std::runtime_error(label);
}
void reject(const Json &n) {
    try {
        solveNetwork(n);
    } catch (const NetworkError &) {
        return;
    }
    throw std::runtime_error("Debía rechazarse la red");
}
int main() {
    try {
        auto demo = loadNetwork(std::filesystem::path(RADIAL_SOURCE_DIR) / "scenarios/subestacion.json");
        auto s = solveNetwork(demo);
        check(s.diagnostics.powerRelative < 1e-9 && s.iterations > 1, "Balance de potencia");
        check(std::abs(s.loadPowers.at("C1") - Complex(54000, 19500)) < .001, "P constante");
        check(std::abs(s.branchCurrents.at("line:L3:n")) > 1, "Desbalance");
        auto &l3 = s.lineFlows.at("L3");
        check(l3.from == 10 && l3.to == 30 && l3.conductors.size() == 4, "Ruta B10 a B30");
        check(std::abs(l3.total.receiving - s.loadPowers.at("C2")) < 1e-6, "Recepción con neutro");
        check(std::abs(l3.total.loss - s.segmentPowers.at("L3")) < 1e-6, "Pérdidas por I cuadrado");
        check(std::abs(l3.total.sending + s.lineFlows.at("L2").total.sending - s.transformerOutput.at("T1")) <
                  1e-6,
              "Derivación en BT");
        check(solutionJson(s).at("line_flows").at("L3").at("conductors").contains("n"),
              "Exportación por conductor");
        for (const auto &sample : exampleNetworks()) {
            auto study = solveNetwork(sample.second);
            for (auto &[key, f] : study.lineFlows) {
                for (auto &[phase, m] : f.conductors)
                    check(std::abs(m.sending - m.receiving - m.loss) <
                              1e-7 * std::max(1., std::abs(m.sending)),
                          "Flujo por fase");
            }
        }
        Json bench = Json::parse(
            R"({"source":{"v_ll":400},"segments":[{"id":"r","from_bus":0,"to_bus":1,"z":{"a":[1,0],"b":[1,0],"c":[1,0]},"neutral_z":[1,0]}],"loads":[{"id":"z","kind":"LN","bus":1,"z":{"a":[8,0]}}]})");
        auto f = solveNetwork(bench).lineFlows.at("r");
        double i2 = 400. * 400. / 300.;
        check(std::abs(f.total.sending - 10. * i2) < 1e-7 && std::abs(f.total.receiving - 8. * i2) < 1e-7 &&
                  std::abs(f.conductors.at("n").loss - i2) < 1e-7,
              "Ejemplo analítico R fase + carga + R neutro");
        bench["loads"].clear();
        bench["banks"] =
            Json::array({{{"id", "cap"}, {"bus", 1}, {"mode", "kvar"}, {"value", 1.}, {"connection", "D"}}});
        check(solveNetwork(bench).lineFlows.at("r").total.sending.imag() < 0, "Q capacitiva");
        auto bad = demo;
        bad["segments"][0]["from_bus"] = 10;
        reject(bad);
        bad = demo;
        bad["segments"][2]["to_bus"] = 20;
        reject(bad);
        bad = demo;
        bad["buses"][3]["v_ll"] = 380;
        reject(bad);
        bad = demo;
        bad["loads"][1]["zip_p"] = {.3, .3, .3};
        reject(bad);
        bad = demo;
        bad["transformers"][0]["pcu_w"] = 50000;
        reject(bad);
        auto n = Json::parse(
            R"({"source":{"v_ll":12000},"buses":[{"id":0,"v_ll":12000},{"id":7,"v_ll":400}],"transformers":[{"id":"T","from_bus":0,"to_bus":7,"uk_pct":0}]})");
        auto &tx = n["transformers"][0];
        for (auto group : {"Dyn11", "Dyn1", "YNyn0"}) {
            tx["group"] = group;
            auto a = solveNetwork(n);
            double angle = tx["group"] == "Dyn11" ? 30. : tx["group"] == "Dyn1" ? -30. : 0.;
            check(std::abs(a.voltages.at("7:a") - polarDegrees(400 / std::sqrt(3.), angle)) < 1e-7, "Reloj");
        }
        tx["tap_pct"] = 5;
        check(std::abs(std::abs(solveNetwork(n).voltages.at("7:a")) - 400 / std::sqrt(3.) / 1.05) < 1e-7,
              "Tap");
        tx["tap_pct"] = 0;
        tx["p0_w"] = 500;
        tx["i0_pct"] = 1.2;
        tx["uk_pct"] = 5;
        tx["pcu_w"] = 4000;
        check(std::abs(solveNetwork(n).sourcePower.real() - 500) < .001, "Pérdidas en vacío");
        auto z = Json::parse(
            R"({"source":{"v_ll":360},"buses":[{"id":0,"v_ll":400}],"loads":[{"id":"c","bus":0,"kind":"LL","phases":"ab","pq":{"ab":[1000,500]},"zip_p":[0.2,0.3,0.5],"zip_q":[0.5,0.3,0.2]}]})");
        for (auto m : {"I", "CP", "ZIP"}) {
            z["loads"][0]["model"] = m;
            auto p = solveNetwork(z).loadPowers.at("c");
            Complex expected = std::string(m) == "I"    ? Complex(900, 450)
                               : std::string(m) == "CP" ? Complex(1000, 500)
                                                        : Complex(932, 437.5);
            check(std::abs(p - expected) < 1e-5, "Dependencia de tensión");
        }
        z["loads"].clear();
        for (int i = 1; i < 1000; ++i) {
            auto line = editing::newSegment(i);
            line["from_bus"] = (i - 1) / 2;
            z["segments"].push_back(line);
            z["buses"].push_back({{"id", i}, {"v_ll", 400}});
        }
        z["loads"].push_back(
            {{"id", "end"}, {"kind", "LN"}, {"bus", 999}, {"model", "Z"}, {"z", {{"a", {200., 0.}}}}});
        auto large = solveNetwork(z);
        check(large.voltages.size() == 4000 && large.loadPowers.at("end").real() > 200, "1.000 barras");
        std::cout << "OK: 1000 barras, 3 grupos, tap, desbalance, vacio, CP/I/ZIP, validacion.\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
