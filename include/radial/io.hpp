#pragma once
// Persistencia y casos de estudio. No depende de Windows ni de las vistas.
#include "radial/core.hpp"
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace radial {
Json loadNetwork(const std::filesystem::path& path);
void saveNetwork(const Json& network, const std::filesystem::path& path);
Json solutionJson(const Solution& solution);
std::string resultsCsv(const Solution& solution);
std::vector<std::pair<std::string, Json>> exampleNetworks();
Json exampleNetwork(std::size_t index);
}
