// SPDX-License-Identifier: Apache-2.0
#pragma once
// Reflected and transmitted flux of physical layers, and the description of a
// layered shading point for LayeredTransport.h.
#include <moonray/rendering/shading/bsdf/FilmOptics.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <moonray/rendering/shading/Ior.h>
#include <moonray/rendering/shading/bsdf/Fresnel.h>
#include <moonray/rendering/shading/bsdf/LayeredTransport.h>
#include <moonray/rendering/shading/bsdf/cook_torrance/BsdfCookTorrance.h>
#include <scene_rdl2/common/math/ReferenceFrame.h>
namespace layer_flux {
constexpr double pi = 3.141592653589793;
struct V {
    double x = 0, y = 0, z = 0;
    V operator*(double k) const { return {x * k, y * k, z * k}; }
    V operator+(V b) const { return {x + b.x, y + b.y, z + b.z}; }
    double dot(V b) const { return x * b.x + y * b.y + z * b.z; }
    V cross(V b) const { return {y * b.z - z * b.y, z * b.x - x * b.z, x * b.y - y * b.x}; }
    V unit() const { return *this * (1 / std::sqrt(dot(*this))); }
};

using RGB = std::array<double, 3>;
struct Frame {
    V x, y, z;
    explicit Frame(V n) : z(n.unit()) {
        x = (std::abs(z.y) < .98 ? V{0, 1, 0} : V{0, 0, 1}).cross(z).unit();
        y = z.cross(x);
    }
    V local(V d) const { return {d.dot(x), d.dot(y), d.dot(z)}; }
    V world(V d) const { return x * d.x + y * d.y + z * d.z; }
};
struct Layer { // outside to inside. Beckmann alpha = rough^2 * (1 +/- aniso), tangent X
    const film::Interface* coating = nullptr;
    double mask = 0;
    double ior = 1.5, rough = .25, aniso = 0, mm = .1;
    RGB absorb = {}, scatter = {}; // per millimetre
    double g = 0;
    V n = {0, 0, 1};
    V tangent = {1, 0, 0};
    int particles = 0;
    double particleRoughness = .5;
};

// The fixed draws for a rough interface: the slopes of the facet normals for unit
// roughness, and the logarithm that picks their length.
struct ReflectionDraws {
    static constexpr int count = 128;
    alignas(64) float x[count], y[count], length[count];
    ReflectionDraws() {
        for (int j = 0; j < count; j++) {
            const double l = -std::log((j + .5) / count);
            const double phi = 2 * pi * std::fmod((j + .5) * .61803398875, 1.);
            length[j] = float(l);
            x[j] = float(std::sqrt(l) * std::cos(phi));
            y[j] = float(std::sqrt(l) * std::sin(phi));
        }
    }
};

// Exponential for -3 to 0 that compilers can vectorize. The relative error is below 1e-6.
inline float smallExp(float x) {
    x *= .125f;
    float p = 1.f + x*(1.f + x*(1.f/2 + x*(1.f/6 + x*(1.f/24 + x*(1.f/120 + x*(1.f/720))))));
    p *= p;
    p *= p;
    return p * p;
}

// Estimate directional reflectance with the draws of AnisoCookTorranceBsdfLobe::sample()
// (including its null events). Its distribution cancels out of value over density up to
// the widening of the roughness, which leaves a short loop without calls. This runs for
// every shading point. Smooth interfaces use the exact discrete probability.
inline RGB reflected(const Layer &l, V view) {
    using namespace moonray::shading;
    using scene_rdl2::math::Vec3f;
    if (!l.coating && l.ior == 1)
        return {};
    const Vec3f n(l.n.x, l.n.y, l.n.z), wo(view.x, view.y, view.z);
    if (l.rough == 0) {
        const DielectricFresnel f(1.f, float(l.ior), l.coating ? l.coating->table : nullptr);
        const auto value = f.eval(float(std::abs(view.dot(l.n))));
        return {value[0], value[1], value[2]};
    }
    const scene_rdl2::math::ReferenceFrame frame(n, Vec3f(l.tangent.x, l.tangent.y, l.tangent.z));
    const float ox = scene_rdl2::math::dot(frame.getX(), wo);
    const float oy = scene_rdl2::math::dot(frame.getY(), wo);
    const float oz = scene_rdl2::math::dot(frame.getN(), wo);
    if (oz <= 0)
        return {};
    // The lobe squares its roughness, and does not go below this
    auto alpha = [&](double sign) {
        const float r = float(std::min(1., l.rough * std::sqrt(1 + sign * l.aniso)));
        return std::max(.001f, r * r);
    };
    const float ax = alpha(1), ay = alpha(-1);
    // See CookTorranceBsdfLobe::widenRoughness(), which only works inside its own source file
    const float widen = 1.2f - .2f * std::sqrt(oz);
    const float sx = ax * widen, sy = ay * widen, narrow = 1 - widen * widen;
    auto masking = [](float cosine, float slopeX, float slopeY) {
        const float a = cosine / std::sqrt(slopeX * slopeX + slopeY * slopeY + 1.e-30f);
        const float g = (3.535f * a + 2.181f * a * a) / (1.f + 2.276f * a + 2.577f * a * a);
        return a < 1.6f ? g : 1.f;
    };
    const float scale = widen * widen * masking(oz, ox * ax, oy * ay) / oz;
    const float ior = float(l.ior), eta2 = 1 / (ior * ior);

    static const ReflectionDraws draws;
    constexpr int count = ReflectionDraws::count;
    alignas(64) float cosine[count], weight[count], uncoated[count];
    for (int j = 0; j < count; j++) {
        const float x = sx * draws.x[j], y = sy * draws.y[j];
        const float length2 = 1 + x * x + y * y;
        const float along = ox * x + oy * y + oz;     // view on the facet normal times its length
        const float twice = 2 * along / length2;
        const float iz = twice - oz;
        const float g = masking(iz, (twice * x - ox) * ax, (twice * y - oy) * ay);
        const float c = std::min(along / std::sqrt(length2), 1.f);
        const float w = g * smallExp(narrow * draws.length[j]) * along;
        weight[j] = along > 0 && iz > 0 ? w : 0.f;
        cosine[j] = c;
        const float ct = std::sqrt(1 - eta2 * (1 - c * c));
        const float rs = (c - ior * ct) / (c + ior * ct), rp = (ior * c - ct) / (ior * c + ct);
        uncoated[j] = .5f * (rs * rs + rp * rp);
    }
    RGB sum = {};
    if (l.coating) {
        for (int j = 0; j < count; j++) {
            if (!weight[j]) continue;
            const auto f = evalFilmResponse(l.coating->table, cosine[j]);
            for (int k = 0; k < 3; k++)
                sum[k] += weight[j] * f[k];
        }
    } else {
        float lanes[8] = {};
        for (int j = 0; j < count; j += 8)
            for (int k = 0; k < 8; k++)
                lanes[k] += weight[j + k] * uncoated[j + k];
        for (float lane : lanes)
            sum[0] += lane;
        sum.fill(sum[0]);
    }
    for (double &value : sum)
        value = std::clamp(value * scale / count, 0., 1.);
    return sum;
}

// Flux adding for the interactive approximation. Each mask chooses
// a whole column. Evaluate the at most eight choices, skipping empty ones.
// A black backing isolates backscatter. The difference to the artist's
// backing is the share available to the original material.
inline void addColumns(const Layer *films, int count, V wo, const RGB &rho, const RGB *direct,
                       const moonray::shading::ConductorFresnel *metal, float *out) {
    for (int bits = 0; bits < (1 << count); ++bits) {
        double probability = 1;
        int slots[3], size = 0;
        for (int i = 0; i < count; i++) {
            const bool present = bits & (1 << i);
            probability *= present ? films[i].mask : 1 - films[i].mask;
            if (present)
                slots[size++] = i;
        }
        if (!probability)
            continue;
        if (!size) {
            for (int k = 0; k < 3; k++)
                out[k + 3] += float(probability);
            continue;
        }
        float buried[3] = {};
        for (int j=1; j<size; ++j) {
            const Layer& layer = films[slots[j]];
            if (!layer.coating) continue;
            auto medium = layer.coating->medium;
            medium.incident = films[slots[j-1]].ior;
            const double cosI = std::sqrt(std::max(0.,1.-(1.-wo.z*wo.z)/(medium.incident*medium.incident)));
            film::build(medium,layer.coating->matrix,buried,cosI);
        }
        for (int k = 0; k < 3; k++) {
            // The native metal is evaluated at the exterior angle. Undo
            // only its excess edge tint under refraction, using the
            // existing artist conductor law at both angles.
            const double etaBase = films[slots[size - 1]].ior;
            const double mu = std::clamp(wo.z, 0., 1.);
            const double inside = std::sqrt(1. - (1. - mu * mu) / (etaBase * etaBase));
            const double bare = metal ? metal->eval(float(mu))[k] : 1.;
            const double bent = metal ? metal->eval(float(inside))[k] : 1.;
            const double b = metal ? 1. : std::max(1.e-6, rho[k]);
            double black = 0, paint = b;
            for (int j = size - 1; j >= 0; --j) {
                const auto &l = films[slots[j]];
                const double eta = l.ior / (j ? films[slots[j - 1]].ior : 1);
                const double cosT = std::sqrt(1. - (1. - mu * mu) / (l.ior * l.ior));
                const double depth = l.mm * l.absorb[k] / std::max(cosT, 1.e-6);
                const double optical = l.mm * l.scatter[k] * (1 - l.g);
                const double r = optical / (2 + optical);
                const double t = std::exp(-std::min(depth, 90.));
                const double f = (eta - 1) / (eta + 1);
                const double front = j ? (l.coating ? buried[k] : f * f) : direct[slots[j]][k];
                const double escape = metal ? 1. : std::min(1., (1. - f * f) / (eta * eta));
                auto add = [&](double base) {
                    const double slab =
                        r * t + (1 - r) * (1 - r) * t * t * base / std::max(1.e-12, 1 - r * base * t);
                    const double internal = slab * escape / std::max(1.e-12, 1 - (1 - escape) * slab);
                    return (j ? front : 0) + (1 - front) * internal;
                };
                black = add(black);
                paint = add(paint);
            }
            out[k] += float(probability * black);
            const double ratio = bare > 1.e-6 ? std::min(1., bent / bare) : 1.;
            out[k + 3] += float(probability * ratio * std::clamp((paint - black) / b, 0., 1.));
        }
    }
}

inline void packInterface(float *p, V normal, V tangent, double x, double y, bool buried)
{
    // A buried mirror gets a little blur, one walk cannot connect two mirrors.
    if (buried) {
        x = std::max(x, .1);
        y = std::max(y, .1);
    }
    const float v[8] = {float(normal.x), float(normal.y), float(normal.z),
                        float(tangent.x), float(tangent.y), float(tangent.z),
                        float(std::min(1., x * x)), float(std::min(1., y * y))};
    std::copy(v, v + 8, p);
}

// A flat C layout lets ISPC call the same solver per active lane. No
// allocation or random state escapes this shading point. Fields 0..15
// describe N, view, base reflectivity, edge tint, metal, roughness, quality
// and the coated slot. Each slot then has 16 floats. Fields 64..69 hold the
// particles of each slot, 70..72 the anisotropy and brush direction of the metal.
#define LAYER_INPUTS 73
inline void resolve(const float *in, float *table, bool accurate = false,
                    const film::Interface* coating = nullptr, const float* base = nullptr) {
    using moonray::shading::ShaderComplexIor;
    using scene_rdl2::math::Color;
    using scene_rdl2::math::Vec3f;
    const scene_rdl2::math::ReferenceFrame frame(Vec3f(in[0], in[1], in[2]));
    auto local = [&](const float *p) {
        auto d = frame.globalToLocal(Vec3f(p[0], p[1], p[2]));
        return V{d.x, d.y, d.z};
    };
    const V wo = local(in + 3);
    const float tangent[3] = {in[31], in[47], in[63]};
    const V dp = local(tangent);
    const Color rho(in[6], in[7], in[8]), edge(in[9], in[10], in[11]);
    const auto ior = ShaderComplexIor::createComplexIorFromColor(in[12] > 0 ? rho : Color(.5f), edge);
    const moonray::shading::ConductorFresnel metal(ior.getEta(), ior.getAbsorption(), base);
    const RGB pigment = {rho.r, rho.g, rho.b};
    const bool isMetal = in[12] > 0;
    Layer films[3];
    int count = 0;
    for (int i = 0; i < 3; i++) {
        const float *p = in + 16 + i * 16;
        if (!(p[0] > 0))
            continue;
        auto &l = films[count++];
        if (in[15] == i+1) l.coating = coating;
        l.mask = std::min(1.f, p[0]);
        l.ior = std::clamp(p[1], 1.f, 3.f);
        l.rough = std::clamp(p[2], 0.f, 1.f);
        l.aniso = std::clamp(p[3], -.99f, .99f);
        l.mm = std::clamp(p[4], 0.f, 1.e6f);
        V n = local(p + 5);
        l.n = n.z > 0 && n.dot(n) > 1.e-12 && n.dot(n) < 1.e12 ? n.unit() : V{0, 0, 1};
        V axis = dp + l.n * (-dp.dot(l.n));
        l.tangent = axis.dot(axis) > 1.e-12 ? axis.unit() : Frame(l.n).x;
        for (int k = 0; k < 3; k++) {
            l.absorb[k] = p[8 + k] <= 0 ? 1.e30 : -std::log(std::min(1.f, p[8 + k]));
            l.scatter[k] = std::clamp(p[11 + k], 0.f, 1.e6f);
        }
        l.g = std::clamp(p[14], -.95f, .95f);
        l.particles = int(in[64 + 2*i]);
        l.particleRoughness = in[65 + 2*i];
    }
    RGB direct[3] = {};
    double gaps = 1;
    for (int i = 0; i < count; ++i) {
        if (gaps > 0)
            direct[i] = reflected(films[i], wo);
        gaps *= 1 - films[i].mask;
    }
    float flux[6] = {};
    addColumns(films, count, wo, pigment, direct, isMetal ? &metal : nullptr, flux);
    if (!accurate) {
        std::copy(flux, flux + 6, table);
        return;
    }

    std::fill_n(table, LT_FLOATS, 0.f);
    table[LT_COUNT] = float(count);
    table[LT_METAL] = isMetal ? 1.f : 0.f;
    const Color eta = ior.getEta(), k = ior.getAbsorption();
    for (int c = 0; c < 3; ++c) {
        table[LT_ALBEDO + c] = float(pigment[c]);
        table[LT_ETA + c] = eta[c];
        table[LT_K + c] = k[c];
        // Only picks between lobes. The base outside the layers stays separate.
        table[LT_FLUX + c] = flux[c] + std::max(0.f, flux[3 + c] - float(gaps)) * float(pigment[c]);
    }
    const V up = {0, 0, 1};
    // Brushing is relative to the surface tangent, like in the native metal
    const V flat = {dp.x, dp.y, 0};
    const V x = flat.dot(flat) > 1.e-12 ? flat.unit() : Frame(up).x;
    V axis = x * in[71] + up.cross(x) * in[72];
    axis = axis.dot(axis) > 1.e-12 ? axis.unit() : x;
    const double a = std::clamp(in[70], -1.f, 1.f);
    packInterface(table + LT_BASE, up, axis, in[13] * (a > 0 ? 1 - a : 1), in[13] * (a < 0 ? 1 + a : 1), true);
    for (int i = 0; i < count; ++i) {
        const Layer &l = films[i];
        float *p = table + LT_HEADER + i * LT_STRIDE;
        packInterface(p, l.n, l.tangent, l.rough * std::sqrt(1 + l.aniso), l.rough * std::sqrt(1 - l.aniso), i > 0);
        const V &along = l.particles == 2 ? l.tangent : l.n;
        const float v[15] = {float(l.mask), float(l.ior), float(l.mm),
                             float(l.absorb[0]), float(l.absorb[1]), float(l.absorb[2]),
                             float(l.scatter[0]), float(l.scatter[1]), float(l.scatter[2]),
                             float(l.g), float(l.particles),
                             float(along.x), float(along.y), float(along.z), float(l.particleRoughness)};
        std::copy(v, v + 15, p + 8);
    }
}
} // namespace layer_flux
