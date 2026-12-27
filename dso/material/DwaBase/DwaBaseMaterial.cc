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
#include "LayerWalk.h"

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
    keys.mDiffuseRoughness              = attrDiffuseRoughness;
    keys.mSubsurface                    = attrSubsurface;
    keys.mScatteringColor               = attrScatteringColor;
    keys.mScatteringRadius              = attrScatteringRadius;
    keys.mWalkInput                   = attrWalkInput;
    keys.mWalkDistanceMm              = attrWalkDistanceMm;
    keys.mWalkAnisotropy              = attrWalkAnisotropy;
    keys.mWalkExitIor                 = attrWalkExitIor;
    keys.mWalkExitRoughness           = attrWalkExitRoughness;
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
    keys.mThinGeometry                  = attrThinGeometry;
    keys.mCastsCaustics                 = attrCastsCaustics;

    return keys;
}

} // end anonymous namespace

RDL2_DSO_CLASS_BEGIN(DwaBaseMaterial, DwaBase)

public:
    DwaBaseMaterial(const SceneClass& sceneClass, const std::string& name);
    ~DwaBaseMaterial() { }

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
    if (me->get(attrPhysicalLayers) && state.isEntering() && (me->get(attrCastsCaustics) || !state.isCausticPath())) {
        LayerInput layers[3];
        layers[0].mask = evalFloat(me, attrLayer1Mask, tls, state);
        if (layers[0].mask > 0.f) {
            layers[0].ior = evalFloat(me, attrLayer1Ior, tls, state);
            layers[0].roughness = evalFloat(me, attrLayer1Roughness, tls, state);
            layers[0].anisotropy = evalFloat(me, attrLayer1Anisotropy, tls, state);
            layers[0].normal = evalVec3f(me, attrLayer1Normal, tls, state);
            layers[0].thickness_mm = evalFloat(me, attrLayer1ThicknessMm, tls, state);
            layers[0].absorption = evalColor(me, attrLayer1Absorption, tls, state);
            layers[0].phase = evalFloat(me, attrLayer1Phase, tls, state);
            layers[0].scattering = evalColor(me, attrLayer1Scattering, tls, state);
        }
        layers[1].mask = evalFloat(me, attrLayer2Mask, tls, state);
        if (layers[1].mask > 0.f) {
            layers[1].ior = evalFloat(me, attrLayer2Ior, tls, state);
            layers[1].roughness = evalFloat(me, attrLayer2Roughness, tls, state);
            layers[1].anisotropy = evalFloat(me, attrLayer2Anisotropy, tls, state);
            layers[1].normal = evalVec3f(me, attrLayer2Normal, tls, state);
            layers[1].thickness_mm = evalFloat(me, attrLayer2ThicknessMm, tls, state);
            layers[1].absorption = evalColor(me, attrLayer2Absorption, tls, state);
            layers[1].phase = evalFloat(me, attrLayer2Phase, tls, state);
            layers[1].scattering = evalColor(me, attrLayer2Scattering, tls, state);
        }
        layers[2].mask = evalFloat(me, attrLayer3Mask, tls, state);
        if (layers[2].mask > 0.f) {
            layers[2].ior = evalFloat(me, attrLayer3Ior, tls, state);
            layers[2].roughness = evalFloat(me, attrLayer3Roughness, tls, state);
            layers[2].anisotropy = evalFloat(me, attrLayer3Anisotropy, tls, state);
            layers[2].normal = evalVec3f(me, attrLayer3Normal, tls, state);
            layers[2].thickness_mm = evalFloat(me, attrLayer3ThicknessMm, tls, state);
            layers[2].absorption = evalColor(me, attrLayer3Absorption, tls, state);
            layers[2].phase = evalFloat(me, attrLayer3Phase, tls, state);
            layers[2].scattering = evalColor(me, attrLayer3Scattering, tls, state);
        }
        if (resolvePhysicalLayers(bsdfBuilder, tls, state, params, layers, sLabels,
                                  me->get(attrLayerWalk) && !dwabase->mUParams.mThinGeometry)) return;
    }
    params.mPolishedPigment = me->get(attrPolishedPigment) && !me->get(attrClearcoatDarkening);
    me->createLobes(me, tls, state, bsdfBuilder, params, dwabase->mUParams, sLabels);
}

Vec3f
DwaBaseMaterial::evalSubsurfaceNormal(const Material* self,
                                      moonray::shading::TLState *tls,
                                      const moonray::shading::State& state)
{
    const DwaBaseMaterial* me = static_cast<const DwaBaseMaterial*>(self);
    return me->resolveSubsurfaceNormal(tls, state);
}

