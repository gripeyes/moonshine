// SPDX-License-Identifier: Apache-2.0

#pragma once

struct LayerInput
{
    float mask;
    float ior;
    float roughness;
    float anisotropy;
    float thickness_mm;
    Vec3f normal;
    Color absorption;
    Color scattering;
    float phase;
    float particles;
    float particleRoughness;
    intptr_t film;
};

#ifdef ISPC
#define PHYSICAL_LAYER_UNIFORM uniform
static inline void
addVisibleInterfaces(varying BsdfBuilder& builder,
                  const varying State& state,
                  const varying DwaBaseParameters& params,
                  const varying LayerInput layers[],
                  const uniform DwaBaseLabels* uniform labels,
                  const varying bool ggx)
{
    const Vec3f stateNormal = getN(state);
    const Vec3f surfaceTangent = getdPds(state);
    const Vec2f rayRoughness = getMinRoughness(state);

#else
#define PHYSICAL_LAYER_UNIFORM
static inline void
addVisibleInterfaces(BsdfBuilder& builder,
                  const State& state,
                  const ispc::DwaBaseParameters& params,
                  const LayerInput layers[],
                  const ispc::DwaBaseLabels& labels,
                  const bool ggx)
{
    using std::sqrt;
    const Vec3f stateNormal = state.getN();
    const Vec3f surfaceTangent = state.getdPds();
    const Vec2f rayRoughness = state.getMinRoughness();

#endif
    // With a return table only the first visible surface contributes
    // directly. Its selection probability includes all the gaps above it.
    float uncovered = 1.f;

    const float minRoughness = min(rayRoughness.x, rayRoughness.y);

    for (PHYSICAL_LAYER_UNIFORM int slot = 0; slot < 3; ++slot) {
        const LayerInput& layer = layers[slot];
        if (!(layer.mask > 0.f)) {
            continue;
        }
        const float coverage = min(layer.mask, 1.f);
        const float mask = coverage * uncovered;
        uncovered *= 1.f - coverage;
        if (mask == 0.f) continue;
        const float ior = clamp(layer.ior, 1.f, 3.f);
        const float eta = ior;
        if (eta == 1.f && !layer.film) continue;
        Vec3f normal = layer.normal;
        const float normalLengthSquared = dot(normal, normal);
        if (normalLengthSquared > 1.e-12f && normalLengthSquared < 1.e12f && dot(normal, stateNormal) > 0.f) {
            normal = normalize(normal);
        } else {
            normal = stateNormal;
        }
        const float roughness = clamp(layer.roughness, 0.f, 1.f);
        const float thickness = 0.f;
        const Color transmission = sWhite;
#ifdef ISPC
        const BsdfBuilderBehavior mode = BSDFBUILDER_ADDITIVE;
#else
        const auto mode = ispc::BSDFBUILDER_ADDITIVE;
#endif
#ifdef ISPC
        BsdfBuilder_setFilmResponse(builder, layer.film);
#else
        builder.setFilmResponse(reinterpret_cast<const float*>(layer.film));
#endif
        if (max(roughness, minRoughness) == 0.f) {
#ifdef ISPC
            MirrorClearcoat coat;
            MirrorClearcoat_init(coat, normal, eta, thickness, transmission, true);
            BsdfBuilder_addMirrorClearcoat(builder, coat, mask, mode,
                                           labels->mOuterSpecular, params.mSpecularLightSet);
#else
            const MirrorClearcoat coat(normal, eta, thickness, transmission, true);
            builder.addMirrorClearcoat(coat, mask, mode, labels.mOuterSpecular, reinterpret_cast<const scene_rdl2::rdl2::LightSet*>(params.mSpecularLightSet));
#endif
        } else if (ggx && layer.anisotropy == 0.f) {
#ifdef ISPC
            MicrofacetIsotropicClearcoat coat;
            MicrofacetIsotropicClearcoat_init(coat, normal, eta, max(roughness, minRoughness),
                    thickness, transmission, true, MICROFACET_DISTRIBUTION_GGX, MICROFACET_GEOMETRIC_SMITH);
            BsdfBuilder_addMicrofacetIsotropicClearcoat(builder, coat, mask, mode,
                                                        labels->mOuterSpecular, params.mSpecularLightSet);
#else
            const MicrofacetIsotropicClearcoat coat(normal, eta, max(roughness, minRoughness),
                    thickness, transmission, true, ispc::MICROFACET_DISTRIBUTION_GGX,
                    ispc::MICROFACET_GEOMETRIC_SMITH);
            builder.addMicrofacetIsotropicClearcoat(coat, mask, mode, labels.mOuterSpecular,
                    reinterpret_cast<const scene_rdl2::rdl2::LightSet*>(params.mSpecularLightSet));
#endif
        } else {
            const float anisotropy = clamp(layer.anisotropy, -0.99f, 0.99f);
            const float roughnessU = max(min(1.f, roughness * sqrt(1.f + anisotropy)), minRoughness);
            const float roughnessV = max(min(1.f, roughness * sqrt(1.f - anisotropy)), minRoughness);

            Vec3f tangent = surfaceTangent - normal * dot(surfaceTangent, normal);
            const float tangentLengthSquared = dot(tangent, tangent);
            if (!(tangentLengthSquared > 1.e-12f && tangentLengthSquared < 1.e12f)) {
                Vec3f axis;
                axis.x = 0.f;
                axis.y = normal.z * normal.z > 0.9801f ? 1.f : 0.f;
                axis.z = 1.f - axis.y;
                tangent = cross(axis, normal);
            }
            tangent = normalize(tangent);
#ifdef ISPC
            MicrofacetAnisotropicClearcoat coat;
            MicrofacetAnisotropicClearcoat_init(coat, normal, eta, roughnessU, roughnessV, tangent,
                    thickness, transmission, true, MICROFACET_DISTRIBUTION_BECKMANN,
                    MICROFACET_GEOMETRIC_SMITH);
            BsdfBuilder_addMicrofacetAnisotropicClearcoat(builder, coat, mask, mode,
                                                          labels->mOuterSpecular, params.mSpecularLightSet);
#else
            const MicrofacetAnisotropicClearcoat coat(normal, eta, roughnessU, roughnessV, tangent,
                    thickness, transmission, true, ispc::MICROFACET_DISTRIBUTION_BECKMANN,
                    ispc::MICROFACET_GEOMETRIC_SMITH);
            builder.addMicrofacetAnisotropicClearcoat(coat, mask, mode,
                                                       labels.mOuterSpecular, reinterpret_cast<const scene_rdl2::rdl2::LightSet*>(params.mSpecularLightSet));
#endif
        }
#ifdef ISPC
        BsdfBuilder_setFilmResponse(builder, 0);
#else
        builder.setFilmResponse(nullptr);
#endif
    }
}

#undef PHYSICAL_LAYER_UNIFORM
