// SPDX-License-Identifier: Apache-2.0
// Standalone transport tests. Link to MoonRay shading and scene_rdl2.
#include "../dso/material/DwaBase/LayerFlux.h"
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace moonray::shading;

// Energy leaving the layers, sampled like the renderer does.
static LtColor leaving(const float* table, LtVec wo, int samples, float* error = nullptr)
{
    double square = 0;
    LtUint seed = 5;
    LtColor sum = ltColor(0.f, 0.f, 0.f);
    for (int i = 0; i < samples; ++i) {
        const float u = ltRandom(seed), v = ltRandom(seed);
        const LtVec wi = ltSample(table, wo, u, v);
        const float pdf = ltPdf(table, wo, wi);
        if (wi.z <= 0.f || pdf <= 0.f) continue;
        const LtColor f = ltReflection(table, wo, wi);
        assert(std::isfinite(f.r) && std::isfinite(pdf) && f.r >= 0.f);
        square += f.r/pdf * (f.r/pdf);
        sum = ltColor(sum.r + f.r/pdf/samples, sum.g + f.g/pdf/samples, sum.b + f.b/pdf/samples);
    }
    if (error) *error = float(std::sqrt((square/samples - sum.r*sum.r) / samples));
    return sum;
}

// The short loop in reflected() has to match drawing from the lobe itself.
static void testReflected()
{
    using scene_rdl2::math::Vec3f;
    for (float rough : {.2f, .5f, .9f}) for (float aniso : {0.f, .6f}) for (float mu : {.15f, .5f, .95f}) {
        layer_flux::Layer layer;
        layer.ior = 1.7;
        layer.rough = rough;
        layer.aniso = aniso;
        const float side = std::sqrt(1 - mu * mu);
        const DielectricFresnel fresnel(1.f, 1.7f);
        AnisoCookTorranceBsdfLobe lobe(Vec3f(0, 0, 1), Vec3f(1, 0, 0),
            std::min(1.f, rough * std::sqrt(1 + aniso)), std::min(1.f, rough * std::sqrt(1 - aniso)));
        lobe.setFresnel(const_cast<DielectricFresnel*>(&fresnel));
        const BsdfSlice slice(Vec3f(0, 0, 1), Vec3f(side * .6f, side * .8f, mu), true, true,
                              ispc::SHADOW_TERMINATOR_FIX_OFF);
        double sum = 0;
        for (int j = 0; j < 128; ++j) {
            Vec3f wi;
            float pdf;
            const auto value = lobe.sample(slice, (j + .5f)/128, float(std::fmod((j + .5)*.61803398875, 1.)), wi, pdf);
            if (pdf > 0) sum += value[0] / pdf / 128;
        }
        assert(std::abs(sum - layer_flux::reflected(layer, {side * .6, side * .8, mu})[0]) < 2e-4);
    }
}

int main()
{
    testReflected();
    float input[LAYER_INPUTS] = {0,0,1, 0,0,1, 1,1,1, 1,1,1};
    input[31] = 1.f;
    float a[LT_FLOATS], b[LT_FLOATS];
    using layer_flux::resolve;
    // A masked middle film cannot move any RNG stream or change adjacent IORs.
    input[16] = .7f;
    input[17] = 1.52f;
    input[18] = .2f;
    input[19] = .8f;
    input[20] = .24f;
    input[24] = .8f;
    input[25] = .4f;
    input[26] = 1.f;
    input[48] = 1.f;
    input[49] = 1.25f;
    input[50] = .32f;
    for (bool accurate : {false, true}) {
        const int size = accurate ? LT_FLOATS : 6;
        resolve(input,a,accurate);
        input[33] = 3.f;
        input[36] = 1.e6f;
        input[43] = 1.e6f;
        resolve(input,b,accurate);
        assert(!std::memcmp(a,b,size*sizeof(float)));
        for (int i=0;i<size;++i) assert(std::isfinite(a[i]));
    }
    input[48] = 0.f;
    input[16] = input[17] = 1.f;
    input[18] = input[19] = 0.f;
    // Transmission at one mm must apply once on each crossing. No
    // scene-unit factor enters a thickness already in millimetres.
    input[20] = 1.f;
    resolve(input,a);
    assert(std::abs(a[3]-.64f)<1.e-6f && std::abs(a[4]-.16f)<1.e-6f && a[5]==1.f);
    input[24] = input[25] = 1.f;
    input[27] = input[28] = input[29] = .55f;
    input[30] = .7f;
    for (float index : {1.f,1.5f,2.69f,3.f}) {
        input[17] = index;
        for (float mu : {1.f,.25f,.01f,.0001f}) {
            input[3] = std::sqrt(1.f-mu*mu);
            input[5] = mu;
            resolve(input,a);
            resolve(input,b,true);
            const moonray::shading::DielectricFresnel f(1.f,index);
            const float reflection = index==1.f ? 0.f : f.eval(mu).r;
            for (int k=0;k<3;k++) assert(std::abs(a[k]+a[k+3]+reflection-1.f)<2.e-5f);
            if (mu < .01f) continue;
            float error;
            const LtColor out = leaving(b, ltVec(std::sqrt(1.f-mu*mu), 0.f, mu), 200000, &error);
            printf("ior %.2f cos %.2f energy %.4f +- %.4f\n", index, mu, out.r+reflection, error);
            assert(std::abs(out.r+reflection-1.f) < .01f + 4.f*error);
        }
    }

    // Deep scattering, buried mirrors, brushed and tilted interfaces, flakes
    // and threads: no light may appear and little may get lost.
    for (float depth : {.5f, 4.f, 8.f}) for (float particles : {0.f, 1.f, 2.f})
    for (float tilt : {.1f, 1.f}) {
        float in[LAYER_INPUTS] = {0,0,1, .6f,0,.8f, 1,1,1, 1,1,1};
        in[31] = 1.f;
        for (int i : {16, 32}) {
            in[i] = 1.f;
            in[i+1] = i == 16 ? 1.3f : 1.6f;
            in[i+2] = i == 16 ? .3f : 0.f;
            in[i+3] = i == 16 ? .6f : 0.f;
            in[i+4] = 1.f;
            in[i+6] = i == 16 ? tilt : 0.f;
            in[i+7] = 1.f;
            in[i+8] = in[i+9] = in[i+10] = 1.f;
            in[i+11] = in[i+12] = in[i+13] = depth * .5f;
        }
        in[64] = particles;
        in[65] = .3f;
        resolve(in, b, true);
        float error;
        const float energy = leaving(b, ltVec(.6f, 0.f, .8f), 200000, &error).r;
        printf("depth %4.1f particles %.0f tilt %.1f energy %.4f +- %.4f\n", depth, particles, tilt, energy, error);
        assert(energy > (tilt < 1.f ? .8f : .3f) && energy < 1.02f + 4.f*error);
    }
}
