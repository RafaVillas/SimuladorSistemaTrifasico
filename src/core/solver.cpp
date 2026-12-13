#include "radial/core.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
#include <suitesparse/klu.h>

namespace radial {
namespace {
using Vector = std::vector<Complex>;
using Sparse = std::vector<std::map<int, Complex>>;
bool finite(Complex c) { return std::isfinite(c.real()) && std::isfinite(c.imag()); }
struct Factor {
    klu_common ctx{};
    klu_symbolic *sym{};
    klu_numeric *num{};
    Factor() { klu_defaults(&ctx); }
    ~Factor() {
        if (num)
            klu_z_free_numeric(&num, &ctx);
        if (sym)
            klu_free_symbolic(&sym, &ctx);
    }
};
} // namespace
NodalResult solveTopology(const Topology &t) {
    std::map<std::string, std::vector<std::string>> adjacent;
    for (const auto &[id, node] : t.nodes)
        adjacent[id];
    for (const auto &b : t.branches) {
        adjacent.at(b.u).push_back(b.v);
        adjacent.at(b.v).push_back(b.u);
    }
    std::set<std::string> visited;
    std::vector<std::string> stack;
    for (const auto &[id, v] : t.knownVoltages) {
        visited.insert(id);
        stack.push_back(id);
    }
    while (!stack.empty()) {
        auto id = stack.back();
        stack.pop_back();
        for (const auto &next : adjacent[id])
            if (visited.insert(next).second)
                stack.push_back(next);
    }
    for (const auto &[id, node] : t.nodes)
        if (!visited.contains(id))
            throw NetworkError("Isla electrica sin referencia de tension: " + id +
                               ". No se agrega una tierra ficticia.");

    std::map<std::string, std::size_t> index, idealIndex;
    for (const auto &[id, node] : t.nodes)
        if (!t.knownVoltages.contains(id))
            index[id] = index.size();
    std::map<std::string, std::pair<std::string, double>> links;
    for (auto &c : t.couplings)
        links[c.secondary] = {c.primary, -c.ratio};
    for (auto &b : t.branches)
        if (b.z == Complex{} && !links.contains(b.id))
            idealIndex[b.id] = index.size() + idealIndex.size();
    int count = int(index.size() + idealIndex.size());
    Sparse a(count);
    Vector rhs(count);
    for (const auto &b : t.branches) {
        if (b.z == Complex{}) {
            auto [key, coef] = links.contains(b.id) ? links.at(b.id) : std::pair{b.id, 1.};
            auto k = idealIndex.at(key);
            for (const auto &[node, sign] : {std::pair{b.u, 1.}, std::pair{b.v, -1.}}) {
                if (index.contains(node)) {
                    auto i = index.at(node);
                    a[i][k] += sign * coef;
                    a[k][i] += sign * coef; // No conjugación: restricción Vu-Vv=0.
                } else
                    rhs[k] -= sign * coef * t.knownVoltages.at(node);
            }
        } else {
            Complex y = 1. / b.z;
            if (!finite(y))
                throw NetworkError(b.id + ": admitancia no finita; revisa escalas.");
            for (const auto &[u, v] : {std::pair{b.u, b.v}, std::pair{b.v, b.u}}) {
                if (!index.contains(u))
                    continue;
                auto i = index.at(u);
                a[i][i] += y;
                if (index.contains(v))
                    a[i][index.at(v)] -= y;
                else
                    rhs[i] += y * t.knownVoltages.at(v);
            }
        }
    }
    Vector answer(count);
    NodalResult out;
    out.conditionNumber = 1.;
    if (count) {
        // Ensamblaje disperso en columnas para KLU complejo.
        std::vector<int> ap(count + 1), ai;
        std::vector<double> ax;
        Sparse cols(count);
        for (int i = 0; i < count; i++) {
            for (auto [j, v] : a[i])
                if (v != Complex{})
                    cols[j][i] = v;
        }
        for (int j = 0; j < count; j++) {
            for (auto [i, v] : cols[j]) {
                if (!finite(v))
                    throw NetworkError("Matriz no finita.");
                ai.push_back(i);
                ax.push_back(v.real());
                ax.push_back(v.imag());
            }
            ap[j + 1] = int(ai.size());
        }
        Factor f;
        f.sym = klu_analyze(count, ap.data(), ai.data(), &f.ctx);
        if (f.sym)
            f.num = klu_z_factor(ap.data(), ai.data(), ax.data(), f.sym, &f.ctx);
        if (!f.num)
            throw NetworkError(
                "Matriz singular. Revise neutros, islas y restricciones ideales incompatibles.");
        if (!klu_z_condest(ap.data(), ax.data(), f.sym, f.num, &f.ctx) || !std::isfinite(f.ctx.condest) ||
            f.ctx.condest > 1e13)
            throw NetworkError("Matriz mal condicionada. Revise las impedancias y restricciones ideales.");
        out.conditionNumber = f.ctx.condest;
        auto solve = [&](Vector v) {
            if (!klu_z_solve(f.sym, f.num, count, 1, reinterpret_cast<double *>(v.data()), &f.ctx))
                throw NetworkError("Fallo de resolución dispersa.");
            return v;
        };
        auto residual = [&]() {
            Vector e = rhs;
            double err = 0, base = 1;
            for (int i = 0; i < count; i++) {
                double row = std::abs(rhs[i]);
                for (auto [j, v] : a[i]) {
                    e[i] -= v * answer[j];
                    row += std::abs(v * answer[j]);
                }
                err = std::max(err, std::abs(e[i]));
                base = std::max(base, row);
            }
            out.matrixRelative = err / base;
        };
        answer = solve(rhs);
        // Refinar mediante las corrientes de rama. Restar las tensiones antes de aplicar
        // la admitancia evita la cancelación de términos grandes en redes con poca carga.
        Vector correction(count);
        auto voltage = [&](const std::string &node) {
            auto i = index.find(node);
            return i == index.end() ? t.knownVoltages.at(node) : answer[i->second];
        };
        for (const auto &b : t.branches) {
            const Complex drop = voltage(b.u) - voltage(b.v);
            Complex current;
            if (b.z != Complex{}) {
                current = drop / b.z;
            } else {
                const auto [key, coef] = links.contains(b.id) ? links.at(b.id) : std::pair{b.id, 1.};
                const auto k = idealIndex.at(key);
                current = coef * answer[k];
                correction[k] -= coef * drop;
            }
            if (auto i = index.find(b.u); i != index.end())
                correction[i->second] -= current;
            if (auto i = index.find(b.v); i != index.end())
                correction[i->second] += current;
        }
        auto dx = solve(std::move(correction));
        for (int i = 0; i < count; i++) {
            answer[i] += dx[i];
            if (!finite(answer[i]))
                throw NetworkError("Solución no finita.");
        }
        residual();
        if (out.matrixRelative > 1e-10)
            throw NetworkError("Residual excesivo en la matriz nodal.");
    }
    out.voltages = t.knownVoltages;
    for (const auto &[node, i] : index)
        out.voltages[node] = answer[i];
    for (const auto &b : t.branches)
        out.currents[b.id] = links.contains(b.id)
                                 ? links.at(b.id).second * answer[idealIndex.at(links.at(b.id).first)]
                             : b.z == Complex{} ? answer[idealIndex.at(b.id)]
                                                : (out.voltages.at(b.u) - out.voltages.at(b.v)) / b.z;
    return out;
}
} // namespace radial
