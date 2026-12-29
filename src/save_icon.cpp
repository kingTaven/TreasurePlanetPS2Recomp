// The program's icon: the figure of the game's own save, a small 3D model with a texture of 128 x 128 that the console shows for a
// save on the memory card (DISK0/SVICON1.ICO). It is drawn here from the player's disc, so the download holds nothing of the game.
// GPL-3.0-or-later, see LICENSE.
#include "core.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace tp {
namespace {
constexpr int kSize = 1024;                               // drawn four times as large as the largest icon, then made smaller
constexpr std::uint32_t kShape = 6;                       // of the model's shapes (it moves on the console): the one with the tail up
constexpr float kTurn = .45f, kTilt = .16f, kEye = 14.f;  // how it is turned, and how far away the eye is
struct Light { float x, y, z, r, g, b; };
constexpr Light kLights[] = {{-.4616f, .6923f, .5539f, .62f, .62f, .62f}, {.8729f, .2182f, .4364f, .16f, .16f, .20f}};
constexpr float kAround = .58f;                           // light from everywhere

struct Corner { float x, y, near, u, v; std::array<float, 3> color; };
using Pixel = std::array<float, 4>;                       // red, green, blue (times the fourth), and how much of it is covered

void put(std::string &s, std::uint32_t v, int bytes) { for (int i = 0; i < bytes; ++i) s += char(v >> 8 * i); }
}  // namespace

std::string save_icon(const std::string &model) {
    const auto number = [&](std::size_t at) { std::uint32_t v = 0; if (at + 4 <= model.size()) std::memcpy(&v, model.data() + at, 4); return v; };
    const auto part = [&](std::size_t at) { std::int16_t v = 0; if (at + 2 <= model.size()) std::memcpy(&v, model.data() + at, 2); return float(v) / 4096.f; };
    const std::uint32_t shapes = number(4), kind = number(8), count = number(16);
    constexpr std::size_t texture = 128 * 128 * 2;
    if (number(0) != 0x10000 || shapes <= kShape || shapes > 64 || (kind & 8) || !count || count % 3 || count > 30000) return {};
    const std::size_t each = 8 * shapes + 16;             // a corner: its place in every shape, its direction, texture place, color
    if (20 + count * each + texture > model.size()) return {};

    float low = 1e9f, high = -1e9f;
    for (std::size_t i = 0; i < count; ++i) { const float y = part(20 + i * each + 8 * kShape + 2); low = std::min(low, y), high = std::max(high, y); }
    const float c = std::cos(kTurn), s = std::sin(kTurn), ct = std::cos(kTilt), st = std::sin(kTilt);
    const auto turned = [&](float x, float y, float z) { const float a = c * x + s * z, b = c * z - s * x; return std::array<float, 3>{a, ct * y - st * b, st * y + ct * b}; };
    std::vector<Corner> corners(count);
    float left = 1e9f, right = -1e9f, top = 1e9f, bottom = -1e9f;
    for (std::size_t i = 0; i < count; ++i) {
        const std::size_t at = 20 + i * each, way = at + 8 * shapes;
        const auto p = turned(part(at + 8 * kShape), part(at + 8 * kShape + 2) - (low + high) / 2, part(at + 8 * kShape + 4)), n = turned(part(way), part(way + 2), part(way + 4));
        Corner &o = corners[i];
        o.near = kEye / (kEye + p[2]), o.x = p[0] * o.near, o.y = p[1] * o.near, o.u = part(way + 8) * 128 - .5f, o.v = part(way + 10) * 128 - .5f;
        o.color = {kAround, kAround, kAround};
        for (const Light &l : kLights) {
            const float bright = std::max(0.f, -(n[0] * l.x + n[1] * l.y + n[2] * l.z));
            o.color[0] += bright * l.r, o.color[1] += bright * l.g, o.color[2] += bright * l.b;
        }
        for (int k = 0; k < 3; ++k) o.color[k] *= float(std::uint8_t(model[way + 12 + k])) / 128.f;
        left = std::min(left, o.x), right = std::max(right, o.x), top = std::min(top, o.y), bottom = std::max(bottom, o.y);
    }
    const float size = std::max(right - left, bottom - top);
    if (!(size > 0)) return {};
    for (Corner &o : corners) o.x = (o.x - (left + right) / 2) * kSize * .94f / size + kSize / 2.f, o.y = (o.y - (top + bottom) / 2) * kSize * .94f / size + kSize / 2.f;

    const char *colors = model.data() + model.size() - texture;
    const auto texel = [&](int u, int v, int k) { std::uint16_t t; std::memcpy(&t, colors + 2 * ((v & 127) * 128 + (u & 127)), 2); return float(t >> 5 * k & 31) * 255.f / 31.f; };
    std::vector<Pixel> picture(std::size_t(kSize) * kSize);
    std::vector<float> depth(picture.size(), 0.f);
    for (std::size_t i = 0; i < count; i += 3) {
        const Corner &p = corners[i], &q = corners[i + 1], &r = corners[i + 2];
        const float area = (q.x - p.x) * (r.y - p.y) - (r.x - p.x) * (q.y - p.y);
        if (std::fabs(area) < 1e-6f) continue;
        const int x0 = std::max(0, int(std::min({p.x, q.x, r.x}))), x1 = std::min(kSize - 1, int(std::max({p.x, q.x, r.x}))), y0 = std::max(0, int(std::min({p.y, q.y, r.y}))), y1 = std::min(kSize - 1, int(std::max({p.y, q.y, r.y})));
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                const float fx = float(x) + .5f - p.x, fy = float(y) + .5f - p.y, b = (fx * (r.y - p.y) - (r.x - p.x) * fy) / area, d = ((q.x - p.x) * fy - fx * (q.y - p.y)) / area, a = 1 - b - d;
                if (a < 0 || b < 0 || d < 0) continue;
                const float near = a * p.near + b * q.near + d * r.near;
                float &behind = depth[std::size_t(y) * kSize + x];
                if (near <= behind) continue;
                behind = near;
                const float wa = a * p.near / near, wb = b * q.near / near, wd = d * r.near / near, u = wa * p.u + wb * q.u + wd * r.u, v = wa * p.v + wb * q.v + wd * r.v, u0 = std::floor(u), v0 = std::floor(v), du = u - u0, dv = v - v0;
                Pixel &out = picture[std::size_t(y) * kSize + x];
                for (int k = 0; k < 3; ++k) {
                    const float t = (texel(int(u0), int(v0), k) * (1 - du) + texel(int(u0) + 1, int(v0), k) * du) * (1 - dv) + (texel(int(u0), int(v0) + 1, k) * (1 - du) + texel(int(u0) + 1, int(v0) + 1, k) * du) * dv;
                    out[k] = std::clamp(t * (wa * p.color[k] + wb * q.color[k] + wd * r.color[k]), 0.f, 255.f);
                }
                out[3] = 1;
            }
    }

    const int sizes[] = {256, 128, 64, 48, 40, 32, 24, 20, 16};
    std::string file, pictures;
    put(file, 0, 2), put(file, 1, 2), put(file, std::uint32_t(std::size(sizes)), 2);
    for (const int n : sizes) {
        const std::uint32_t mask_row = std::uint32_t(n + 31) / 32 * 4, bytes = 40 + std::uint32_t(n * n * 4) + mask_row * n;
        put(file, n & 255, 1), put(file, n & 255, 1), put(file, 0, 2), put(file, 1, 2), put(file, 32, 2), put(file, bytes, 4), put(file, std::uint32_t(6 + 16 * std::size(sizes) + pictures.size()), 4);
        put(pictures, 40, 4), put(pictures, n, 4), put(pictures, 2 * n, 4), put(pictures, 1, 2), put(pictures, 32, 2), put(pictures, 0, 4), put(pictures, n * n * 4, 4), put(pictures, 0, 4), put(pictures, 0, 4), put(pictures, 0, 4), put(pictures, 0, 4);
        for (int y = n - 1; y >= 0; --y)  // from the lowest line up
            for (int x = 0; x < n; ++x) {
                Pixel sum{};
                int all = 0;
                for (int j = y * kSize / n; j < (y + 1) * kSize / n; ++j)
                    for (int i = x * kSize / n; i < (x + 1) * kSize / n; ++i, ++all)
                        for (int k = 0; k < 4; ++k) sum[k] += picture[std::size_t(j) * kSize + i][k];
                const auto color = [&](int k) { return std::uint32_t(sum[3] > 0 ? std::lround(sum[k] / sum[3]) : 0); };
                put(pictures, color(2) | color(1) << 8 | color(0) << 16 | std::uint32_t(std::lround(255 * sum[3] / float(all))) << 24, 4);
            }
        pictures.append(mask_row * std::size_t(n), '\0');  // the old black and white mask: the fourth value above says what is see-through
    }
    return file + pictures;
}
}  // namespace tp
