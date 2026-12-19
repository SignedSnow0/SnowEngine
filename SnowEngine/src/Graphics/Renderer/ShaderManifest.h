#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "Core/Types.h"
#include "Graphics/Renderer/Types.h"

namespace SnowEngine {
/**
 * @brief Pipeline stage a shader entry point executes in.
 */
enum class ShaderStage {
    Vertex,          ///< Vertex shader stage.
    TessControl,     ///< Tessellation control stage.
    TessEvaluation,  ///< Tessellation evaluation stage.
    Geometry,        ///< Geometry shader stage.
    Fragment,        ///< Fragment (pixel) shader stage.
    Compute,         ///< Compute shader stage.
    Task,            ///< Mesh task (amplification) stage.
    Mesh,            ///< Mesh shader stage.
    RayGen,          ///< Ray generation shader.
    RayClosestHit,   ///< Closest-hit shader.
    RayMiss,         ///< Miss shader.
    RayAnyHit,       ///< Any-hit shader.
    RayIntersection, ///< Intersection shader.
    RayCallable,     ///< Callable shader.
};

/**
 * @brief Primitive topology used by geometry and tessellation shaders.
 */
enum class Topology {
    Points,             ///< Point list.
    Lines,              ///< Line list.
    LineStrip,          ///< Line strip.
    LinesAdjacency,     ///< Line list with adjacency.
    Triangles,          ///< Triangle list.
    TriangleStrip,      ///< Triangle strip.
    TrianglesAdjacency, ///< Triangle list with adjacency.
    Quads,              ///< Quad patches.
    Isolines,           ///< Isoline patches.
    Patches,            ///< Tessellation patches.
};

/**
 * @brief Type of a shader descriptor resource.
 */
enum class ResourceType {
    Uniform,               ///< Uniform buffer.
    StorageBuffer,         ///< Storage buffer.
    Sampler,               ///< Sampler.
    CombinedImageSampler,  ///< Combined image and sampler.
    SampledImage,          ///< Sampled image.
    StorageImage,          ///< Storage image.
    AccelerationStructure, ///< Acceleration structure.
};

/**
 * @brief Access flags of a shader resource.
 */
enum class AccessFlags {
    None = 0,       ///< No access.
    Read = 1 << 0,  ///< Read access.
    Write = 1 << 1, ///< Write access.

};

/**
 * @brief Combines two access flag sets.
 *
 * @param a The left-hand flags.
 * @param b The right-hand flags.
 * @return AccessFlags The combined flags.
 */
constexpr AccessFlags operator|(AccessFlags a, AccessFlags b) {
    return static_cast<AccessFlags>(static_cast<u32>(a) | static_cast<u32>(b));
}

/**
 * @brief Intersects two access flag sets.
 *
 * @param a The left-hand flags.
 * @param b The right-hand flags.
 * @return AccessFlags The common flags.
 */
constexpr AccessFlags operator&(AccessFlags a, AccessFlags b) {
    return static_cast<AccessFlags>(static_cast<u32>(a) & static_cast<u32>(b));
}

/**
 * @brief Adds access flags in place.
 *
 * @param a The flags to modify.
 * @param b The flags to add.
 * @return AccessFlags& A reference to @p a.
 */
constexpr AccessFlags &operator|=(AccessFlags &a, AccessFlags b) {
    return a = a | b;
}

/**
 * @brief Dimensionality of an image resource.
 */
enum class ImageDimension : u8 {
    Undefined, ///< Dimension not specified.
    Dim1D,     ///< One-dimensional image.
    Dim2D,     ///< Two-dimensional image.
    Dim3D,     ///< Three-dimensional image.
    Cube,      ///< Cube map.
    Buffer,    ///< Buffer-backed texture.
};

/**
 * @brief Depth output behavior of a fragment shader.
 */
enum class DepthMode {
    Normal,         ///< Standard depth write.
    DepthReplacing, ///< Shader writes gl_FragDepth.
    DepthGreater,   ///< Depth is greater than current value.
    DepthLess,      ///< Depth is less than current value.
    DepthUnchanged, ///< Depth is not modified.
};

/**
 * @brief Tessellation patch spacing mode.
 */
enum class TesselationSpacing {
    Equal,          ///< Equal spacing.
    FractionalEven, ///< Fractional-even spacing.
    FractionalOdd,  ///< Fractional-odd spacing.
};

/**
 * @brief Winding order of tessellated/generated primitives.
 */
enum class WindingOrder {
    Clockwise,        ///< Clockwise winding.
    CounterClockwise, ///< Counter-clockwise winding.
};

/**
 * @brief Shader resource image metadata.
 */
struct ImageData {
    ImageDimension Dimension =
        ImageDimension::Undefined; ///< Image dimensionality.
    b8 IsArray = false;            ///< Whether the image is an array.
    b8 IsMultisampled = false;     ///< Whether the image is multisampled.
    ImageFormat Format = ImageFormat::Undefined; ///< Image format.
};

/**
 * @brief A descriptor resource declared by a shader.
 */
struct ShaderResource {
    std::string Name;  ///< Resource name.
    u32 Set = 0;       ///< Descriptor set index.
    u32 Binding = 0;   ///< Binding index within the set.
    ResourceType Type; ///< Resource type.
    u32 Count = 1;     ///< Number of descriptors in the array.
    u32 ByteSize = 0;  ///< Size of the resource in bytes.
    ImageData Image;   ///< Image metadata, for image resources.
    AccessFlags Access = AccessFlags::None; ///< Access flags.
};

/**
 * @brief A push constant range declared by a shader.
 */
struct PushConstant {
    std::string Name; ///< Push constant name.
    u32 Offset = 0;   ///< Byte offset of the constant.
    u32 Size = 0;     ///< Size of the constant in bytes.
};

/**
 * @brief A specialization constant declared by a shader.
 */
struct SpecializationConstant {
    std::string Name;     ///< Constant name.
    u32 ID = 0;           ///< Specialization constant id.
    u32 Size = 0;         ///< Size of the constant in bytes.
    u64 DefaultValue = 0; ///< Default value.
};

/**
 * @brief Output render target declared by a fragment shader.
 */
struct RenderTargetInfo {
    u32 Location = 0;                            ///< Output location.
    ImageFormat Format = ImageFormat::Undefined; ///< Output format.
    std::string Name;                            ///< Output variable name.
};

/**
 * @brief Input vertex attribute declared by a vertex shader.
 */
struct VertexAttribute {
    u32 Location = 0;                            ///< Attribute location.
    ImageFormat Format = ImageFormat::Undefined; ///< Attribute format.
    u32 ByteSize = 0;                            ///< Attribute size in bytes.
    std::string Name;                            ///< Attribute variable name.
};

/**
 * @brief Vertex stage interface information.
 */
struct VertexInfo {
    std::vector<VertexAttribute> Attributes; ///< Declared input attributes.
};

/**
 * @brief Fragment stage interface information.
 */
struct FragmentInfo {
    std::vector<RenderTargetInfo> RenderTargets; ///< Declared render targets.
    b8 EarlyFragmentTests = false; ///< Enables early fragment tests.
    DepthMode DepthWriteMode = DepthMode::Normal; ///< Depth output mode.
    b8 DiscardEnabled = false;                    ///< Whether discard is used.
};

/**
 * @brief Compute shader workgroup configuration.
 */
struct ComputeInfo {
    u32 LocalSizeX = 1; ///< Workgroup size along X.
    u32 LocalSizeY = 1; ///< Workgroup size along Y.
    u32 LocalSizeZ = 1; ///< Workgroup size along Z.
};

/**
 * @brief Mesh task shader configuration.
 */
struct TaskInfo {
    u32 LocalSizeX = 1; ///< Workgroup size along X.
    u32 LocalSizeY = 1; ///< Workgroup size along Y.
    u32 LocalSizeZ = 1; ///< Workgroup size along Z.

    u32 TaskPayloadByteSize = 0; ///< Size of the task payload in bytes.
};

/**
 * @brief Mesh shader configuration and limits.
 */
struct MeshInfo {
    u32 LocalSizeX = 1; ///< Workgroup size along X.
    u32 LocalSizeY = 1; ///< Workgroup size along Y.
    u32 LocalSizeZ = 1; ///< Workgroup size along Z.

    u32 TaskPayloadByteSize = 0; ///< Size of the task payload in bytes.

    u32 MaxVertices = 0;   ///< Maximum output vertices per workgroup.
    u32 MaxPrimitives = 0; ///< Maximum output primitives per workgroup.
    Topology OutputTopology =
        Topology::Triangles; ///< Output primitive topology.
};

/**
 * @brief Tessellation control shader configuration.
 */
struct TesselationControlInfo {
    u32 PatchControlPoints = 0; ///< Number of control points per patch.
};

/**
 * @brief Tessellation evaluation shader configuration.
 */
struct TesselationEvaluationInfo {
    Topology InputTopology = Topology::Triangles; ///< Patch input topology.
    TesselationSpacing Spacing = TesselationSpacing::Equal; ///< Patch spacing.
    WindingOrder Winding = WindingOrder::CounterClockwise;  ///< Output winding.
};

/**
 * @brief Geometry shader configuration.
 */
struct GeometryInfo {
    Topology InputTopology = Topology::Triangles; ///< Input primitive topology.
    Topology OutputTopology =
        Topology::TriangleStrip; ///< Output primitive topology.
    u32 MaxOutputVertices = 0;   ///< Maximum number of output vertices.
    u32 Invocations = 1;         ///< Number of invocations per primitive.
};

/**
 * @brief Ray tracing shader payload and attribute sizes.
 */
struct RayTracingInfo {
    u32 RayPayloadSize = 0;   ///< Ray payload size in bytes.
    u32 RayAttributeSize = 0; ///< Ray attribute size in bytes.
    u32 CallableDataSize = 0; ///< Callable data size in bytes.
};

/// Variant holding the stage-specific information for an entry point.
using StageInfo =
    std::variant<std::monostate, VertexInfo, FragmentInfo, ComputeInfo,
                 TaskInfo, MeshInfo, TesselationControlInfo,
                 TesselationEvaluationInfo, GeometryInfo, RayTracingInfo>;

/**
 * @brief A compiled shader entry point with its resources and constants.
 */
struct ShaderEntryPoint {
    ShaderStage Stage;           ///< Stage the entry point executes in.
    std::string EntryPoint;      ///< Entry point function name.
    StageInfo StageSpecificInfo; ///< Stage-specific interface information.

    std::vector<u32> Bytecode;               ///< Compiled bytecode words.
    std::vector<ShaderResource> Resources;   ///< Declared descriptor resources.
    std::vector<PushConstant> PushConstants; ///< Declared push constants.
    std::vector<SpecializationConstant>
        SpecializationConstants; ///< Declared specialization constants.
};

/**
 * @brief Complete serialized manifest of a compiled shader.
 */
struct ShaderManifest {
    std::string Path; ///< Source shader file path.
    u64 Hash = 0;     ///< Hash of the source file contents.
    std::vector<ShaderEntryPoint> EntryPoints; ///< Compiled entry points.
};

/**
 * @brief Gets the cache directory used for a shader's compiled artifacts.
 *
 * @param shaderPath The shader source file path.
 * @return std::filesystem::path The cache directory path.
 */
std::filesystem::path
GetShaderCacheBasePath(const std::filesystem::path &shaderPath);

/**
 * @brief Checks whether the cached shader artifacts match the source.
 *
 * @param shaderPath The shader source file path.
 * @param baseOutputPath The cache base path for the shader.
 * @return b8 True if the cached artifacts are up to date.
 */
b8 IsShaderCacheUpToDate(const std::filesystem::path &shaderPath,
                         const std::filesystem::path &baseOutputPath);

/**
 * @brief Saves compiled shader artifacts to disk.
 *
 * @param baseOutputPath The cache base path for the shader.
 * @param manifest The manifest to save.
 * @return b8 True if the artifacts were saved successfully.
 */
b8 SaveShaderArtifacts(const std::filesystem::path &baseOutputPath,
                       const ShaderManifest &manifest);
/**
 * @brief Loads compiled shader artifacts from disk if their hash matches.
 *
 * @param baseOutputPath The cache base path for the shader.
 * @param expectedHash The expected hash of the source shader.
 * @return std::optional<ShaderManifest> The loaded manifest, or std::nullopt
 * if missing or stale.
 */
std::optional<ShaderManifest>
LoadShaderArtifacts(const std::filesystem::path &baseOutputPath,
                    u64 expectedHash);
} // namespace SnowEngine
