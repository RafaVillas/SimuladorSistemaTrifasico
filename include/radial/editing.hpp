#pragma once
#include "radial/core.hpp"
namespace radial::editing {
Json newLoad(const Json& network);
Json newBank(const Json& network);
Json newFault(const Json& network);
Json newSegment(int index);
double nominalVoltage(double lineVoltage, const std::string& kind);
Json apparentPower(double magnitudeVA, double factor, bool capacitive);
Json effective(const Json& network, double demand, double capacitors);
std::string uniqueId(const Json& devices, const std::string& prefix);
}
