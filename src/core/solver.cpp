#include "radial/core.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <set>

namespace radial {
namespace {
using Vector = std::vector<Complex>;
using Matrix = std::vector<Vector>;
double infinityNorm(const Vector& v) { double n = 0; for (auto x : v) n = std::max(n, std::abs(x)); return n; }
double infinityNorm(const Matrix& a) {
    double n = 0;
    for (const auto& row : a) { double s = 0; for (auto x : row) s += std::abs(x); n = std::max(n, s); }
    return n;
}
Vector product(const Matrix& a, const Vector& v) {
    Vector r(v.size());
    for (std::size_t i = 0; i < a.size(); ++i)
        for (std::size_t j = 0; j < v.size(); ++j) r[i] += a[i][j] * v[j];
    return r;
}
bool finite(Complex c) { return std::isfinite(c.real()) && std::isfinite(c.imag()); }

// Doolittle con pivoteo parcial por magnitud compleja: PA=LU.
// pivots[k] registra el intercambio aplicado en la etapa k, también al RHS.
class PivotedLU {
    Matrix lu;
    std::vector<std::size_t> pivots;
public:
    explicit PivotedLU(const Matrix& a) : lu(a), pivots(a.size()) {
        const double norm = infinityNorm(a);
        if (!std::isfinite(norm) || norm == 0.) throw NetworkError("Matriz nodal nula o no finita.");
        for (std::size_t k = 0; k < lu.size(); ++k) {
            std::size_t p = k;
            for (std::size_t i = k + 1; i < lu.size(); ++i)
                if (std::abs(lu[i][k]) > std::abs(lu[p][k])) p = i;
            if (std::abs(lu[p][k]) <= 1e-14 * norm)
                throw NetworkError("Matriz singular o restriccion ideal incompatible/redundante. Revisa islas, fallas francas sobre fuentes ideales y caminos de impedancia cero.");
            pivots[k] = p;
            if (p != k) std::swap(lu[p], lu[k]);
            for (std::size_t i = k + 1; i < lu.size(); ++i) {
                lu[i][k] /= lu[k][k];
                for (std::size_t j = k + 1; j < lu.size(); ++j) lu[i][j] -= lu[i][k] * lu[k][j];
            }
        }
    }
    Vector solve(Vector rhs) const {
        const std::size_t n = lu.size();
        for (std::size_t k = 0; k < n; ++k) if (pivots[k] != k) std::swap(rhs[pivots[k]], rhs[k]);
        for (std::size_t i = 0; i < n; ++i)
            for (std::size_t j = 0; j < i; ++j) rhs[i] -= lu[i][j] * rhs[j];
        for (std::size_t i = n; i-- > 0;) {
            for (std::size_t j = i + 1; j < n; ++j) rhs[i] -= lu[i][j] * rhs[j];
            rhs[i] /= lu[i][i];
        }
        return rhs;
    }
    double conditionInfinity(const Matrix& a) const {
        // ||A^-1||inf sin formar la inversa para resolver el problema:
        // cada columna se obtiene con LU*x=e_j; sólo se acumulan sumas por fila.
        std::vector<double> rowSum(a.size());
        for (std::size_t j = 0; j < a.size(); ++j) {
            Vector unit(a.size()); unit[j] = 1.;
            auto col = solve(unit);
            for (std::size_t i = 0; i < a.size(); ++i) rowSum[i] += std::abs(col[i]);
        }
        return infinityNorm(a) * *std::max_element(rowSum.begin(), rowSum.end());
    }
};
}

NodalResult solveTopology(const Topology& t) {
    std::map<std::string, std::vector<std::string>> adjacent;
    for (const auto& [id, node] : t.nodes) adjacent[id];
    for (const auto& b : t.branches) { adjacent.at(b.u).push_back(b.v); adjacent.at(b.v).push_back(b.u); }
    std::set<std::string> visited;
    std::vector<std::string> stack;
    for (const auto& [id, v] : t.knownVoltages) { visited.insert(id); stack.push_back(id); }
    while (!stack.empty()) {
        auto id = stack.back(); stack.pop_back();
        for (const auto& next : adjacent[id]) if (visited.insert(next).second) stack.push_back(next);
    }
    for (const auto& [id, node] : t.nodes)
        if (!visited.contains(id)) throw NetworkError("Isla electrica sin referencia de tension: " + id + ". No se agrega una tierra ficticia.");

    std::map<std::string, std::size_t> index, idealIndex;
    for (const auto& [id, node] : t.nodes) if (!t.knownVoltages.contains(id)) index[id] = index.size();
    for (const auto& b : t.branches) if (b.z == Complex{}) idealIndex[b.id] = index.size() + idealIndex.size();
    const std::size_t count = index.size() + idealIndex.size();
    if (count > 300) throw NetworkError("Se excede el limite de 300 incognitas de esta primera version densa.");
    Matrix a(count, Vector(count));
    Vector rhs(count);
    for (const auto& b : t.branches) {
        if (b.z == Complex{}) {
            auto k = idealIndex.at(b.id);
            for (const auto& [node, sign] : {std::pair{b.u, 1.}, std::pair{b.v, -1.}}) {
                if (index.contains(node)) {
                    auto i = index.at(node);
                    a[i][k] += sign;
                    a[k][i] += sign; // No conjugación: restricción Vu-Vv=0.
                } else rhs[k] -= sign * t.knownVoltages.at(node);
            }
        } else {
            Complex y = 1. / b.z;
            if (!finite(y)) throw NetworkError(b.id + ": admitancia no finita; revisa escalas.");
            for (const auto& [u, v] : {std::pair{b.u, b.v}, std::pair{b.v, b.u}}) {
                if (!index.contains(u)) continue;
                auto i = index.at(u);
                a[i][i] += y;
                if (index.contains(v)) a[i][index.at(v)] -= y;
                else rhs[i] += y * t.knownVoltages.at(v);
            }
        }
    }
    Vector answer(count);
    NodalResult out;
    out.conditionNumber = 1.;
    if (count) {
        std::vector<double> scale(count);
        Matrix equilibrated = a;
        Vector scaledRhs = rhs;
        for (std::size_t i = 0; i < count; ++i) {
            double norm = 0;
            for (auto v : a[i]) { if (!finite(v)) throw NetworkError("Matriz no finita."); norm = std::max(norm, std::abs(v)); }
            if (norm == 0. || !finite(rhs[i])) throw NetworkError("Matriz singular: nodo aislado o restriccion ideal incompatible/redundante.");
            scale[i] = 1 / std::sqrt(norm);
        }
        for (std::size_t i = 0; i < count; ++i) {
            scaledRhs[i] *= scale[i];
            for (std::size_t j = 0; j < count; ++j) equilibrated[i][j] *= scale[i] * scale[j];
        }
        PivotedLU lu(equilibrated);
        out.conditionNumber = lu.conditionInfinity(equilibrated);
        if (!std::isfinite(out.conditionNumber) || out.conditionNumber > 1e13)
            throw NetworkError("Matriz mal condicionada (kappa_inf>1e13). Revisa cortocircuitos ideales, resonancias y escalas.");
        auto scaled = lu.solve(scaledRhs);
        // Un paso de refinamiento sobre el sistema equilibrado reduce cancelación.
        auto residual = product(equilibrated, scaled);
        for (std::size_t i = 0; i < count; ++i) residual[i] = scaledRhs[i] - residual[i];
        auto correction = lu.solve(residual);
        for (std::size_t i = 0; i < count; ++i) answer[i] = scale[i] * (scaled[i] + correction[i]);
        auto check = product(a, answer);
        for (std::size_t i = 0; i < count; ++i) {
            if (!finite(answer[i])) throw NetworkError("La solucion contiene valores no finitos.");
            check[i] -= rhs[i];
        }
        out.matrixRelative = infinityNorm(check) / std::max({1., infinityNorm(a) * infinityNorm(answer), infinityNorm(rhs)});
        if (out.matrixRelative > 1e-10) throw NetworkError("Residual nodal superior a la tolerancia 1e-10.");
    }
    out.voltages = t.knownVoltages;
    for (const auto& [node, i] : index) out.voltages[node] = answer[i];
    for (const auto& b : t.branches)
        out.currents[b.id] = b.z == Complex{} ? answer[idealIndex.at(b.id)] : (out.voltages.at(b.u) - out.voltages.at(b.v)) / b.z;
    return out;
}
}
