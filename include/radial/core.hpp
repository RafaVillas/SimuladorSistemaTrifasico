#pragma once
// Contrato del motor. No incluye Windows, dibujado ni componentes de interfaz.
#include "json.hpp"
#include <complex>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace radial {
using Complex = std::complex<double>;
using Json = nlohmann::json;

struct NetworkError : std::runtime_error { using std::runtime_error::runtime_error; };
struct Node {
    std::string id;
    int bus{};
    std::string phase, kind, owner;
};
struct Branch {
    std::string id, u, v, kind, owner, phase;
    Complex z{};
};
struct Coupling {
    std::string primary,secondary;
    double ratio;
};
struct VoltageLoad {
    size_t branch;
    Complex nominal;
    double volts;
    std::vector<double> p,q;
};
struct Topology {
    std::vector<Coupling> couplings;
    std::vector<VoltageLoad> nonlinear;
    Json network;
    std::map<std::string, Node> nodes;
    std::vector<Branch> branches;
    std::map<std::string, Complex> knownVoltages;
};
struct Diagnostics {
    double conditionNumber{}, kclMax{}, kclRelative{}, powerError{}, powerRelative{};
    double voltageDropMax{}, voltageDropRelative{}, matrixRelative{};
};
// Potencia en ambos extremos con la MISMA orientación de corriente.
// Se conserva la referencia común 0:n para sumar conductores incluso con
// retorno por tierra. La caída se obtiene del modelo serie, no de redondeos.
struct Transfer {
    Complex sending{}, receiving{}, loss{};
    void add(const Transfer& t){
        sending+=t.sending; receiving+=t.receiving; loss+=t.loss;
    }
};
struct LineFlow {
    int from{},to{};
    std::map<std::string,Transfer> conductors;
    Transfer total;
};
struct Solution {
    std::map<std::string,LineFlow> lineFlows;
    Topology topology;
    std::map<std::string, Complex> voltages, branchCurrents, branchPowers;
    std::map<std::string, Complex> loadPowers, bankPowers, segmentPowers, faultPowers;
    std::map<std::string,Complex> transformerLosses, transformerOutput;
    int iterations{};
    Complex sourcePower{}, idealSourcePower{}, sourceLossPower{}, earthPower{};
    Diagnostics diagnostics;
};
struct Suggestion {
    Json network, bank;
    Solution before, after;
    double capacitanceUf{}, requestedQ{}, actualQ{}, targetPf{}, achievedPf{};
    std::string note;
};

// Pares [real,imag] y ángulos en grados. Todos los valores eléctricos son RMS.
Complex pairComplex(const Json& pair);
Complex polarDegrees(double magnitude, double degrees);
double powerFactor(Complex power); // NaN sólo si |S|<1e-8 VA (FP no definido).
std::vector<std::string> branchKeys(const Json& device);
Json validateNetwork(const Json& input); // Devuelve copia normalizada, sin modificar input.
Topology buildTopology(const Json& network);
Solution solveNetwork(const Json& network);
Suggestion suggestBank(const Json& network, int bus, const std::string& connection,
                       double targetPf, const std::string& neutral = "bus");

// Resultado intermedio del solucionador: A partir de la topología, sin vistas.
struct NodalResult {
    std::map<std::string, Complex> voltages, currents;
    double conditionNumber{}, matrixRelative{};
};
NodalResult solveTopology(const Topology& topology);
}
