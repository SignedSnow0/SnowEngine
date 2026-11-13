#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "Core/Types.h"
#include "Graphics/Renderer/Types.h"

namespace SnowEngine {
enum class ShaderStage {
    Vertex,
    TessControl,
    TessEvaluation,
    Geometry,
    Fragment,
    Compute,
    Task,
    Mesh,
    RayGen,
    RayClosestHit,
    RayMiss,
    RayAnyHit,
    RayIntersection,
    RayCallable,
};

enum class Topology {
    Points,
    Lines,
    LineStrip,
    LinesAdjacency,
    Triangles,
    TriangleStrip,
    TrianglesAdjacency,
    Quads,
    Isolines,
    Patches,
};

enum class ResourceType {
    Uniform,
    StorageBuffer,
    Sampler,
    CombinedImageSampler,
    SampledImage,
    StorageImage,
    AccelerationStructure,
};

enum class AccessFlags {
    None = 0,
    Read = 1 << 0,
    Write = 1 << 1,

};

constexpr AccessFlags operator|(AccessFlags a, AccessFlags b) {
    return static_cast<AccessFlags>(static_cast<u32>(a) | static_cast<u32>(b));
}

constexpr AccessFlags operator&(AccessFlags a, AccessFlags b) {
    return static_cast<AccessFlags>(static_cast<u32>(a) & static_cast<u32>(b));
}

constexpr AccessFlags &operator|=(AccessFlags &a, AccessFlags b) {
    return a = a | b;
}

enum class ImageDimension : u8 {
    Undefined,
    Dim1D,
    Dim2D,
    Dim3D,
    Cube,
    Buffer,
};

enum class DepthMode {
    Normal,
    DepthReplacing,
    DepthGreater,
    DepthLess,
    DepthUnchanged,
};

enum class TesselationSpacing {
    Equal,
    FractionalEven,
    FractionalOdd,
};

enum class WindingOrder {
    Clockwise,
    CounterClockwise,
};

struct ImageData {
    ImageDimension Dimension = ImageDimension::Undefined;
    b8 IsArray = false;
    b8 IsMultisampled = false;
    ImageFormat Format = ImageFormat::Undefined;
};

struct ShaderResource {
    std::string Name;
    u32 Set = 0;
    u32 Binding = 0;
    ResourceType Type;
    u32 Count = 1;
    u32 ByteSize = 0;
    ImageData Image;
    AccessFlags Access = AccessFlags::None;
};

struct PushConstant {
    std::string Name;
    u32 Offset = 0;
    u32 Size = 0;
};

struct SpecializationConstant {
    std::string Name;
    u32 ID = 0;
    u32 Size = 0;
    u64 DefaultValue = 0;
};

struct RenderTargetInfo {
    u32 Location = 0;
    ImageFormat Format = ImageFormat::Undefined;
    std::string Name;
};

struct VertexAttribute {
    u32 Location = 0;
    ImageFormat Format = ImageFormat::Undefined;
    u32 ByteSize = 0;
    std::string Name;
};

struct VertexInfo {
    std::vector<VertexAttribute> Attributes;
};

struct FragmentInfo {
    std::vector<RenderTargetInfo> RenderTargets;
    b8 EarlyFragmentTests = false;
    DepthMode DepthWriteMode = DepthMode::Normal;
    b8 DiscardEnabled = false;
};

struct ComputeInfo {
    u32 LocalSizeX = 1;
    u32 LocalSizeY = 1;
    u32 LocalSizeZ = 1;
};

struct TaskInfo {
    u32 LocalSizeX = 1;
    u32 LocalSizeY = 1;
    u32 LocalSizeZ = 1;

    u32 TaskPayloadByteSize = 0;
};

struct MeshInfo {
    u32 LocalSizeX = 1;
    u32 LocalSizeY = 1;
    u32 LocalSizeZ = 1;

    u32 TaskPayloadByteSize = 0;

    u32 MaxVertices = 0;
    u32 MaxPrimitives = 0;
    Topology OutputTopology = Topology::Triangles;
};

struct TesselationControlInfo {
    u32 PatchControlPoints = 0;
};

struct TesselationEvaluationInfo {
    Topology InputTopology = Topology::Triangles;
    TesselationSpacing Spacing = TesselationSpacing::Equal;
    WindingOrder Winding = WindingOrder::CounterClockwise;
};

struct GeometryInfo {
    Topology InputTopology = Topology::Triangles;
    Topology OutputTopology = Topology::TriangleStrip;
    u32 MaxOutputVertices = 0;
    u32 Invocations = 1;
};

struct RayTracingInfo {
    u32 RayPayloadSize = 0;
    u32 RayAttributeSize = 0;
    u32 CallableDataSize = 0;
};

using StageInfo =
    std::variant<std::monostate, VertexInfo, FragmentInfo, ComputeInfo,
                 TaskInfo, MeshInfo, TesselationControlInfo,
                 TesselationEvaluationInfo, GeometryInfo, RayTracingInfo>;

struct ShaderEntryPoint {
    ShaderStage Stage;
    std::string EntryPoint;
    StageInfo StageSpecificInfo;

    std::vector<u32> Bytecode;
    std::vector<ShaderResource> Resources;
    std::vector<PushConstant> PushConstants;
    std::vector<SpecializationConstant> SpecializationConstants;
};

struct ShaderManifest {
    std::string Path;
    u64 Hash = 0;
    std::vector<ShaderEntryPoint> EntryPoints;
};

std::filesystem::path
GetShaderCacheBasePath(const std::filesystem::path &shaderPath);

b8 IsShaderCacheUpToDate(const std::filesystem::path &shaderPath,
                         const std::filesystem::path &baseOutputPath);

b8 SaveShaderArtifacts(const std::filesystem::path &baseOutputPath,
                       const ShaderManifest &manifest);
std::optional<ShaderManifest>
LoadShaderArtifacts(const std::filesystem::path &baseOutputPath,
                    u64 expectedHash);
} // namespace SnowEngine