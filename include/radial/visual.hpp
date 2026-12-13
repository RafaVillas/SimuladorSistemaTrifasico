#pragma once

#include "radial/core.hpp"
#include <string>
#include <vector>

namespace radial::visual {

struct Point { double x{}, y{}; };

// Coordinates are logical canvas pixels. Text.y denotes its baseline.
struct Primitive {
    enum class Kind { Line, Polyline, Polygon, Text, Circle, Rect };
    Kind kind{Kind::Line};
    std::vector<Point> points;
    std::string text;
    std::string color{"#334155"};
    std::string fill{"none"};
    double width{1.5};
    double fontSize{13};
    double radius{3};
    bool dashed{};
    std::string anchor{"start"}; // Text only: start, middle, end.
    std::string id;             // Semantic identifier, also written to SVG.
};

struct VectorData {
    std::string id, label, unit;
    Complex origin{}, delta{};  // Physical, UNROTATED complex quantities.
};

struct Scene {
    double width{1000}, height{650};
    std::vector<Primitive> items;
    std::vector<VectorData> vectors;
};

enum class View { Circuit, VoltageChain, PhaseLine, Current, Power, Profile, Results };

struct PlotOptions {
    int bus{1};
    std::string segmentId{"s1"};
    std::string phase{"a"};
    std::string loadId;
    // source: source n0; local: physical local neutral;
    // load:ID / bank:ID: a particular floating star; ll: line-to-line profile.
    std::string reference{"source"};
    double rotationDegrees{};
    double zoom{1};
    bool showAll{};
};

struct ProfileSample {
    double distanceKm{}, fraction{};
    Complex voltage{};
    std::string segmentId;
    bool breakBefore{};
};
std::vector<ProfileSample> voltageProfileSamples(const Solution&, const std::string& reference,
                                               const std::string& phase);

Scene makeScene(View view, const Solution& solution, const PlotOptions& options,
                double width = 1000, double height = 650,
                const Solution* comparison = nullptr);
std::string exportSvg(const Scene& scene);
std::string viewName(View view);

// Shared small drawing helpers; GUI painters do not contain circuit formulas.
void line(Scene&, Point from, Point to, const std::string& color = "#334155",
          double width = 1.5, bool dashed = false, const std::string& id = {});
void polyline(Scene&, const std::vector<Point>&, const std::string& color,
              double width = 1.5, bool dashed = false, const std::string& id = {});
void text(Scene&, Point baseline, const std::string&, const std::string& color = "#334155",
          double size = 13, const std::string& anchor = "start", const std::string& id = {});
void circle(Scene&, Point center, double radius, const std::string& color,
            const std::string& fill = "white", const std::string& id = {});
void rectangle(Scene&, Point topLeft, Point bottomRight, const std::string& color,
               const std::string& fill = "white", double width = 1, const std::string& id = {});
void arrow(Scene&, Point from, Point to, const std::string& color,
           double width = 2, bool dashed = false, const std::string& id = {});

// Implementations are split from dispatch to keep the diagram independently editable.
Scene circuitScene(const Solution&, const PlotOptions&, double width, double height);
Scene chartScene(View, const Solution&, const PlotOptions&, double width, double height,
                 const Solution* comparison);

} // namespace radial::visual
