// SPDX-License-Identifier: Apache-2.0
#pragma once
// Independent implementation of the forward estimator in Guo, Hasan
// and Zhao, Position-Free Monte Carlo Simulation for Arbitrary Layered
// BSDFs (2018), section 5.1. Sample only the buried response. Direct
// reflections are separate native lobes and must not enter this table.
#include "FilmOptics.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <moonray/rendering/shading/Ior.h>
#include <moonray/rendering/shading/bsdf/Fresnel.h>
#include <moonray/rendering/shading/bsdf/cook_torrance/BsdfCookTorrance.h>
#include <scene_rdl2/common/math/ReferenceFrame.h>
namespace layer_walk {
constexpr double pi = 3.141592653589793;
struct V {
    double x = 0, y = 0, z = 0;
    V operator*(double k) const { return {x * k, y * k, z * k}; }
    V operator+(V b) const { return {x + b.x, y + b.y, z + b.z}; }
    double dot(V b) const { return x * b.x + y * b.y + z * b.z; }
    V cross(V b) const { return {y * b.z - z * b.y, z * b.x - x * b.z, x * b.y - y * b.x}; }
    V unit() const { return *this * (1 / std::sqrt(dot(*this))); }
};

inline int exitColumn(V d) {
    const double x = std::abs(d.x), y = std::abs(d.y);
    const bool steep = y > x;
    const double major = steep ? y : x;
    const double minor = steep ? x : y;
    constexpr double tanPiOver8 = 0x1.a827999fcef32p-2;
    const double halfOctant = major * tanPiOver8;
    // Keep atan2 rounding on the axes and around all sector boundaries.
    // The lower bound keeps the scaled tolerance normal in double precision.
    const double tolerance = major * 0x1p-46;
    if (major >= 0x1p-976 && minor > tolerance &&
        major - minor > tolerance && std::abs(minor - halfOctant) > tolerance) {
        int col = minor < halfOctant ? 0 : 1;
        if (steep) col = 3 - col;
        if (d.x < 0) col = 7 - col;
        if (d.y < 0) col = 15 - col;
        return col;
    }
    const double angle = std::atan2(d.y, d.x);
    return std::isnan(angle) ? 0 : int(std::floor(angle * 8 / pi)) & 15;
}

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
    Frame basis{n};
    double ax = .0625, ay = .0625;

    // Directions and masks vary per path. The local frame and NDF do not.
    void prepare() {
        basis.z = n.unit();
        basis.x = tangent;
        basis.y = n.cross(tangent);
        const double a = rough * rough;
        ax = std::clamp(a * (1 + aniso), .001, 1.);
        ay = std::clamp(a * (1 - aniso), .001, 1.);
    }
};

struct BoundaryIor {
    double enter, exit;
};
struct Mat {
    const Layer* layers[3];
    const BoundaryIor* boundaryIors[3];
    int count = 0;
    RGB rho;
    Layer substrate;
    const moonray::shading::ConductorFresnel *metal;
};
struct Hit {
    RGB throughput = {};
    V d = {};
    double white = 0;
}; // outgoing direction away from surface, weight f*cos/pdf
struct RNG {
    unsigned long long s;
    double operator()() {
        s ^= s >> 12;
        s ^= s << 25;
        s ^= s >> 27;
        return ((s * 2685821657736338717ULL >> 12) + .5) * 0x1p-52;
    }
};
inline V scatter(V dir, double g, RNG &rnd) {
    double u = rnd(), c = 2 * u - 1;
    if (std::abs(g) > 1e-5) {
        double q = (1 - g * g) / (1 - g + 2 * g * u);
        c = std::clamp((1 + g * g - q * q) / (2 * g), -1., 1.);
    }
    double phi = 2 * pi * rnd(), r = std::sqrt(1 - c * c);
    return Frame(dir).world({r * std::cos(phi), r * std::sin(phi), c});
}
inline double F(double c, double ratio, double &t) {
    if (ratio == 1) {
        t = c;
        return 0;
    }
    double k = 1 - ratio * ratio * (1 - c * c);
    if (k <= 0)
        return 1;
    t = std::sqrt(k);
    double a = (ratio * c - t) / (ratio * c + t), b = (c - ratio * t) / (c + ratio * t);
    return .5 * (a * a + b * b);
}
inline double smith(V d, double ax, double ay) {
    double u = d.x * ax, v = d.y * ay, s = u * u + v * v;
    if (!s || d.z * d.z > 25 * s)
        return 1;
    double t = std::abs(d.z) / std::sqrt(s);
    return t > 0 ? 2 / (1 + std::erf(t) + std::exp(-t * t) / (std::sqrt(pi) * t)) : 0;
}
// Sample D(m)|m.z|. Fresnel probabilities cancel. NDF sampling incurs
// the projected-area ratio. Single-scatter Smith. Matched indices bypass.
inline bool crossBoundary(V &d, double &w, const Layer &l, double ratio,
                          const moonray::shading::ConductorFresnel *metal, RGB &survival, bool &reflect,
                          RNG &rnd) {
    if (!metal && ratio == 1) {
        reflect = false;
        return true;
    }
    const Frame& basis = l.basis;
    const int side = d.z < 0 ? 1 : -1;
    V v = basis.local(d);
    if (v.z * side >= 0)
        return false;
    const double ax = l.ax, ay = l.ay;
    V m = {0, 0, double(side)};
    if (l.rough) {
        double phi = 2 * pi * rnd(), s = std::sqrt(-std::log(rnd()));
        m = V{s * ax * std::cos(phi), s * ay * std::sin(phi), double(side)}.unit();
    }
    double c = -v.dot(m), t = 0;
    if (c <= 0)
        return false;
    reflect = metal || rnd() < F(c, ratio, t);
    V o = reflect ? v + m * (2 * c) : v * ratio + m * (ratio * c - t);
    const int outgoingSide = side * (reflect ? 1 : -1);
    if (o.z * outgoingSide <= 0)
        return false;
    d = basis.world(o).unit();
    if (d.z * outgoingSide <= 0)
        return false;
    w *= smith(v, ax, ay) * c / std::abs(v.z * m.z);
    if (metal) {
        const auto color = metal->eval(float(c));
        for (int k = 0; k < 3; ++k)
            survival[k] *= color[k];
    }
    w *= smith(o, ax, ay);
    return true;
}
struct Walk {
    const Mat &mat;
    V wo;
    int c, end;
    mutable long long lost = 0;
    Walk(const Mat &m, V o, int ch, int stop) : mat(m), wo(o), c(ch), end(stop) {}
    Hit sample(RNG &rnd) const {
        V d = wo * (-1);
        double w = 1;
        int i = -1;
        double depth = 0;
        RGB survival = {1., 1., 1.};
        const int count = mat.count;
        for (int step = 0; step < 512; step++) {
            if (w <= 0)
                return {};
            if (step > 32 || (step > 10 && w < .2)) {
                if (rnd() > .8)
                    return {};
                w /= .8;
            }
            if (i >= 0) {
                const auto &l = *mat.layers[i];
                double remaining = std::max(0., d.z < 0 ? l.mm - depth : depth);
                double flight = remaining / std::abs(d.z);
                const double s = l.scatter[c];
                double dist = s > 0 ? -std::log(rnd()) / s : INFINITY;
                // Sample scattering optical depth; absorption is continuous.
                for (int k = c; k < end; ++k)
                    survival[k] *= std::exp(-l.absorb[k] * std::min(flight, dist));
                if (dist < flight) {
                    depth = std::clamp(depth - d.z * dist, 0., l.mm);
                    d = scatter(d, l.g, rnd);
                    continue;
                }
            }
            const bool down = d.z < 0;
            int b = down ? i + 1 : i;
            if (b == count) {

                if (mat.metal) {
                    const Layer& l = mat.substrate;
                    bool r;
                    if (!crossBoundary(d, w, l, 1, mat.metal, survival, r, rnd))
                        return {};
                } else {
                    double r = std::sqrt(rnd()), phi = 2 * pi * rnd();
                    d = {r * std::cos(phi), r * std::sin(phi), std::sqrt(1 - r * r)};
                    for (int k = c; k < end; ++k)
                        survival[k] *= mat.rho[k];
                }
            } else {
                const BoundaryIor& ior = *mat.boundaryIors[b];
                bool reflected = false;
                if (!crossBoundary(d, w, *mat.layers[b], down ? ior.enter : ior.exit, nullptr, survival,
                                   reflected, rnd))
                    return {};
                if (step == 0 && reflected)
                    return {};
                if (!reflected)
                    i += down ? 1 : -1;
            }
            if (i < 0)
                return {survival, d, w};
            depth = d.z < 0 ? 0 : mat.layers[i]->mm;
        }
        ++lost;
        return {};
    }
};

// Estimate directional reflectance with the native sampler (including
// its null events). Smooth interfaces use the exact discrete probability.
inline RGB reflected(const Layer &l, V view) {
    using namespace moonray::shading;
    using scene_rdl2::math::Vec3f;
    if (!l.coating && l.ior == 1)
        return {};
    const Vec3f n(l.n.x, l.n.y, l.n.z), wo(view.x, view.y, view.z);
    DielectricFresnel f(1.f, float(l.ior), l.coating ? l.coating->table : nullptr);
    if (l.rough == 0) {
        const auto value = f.eval(float(std::abs(view.dot(l.n))));
        return {value[0], value[1], value[2]};
    }
    const Vec3f tangent(l.tangent.x, l.tangent.y, l.tangent.z);
    AnisoCookTorranceBsdfLobe lobe(n, tangent, float(std::min(1., l.rough * std::sqrt(1 + l.aniso))),
                                   float(std::min(1., l.rough * std::sqrt(1 - l.aniso))));
    lobe.setFresnel(&f);
    BsdfSlice slice(Vec3f(0, 0, 1), wo, true, true, ispc::SHADOW_TERMINATOR_FIX_OFF);
    // Each direction and its PDF are shared by all three film channels.
    RGB sum = {};
    constexpr int draws = 128;
    for (int j = 0; j < draws; j++) {
        Vec3f wi;
        float pdf;
        auto val =
            lobe.sample(slice, (j + .5f) / draws, float(std::fmod((j + .5) * .61803398875, 1.)), wi, pdf);
        if (pdf > 0) {
            sum[0] += val[0] / pdf;
            if (l.coating) {
                sum[1] += val[1] / pdf;
                sum[2] += val[2] / pdf;
            }
        }
    }
    if (!l.coating)
        sum.fill(sum[0]);
    for (double &value : sum)
        value = std::clamp(value / draws, 0., 1.);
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

// A flat C layout lets ISPC call the same solver per active lane. No
// allocation or random state escapes this shading point. Fields 0..15
// describe N, view, base reflectivity, edge tint, metal, roughness.
// Each slot then has 16 floats. The last three output values are flux.
inline void resolve(const float *in, float *table, int samples = 4096,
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
    Mat mat;
    mat.metal = in[12] > 0 ? &metal : nullptr;
    mat.substrate.rough = in[13];
    mat.rho = {rho.r, rho.g, rho.b};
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
    }
    RGB direct[3] = {};
    double available = 1, gaps = 1;
    for (int i = 0; i < count; ++i) {
        if (gaps > 0)
            direct[i] = reflected(films[i], wo);
        available -= gaps * films[i].mask * direct[i][0];
        gaps *= 1 - films[i].mask;
    }
    if (!samples) {
        std::fill_n(table, 6, 0.f);
        addColumns(films, count, wo, mat.rho, direct, mat.metal, table);
        return;
    }
    // Estimate reflectance relative to lossless paths using the same
    // geometry and scatter events. This restores missing Smith returns
    // without refunding real absorption or debiting direct Fresnel twice.
    std::fill_n(table, 387, 0.f);
    if (!count) return;
    mat.substrate.prepare();
    for (int i = 0; i < count; ++i) films[i].prepare();
    // Coverage can expose any earlier film, or air, above this boundary.
    // Keep the exit ratio as the reciprocal of the rounded enter ratio.
    BoundaryIor boundaryIors[3][3];
    for (int i = 0; i < count; ++i) {
        for (int from = 0; from <= i; ++from) {
            const double enter = (from ? films[from - 1].ior : 1.) / films[i].ior;
            boundaryIors[i][from] = {enter, 1 / enter};
        }
    }
    available -= gaps;
    // Identical free-flight distributions use one geometric path for
    // all bands, with separate Beer weights and conductor reflectances.
    for (int k = 0, stop; k < 3; k = stop) {
        // Each band starts at the same RNG seed. Adjacent bands with
        // identical free-flight distributions also share every draw.
        for (stop = k + 1; stop < 3; ++stop) {
            bool same = true;
            for (int i = 0; i < count; ++i)
                same &= films[i].scatter[k] == films[i].scatter[stop];
            if (!same) break;
        }
        RNG rng{0x9e3779b97f4a7c15ull};
        Walk walk(mat, wo, k, stop);
        double white = 0;
        for (int i = 0; i < samples; ++i) {
            mat.count = 0;
            int previous = 0;
            // Sample a nonempty column. Gaps retain the unmodified
            // native BSDF, including sharp metallic reflections.
            double choice = films[0].mask == 1 ? 0 : rng()*(1-gaps);
            double prefix = 1.;
            for (int j=0; j<count; ++j) {
                if (!mat.count) {
                    const double mass = prefix * films[j].mask;
                    prefix *= 1-films[j].mask;
                    if (choice >= mass && j+1<count) {
                        choice -= mass;
                        continue;
                    }
                } else if (films[j].mask < 1 && rng() >= films[j].mask) {
                    continue;
                }
                mat.boundaryIors[mat.count] = &boundaryIors[j][previous];
                mat.layers[mat.count++] = &films[j];
                previous = j + 1;
            }
            auto h = walk.sample(rng);
            white += h.white;
            if (!(h.white > 0 && std::isfinite(h.white)))
                continue;
            int row = std::min(7, int(8 * h.d.z * h.d.z));
            int col = exitColumn(h.d);
            for (int band = k; band < stop; ++band) {
                double value = h.white * h.throughput[band] / samples;
                table[3 * (row * 16 + col) + band] += float(128 * value);
                table[384 + band] += float(value);
            }
        }
        // A capped or unobserved exit must not turn a white layer black.
        if (walk.lost || !(white > 0)) {
            float fallback[6] = {};
            addColumns(films, count, wo, mat.rho, direct, mat.metal, fallback);
            for (int band = k; band < stop; ++band) {
                float flux = fallback[band] + std::max(0.f,fallback[3 + band]-float(gaps)) * float(mat.rho[band]);
                for (int p = band; p < 387; p += 3)
                    table[p] = flux;
            }
            continue;
        }
        const float factor = float(std::max(0., available) * samples / white);
        for (int band = k; band < stop; ++band)
            for (int p = band; p < 387; p += 3)
                table[p] *= factor;
    }
}
} // namespace layer_walk
