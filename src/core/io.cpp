#include "radial/io.hpp"
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>

namespace radial {
namespace {
Json complexJson(Complex value) {
    return Json{{"re", value.real()}, {"im", value.imag()},
                {"magnitude", std::abs(value)},
                {"angle_deg", std::arg(value) * 180.0 / std::acos(-1.0)}};
}
Json complexMap(const std::map<std::string, Complex>& values) {
    auto result = Json::object();
    for (const auto& [name, value] : values) result[name] = complexJson(value);
    return result;
}
std::string csvText(const std::string& input) {
    std::string result = "\"";
    for (char c : input) result += c == '"' ? "\"\"" : std::string(1, c);
    return result + '"';
}
}

Json loadNetwork(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw NetworkError("No se pudo abrir el archivo de red.");
    std::error_code error;
    const auto size = std::filesystem::file_size(path, error);
    if (!error && size > 32'000'000) throw NetworkError("La configuración JSON supera 32 MB.");
    try {
        Json input = Json::parse(file);
        return validateNetwork(input);
    } catch (const nlohmann::json::exception& problem) {
        throw NetworkError(std::string("JSON inválido: ") + problem.what());
    }
}

void saveNetwork(const Json& network, const std::filesystem::path& path) {
    const auto normalized = validateNetwork(network);
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file) throw NetworkError("No se pudo crear el archivo de red.");
    file << normalized.dump(2) << '\n';
    file.close();
    if (!file) throw NetworkError("No se pudo terminar de guardar la configuración.");
}

Json solutionJson(const Solution& s) {
    const auto& d = s.diagnostics;
    Json branches = Json::array();
    for (const auto& b : s.topology.branches) {
        const auto voltage = s.voltages.at(b.u) - s.voltages.at(b.v);
        branches.push_back({{"id", b.id}, {"u", b.u}, {"v", b.v}, {"kind", b.kind},
                            {"owner", b.owner}, {"phase", b.phase},
                            {"z", b.kind=="tx_h"||b.kind=="tx_l"?Json(nullptr):Json::array({b.z.real(), b.z.imag()})},
                            {"voltage", complexJson(voltage)},
                            {"current", complexJson(s.branchCurrents.at(b.id))},
                            {"power", complexJson(s.branchPowers.at(b.id))}});
    }
    Json result{{"schema_version", 2}, {"name", s.topology.network.value("name", "Red")},
                {"convention", "RMS; S=U*conj(I); source_power entregada en barra 0; ramas absorben"},
                {"source_power", complexJson(s.sourcePower)},
                {"ideal_source_power", complexJson(s.idealSourcePower)},
                {"source_loss_power", complexJson(s.sourceLossPower)},
                {"earth_power", complexJson(s.earthPower)},
                {"voltages", complexMap(s.voltages)},
                {"branch_currents", complexMap(s.branchCurrents)},
                {"branch_powers", complexMap(s.branchPowers)},
                {"load_powers", complexMap(s.loadPowers)},
                {"bank_powers", complexMap(s.bankPowers)},
                {"segment_powers", complexMap(s.segmentPowers)},
                {"fault_powers", complexMap(s.faultPowers)}, {"branches", branches},
                {"diagnostics", {{"condition_number", d.conditionNumber}, {"kcl_max_a", d.kclMax},
                    {"kcl_relative", d.kclRelative}, {"power_error_va", d.powerError},
                    {"power_relative", d.powerRelative}, {"voltage_drop_max_v", d.voltageDropMax},
                    {"voltage_drop_relative", d.voltageDropRelative}, {"matrix_relative", d.matrixRelative}}}};
    result["schema_version"]=s.topology.network.at("schema_version");
    result["transformer_losses"]=complexMap(s.transformerLosses);
    result["transformer_output"]=complexMap(s.transformerOutput);
    auto transfer=[](const Transfer& t){
        return Json{{"sending",complexJson(t.sending)},{"receiving",complexJson(t.receiving)},
                    {"loss",complexJson(t.loss)}};
    };
    result["line_flows"]=Json::object();
    for(auto& [id,f]:s.lineFlows){
        auto& out=result["line_flows"][id];
        out={{"from_bus",f.from},{"to_bus",f.to},{"total",transfer(f.total)}};
        for(auto& [k,v]:f.conductors)out["conductors"][k]=transfer(v);
    }
    result["iterations"]=s.iterations;
    if(s.topology.network.contains("buses"))result["buses"]=s.topology.network["buses"];
    const double fp = powerFactor(s.sourcePower);
    result["source_power_factor"] = std::isfinite(fp) ? Json(fp) : Json(nullptr);
    return result;
}

std::string resultsCsv(const Solution& s) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setprecision(15);
    out << "rama,tipo,dispositivo,desde_positivo,hacia_negativo,R_ohm,X_ohm,"
           "U_re_V,U_im_V,U_RMS_V,angulo_U_deg,I_re_A,I_im_A,I_RMS_A,angulo_I_deg,P_W,Q_var\n";
    for (const auto& b : s.topology.branches) {
        const Complex u = s.voltages.at(b.u) - s.voltages.at(b.v);
        const Complex i = s.branchCurrents.at(b.id), p = s.branchPowers.at(b.id);
        out << csvText(b.id) << ',' << csvText(b.kind) << ',' << csvText(b.owner) << ','
            << csvText(b.u) << ',' << csvText(b.v) << ',';
        // Los puertos acoplados no representan una impedancia serie.
        if (b.kind == "tx_h" || b.kind == "tx_l")
            out << ",,";
        else
            out << b.z.real() << ',' << b.z.imag() << ',';
        out << u.real() << ',' << u.imag() << ',' << std::abs(u) << ',' << std::arg(u) * 180 / std::acos(-1.0) << ','
            << i.real() << ',' << i.imag() << ',' << std::abs(i) << ',' << std::arg(i) * 180 / std::acos(-1.0) << ','
            << p.real() << ',' << p.imag() << '\n';
    }
    return out.str();
}
}
