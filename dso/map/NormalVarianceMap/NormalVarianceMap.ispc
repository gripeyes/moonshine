// SPDX-License-Identifier: Apache-2.0

/// @file NormalVarianceMap.ispc

#include "attributes.isph"

#include <moonray/rendering/shading/ispc/BasicTexture.isph>
#include <moonray/rendering/shading/ispc/MapApi.isph>
#include <moonray/rendering/shading/ispc/UdimTexture.isph>

enum InputTextureType {
    ST = 0,
    INPUT_TEXTURE_COORDINATES = 1,
};
ISPC_UTIL_EXPORT_ENUM_TO_HEADER(InputTextureType);

struct NormalVarianceMap
{
    // One lookup returns four of the six channels
    const uniform BASIC_TEXTURE_Data * uniform mTexture[2];
    const uniform UDIM_TEXTURE_Data * uniform mUdimTexture[2];
};
ISPC_UTIL_EXPORT_UNIFORM_STRUCT_TO_HEADER(NormalVarianceMap);

static Color
sample(const uniform Map* uniform map,
       uniform ShadingTLState* uniform tls,
       const varying State& state)
{
    const uniform NormalVarianceMap* uniform me = MAP_GET_ISPC_PTR(NormalVarianceMap, map);

    Vec2f st = state.mSt;
    float dsdx = state.mdSdx, dsdy = state.mdSdy;
    float dtdx = state.mdTdx, dtdy = state.mdTdy;
    if (getAttrTextureEnum(map) == INPUT_TEXTURE_COORDINATES) {
        const Vec3f uvw = evalAttrInputTextureCoordinate(map, tls, state);
        if (uvw.z < 0.f) return sBlack;
        st = asAVec2f(uvw);
        dsdx = dsdy = dtdx = dtdy = 0.f;
    }
    if (!getAttrWrapAround(map) && (st.x < 0.f || st.x > 1.f || st.y < 0.f || st.y > 1.f)) return sBlack;

    // Texture lookup and turning as in ImageNormalMap, so both see the same bumps
    Vec2f axisS = Vec2f_ctor(1.f, 0.f);
    Vec2f axisT = Vec2f_ctor(0.f, 1.f);
    varying Col4f a, b;
    if (me->mTexture[0]) {
        const Vec2f offset = evalAttrOffset(map, tls, state);
        const Vec2f scale = evalAttrScale(map, tls, state);
        const uniform float theta = deg2rad(getAttrRotationAngle(map));
        if (!isZero(theta)) {
            const uniform float c = cos(theta), s = sin(theta);
            const uniform Vec2f center = getAttrRotationCenter(map);
            const float px = st.x - center.x, py = st.y - center.y;
            st = Vec2f_ctor(center.x + px * c + py * s, center.y + py * c - px * s);
            const float sx = dsdx, sy = dsdy, tx = dtdx, ty = dtdy;
            dsdx = sx * c - sy * s;
            dsdy = sx * s + sy * c;
            dtdx = tx * c - ty * s;
            dtdy = tx * s + ty * c;
            axisS = Vec2f_ctor(c, -s);
            axisT = Vec2f_ctor(s, c);
        }
        if (scale.x < 0.f) { axisS.x = -axisS.x; axisT.x = -axisT.x; }
        if (scale.y < 0.f) { axisS.y = -axisS.y; axisT.y = -axisT.y; }
        st = Vec2f_ctor(scale.x * st.x + offset.x, 1.f - (scale.y * st.y + offset.y));
        float derivatives[4] = { dsdx * scale.x, -dtdx * scale.x, dsdy * scale.y, -dtdy * scale.y };
        a = BASIC_TEXTURE_sample(me->mTexture[0], tls, state, st, derivatives);
        b = BASIC_TEXTURE_sample(me->mTexture[1], tls, state, st, derivatives);
    } else if (me->mUdimTexture[0]) {
        const int udim = UDIM_TEXTURE_compute_udim(me->mUdimTexture[0], tls, st);
        if (udim == -1) return sBlack;
        st = Vec2f_ctor(st.x - (int)st.x, 1.f - (st.y - (int)st.y));
        float derivatives[4] = { dsdx, -dtdx, dsdy, -dtdy };
        a = UDIM_TEXTURE_sample(me->mUdimTexture[0], tls, state, udim, st, derivatives);
        b = UDIM_TEXTURE_sample(me->mUdimTexture[1], tls, state, udim, st, derivatives);
    } else {
        return sBlack;
    }

    // Variance is the mean square less the squared mean
    const float ss = max(a.b - a.r * a.r, 0.f);
    const float tt = max(a.a - a.g * a.g, 0.f);
    const float cross = b.r - a.r * a.g;
    if (!isfinite(ss + tt + cross)) return sBlack;

    float side;
    getNormalMapTangent(tls, state, side);
    return Color_ctor(
        axisS.x * axisS.x * ss + 2.f * axisS.x * axisS.y * cross + axisS.y * axisS.y * tt,
        axisT.x * axisT.x * ss + 2.f * axisT.x * axisT.y * cross + axisT.y * axisT.y * tt,
        side * (axisS.x * axisT.x * ss + (axisS.x * axisT.y + axisS.y * axisT.x) * cross +
                axisS.y * axisT.y * tt));
}

DEFINE_MAP_SHADER(NormalVarianceMap, sample)
