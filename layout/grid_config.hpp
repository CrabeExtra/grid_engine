
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

class Grid;

enum class BorderShape {
    Rectangle,
    RoundedRectangle,
    Ellipse,
    Circle
};

enum class GridDirection {
    Row,
    Col
};

struct GridStyle {
    GridDirection gridDirection = GridDirection::Row;
    uint32_t background_color = 0;
    uint32_t border_color = 0;
    std::string text = "";
    BorderShape borderShape = BorderShape::Rectangle;
    float border_radius_width = 0;
    float border_radius_height = 0;
};

struct GridSize {
    std::string width = "100%";
    std::string height = "100%";
};

struct GridConfig {
    std::string id = "";
    std::vector<float> coordinates = std::vector<float> { 0.0f, 0.0f};
    GridSize size{};
    GridStyle style{};
    Grid* container = nullptr;
};