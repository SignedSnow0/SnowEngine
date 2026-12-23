// Shared std430 material record matching GpuMaterial (80 bytes) in Material.h.
const uint MATERIAL_ALPHA_MODE_OPAQUE = 0u;
const uint MATERIAL_ALPHA_MODE_MASK   = 1u;
const uint MATERIAL_ALPHA_MODE_BLEND  = 2u;

const uint MATERIAL_FLAG_ALPHA_MODE_MASK = 0x3u;
const uint MATERIAL_FLAG_DOUBLE_SIDED    = 1u << 2;

struct Material {
    vec3 Color;
    float MetallicFactor;
    vec3 EmissiveColor;
    float RoughnessFactor;
    float EmissiveFactor;
    uint AlbedoTexIndex;
    uint NormalTexIndex;
    uint MetallicRoughnessTexIndex;
    uint AmbientOcclusionTexIndex;
    uint EmissionTexIndex;
    float AlphaCutoff;
    float Opacity;
    float IOR;
    uint Flags;
    uint _pad0;
    uint _pad1;
};
