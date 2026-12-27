// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <algorithm>
#include <cmath>
#include <complex>

// Belcour and Barla (2017), sections 3-4. Integrate both polarized Airy
// powers before RGB reconstruction. Quadrature retains spectral dispersion
// and the complex reflection phase without a constant-IOR Fourier fit.
namespace film {
using Complex = std::complex<double>;
struct Medium {
    int metal = 0; // 0 dielectric, 1 direct RGB, 2..6 measured
    double n[3] = {1.5,1.5,1.5}, k[3] = {};
    double thickness = 0, index = 1.5, incident = 1;
};
struct Matrix {
    double m[3][3] = {{1,0,0},{0,1,0},{0,0,1}};
};

inline double power(double mu, double nm, const Medium& s, Complex n)
{
    const double a = s.incident, b = s.index;
    const double q = a*a*(1-mu*mu);
    // Measured samples have bounded, positive eta and extinction. Use
    // the Cartesian principal root and solve its smaller component by
    // division to avoid cancellation. Keep general complex arithmetic
    // for arbitrary user inputs, including lossless dielectrics.
    const Complex d = n*n-q;
    Complex z;
    if (s.metal >= 2 && d.imag() > 0) {
        const double magnitude = std::sqrt(std::norm(d));
        const double large = std::sqrt(.5*(magnitude + std::abs(d.real())));
        const double small = .5*d.imag()/large;
        z = d.real() < 0 ? Complex(small,large) : Complex(large,small);
    } else {
        z = std::sqrt(d);
    }
    if ((s.thickness == 0 || a == b) && n == Complex(a)) return 0;
    if (mu <= 0) return 1;
    const double x = a*mu;
    // Propagating wave in the film. The front amplitude is real, so
    // |(r + v)/(1 + r v)|^2 needs only |v|^2 and the real part of v.
    // Avoid complex division in the spectral loop. Keep the general
    // expression below for evanescent waves between buried interfaces.
    if (b*b > q && s.thickness > 0) {
        const double y = std::sqrt(b*b-q);
        const double phase = 12.566370614359172*s.thickness*y/nm;
        const double cs = std::cos(phase), sn = std::sin(phase);
        auto intensity = [&](double r, Complex u, Complex v) {
            const Complex numerator = u-v, denominator = u+v;
            const double a2 = std::norm(numerator), b2 = std::norm(denominator);
            const Complex cross = numerator*std::conj(denominator);
            const double interference = 2*r*(cross.real()*cs-cross.imag()*sn);
            return (r*r*b2+a2+interference)/(b2+r*r*a2+interference);
        };
        return .5*(intensity((x-y)/(x+y),y,z) +
                   intensity((b*b*x-a*a*y)/(b*b*x+a*a*y),n*n*y,b*b*z));
    }
    const Complex y = std::sqrt(Complex(b*b-q));
    if (s.thickness == 0 || std::abs(y) < 1.e-10) {
        const Complex p = x*n*n, t = a*a*z;
        return .5*(std::norm((x-z)/(x+z)) + std::norm((p-t)/(p+t)));
    }
    const Complex phase = std::exp(Complex(0,12.566370614359172*s.thickness/nm)*y);
    auto airy = [&](Complex r, Complex f) {
        const Complex v = f*phase;
        return std::norm((r+v)/(1.+r*v));
    };
    const double rs = airy((x-y)/(x+y),(y-z)/(y+z));
    const double rp = airy((b*b*x-a*a*y)/(b*b*x+a*a*y),(n*n*y-b*b*z)/(n*n*y+b*b*z));
    return .5*(rs+rp);
}

// Inverse of evalFilmResponse in MoonRay's scalar and ISPC Fresnel code.
inline double cosine(int i)
{
    return i <= 8 ? i*i/2048. : (1.+(i-8)*(31./56.))/32.;
}

struct Interface {
    float table[198];
    Medium medium;
    Matrix matrix;
};

// A buried boundary needs only the internal direction of this column.
inline void build(const Medium& s, const Matrix& matrix, float* table, double direction = -1)
{
    static constexpr double data[][14] = {
#include "FilmData.inc"
    };
    constexpr double xyz[3][3] = {{3.2404542,-1.5371385,-.4985314},
        {-.969266,1.8760108,.041556},{.0556434,-.2040259,1.0572252}};
    // Integrate narrow resonances on the original 1 nm grid. Direct RGB
    // and dielectric materials have no measured spectral dispersion.
    const int stride = s.metal >= 2 && s.thickness > 0 ? 1 : 5;
    const int samples = 400/stride+1;
    double weight[401][3], white[3] = {};
    for (int j=0;j<samples;++j) for (int c=0;c<3;++c) {
        double w = 0;
        for (int r=0;r<3;++r) for (int i=0;i<3;++i)
            w += matrix.m[c][r]*xyz[r][i]*data[j*stride][1+i];
        weight[j][c] = w;
        white[c] += w;
    }
    if (direction < 0) std::fill_n(table+195,3,0.f);
    for (int i=0;i<=64;++i) {
        const double mu = direction < 0 ? cosine(i) : direction;
        double sum[3] = {};
        if (s.metal < 2 && s.thickness == 0) {
            for (int c=0;c<3;++c)
                sum[c] = white[c]*power(mu,550,s,{s.n[c],s.k[c]});
        } else for (int j=0;j<samples;++j) {
            const double *d = data[j*stride];
            if (s.metal == 1) {
                for (int c=0;c<3;++c)
                    sum[c] += weight[j][c]*power(mu,d[0],s,{s.n[c],s.k[c]});
            } else {
                const int t = 2*s.metal;
                const Complex n = s.metal ? Complex(d[t],d[t+1]) : Complex(s.n[0]);
                const double r = power(mu,d[0],s,n);
                for (int c=0;c<3;++c) sum[c] += weight[j][c]*r;
            }
        }
        for (int c=0;c<3;++c) {
            const double r = sum[c]/white[c];
            table[3*i+c] = float(std::isfinite(r) ? std::clamp(r,0.,1.) : 1.);
            if (i) {
                // Integrate 2 mu F(mu) exactly for the linear interpolant.
                const double lo = cosine(i-1);
                table[195+c] += float((mu-lo)/3 * ((2*lo+mu)*table[3*i-3+c] +
                                                   (lo+2*mu)*table[3*i+c]));
            }
        }
        if (direction >= 0) return;
    }
}
}
