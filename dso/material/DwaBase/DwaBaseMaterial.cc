// Copyright 2023-2024 DreamWorks Animation LLC
// SPDX-License-Identifier: Apache-2.0

/// @file DwaBaseMaterial.cc

#include "attributes.cc"
#include "labels.h"
#include "DwaBaseMaterial_ispc_stubs.h"

#include <moonshine/material/dwabase/DwaBase.h>
#include <moonshine/material/dwabase/DwaBaseLayerable.h>
#include <moonray/rendering/shading/MaterialApi.h>

#include <string>
#include "LayerFlux.h"
#include <moonray/rendering/shading/bsdf/FilmOptics.h>
#include <memory>
#include <moonray/rendering/shading/TextureColorManagement.h>

using namespace scene_rdl2::math;
using namespace moonray::shading;
using namespace moonshine::dwabase;

namespace {

DECLARE_DWA_BASE_LABELS()

DwaBaseAttributeKeys
collectAttributeKeys()
{
    DwaBaseAttributeKeys keys;
    ASSIGN_GLITTER_ATTR_KEYS(keys);
    ASSIGN_IRIDESCENCE_ATTR_KEYS(keys);

    keys.mShowFuzz                      = attrShowFuzz;
    keys.mFuzz                          = attrFuzz;
    keys.mFuzzAlbedo                    = attrFuzzAlbedo;
    keys.mFuzzRoughness                 = attrFuzzRoughness;
    keys.mUseLtcSheen        = attrUseLtcSheen;
    keys.mFuzzStructure                 = attrFuzzStructure;
    keys.mFuzzDensity                   = attrFuzzDensity;
    keys.mFuzzThreadAngle               = attrFuzzThreadAngle;
    keys.mFuzzUseAbsorbingFibers        = attrFuzzUseAbsorbingFibers;
    keys.mFuzzNormal                    = attrFuzzNormal;
    keys.mFuzzNormalDial                = attrFuzzNormalDial;

    keys.mShowSpecular                  = attrShowSpecular;
    keys.mSpecular                      = attrSpecular;
    keys.mSpecularModel                 = attrSpecularModel;
    keys.mRefractiveIndex               = attrRefractiveIndex;
    keys.mMetallic                      = attrMetallic;
    keys.mMetallicColor                 = attrMetallicColor;
    keys.mMetallicEdgeColor             = attrMetallicEdgeColor;
    keys.mRoughness                     = attrRoughness;
    keys.mSecondarySpecular             = attrSecondarySpecular;
    keys.mSecondaryRoughness            = attrSecondaryRoughness;
    keys.mAnisotropy                    = attrAnisotropy;
    keys.mShadingTangent                = attrShadingTangent;
    keys.mShowTransmission              = attrShowTransmission;
    keys.mTransmission                  = attrTransmission;
    keys.mTransmissionColor             = attrTransmissionColor;
    keys.mUseIndependentTransmissionRefractiveIndex= attrUseIndependentTransmissionRefractiveIndex;
    keys.mIndependentTransmissionRefractiveIndex   = attrIndependentTransmissionRefractiveIndex;
    keys.mUseIndependentTransmissionRoughness      = attrUseIndependentTransmissionRoughness;
    keys.mIndependentTransmissionRoughness         = attrIndependentTransmissionRoughness;
    keys.mUseDispersion                 = attrUseDispersion;
    keys.mDispersionAbbeNumber          = attrDispersionAbbeNumber;
    keys.mShowDiffuse                   = attrShowDiffuse;
    keys.mAlbedo                        = attrAlbedo;
    keys.mUseEon              = attrUseEon;
    keys.mUsePorousDiffuse    = attrUsePorousDiffuse;
    keys.mDiffuseRoughness              = attrDiffuseRoughness;
    keys.mSubsurface                    = attrSubsurface;
    keys.mScatteringColor               = attrScatteringColor;
    keys.mScatteringRadius              = attrScatteringRadius;
    keys.mWalkInput                   = attrWalkInput;
    keys.mWalkDistanceMm              = attrWalkDistanceMm;
    keys.mWalkAnisotropy              = attrWalkAnisotropy;
    keys.mWalkExitIor                 = attrWalkExitIor;
    keys.mWalkExitRoughness           = attrWalkExitRoughness;
    keys.mWalkInteriorColor           = attrWalkInteriorColor;
    keys.mWalkInteriorDensity         = attrWalkInteriorDensity;
    keys.mWalkFibers                  = attrWalkFibers;
    keys.mWalkFiberDirection          = attrWalkFiberDirection;
    keys.mCreaseAttenuation             = attrCreaseAttenuation;
    keys.mSubsurfaceTraceSet            = attrSubsurfaceTraceSet;
    keys.mEnableSubsurfaceInputNormal   = attrEnableSubsurfaceInputNormal;
    keys.mSSSResolveSelfIntersections   = attrSSSResolveSelfIntersections;
    keys.mDiffuseTransmission           = attrDiffuseTransmission;
    keys.mDiffuseTransmissionColor      = attrDiffuseTransmissionColor;
    keys.mDiffuseTransmissionBlendingBehavior = attrDiffuseTransmissionBlendingBehavior;
    keys.mShowOuterSpecular             = attrShowClearcoat;
    keys.mOuterSpecular                 = attrClearcoat;
    keys.mOuterSpecularModel            = attrClearcoatModel;
    keys.mOuterSpecularRefractiveIndex  = attrClearcoatRefractiveIndex;
    keys.mOuterSpecularRoughness        = attrClearcoatRoughness;
    keys.mOuterSpecularRoughening       = attrClearcoatRoughening;
    keys.mOuterSpecularDarkening        = attrClearcoatDarkening;
    keys.mOuterSpecularReturns          = attrClearcoatInternalReflections;
    keys.mOuterSpecularThickness        = attrClearcoatThickness;
    keys.mOuterSpecularAttenuationColor = attrClearcoatAttenuationColor;
    keys.mOuterSpecularUseBending       = attrClearcoatUseBending;
    keys.mUseOuterSpecularNormal        = attrUseClearcoatNormal;
    keys.mOuterSpecularNormal           = attrClearcoatNormal;
    keys.mOuterSpecularNormalDial       = attrClearcoatNormalDial;
    keys.mShowEmission                  = attrShowEmission;
    keys.mEmission                      = attrEmission;
    keys.mPresence                      = attrPresence;
    keys.mInputNormal                   = attrInputNormal;
    keys.mInputNormalDial               = attrInputNormalDial;
    keys.mNormalAAStrategy              = attrNormalAAStrategy;
    keys.mNormalAADial                  = attrNormalAADial;
    keys.mNormalVariance                = attrNormalVariance;
    keys.mMicrofacetNormals             = attrMicrofacetNormals;
    keys.mThinGeometry                  = attrThinGeometry;
    keys.mCastsCaustics                 = attrCastsCaustics;

    return keys;
}

} // end anonymous namespace

struct FilmCache
{
    film::Matrix matrix;
    film::Medium metal, glass;
    float conductor[198], dielectric[198];
    std::unique_ptr<film::Interface> boundary;
    bool fixedMetal = false, fixedGlass = false;
};

RDL2_DSO_CLASS_BEGIN(DwaBaseMaterial, DwaBase)

public:
    DwaBaseMaterial(const SceneClass& sceneClass, const std::string& name);
    ~DwaBaseMaterial() { }

    std::unique_ptr<FilmCache> mFilm;

private:
    void update() override;
    static void shade(const Material* self, moonray::shading::TLState *tls,
                      const State& state, BsdfBuilder& bsdfBuilder);

    static Vec3f evalSubsurfaceNormal(const Material* self,
                                      moonray::shading::TLState *tls,
                                      const moonray::shading::State& state);

RDL2_DSO_CLASS_END(DwaBaseMaterial)

DwaBaseMaterial::DwaBaseMaterial(const SceneClass& sceneClass, const std::string& name) :
    DwaBase(sceneClass,
            name,
            collectAttributeKeys(),
            ispc::DwaBaseMaterial_collectAttributeFuncs(),
            sLabels,
            ispc::Model::Mixed)
{
    mType |= INTERFACE_DWABASE;
    mType |= INTERFACE_DWABASELAYERABLE;

    mShadeFunc = DwaBaseMaterial::shade;
    mShadeFuncv = (ShadeFuncv) ispc::DwaBaseMaterial_getShadeFunc();
}

void
DwaBaseMaterial::update()
{
    // must call DwaBase::update()!
    DwaBase::update();

    // set bssrdf normal map
    ispc::DwaBase* dwabase = getISPCBaseMaterialStruct();
    dwabase->mAttrFuncs.mEvalSubsurfaceNormal = getEnableSubsurfaceInputNormal() ?
            (intptr_t)DwaBaseMaterial::evalSubsurfaceNormal : 0;

    if (get(attrDiffuseLightSet)) {
        dwabase->mDiffuseLightSet = get(attrDiffuseLightSet)->asA<scene_rdl2::rdl2::LightSet>();
    }
    if (get(attrSpecularLightSet)) {
        dwabase->mSpecularLightSet = get(attrSpecularLightSet)->asA<scene_rdl2::rdl2::LightSet>();
    }
    mFilm.reset();
    const int source = std::clamp(get(attrMetalOptics),0,6);
    const int target = get(attrFilmTarget);
    if (!source && !target) return;
    mFilm.reset(new FilmCache);
    auto& cache = *mFilm;
    using namespace moonray::shading::texture_color_management;
    auto transform = createTextureProcessor("DwaBase metal and film", "lin_rec709");
    if (transform.mUseLegacyFallback)
        warn("Cannot resolve linear Rec.709 for physical optics. Using linear Rec.709. ",transform.mDiagnostic);
    if (transform.mProcessor) {
        for (int j=0; j<3; ++j) {
            float rgb[3] = {};
            rgb[j] = 1.f;
            applyProcessor(reinterpret_cast<intptr_t>(transform.mProcessor.get()), rgb);
            for (int c=0; c<3; ++c) cache.matrix.m[c][j] = rgb[c];
        }
    }
    cache.metal.metal = source;
    for (int c=0;c<3;++c) {
        cache.metal.n[c] = std::clamp(get(attrMetalEta)[c],.001f,100.f);
        cache.metal.k[c] = std::clamp(get(attrMetalK)[c],0.f,100.f);
        cache.glass.n[c] = std::clamp(get(target == 2 ? attrClearcoatRefractiveIndex : attrRefractiveIndex),1.f,10.f);
    }
    cache.metal.index = cache.glass.index = std::clamp(get(attrFilmIor),1.f,3.f);
    const float nm = std::clamp(get(attrFilmThicknessNm),0.f,2000.f);
    cache.glass.thickness = nm;
    cache.metal.thickness = target == 1 ? nm : 0;
    cache.fixedMetal = source && (target != 1 || !getBinding(attrFilmThicknessNm));
    cache.fixedGlass = (target == 1 || target == 2) && !getBinding(attrFilmThicknessNm);
    if (cache.fixedMetal) film::build(cache.metal, cache.matrix, cache.conductor);
    if (cache.fixedGlass) film::build(cache.glass, cache.matrix, cache.dielectric);
    if (target >= 3 && target <= 5 && nm > 0 && !getBinding(attrFilmThicknessNm)) {
        const auto key = target == 3 ? attrLayer1Ior : target == 4 ? attrLayer2Ior : attrLayer3Ior;
        if (!getBinding(key)) {
            cache.boundary = std::make_unique<film::Interface>();
            auto& boundary = *cache.boundary;
            boundary.medium = cache.glass;
            for (double& n : boundary.medium.n) n = std::clamp(get(key),1.f,3.f);
            boundary.matrix = cache.matrix;
            film::build(boundary.medium, boundary.matrix, boundary.table);
        }
    }
}

// The scalar and vector paths share the same integration and uniform cache.
// A textured response lives until the current shading arena is released.
extern "C" intptr_t
dwaFilmTable(intptr_t material, intptr_t arena, int metal, float nm, float ior,
             float r, float g, float b, float er, float eg, float eb)
{
    const FilmCache* cache = reinterpret_cast<const DwaBaseMaterial*>(material)->mFilm.get();
    if (!cache) return 0;
    if (metal == 1 && cache->fixedMetal && cache->metal.thickness == nm) return reinterpret_cast<intptr_t>(cache->conductor);
    if (!metal && cache->fixedGlass && cache->glass.thickness == nm && cache->glass.n[0] == ior)
        return reinterpret_cast<intptr_t>(cache->dielectric);
    if (metal == 2 && cache->boundary && cache->boundary->medium.n[0] == ior &&
        cache->boundary->medium.thickness == nm)
        return reinterpret_cast<intptr_t>(cache->boundary.get());
    film::Medium s = metal == 1 ? cache->metal : cache->glass;
    s.thickness = std::clamp(nm,0.f,2000.f);
    if (metal != 1) {
        for (auto& n : s.n) n = std::clamp(ior,1.f,10.f);
    } else if (!s.metal) {
        const auto artist = ShaderComplexIor::createComplexIorFromColor(Color(r,g,b),Color(er,eg,eb));
        s.metal = 1;
        for (int c=0;c<3;++c) {
            s.n[c] = std::max(.001f,artist.getEta()[c]);
            s.k[c] = artist.getAbsorption()[c];
        }
    }
    auto* pool = reinterpret_cast<scene_rdl2::alloc::Arena*>(arena);
    if (metal == 2) {
        auto* boundary = pool->allocWithArgs<film::Interface>();
        boundary->medium = s;
        boundary->matrix = cache->matrix;
        film::build(s,cache->matrix,boundary->table);
        return reinterpret_cast<intptr_t>(boundary);
    }
    auto* out = pool->allocArray<float>(198);
    film::build(s,cache->matrix,out);
    return reinterpret_cast<intptr_t>(out);
}

#include "PhysicalLayers.h"
#include "LayerExit.h"

void
DwaBaseMaterial::shade(const Material* self,
                       moonray::shading::TLState *tls,
                       const State& state,
                       BsdfBuilder& bsdfBuilder)
{
    const DwaBaseMaterial* me = static_cast<const DwaBaseMaterial*>(self);
    const ispc::DwaBase* dwabase = me->getISPCBaseMaterialStruct();

    ispc::DwaBaseParameters params;
    initColorCorrectParameters(params);

    me->resolveParameters(tls, state, me->get(attrCastsCaustics), params);
    auto filmTable = [](const DwaBaseMaterial* self, TLState* tls, int metal, float d, float n,
                        const ispc::DwaBaseParameters& p) {
        return dwaFilmTable(reinterpret_cast<intptr_t>(self),reinterpret_cast<intptr_t>(getArena(tls)),
            metal,d,n,p.mMetallicColor.r,p.mMetallicColor.g,p.mMetallicColor.b,
            p.mMetallicEdgeColor.r,p.mMetallicEdgeColor.g,p.mMetallicEdgeColor.b);
    };
    intptr_t metalTable = 0, glassTable = 0, coatTable = 0;
    const int target = me->get(attrFilmTarget);
    const int source = me->get(attrMetalOptics);
    float nm = 0.f;
    if (target && state.isEntering()) nm = clamp(evalFloat(me, attrFilmThicknessNm, tls, state),0.f,2000.f);
    if (params.mSpecular > 0.f && params.mMetallic > 0.f && (source || (target == 1 && nm > 0.f)))
        metalTable = filmTable(me,tls,1,target == 1 ? nm : 0.f,1.f,params);
    if (nm > 0.f && target == 1 && params.mMetallic < 1.f && (params.mSpecular > 0.f || params.mTransmission > 0.f))
        glassTable = filmTable(me,tls,0,nm,params.mRefractiveIndex,params);
    if (nm > 0.f && target == 2 && params.mOuterSpecular > 0.f)
        coatTable = filmTable(me,tls,0,nm,params.mOuterSpecularRefractiveIndex,params);
    if (me->get(attrPhysicalLayers) && state.isEntering() && (me->get(attrCastsCaustics) || !state.isCausticPath())) {
        LayerInput layers[3];
        layers[0].film = 0;
        layers[0].mask = evalFloat(me, attrLayer1Mask, tls, state);
        if (layers[0].mask > 0.f) {
            layers[0].ior = evalFloat(me, attrLayer1Ior, tls, state);
            if (target == 3 && nm > 0.f)
                layers[0].film = filmTable(me,tls,2,nm,clamp(layers[0].ior,1.f,3.f),params);
            layers[0].roughness = evalFloat(me, attrLayer1Roughness, tls, state);
            layers[0].anisotropy = evalFloat(me, attrLayer1Anisotropy, tls, state);
            layers[0].normal = evalVec3f(me, attrLayer1Normal, tls, state);
            layers[0].thickness_mm = evalFloat(me, attrLayer1ThicknessMm, tls, state);
            layers[0].absorption = evalColor(me, attrLayer1Absorption, tls, state);
            layers[0].phase = evalFloat(me, attrLayer1Phase, tls, state);
            layers[0].scattering = evalColor(me, attrLayer1Scattering, tls, state);
            layers[0].particles = me->get(attrLayer1Particles);
            layers[0].particleRoughness = evalFloat(me, attrLayer1ParticleRoughness, tls, state);
        }
        layers[1].film = 0;
        layers[1].mask = evalFloat(me, attrLayer2Mask, tls, state);
        if (layers[1].mask > 0.f) {
            layers[1].ior = evalFloat(me, attrLayer2Ior, tls, state);
            if (target == 4 && nm > 0.f)
                layers[1].film = filmTable(me,tls,2,nm,clamp(layers[1].ior,1.f,3.f),params);
            layers[1].roughness = evalFloat(me, attrLayer2Roughness, tls, state);
            layers[1].anisotropy = evalFloat(me, attrLayer2Anisotropy, tls, state);
            layers[1].normal = evalVec3f(me, attrLayer2Normal, tls, state);
            layers[1].thickness_mm = evalFloat(me, attrLayer2ThicknessMm, tls, state);
            layers[1].absorption = evalColor(me, attrLayer2Absorption, tls, state);
            layers[1].phase = evalFloat(me, attrLayer2Phase, tls, state);
            layers[1].scattering = evalColor(me, attrLayer2Scattering, tls, state);
            layers[1].particles = me->get(attrLayer2Particles);
            layers[1].particleRoughness = evalFloat(me, attrLayer2ParticleRoughness, tls, state);
        }
        layers[2].film = 0;
        layers[2].mask = evalFloat(me, attrLayer3Mask, tls, state);
        if (layers[2].mask > 0.f) {
            layers[2].ior = evalFloat(me, attrLayer3Ior, tls, state);
            if (target == 5 && nm > 0.f)
                layers[2].film = filmTable(me,tls,2,nm,clamp(layers[2].ior,1.f,3.f),params);
            layers[2].roughness = evalFloat(me, attrLayer3Roughness, tls, state);
            layers[2].anisotropy = evalFloat(me, attrLayer3Anisotropy, tls, state);
            layers[2].normal = evalVec3f(me, attrLayer3Normal, tls, state);
            layers[2].thickness_mm = evalFloat(me, attrLayer3ThicknessMm, tls, state);
            layers[2].absorption = evalColor(me, attrLayer3Absorption, tls, state);
            layers[2].phase = evalFloat(me, attrLayer3Phase, tls, state);
            layers[2].scattering = evalColor(me, attrLayer3Scattering, tls, state);
            layers[2].particles = me->get(attrLayer3Particles);
            layers[2].particleRoughness = evalFloat(me, attrLayer3ParticleRoughness, tls, state);
        }
        if (resolvePhysicalLayers(bsdfBuilder, tls, state, params, layers, sLabels,
                                  !metalTable && !glassTable && !coatTable && me->get(attrLayerWalk) && !dwabase->mUParams.mThinGeometry, metalTable)) return;
    }
    params.mPolishedPigment = !coatTable && me->get(attrPolishedPigment) && !me->get(attrClearcoatDarkening);
    me->createLobes(me, tls, state, bsdfBuilder, params, dwabase->mUParams, sLabels,
        reinterpret_cast<const float*>(metalTable), reinterpret_cast<const float*>(glassTable),
        reinterpret_cast<const float*>(coatTable));
}

Vec3f
DwaBaseMaterial::evalSubsurfaceNormal(const Material* self,
                                      moonray::shading::TLState *tls,
                                      const moonray::shading::State& state)
{
    const DwaBaseMaterial* me = static_cast<const DwaBaseMaterial*>(self);
    return me->resolveSubsurfaceNormal(tls, state);
}

