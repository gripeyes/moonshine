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
};

// Isotropic two-flux reflectance for scattering optical depth in a finite film.
static inline float
physicalLayerScatterReflectance(float coefficient, float thickness)
{
    const float opticalDepth = min(max(coefficient, 0.f) * thickness, 1.e20f);
    return opticalDepth / (2.f + opticalDepth);
}

#ifdef ISPC
#define PHYSICAL_LAYER_UNIFORM uniform
static inline void
addPhysicalLayers(varying BsdfBuilder& builder,
                  const varying State& state,
                  const varying DwaBaseParameters& params,
                  const varying LayerInput layers[],
                  const uniform DwaBaseLabels* uniform labels)
{
    const Vec3f stateNormal = getN(state);
    const Vec3f surfaceTangent = getdPds(state);
    const Vec2f rayRoughness = getMinRoughness(state);
    const float incidentIor = getMediumIor(state);
#else
#define PHYSICAL_LAYER_UNIFORM
static inline void
addPhysicalLayers(BsdfBuilder& builder,
                  const State& state,
                  const ispc::DwaBaseParameters&,
                  const LayerInput layers[],
                  const ispc::DwaBaseLabels& labels)
{
    using std::sqrt;
    const Vec3f stateNormal = state.getN();
    const Vec3f surfaceTangent = state.getdPds();
    const Vec2f rayRoughness = state.getMinRoughness();
    const float incidentIor = state.getMediumIor();
#endif
    float previousIor = incidentIor;
    const float minRoughness = min(rayRoughness.x, rayRoughness.y);

    for (PHYSICAL_LAYER_UNIFORM int slot = 0; slot < 3; ++slot) {
        const LayerInput& layer = layers[slot];
        if (!(layer.mask > 0.f)) {
            continue;
        }
        const float mask = min(layer.mask, 1.f);
        const float ior = clamp(layer.ior, 1.f, 3.f);
        // The builder divides the component IOR by the ray's medium IOR.
        // Supply an effective IOR so this interface instead uses the previous film.
        const float eta = incidentIor * (ior / previousIor);
        previousIor = lerp(previousIor, ior, mask);

        Vec3f normal = layer.normal;
        const float normalLengthSquared = dot(normal, normal);
        if (normalLengthSquared > 1.e-12f && normalLengthSquared < 1.e12f && dot(normal, stateNormal) > 0.f) {
            normal = normalize(normal);
        } else {
            normal = stateNormal;
        }
        const float roughness = clamp(layer.roughness, 0.f, 1.f);
        // Native clearcoat applies the one-millimetre transmission over the film path.
        const float thickness = max(0.f, layer.thickness_mm);
        Color transmission;
        transmission.r = clamp(layer.absorption.r, 0.f, 1.f);
        transmission.g = clamp(layer.absorption.g, 0.f, 1.f);
        transmission.b = clamp(layer.absorption.b, 0.f, 1.f);

        if (thickness > 0.f) {
            Color reflection;
            reflection.r = physicalLayerScatterReflectance(layer.scattering.r, thickness);
            reflection.g = physicalLayerScatterReflectance(layer.scattering.g, thickness);
            reflection.b = physicalLayerScatterReflectance(layer.scattering.b, thickness);
            const float reflectionMax = max(reflection.r, max(reflection.g, reflection.b));
            if (reflectionMax > 0.f) {
                reflection.r /= reflectionMax;
                reflection.g /= reflectionMax;
                reflection.b /= reflectionMax;
                const float weight = mask * reflectionMax;
#ifdef ISPC
                LambertianBRDF scatter;
                LambertianBRDF_init(scatter, normal, reflection);
                BsdfBuilder_addLambertianBRDF(builder, scatter, weight, BSDFBUILDER_PHYSICAL,
                                              labels->mDiffuse);
#else
                const LambertianBRDF scatter(normal, reflection);
                builder.addLambertianBRDF(scatter, weight, ispc::BSDFBUILDER_PHYSICAL,
                                           labels.mDiffuse);
#endif
            }
        }

        if (max(roughness, minRoughness) == 0.f) {
#ifdef ISPC
            MirrorClearcoat coat;
            MirrorClearcoat_init(coat, normal, eta, thickness, transmission, true);
            BsdfBuilder_addMirrorClearcoat(builder, coat, mask, BSDFBUILDER_PHYSICAL,
                                           labels->mOuterSpecular);
#else
            const MirrorClearcoat coat(normal, eta, thickness, transmission, true);
            builder.addMirrorClearcoat(coat, mask, ispc::BSDFBUILDER_PHYSICAL, labels.mOuterSpecular);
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
            BsdfBuilder_addMicrofacetAnisotropicClearcoat(builder, coat, mask, BSDFBUILDER_PHYSICAL,
                                                          labels->mOuterSpecular);
#else
            const MicrofacetAnisotropicClearcoat coat(normal, eta, roughnessU, roughnessV, tangent,
                    thickness, transmission, true, ispc::MICROFACET_DISTRIBUTION_BECKMANN,
                    ispc::MICROFACET_GEOMETRIC_SMITH);
            builder.addMicrofacetAnisotropicClearcoat(coat, mask, ispc::BSDFBUILDER_PHYSICAL,
                                                       labels.mOuterSpecular);
#endif
        }
    }
}

#undef PHYSICAL_LAYER_UNIFORM
