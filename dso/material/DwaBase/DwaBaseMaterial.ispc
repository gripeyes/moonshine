// Copyright 2023-2024 DreamWorks Animation LLC
// SPDX-License-Identifier: Apache-2.0

/// @file DwaBaseMaterial.ispc

#include "attributes.isph"
#include "labels.isph"

#include <moonshine/material/dwabase/ispc/DwaBase.isph>
#include <moonshine/material/dwabase/ispc/DwaBaseLayerable.isph>
#include <moonray/rendering/shading/ispc/MaterialApi.isph>

export uniform DwaBaseAttributeFuncs DwaBaseMaterial_collectAttributeFuncs()
{
    uniform DwaBaseAttributeFuncs fns;
    DWABASE_initDwaBaseAttributeFuncs(fns); // set all struct members to 0 (null)

    ASSIGN_GLITTER_ATTR_FUNCS(fns);
    ASSIGN_IRIDESCENCE_ATTR_FUNCS(fns);

    fns.mGetAttrShowFuzz                    = (uniform intptr_t) (void*) getAttrShowFuzz;
    fns.mEvalAttrFuzz                       = (uniform intptr_t) (void*) evalAttrFuzz;
    fns.mEvalAttrFuzzRoughness              = (uniform intptr_t) (void*) evalAttrFuzzRoughness;
    fns.mEvalAttrFuzzAlbedo                 = (uniform intptr_t) (void*) evalAttrFuzzAlbedo;
    fns.mGetAttrUseLtcSheen      = (uniform intptr_t) (void*) getAttrUseLtcSheen;
    fns.mGetAttrFuzzStructure               = (uniform intptr_t) (void*) getAttrFuzzStructure;
    fns.mEvalAttrFuzzDensity                = (uniform intptr_t) (void*) evalAttrFuzzDensity;
    fns.mEvalAttrFuzzThreadAngle            = (uniform intptr_t) (void*) evalAttrFuzzThreadAngle;
    fns.mGetAttrFuzzUseAbsorbingFibers      = (uniform intptr_t) (void*) getAttrFuzzUseAbsorbingFibers;
    fns.mEvalAttrFuzzNormalDial             = (uniform intptr_t) (void*) evalAttrFuzzNormalDial;

    fns.mGetAttrShowSpecular                = (uniform intptr_t) (void*) getAttrShowSpecular;
    fns.mEvalAttrSpecular                   = (uniform intptr_t) (void*) evalAttrSpecular;
    fns.mGetAttrSpecularModel               = (uniform intptr_t) (void*) getAttrSpecularModel;
    fns.mGetAttrRefractiveIndex             = (uniform intptr_t) (void*) getAttrRefractiveIndex;
    fns.mEvalAttrMetallic                   = (uniform intptr_t) (void*) evalAttrMetallic;
    fns.mEvalAttrMetallicColor              = (uniform intptr_t) (void*) evalAttrMetallicColor;
    fns.mEvalAttrMetallicEdgeColor          = (uniform intptr_t) (void*) evalAttrMetallicEdgeColor;
    fns.mEvalAttrRoughness                  = (uniform intptr_t) (void*) evalAttrRoughness;
    fns.mEvalAttrSecondarySpecular          = (uniform intptr_t) (void*) evalAttrSecondarySpecular;
    fns.mEvalAttrSecondaryRoughness         = (uniform intptr_t) (void*) evalAttrSecondaryRoughness;
    fns.mEvalAttrAnisotropy                 = (uniform intptr_t) (void*) evalAttrAnisotropy;
    fns.mEvalAttrShadingTangent             = (uniform intptr_t) (void*) evalAttrShadingTangent;
    fns.mGetAttrShowTransmission            = (uniform intptr_t) (void*) getAttrShowTransmission;
    fns.mEvalAttrTransmission               = (uniform intptr_t) (void*) evalAttrTransmission;
    fns.mEvalAttrTransmissionColor          = (uniform intptr_t) (void*) evalAttrTransmissionColor;
    fns.mGetAttrUseIndependentTransmissionRefractiveIndex = (uniform intptr_t) (void*) getAttrUseIndependentTransmissionRefractiveIndex;
    fns.mGetAttrIndependentTransmissionRefractiveIndex    = (uniform intptr_t) (void*) getAttrIndependentTransmissionRefractiveIndex;
    fns.mGetAttrUseIndependentTransmissionRoughness = (uniform intptr_t) (void*) getAttrUseIndependentTransmissionRoughness;
    fns.mEvalAttrIndependentTransmissionRoughness   = (uniform intptr_t) (void*) evalAttrIndependentTransmissionRoughness;
    fns.mGetAttrUseDispersion               = (uniform intptr_t) (void*) getAttrUseDispersion;
    fns.mGetAttrDispersionAbbeNumber        = (uniform intptr_t) (void*) getAttrDispersionAbbeNumber;
    fns.mGetAttrShowDiffuse                 = (uniform intptr_t) (void*) getAttrShowDiffuse;
    fns.mEvalAttrAlbedo                     = (uniform intptr_t) (void*) evalAttrAlbedo;
    fns.mGetAttrUseEon           = (uniform intptr_t) (void*) getAttrUseEon;
    fns.mGetAttrUsePorousDiffuse = (uniform intptr_t) (void*) getAttrUsePorousDiffuse;
    fns.mEvalAttrDiffuseRoughness           = (uniform intptr_t) (void*) evalAttrDiffuseRoughness;
    fns.mGetAttrSubsurface                  = (uniform intptr_t) (void*) getAttrSubsurface;
    fns.mEvalAttrScatteringColor            = (uniform intptr_t) (void*) evalAttrScatteringColor;
    fns.mEvalAttrScatteringRadius           = (uniform intptr_t) (void*) evalAttrScatteringRadius;
    fns.mEvalAttrWalkDistanceMm            = (uniform intptr_t) (void*) evalAttrWalkDistanceMm;
    fns.mEvalAttrCreaseAttenuation          = (uniform intptr_t) (void*) evalAttrCreaseAttenuation;
    fns.mGetAttrSSSResolveSelfIntersections = (uniform intptr_t) (void*) getAttrSSSResolveSelfIntersections;
    fns.mGetEnableSubsurfaceInputNormal     = (uniform intptr_t) (void*) getAttrEnableSubsurfaceInputNormal;
    fns.mEvalAttrDiffuseTransmission        = (uniform intptr_t) (void*) evalAttrDiffuseTransmission;
    fns.mEvalAttrDiffuseTransmissionColor   = (uniform intptr_t) (void*) evalAttrDiffuseTransmissionColor;
    fns.mGetAttrDiffuseTransmissionBlendingBehavior = (uniform intptr_t) (void*) getAttrDiffuseTransmissionBlendingBehavior;
    fns.mGetAttrShowOuterSpecular               = (uniform intptr_t) (void*) getAttrShowClearcoat;
    fns.mEvalAttrOuterSpecular                  = (uniform intptr_t) (void*) evalAttrClearcoat;
    fns.mGetAttrOuterSpecularModel              = (uniform intptr_t) (void*) getAttrClearcoatModel;
    fns.mGetAttrOuterSpecularRefractiveIndex    = (uniform intptr_t) (void*) getAttrClearcoatRefractiveIndex;
    fns.mEvalAttrOuterSpecularRoughness         = (uniform intptr_t) (void*) evalAttrClearcoatRoughness;
    fns.mGetAttrOuterSpecularRoughening         = (uniform intptr_t) (void*) getAttrClearcoatRoughening;
    fns.mGetAttrOuterSpecularDarkening          = (uniform intptr_t) (void*) getAttrClearcoatDarkening;
    fns.mGetAttrOuterSpecularReturns            = (uniform intptr_t) (void*) getAttrClearcoatInternalReflections;
    fns.mEvalAttrOuterSpecularThickness         = (uniform intptr_t) (void*) evalAttrClearcoatThickness;
    fns.mEvalAttrOuterSpecularAttenuationColor  = (uniform intptr_t) (void*) evalAttrClearcoatAttenuationColor;
    fns.mGetAttrOuterSpecularUseBending         = (uniform intptr_t) (void*) getAttrClearcoatUseBending;
    fns.mGetAttrUseOuterSpecularNormal          = (uniform intptr_t) (void*) getAttrUseClearcoatNormal;
    fns.mEvalAttrOuterSpecularNormalDial        = (uniform intptr_t) (void*) evalAttrClearcoatNormalDial;
    fns.mEvalAttrInputNormalDial            = (uniform intptr_t) (void*) evalAttrInputNormalDial;
    fns.mGetAttrNormalAAStrategy            = (uniform intptr_t) (void*) getAttrNormalAAStrategy;
    fns.mGetAttrNormalAADial                = (uniform intptr_t) (void*) getAttrNormalAADial;
    fns.mEvalAttrNormalVariance             = (uniform intptr_t) (void*) evalAttrNormalVariance;
    fns.mGetAttrMicrofacetNormals           = (uniform intptr_t) (void*) getAttrMicrofacetNormals;
    fns.mGetAttrShowEmission                = (uniform intptr_t) (void*) getAttrShowEmission;
    fns.mEvalAttrEmission                   = (uniform intptr_t) (void*) evalAttrEmission;
    fns.mEvalAttrPresence                   = (uniform intptr_t) (void*) evalAttrPresence;
    fns.mGetAttrThinGeometry                = (uniform intptr_t) (void*) getAttrThinGeometry;
    fns.mGetAttrCastsCaustics               = (uniform intptr_t) (void*) getAttrCastsCaustics;

    return fns;
}

extern "C" const void* uniform getLabelsDataPtr(const uniform Material* uniform);
extern "C" uniform intptr_t dwaFilmTable(uniform intptr_t material, uniform intptr_t arena,
    uniform int metal, uniform float nm, uniform float ior, uniform float r, uniform float g,
    uniform float b, uniform float er, uniform float eg, uniform float eb);

static inline varying intptr_t
filmTable(const uniform Material * uniform me, uniform ShadingTLState *uniform tls,
          uniform int metal, float nm, float ior, const DwaBaseParameters& params)
{
    varying intptr_t table = 0;
    foreach_active (lane) {
        table = dwaFilmTable((uniform intptr_t)me, (uniform intptr_t)tls->mArena, metal,
                extract(nm,lane), extract(ior,lane),
                extract(params.mMetallicColor.r,lane), extract(params.mMetallicColor.g,lane),
                extract(params.mMetallicColor.b,lane), extract(params.mMetallicEdgeColor.r,lane),
                extract(params.mMetallicEdgeColor.g,lane), extract(params.mMetallicEdgeColor.b,lane));
    }
    return table;
}

#include "PhysicalLayers.h"
#include "LayerExit.h"

static void
shade(const uniform Material *      uniform  me,
            uniform ShadingTLState *uniform  tls,
      const varying State                   &state,
            varying BsdfBuilder             &bsdfBuilder)
{
    const uniform DwaBase * uniform dwaBase =
                (const uniform DwaBase* uniform)getDwaBaseMaterialStruct(me);
    varying DwaBaseParameters params;
    DWABASELAYERABLE_initColorCorrectParameters(&params);
    DWABASE_resolveParameters(me, tls, state, getAttrCastsCaustics(me), &params);
    intptr_t metalTable = 0, glassTable = 0, coatTable = 0;
    const uniform int target = getAttrFilmTarget(me);
    const uniform int source = getAttrMetalOptics(me);
    float nm = 0.f;
    if (target && isEntering(state)) nm = clamp(evalAttrFilmThicknessNm(me, tls, state),0.f,2000.f);
    if (params.mSpecular > 0.f && params.mMetallic > 0.f && (source || (target == 1 && nm > 0.f)))
        metalTable = filmTable(me,tls,1,target == 1 ? nm : 0.f,1.f,params);
    if (nm > 0.f && target == 1 && params.mMetallic < 1.f && (params.mSpecular > 0.f || params.mTransmission > 0.f))
        glassTable = filmTable(me,tls,0,nm,params.mRefractiveIndex,params);
    if (nm > 0.f && target == 2 && params.mOuterSpecular > 0.f)
        coatTable = filmTable(me,tls,0,nm,params.mOuterSpecularRefractiveIndex,params);
    if (getAttrPhysicalLayers(me) && isEntering(state) && (getAttrCastsCaustics(me) || !isCausticPath(state))) {
        LayerInput layers[3];
        layers[0].film = 0;
        layers[0].mask = evalAttrLayer1Mask(me, tls, state);
        if (layers[0].mask > 0.f) {
            layers[0].ior = evalAttrLayer1Ior(me, tls, state);
            if (target == 3 && nm > 0.f)
                layers[0].film = filmTable(me,tls,2,nm,clamp(layers[0].ior,1.f,3.f),params);
            layers[0].roughness = evalAttrLayer1Roughness(me, tls, state);
            layers[0].anisotropy = evalAttrLayer1Anisotropy(me, tls, state);
            layers[0].normal = evalAttrLayer1Normal(me, tls, state);
            layers[0].thickness_mm = evalAttrLayer1ThicknessMm(me, tls, state);
            layers[0].absorption = evalAttrLayer1Absorption(me, tls, state);
            layers[0].phase = evalAttrLayer1Phase(me, tls, state);
            layers[0].scattering = evalAttrLayer1Scattering(me, tls, state);
            layers[0].particles = getAttrLayer1Particles(me);
            layers[0].particleRoughness = evalAttrLayer1ParticleRoughness(me, tls, state);
        }
        layers[1].film = 0;
        layers[1].mask = evalAttrLayer2Mask(me, tls, state);
        if (layers[1].mask > 0.f) {
            layers[1].ior = evalAttrLayer2Ior(me, tls, state);
            if (target == 4 && nm > 0.f)
                layers[1].film = filmTable(me,tls,2,nm,clamp(layers[1].ior,1.f,3.f),params);
            layers[1].roughness = evalAttrLayer2Roughness(me, tls, state);
            layers[1].anisotropy = evalAttrLayer2Anisotropy(me, tls, state);
            layers[1].normal = evalAttrLayer2Normal(me, tls, state);
            layers[1].thickness_mm = evalAttrLayer2ThicknessMm(me, tls, state);
            layers[1].absorption = evalAttrLayer2Absorption(me, tls, state);
            layers[1].phase = evalAttrLayer2Phase(me, tls, state);
            layers[1].scattering = evalAttrLayer2Scattering(me, tls, state);
            layers[1].particles = getAttrLayer2Particles(me);
            layers[1].particleRoughness = evalAttrLayer2ParticleRoughness(me, tls, state);
        }
        layers[2].film = 0;
        layers[2].mask = evalAttrLayer3Mask(me, tls, state);
        if (layers[2].mask > 0.f) {
            layers[2].ior = evalAttrLayer3Ior(me, tls, state);
            if (target == 5 && nm > 0.f)
                layers[2].film = filmTable(me,tls,2,nm,clamp(layers[2].ior,1.f,3.f),params);
            layers[2].roughness = evalAttrLayer3Roughness(me, tls, state);
            layers[2].anisotropy = evalAttrLayer3Anisotropy(me, tls, state);
            layers[2].normal = evalAttrLayer3Normal(me, tls, state);
            layers[2].thickness_mm = evalAttrLayer3ThicknessMm(me, tls, state);
            layers[2].absorption = evalAttrLayer3Absorption(me, tls, state);
            layers[2].phase = evalAttrLayer3Phase(me, tls, state);
            layers[2].scattering = evalAttrLayer3Scattering(me, tls, state);
            layers[2].particles = getAttrLayer3Particles(me);
            layers[2].particleRoughness = evalAttrLayer3ParticleRoughness(me, tls, state);
        }
        const uniform DwaBaseLabels* uniform labels = (const uniform DwaBaseLabels* uniform) getLabelsDataPtr(me);
        if (resolvePhysicalLayers(bsdfBuilder, tls, state, params, layers, labels,
                                  !metalTable && !glassTable && !coatTable && getAttrLayerWalk(me) && !dwaBase->mUParams.mThinGeometry, metalTable)) return;
    }
    params.mPolishedPigment = !coatTable && getAttrPolishedPigment(me) && !getAttrClearcoatDarkening(me);
    DWABASE_createOpticalLobes(me, tls, state, bsdfBuilder, &params, &dwaBase->mUParams, metalTable, glassTable, coatTable);
}
DEFINE_MATERIAL_SHADER(DwaBaseMaterial, shade)

