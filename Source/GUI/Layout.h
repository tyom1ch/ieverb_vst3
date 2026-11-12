#pragma once
#include <algorithm>
#include <array>
#include <cmath>

// Design coordinates = pixels of Assets/source/mockup.png (1536 x 1024).
// UI scale 100 % shows the window at 960 x 640 (factor 0.625).
namespace IRXUI
{
constexpr int designWidth = 1536, designHeight = 1024;
constexpr float baseFactor = 0.625f;
constexpr float minimumScale = 1.0f, maximumScale = 2.0f, defaultScale = 1.0f;
constexpr std::array<int, 4> scalePercents { 100, 125, 150, 200 };

inline float validScale (float s) noexcept { return std::isfinite (s) ? std::clamp (s, minimumScale, maximumScale) : defaultScale; }
inline int windowWidth (float s) noexcept  { return static_cast<int> (std::lround (designWidth * baseFactor * validScale (s))); }
inline int windowHeight (float s) noexcept { return static_cast<int> (std::lround (designHeight * baseFactor * validScale (s))); }

struct Placement { float factor, x, y; };
inline Placement fit (int w, int h) noexcept
{
    const float f = std::max (0.0f, std::min (static_cast<float> (w) / designWidth, static_cast<float> (h) / designHeight));
    return { f, (static_cast<float> (w) - designWidth * f) * 0.5f, (static_cast<float> (h) - designHeight * f) * 0.5f };
}
inline float scaleForFactor (float f) noexcept { return validScale (f / baseFactor); }

struct R { int x, y, w, h; };
namespace L
{
constexpr R titleBar   { 0, 0, 1536, 56 };
constexpr R menuBar    { 6, 57, 1440, 40 };
constexpr R throbber   { 1448, 57, 82, 40 };
constexpr R toolbar    { 6, 98, 1524, 90 };
constexpr R addressRow { 6, 188, 1524, 50 };
constexpr R addressLabel { 18, 192, 108, 42 };
constexpr R addressField { 135, 192, 1156, 42 };
constexpr R goButton   { 1300, 192, 100, 42 };
constexpr R linksButton { 1420, 192, 106, 42 };
constexpr R page       { 6, 239, 1524, 726 };       // everything below the address bar
constexpr R header     { 12, 240, 1513, 146 };
constexpr R explorer   { 12, 386, 296, 579 };
constexpr R sitesBox   { 22, 400, 274, 314 };
constexpr R presetsBox { 22, 729, 274, 152 };
constexpr R globe      { 22, 885, 276, 81 };
constexpr R banner     { 310, 386, 978, 272 };
constexpr R knobPanel  { 310, 660, 982, 184 };
constexpr std::array<int, 7> knobCentres { 397, 535, 672, 808, 945, 1084, 1222 };
constexpr int knobLabelY = 670, knobTop = 704, knobSize = 92, valueY = 798, valueW = 90, valueH = 32;
constexpr R sidePanel  { 1293, 386, 233, 460 };
constexpr R visualizer { 316, 848, 1203, 112 };
constexpr R statusBar  { 6, 968, 1524, 50 };

// Toolbar button centres (x) and widths, measured on the mockup.
struct Tool { int centre, width; };
constexpr std::array<Tool, 9> tools { {
    { 95, 150 }, { 272, 150 }, { 405, 92 }, { 521, 110 }, { 641, 100 },
    { 770, 110 }, { 900, 120 }, { 1032, 120 }, { 1163, 92 } } };
constexpr std::array<int, 3> toolSeparators { 705, 1097, 1222 };
}
}
