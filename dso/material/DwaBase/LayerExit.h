// SPDX-License-Identifier: Apache-2.0
#pragma once

#ifdef ISPC
extern "C" void dwaResolveLayerExit(uniform float input[], uniform float output[], uniform intptr_t coating, uniform intptr_t base);
#define EXIT_UNIFORM uniform
// LayerFlux.h and LayeredTransport.h
#define LAYER_INPUTS 73
#define LT_FLOATS 104
#define LT_FLUX 11
static inline bool
resolvePhysicalLayers(BsdfBuilder &builder, uniform ShadingTLState *uniform tls,
             const State &state, const DwaBaseParameters &p, LayerInput layers[],
             const uniform DwaBaseLabels *uniform labels, varying bool quality, intptr_t base)
{
    const Vec3f n = getN(state), wo = getWo(asAnIntersection(state));
    const Vec2f minimum = getMinRoughness(state);
    const Color albedo = p.mAlbedo, metallic = p.mMetallicColor, edge = p.mMetallicEdgeColor;
    const Vec3f delta = n - p.mDiffuseNormal;
    const Vec3f dp = getdPds(state);
    const bool volume = !isBlack(p.mScatteringRadius) || !isBlack(p.mDiffuseTransmission);
#else
extern "C" void
dwaResolveLayerExit(float input[], float output[], intptr_t coating, intptr_t base)
{
    layer_flux::resolve(input, output, input[14] > 0.f,
        reinterpret_cast<const film::Interface*>(coating), reinterpret_cast<const float*>(base));
}
static_assert(LT_FLOATS == 104 && LT_FLUX == 11 && LAYER_INPUTS == 73, "update the ISPC copy");
#define EXIT_UNIFORM
static inline bool
resolvePhysicalLayers(BsdfBuilder &builder, TLState *tls, const State &state,
             const ispc::DwaBaseParameters &p, LayerInput layers[], const ispc::DwaBaseLabels &labels, bool quality, intptr_t base)
{
    const Vec3f n = state.getN(), wo = state.getWo();
    const Vec2f minimum = state.getMinRoughness();
    const Color albedo = asCpp(p.mAlbedo), metallic = asCpp(p.mMetallicColor), edge = asCpp(p.mMetallicEdgeColor);
    const Vec3f delta = n - asCpp(p.mDiffuseNormal);
    if (state.getMediumIor() != 1.f) return false;
    const Vec3f dp = state.getdPds();
    const bool volume = !isBlack(asCpp(p.mScatteringRadius)) || !isBlack(asCpp(p.mDiffuseTransmission));
#endif
    // Never approximate an unrelated native lobe by pigment. In particular
    // the base owns glass transmission, EON, sheen and subsurface transport.
    // Fast layers keep polished and brushed metal as a native lobe.
    const bool metal = p.mMetallic == 1.f && p.mSpecular == 1.f && p.mSecondarySpecular == 0.f &&
                       (quality || (p.mRoughness >= .1f && p.mAnisotropy == 0.f));
    const bool complexBase = volume ||
        p.mOuterSpecular != 0.f || p.mTransmission != 0.f || p.mFuzz != 0.f ||
        p.mFabricSpecular != 0.f || p.mGlitterVaryingParameters.mGlitterMask != 0.f ||
        p.mIridescenceParameters.mIridescence != 0.f || p.mWalkMode != 0 ||
        dot(delta, delta) > 1.e-12f;
    const bool pigment = !complexBase && p.mSpecular == 0.f && p.mDiffuseRoughness == 0.f;
    bool walk = quality && !complexBase && (pigment || metal);
    if (dot(n, wo) <= 0.f) return false;

    const Color rho = metal ? metallic : (pigment ? albedo : sWhite);
    float input[LAYER_INPUTS];
    for (EXIT_UNIFORM int j = 0; j < LAYER_INPUTS; ++j) input[j] = 0.f;
    input[0] = n.x; input[1] = n.y; input[2] = n.z;
    input[3] = wo.x; input[4] = wo.y; input[5] = wo.z;
    input[6] = rho.r; input[7] = rho.g; input[8] = rho.b;
    input[9] = edge.r; input[10] = edge.g; input[11] = edge.b;
    input[12] = metal ? 1.f : 0.f;
    input[13] = max(p.mRoughness, min(minimum.x, minimum.y));
    input[70] = p.mAnisotropy;
    input[71] = p.mShadingTangent.x; input[72] = p.mShadingTangent.y;
    input[31] = dp.x; input[47] = dp.y; input[63] = dp.z;
    intptr_t coating = 0;
    int count = 0;
    float gaps = 1.f;
    for (EXIT_UNIFORM int i = 0; i < 3; ++i) {
        if (layers[i].mask <= 0.f) continue;
        const LayerInput &l = layers[i];
        if (!l.film && !count && l.ior <= 1.f && (l.thickness_mm <= 0.f ||
            (l.absorption.r >= 1.f && l.absorption.g >= 1.f && l.absorption.b >= 1.f &&
             l.scattering.r <= 0.f && l.scattering.g <= 0.f && l.scattering.b <= 0.f))) {
            layers[i].mask = 0.f;
            continue;
        }
        if (max(l.scattering.r, max(l.scattering.g,l.scattering.b))*l.thickness_mm > 8.f) walk = false;
        gaps *= 1.f - clamp(l.mask, 0.f, 1.f);
        ++count;
        EXIT_UNIFORM int k = 16 + 16*i;
        input[k] = l.mask; input[k+1] = l.ior;
        input[k+2] = max(l.roughness, min(minimum.x, minimum.y)); input[k+3] = l.anisotropy;
        input[k+4] = l.thickness_mm;
        // Match the mirror and microfacet normal adaptation performed by
        // BsdfBuilder. Pass the original normal to the builder only once.
        const float len2 = dot(l.normal, l.normal);
        const Vec3f ns = len2 > 1.e-12f && len2 < 1.e12f && dot(l.normal, n) > 0.f
            ? normalize(l.normal) : n;
#ifdef ISPC
        const Vec3f adapted = Intersection_adaptNormal(asAnIntersection(state), ns);
#else
        const Vec3f adapted = state.adaptNormal(ns);
#endif
        input[k+5] = adapted.x; input[k+6] = adapted.y; input[k+7] = adapted.z;
        input[k+8] = l.absorption.r; input[k+9] = l.absorption.g; input[k+10] = l.absorption.b;
        input[k+11] = l.scattering.r; input[k+12] = l.scattering.g; input[k+13] = l.scattering.b;
        input[k+14] = l.phase;
        input[64+2*i] = l.particles; input[65+2*i] = l.particleRoughness;
        if (l.film) {
            input[15] = i+1;
            coating = l.film;
            walk = false;
        }
    }
    if (!count) return false;
    input[14] = walk ? 1.f : 0.f;
    if (!walk && !pigment && !metal) { input[6] = 1.f; input[7] = 1.f; input[8] = 1.f; }
    addVisibleInterfaces(builder, state, p, layers, labels, walk);
#ifdef ISPC
    // Allocate only for active lanes. The scalar solver and RNG sequence
    // are identical. Subsequent lobe sampling and evaluation stay vector.
    varying intptr_t address = 0;
    foreach_active (lane) {
        uniform float packed[LAYER_INPUTS];
        for (uniform int j = 0; j < LAYER_INPUTS; ++j) packed[j] = extract(input[j], lane);
        uniform float * uniform output = (uniform float * uniform)Arena_alloc(tls->mArena, packed[14] > 0.f ? LT_FLOATS*4 : 6*4);
        dwaResolveLayerExit(packed, output, extract(coating,lane), extract(base,lane));
        address = (uniform intptr_t)output;
    }
    uniform float * varying table = (uniform float * varying)address;
    if (!walk) {
        const Color back = Color_ctor(table[0], table[1], table[2]);
        if (!isBlack(back)) {
            LambertianBRDF scatter;
            LambertianBRDF_init(scatter, n, back);
            BsdfBuilder_addLambertianBRDF(builder, scatter, 1.f, BSDFBUILDER_ADDITIVE,
                                          labels->mDiffuse, p.mDiffuseLightSet);
        }
        const Color transmission = Color_ctor(table[3], table[4], table[5]);
        BsdfBuilder_applyLayerTransmission(builder, transmission);
        return false;
    }
    const Color flux = Color_ctor(table[LT_FLUX], table[LT_FLUX+1], table[LT_FLUX+2]);

    FlatDiffuseBRDF exitLobe;
    FlatDiffuseBRDF_init(exitLobe, n, flux, 0.f, 0.f, 0.f, 0.f);
    exitLobe.mLayerResponse = address;
    if (metal) {
        BsdfBuilder_addFlatDiffuseBRDF(builder, exitLobe, 1.f, BSDFBUILDER_ADDITIVE,
                                       labels->mSpecular, p.mSpecularLightSet);
    } else {
        BsdfBuilder_addFlatDiffuseBRDF(builder, exitLobe, 1.f, BSDFBUILDER_ADDITIVE,
                                       labels->mDiffuse, p.mDiffuseLightSet);
    }
#else
    float fast[6];
    float* table = walk ? getArena(tls)->allocArray<float>(LT_FLOATS) : fast;
    dwaResolveLayerExit(input, table, coating, base);
    if (!walk) {
        const Color back(table[0],table[1],table[2]);
        if (!isBlack(back)) {
            const LambertianBRDF scatter(n, back);
            builder.addLambertianBRDF(scatter, 1.f, ispc::BSDFBUILDER_ADDITIVE,
                labels.mDiffuse, reinterpret_cast<const scene_rdl2::rdl2::LightSet*>(p.mDiffuseLightSet));
        }
        builder.applyLayerTransmission(Color(table[3],table[4],table[5]));
        return false;
    }

    const Color flux(table[LT_FLUX], table[LT_FLUX+1], table[LT_FLUX+2]);
    FlatDiffuseBRDF exitLobe(n, flux, 0.f, 0.f, 0.f, 0.f);
    exitLobe.mLayerResponse = table;
    builder.addFlatDiffuseBRDF(exitLobe, 1.f, ispc::BSDFBUILDER_ADDITIVE,
                              metal ? labels.mSpecular : labels.mDiffuse,
                              reinterpret_cast<const scene_rdl2::rdl2::LightSet*>(
                                  metal ? p.mSpecularLightSet : p.mDiffuseLightSet));
#endif
    if (gaps > 0.f) {
#ifdef ISPC
        const Color uncovered = Color_ctor(gaps);
        BsdfBuilder_applyLayerTransmission(builder, uncovered);
#else
        builder.applyLayerTransmission(Color(gaps));
#endif
        return false;
    }
#ifdef ISPC
    BsdfBuilder_addEmission(builder, p.mEmission);
#else
    builder.addEmission(asCpp(p.mEmission));
#endif
    return true;
}
#undef EXIT_UNIFORM
