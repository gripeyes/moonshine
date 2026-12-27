// SPDX-License-Identifier: Apache-2.0

/// @file NormalVarianceMap.cc

#include "attributes.cc"
#include "NormalVarianceMap_ispc_stubs.h"

#include <moonray/rendering/shading/BasicTexture.h>
#include <moonray/rendering/shading/MapApi.h>
#include <moonray/rendering/shading/UdimTexture.h>

#include <memory>

using namespace scene_rdl2::math;
using namespace moonray::shading;

RDL2_DSO_CLASS_BEGIN(NormalVarianceMap, scene_rdl2::rdl2::Map)

public:
    NormalVarianceMap(const scene_rdl2::rdl2::SceneClass& sceneClass, const std::string& name);
    void update() override;

private:
    static void sample(const scene_rdl2::rdl2::Map* self, TLState* tls, const State& state, Color* sample);

    ispc::NormalVarianceMap mIspc;
    // One lookup returns four of the six channels
    std::unique_ptr<BasicTexture> mTexture[2];
    std::unique_ptr<UdimTexture> mUdimTexture[2];

RDL2_DSO_CLASS_END(NormalVarianceMap)

NormalVarianceMap::NormalVarianceMap(const scene_rdl2::rdl2::SceneClass& sceneClass, const std::string& name) :
    Parent(sceneClass, name)
{
    mSampleFunc = NormalVarianceMap::sample;
    mSampleFuncv = (scene_rdl2::rdl2::SampleFuncv) ispc::NormalVarianceMap_getSampleFunc();
}

void
NormalVarianceMap::update()
{
    if (mTexture[0] || mUdimTexture[0]) {
        if (!hasChanged(attrTexture) && !hasChanged(attrWrapAround)) return;
    }

    const std::string& filename = get(attrTexture);
    const bool isUdim = filename.find("<UDIM>") != std::string::npos;
    const WrapType wrap = get(attrWrapAround) ? WrapType::Periodic : WrapType::Clamp;

    // maketx writes the height, both slopes, their squares and their product
    const int firstChannel[2] = { 1, 5 };
    for (int i = 0; i < 2; ++i) {
        mTexture[i].reset();
        mUdimTexture[i].reset();
        mIspc.mTexture[i] = nullptr;
        mIspc.mUdimTexture[i] = nullptr;

        std::string errorStr;
        bool valid;
        if (isUdim) {
            // Missing tiles have no bumps
            mUdimTexture[i] = std::make_unique<UdimTexture>(this);
            valid = mUdimTexture[i]->update(this, sLogEventRegistry, filename, ispc::TEXTURE_GAMMA_OFF, "raw",
                                            wrap, wrap, true, sBlack, sBlack, errorStr, firstChannel[i]) &&
                    mUdimTexture[i]->isValid();
            mIspc.mUdimTexture[i] = &mUdimTexture[i]->getUdimTextureData();
        } else {
            mTexture[i] = std::make_unique<BasicTexture>(this, sLogEventRegistry);
            valid = mTexture[i]->update(filename, ispc::TEXTURE_GAMMA_OFF, "raw",
                                        wrap, wrap, false, sBlack, sBlack, errorStr, firstChannel[i]) &&
                    mTexture[i]->isValid();
            mIspc.mTexture[i] = &mTexture[i]->getBasicTextureData();
        }
        if (!valid) {
            fatal(filename, " is not a texture made with maketx --bumpslopes. ", errorStr);
            return;
        }
    }
}

void
NormalVarianceMap::sample(const scene_rdl2::rdl2::Map* self, TLState* tls, const State& state, Color* sample)
{
    const NormalVarianceMap* me = static_cast<const NormalVarianceMap*>(self);
    *sample = sBlack;

    Vec2f st = state.getSt();
    float dsdx = state.getdSdx(), dsdy = state.getdSdy();
    float dtdx = state.getdTdx(), dtdy = state.getdTdy();
    if (me->get(attrTextureEnum) == ispc::INPUT_TEXTURE_COORDINATES) {
        const Vec3f uvw = evalVec3f(me, attrInputTextureCoordinate, tls, state);
        if (uvw.z < 0.f) return;
        st = Vec2f(uvw.x, uvw.y);
        dsdx = dsdy = dtdx = dtdy = 0.f;
    }
    if (!me->get(attrWrapAround) && (st.x < 0.f || st.x > 1.f || st.y < 0.f || st.y > 1.f)) return;

    // Texture lookup and turning as in ImageNormalMap, so both see the same bumps
    Vec2f axisS(1.f, 0.f), axisT(0.f, 1.f);
    Color4 a, b;
    if (me->mTexture[0]) {
        const Vec2f offset = evalVec2f(me, attrOffset, tls, state);
        const Vec2f scale = evalVec2f(me, attrScale, tls, state);
        const float theta = deg2rad(me->get(attrRotationAngle));
        if (!isZero(theta)) {
            const float c = scene_rdl2::math::cos(theta), s = scene_rdl2::math::sin(theta);
            const Vec2f center = me->get(attrRotationCenter);
            const Vec2f p = st - center;
            st = center + Vec2f(p.x * c + p.y * s, p.y * c - p.x * s);
            const Vec4f d(dsdx, dsdy, dtdx, dtdy);
            dsdx = d.x * c - d.y * s;
            dsdy = d.x * s + d.y * c;
            dtdx = d.z * c - d.w * s;
            dtdy = d.z * s + d.w * c;
            axisS = Vec2f(c, -s);
            axisT = Vec2f(s, c);
        }
        if (scale.x < 0.f) { axisS.x = -axisS.x; axisT.x = -axisT.x; }
        if (scale.y < 0.f) { axisS.y = -axisS.y; axisT.y = -axisT.y; }
        st = Vec2f(scale.x * st.x + offset.x, 1.f - (scale.y * st.y + offset.y));
        float derivatives[4] = { dsdx * scale.x, -dtdx * scale.x, dsdy * scale.y, -dtdy * scale.y };
        a = me->mTexture[0]->sample(tls, state, st, derivatives);
        b = me->mTexture[1]->sample(tls, state, st, derivatives);
    } else if (me->mUdimTexture[0]) {
        const int udim = me->mUdimTexture[0]->computeUdim(tls, st.x, st.y);
        if (udim == -1) return;
        st = Vec2f(st.x - static_cast<int>(st.x), 1.f - (st.y - static_cast<int>(st.y)));
        float derivatives[4] = { dsdx, -dtdx, dsdy, -dtdy };
        a = me->mUdimTexture[0]->sample(tls, state, udim, st, derivatives);
        b = me->mUdimTexture[1]->sample(tls, state, udim, st, derivatives);
    } else {
        return;
    }

    // Variance is the mean square less the squared mean
    const float ss = max(a[2] - a[0] * a[0], 0.f);
    const float tt = max(a[3] - a[1] * a[1], 0.f);
    const float cross = b[0] - a[0] * a[1];
    if (!std::isfinite(ss + tt + cross)) return;

    float side;
    state.getNormalMapTangent(side);
    sample->r = axisS.x * axisS.x * ss + 2.f * axisS.x * axisS.y * cross + axisS.y * axisS.y * tt;
    sample->g = axisT.x * axisT.x * ss + 2.f * axisT.x * axisT.y * cross + axisT.y * axisT.y * tt;
    sample->b = side * (axisS.x * axisT.x * ss + (axisS.x * axisT.y + axisS.y * axisT.x) * cross +
                        axisS.y * axisT.y * tt);
}
