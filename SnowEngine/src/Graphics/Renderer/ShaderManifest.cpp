#include "ShaderManifest.h"

#include <filesystem>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include <yaml-cpp/yaml.h>

#include "Core/EnginePaths.h"

namespace SnowEngine {
std::string_view ToString(ShaderStage s) {
    switch (s) {
    case ShaderStage::Vertex:
        return "Vertex";
    case ShaderStage::TessControl:
        return "TessControl";
    case ShaderStage::TessEvaluation:
        return "TessEvaluation";
    case ShaderStage::Geometry:
        return "Geometry";
    case ShaderStage::Fragment:
        return "Fragment";
    case ShaderStage::Compute:
        return "Compute";
    case ShaderStage::Task:
        return "Task";
    case ShaderStage::Mesh:
        return "Mesh";
    case ShaderStage::RayGen:
        return "RayGen";
    case ShaderStage::RayClosestHit:
        return "RayClosestHit";
    case ShaderStage::RayMiss:
        return "RayMiss";
    case ShaderStage::RayAnyHit:
        return "RayAnyHit";
    case ShaderStage::RayIntersection:
        return "RayIntersection";
    case ShaderStage::RayCallable:
        return "RayCallable";
    }
    return "Unknown";
}

ShaderStage ParseShaderStage(std::string_view str) {
    if (str == "Vertex")
        return ShaderStage::Vertex;
    if (str == "TessControl")
        return ShaderStage::TessControl;
    if (str == "TessEvaluation")
        return ShaderStage::TessEvaluation;
    if (str == "Geometry")
        return ShaderStage::Geometry;
    if (str == "Fragment")
        return ShaderStage::Fragment;
    if (str == "Compute")
        return ShaderStage::Compute;
    if (str == "Task")
        return ShaderStage::Task;
    if (str == "Mesh")
        return ShaderStage::Mesh;
    if (str == "RayGen")
        return ShaderStage::RayGen;
    if (str == "RayClosestHit")
        return ShaderStage::RayClosestHit;
    if (str == "RayMiss")
        return ShaderStage::RayMiss;
    if (str == "RayAnyHit")
        return ShaderStage::RayAnyHit;
    if (str == "RayIntersection")
        return ShaderStage::RayIntersection;
    if (str == "RayCallable")
        return ShaderStage::RayCallable;
    throw std::runtime_error("Unknown ShaderStage in manifest: " +
                             std::string(str));
}

std::string_view ToString(ResourceType t) {
    switch (t) {
    case ResourceType::Uniform:
        return "Uniform";
    case ResourceType::StorageBuffer:
        return "StorageBuffer";
    case ResourceType::Sampler:
        return "Sampler";
    case ResourceType::CombinedImageSampler:
        return "CombinedImageSampler";
    case ResourceType::SampledImage:
        return "SampledImage";
    case ResourceType::StorageImage:
        return "StorageImage";
    case ResourceType::AccelerationStructure:
        return "AccelerationStructure";
    }
    return "Unknown";
}

ResourceType ParseResourceType(std::string_view str) {
    if (str == "Uniform")
        return ResourceType::Uniform;
    if (str == "StorageBuffer")
        return ResourceType::StorageBuffer;
    if (str == "Sampler")
        return ResourceType::Sampler;
    if (str == "CombinedImageSampler")
        return ResourceType::CombinedImageSampler;
    if (str == "SampledImage")
        return ResourceType::SampledImage;
    if (str == "StorageImage")
        return ResourceType::StorageImage;
    if (str == "AccelerationStructure")
        return ResourceType::AccelerationStructure;
    throw std::runtime_error("Unknown ResourceType in manifest: " +
                             std::string(str));
}

std::string_view ToString(Topology t) {
    switch (t) {
    case Topology::Points:
        return "Points";
    case Topology::Lines:
        return "Lines";
    case Topology::LineStrip:
        return "LineStrip";
    case Topology::LinesAdjacency:
        return "LinesAdjacency";
    case Topology::Triangles:
        return "Triangles";
    case Topology::TriangleStrip:
        return "TriangleStrip";
    case Topology::TrianglesAdjacency:
        return "TrianglesAdjacency";
    case Topology::Quads:
        return "Quads";
    case Topology::Isolines:
        return "Isolines";
    case Topology::Patches:
        return "Patches";
    }
    return "Triangles";
}

Topology ParseTopology(std::string_view str) {
    if (str == "Points")
        return Topology::Points;
    if (str == "Lines")
        return Topology::Lines;
    if (str == "LineStrip")
        return Topology::LineStrip;
    if (str == "LinesAdjacency")
        return Topology::LinesAdjacency;
    if (str == "Triangles")
        return Topology::Triangles;
    if (str == "TriangleStrip")
        return Topology::TriangleStrip;
    if (str == "TrianglesAdjacency")
        return Topology::TrianglesAdjacency;
    if (str == "Quads")
        return Topology::Quads;
    if (str == "Isolines")
        return Topology::Isolines;
    if (str == "Patches")
        return Topology::Patches;
    return Topology::Triangles;
}

std::string_view ToString(ImageDimension d) {
    switch (d) {
    case ImageDimension::Undefined:
        return "Undefined";
    case ImageDimension::Dim1D:
        return "Dim1D";
    case ImageDimension::Dim2D:
        return "Dim2D";
    case ImageDimension::Dim3D:
        return "Dim3D";
    case ImageDimension::Cube:
        return "Cube";
    case ImageDimension::Buffer:
        return "Buffer";
    }
    return "Undefined";
}

ImageDimension ParseImageDimension(std::string_view str) {
    if (str == "Dim1D")
        return ImageDimension::Dim1D;
    if (str == "Dim2D")
        return ImageDimension::Dim2D;
    if (str == "Dim3D")
        return ImageDimension::Dim3D;
    if (str == "Cube")
        return ImageDimension::Cube;
    if (str == "Buffer")
        return ImageDimension::Buffer;
    return ImageDimension::Undefined;
}

std::string_view ToString(DepthMode m) {
    switch (m) {
    case DepthMode::Normal:
        return "Normal";
    case DepthMode::DepthReplacing:
        return "DepthReplacing";
    case DepthMode::DepthGreater:
        return "DepthGreater";
    case DepthMode::DepthLess:
        return "DepthLess";
    case DepthMode::DepthUnchanged:
        return "DepthUnchanged";
    }
    return "Normal";
}

DepthMode ParseDepthMode(std::string_view str) {
    if (str == "DepthReplacing")
        return DepthMode::DepthReplacing;
    if (str == "DepthGreater")
        return DepthMode::DepthGreater;
    if (str == "DepthLess")
        return DepthMode::DepthLess;
    if (str == "DepthUnchanged")
        return DepthMode::DepthUnchanged;
    return DepthMode::Normal;
}

std::string_view ToString(TesselationSpacing s) {
    switch (s) {
    case TesselationSpacing::Equal:
        return "Equal";
    case TesselationSpacing::FractionalEven:
        return "FractionalEven";
    case TesselationSpacing::FractionalOdd:
        return "FractionalOdd";
    }
    return "Equal";
}

TesselationSpacing ParseTessSpacing(std::string_view str) {
    if (str == "FractionalEven")
        return TesselationSpacing::FractionalEven;
    if (str == "FractionalOdd")
        return TesselationSpacing::FractionalOdd;
    return TesselationSpacing::Equal;
}

std::string_view ToString(WindingOrder w) {
    return (w == WindingOrder::Clockwise) ? "Clockwise" : "CounterClockwise";
}

WindingOrder ParseWindingOrder(std::string_view str) {
    return (str == "Clockwise") ? WindingOrder::Clockwise
                                : WindingOrder::CounterClockwise;
}

std::string_view ToString(ImageFormat f) {
    switch (f) {
    case ImageFormat::Undefined:
        return "Undefined";
    case ImageFormat::R8_UNORM:
        return "R8_UNORM";
    case ImageFormat::R8_UINT:
        return "R8_UINT";
    case ImageFormat::R8G8B8A8_UNORM:
        return "R8G8B8A8_UNORM";
    case ImageFormat::R8G8B8A8_SRGB:
        return "R8G8B8A8_SRGB";
    case ImageFormat::B8G8R8A8_UNORM:
        return "B8G8R8A8_UNORM";
    case ImageFormat::B8G8R8A8_SRGB:
        return "B8G8R8A8_SRGB";
    case ImageFormat::R16_SFLOAT:
        return "R16_SFLOAT";
    case ImageFormat::R16G16_SFLOAT:
        return "R16G16_SFLOAT";
    case ImageFormat::R16G16B16_SFLOAT:
        return "R16G16B16_SFLOAT";
    case ImageFormat::R16G16B16A16_UNORM:
        return "R16G16B16A16_UNORM";
    case ImageFormat::R16G16B16A16_SFLOAT:
        return "R16G16B16A16_SFLOAT";
    case ImageFormat::R16G16B16A16_UINT:
        return "R16G16B16A16_UINT";
    case ImageFormat::R32_UINT:
        return "R32_UINT";
    case ImageFormat::R32_SINT:
        return "R32_SINT";
    case ImageFormat::R32_SFLOAT:
        return "R32_SFLOAT";
    case ImageFormat::R32G32_UINT:
        return "R32G32_UINT";
    case ImageFormat::R32G32_SINT:
        return "R32G32_SINT";
    case ImageFormat::R32G32_SFLOAT:
        return "R32G32_SFLOAT";
    case ImageFormat::R32G32B32_UINT:
        return "R32G32B32_UINT";
    case ImageFormat::R32G32B32_SINT:
        return "R32G32B32_SINT";
    case ImageFormat::R32G32B32_SFLOAT:
        return "R32G32B32_SFLOAT";
    case ImageFormat::R32G32B32A32_UINT:
        return "R32G32B32A32_UINT";
    case ImageFormat::R32G32B32A32_SINT:
        return "R32G32B32A32_SINT";
    case ImageFormat::R32G32B32A32_SFLOAT:
        return "R32G32B32A32_SFLOAT";
    case ImageFormat::R11G11B10_UFLOAT:
        return "R11G11B10_UFLOAT";
    case ImageFormat::D32_SFLOAT:
        return "D32_SFLOAT";
    case ImageFormat::D24_UNORM_S8_UINT:
        return "D24_UNORM_S8_UINT";
    default:
        return "Undefined";
    }
}

ImageFormat ParseImageFormat(std::string_view str) {
    if (str == "R8_UNORM")
        return ImageFormat::R8_UNORM;
    if (str == "R8_UINT")
        return ImageFormat::R8_UINT;
    if (str == "R8G8B8A8_UNORM")
        return ImageFormat::R8G8B8A8_UNORM;
    if (str == "R8G8B8A8_SRGB")
        return ImageFormat::R8G8B8A8_SRGB;
    if (str == "B8G8R8A8_UNORM")
        return ImageFormat::B8G8R8A8_UNORM;
    if (str == "B8G8R8A8_SRGB")
        return ImageFormat::B8G8R8A8_SRGB;
    if (str == "R16_SFLOAT")
        return ImageFormat::R16_SFLOAT;
    if (str == "R16G16_SFLOAT")
        return ImageFormat::R16G16_SFLOAT;
    if (str == "R16G16B16_SFLOAT")
        return ImageFormat::R16G16B16_SFLOAT;
    if (str == "R16G16B16A16_UNORM")
        return ImageFormat::R16G16B16A16_UNORM;
    if (str == "R16G16B16A16_SFLOAT")
        return ImageFormat::R16G16B16A16_SFLOAT;
    if (str == "R16G16B16A16_UINT")
        return ImageFormat::R16G16B16A16_UINT;
    if (str == "R32_UINT")
        return ImageFormat::R32_UINT;
    if (str == "R32_SINT")
        return ImageFormat::R32_SINT;
    if (str == "R32_SFLOAT")
        return ImageFormat::R32_SFLOAT;
    if (str == "R32G32_UINT")
        return ImageFormat::R32G32_UINT;
    if (str == "R32G32_SINT")
        return ImageFormat::R32G32_SINT;
    if (str == "R32G32_SFLOAT")
        return ImageFormat::R32G32_SFLOAT;
    if (str == "R32G32B32_UINT")
        return ImageFormat::R32G32B32_UINT;
    if (str == "R32G32B32_SINT")
        return ImageFormat::R32G32B32_SINT;
    if (str == "R32G32B32_SFLOAT")
        return ImageFormat::R32G32B32_SFLOAT;
    if (str == "R32G32B32A32_UINT")
        return ImageFormat::R32G32B32A32_UINT;
    if (str == "R32G32B32A32_SINT")
        return ImageFormat::R32G32B32A32_SINT;
    if (str == "R32G32B32A32_SFLOAT")
        return ImageFormat::R32G32B32A32_SFLOAT;
    if (str == "R11G11B10_UFLOAT")
        return ImageFormat::R11G11B10_UFLOAT;
    if (str == "D32_SFLOAT")
        return ImageFormat::D32_SFLOAT;
    if (str == "D24_UNORM_S8_UINT")
        return ImageFormat::D24_UNORM_S8_UINT;
    return ImageFormat::Undefined;
}

constexpr u32 kYamlManifestVersion = 4;

void EmitStageInfo(YAML::Emitter &out, const StageInfo &info) {
    out << YAML::Key << "stage_info" << YAML::Value << YAML::BeginMap;

    std::visit(
        [&out](const auto &s) {
            using T = std::decay_t<decltype(s)>;
            if constexpr (std::is_same_v<T, VertexInfo>) {
                out << YAML::Key << "attributes" << YAML::Value
                    << YAML::BeginSeq;
                for (const auto &attr : s.Attributes) {
                    out << YAML::BeginMap << YAML::Key << "location"
                        << YAML::Value << attr.Location << YAML::Key << "format"
                        << YAML::Value << std::string(ToString(attr.Format))
                        << YAML::Key << "byte_size" << YAML::Value
                        << attr.ByteSize << YAML::Key << "name" << YAML::Value
                        << attr.Name << YAML::EndMap;
                }
                out << YAML::EndSeq;
            } else if constexpr (std::is_same_v<T, FragmentInfo>) {
                out << YAML::Key << "early_fragment_tests" << YAML::Value
                    << static_cast<bool>(s.EarlyFragmentTests) << YAML::Key
                    << "depth_mode" << YAML::Value
                    << std::string(ToString(s.DepthWriteMode)) << YAML::Key
                    << "discard_enabled" << YAML::Value
                    << static_cast<bool>(s.DiscardEnabled) << YAML::Key
                    << "render_targets" << YAML::Value << YAML::BeginSeq;
                for (const auto &rt : s.RenderTargets) {
                    out << YAML::BeginMap << YAML::Key << "location"
                        << YAML::Value << rt.Location << YAML::Key << "format"
                        << YAML::Value << std::string(ToString(rt.Format))
                        << YAML::Key << "name" << YAML::Value << rt.Name
                        << YAML::EndMap;
                }
                out << YAML::EndSeq;
            } else if constexpr (std::is_same_v<T, ComputeInfo>) {
                out << YAML::Key << "local_size" << YAML::Value << YAML::Flow
                    << std::vector<u32>{s.LocalSizeX, s.LocalSizeY,
                                        s.LocalSizeZ};
            } else if constexpr (std::is_same_v<T, TaskInfo>) {
                out << YAML::Key << "local_size" << YAML::Value << YAML::Flow
                    << std::vector<u32>{s.LocalSizeX, s.LocalSizeY,
                                        s.LocalSizeZ}
                    << YAML::Key << "task_payload_byte_size" << YAML::Value
                    << s.TaskPayloadByteSize;
            } else if constexpr (std::is_same_v<T, MeshInfo>) {
                out << YAML::Key << "local_size" << YAML::Value << YAML::Flow
                    << std::vector<u32>{s.LocalSizeX, s.LocalSizeY,
                                        s.LocalSizeZ}
                    << YAML::Key << "task_payload_byte_size" << YAML::Value
                    << s.TaskPayloadByteSize << YAML::Key << "max_vertices"
                    << YAML::Value << s.MaxVertices << YAML::Key
                    << "max_primitives" << YAML::Value << s.MaxPrimitives
                    << YAML::Key << "output_topology" << YAML::Value
                    << std::string(ToString(s.OutputTopology));
            } else if constexpr (std::is_same_v<T, TesselationControlInfo>) {
                out << YAML::Key << "patch_control_points" << YAML::Value
                    << s.PatchControlPoints;
            } else if constexpr (std::is_same_v<T, TesselationEvaluationInfo>) {
                out << YAML::Key << "input_topology" << YAML::Value
                    << std::string(ToString(s.InputTopology)) << YAML::Key
                    << "spacing" << YAML::Value
                    << std::string(ToString(s.Spacing)) << YAML::Key
                    << "winding_order" << YAML::Value
                    << std::string(ToString(s.Winding));
            } else if constexpr (std::is_same_v<T, GeometryInfo>) {
                out << YAML::Key << "input_topology" << YAML::Value
                    << std::string(ToString(s.InputTopology)) << YAML::Key
                    << "output_topology" << YAML::Value
                    << std::string(ToString(s.OutputTopology)) << YAML::Key
                    << "max_output_vertices" << YAML::Value
                    << s.MaxOutputVertices << YAML::Key << "invocations"
                    << YAML::Value << s.Invocations;
            } else if constexpr (std::is_same_v<T, RayTracingInfo>) {
                out << YAML::Key << "ray_payload_size" << YAML::Value
                    << s.RayPayloadSize << YAML::Key << "ray_attribute_size"
                    << YAML::Value << s.RayAttributeSize << YAML::Key
                    << "callable_data_size" << YAML::Value
                    << s.CallableDataSize;
            }
        },
        info);

    out << YAML::EndMap;
}

StageInfo ParseStageInfo(ShaderStage stage, const YAML::Node &node) {
    if (!node || !node.IsMap())
        return std::monostate{};

    switch (stage) {
    case ShaderStage::Vertex: {
        VertexInfo info{};
        if (const auto attrs = node["attributes"];
            attrs && attrs.IsSequence()) {
            for (const auto &a : attrs) {
                info.Attributes.push_back(VertexAttribute{
                    .Location = a["location"].as<u32>(0),
                    .Format = ParseImageFormat(
                        a["format"].as<std::string>("Undefined")),
                    .ByteSize = a["byte_size"].as<u32>(0),
                    .Name = a["name"].as<std::string>(""),
                });
            }
        }
        return info;
    }
    case ShaderStage::Fragment: {
        FragmentInfo info{};
        info.EarlyFragmentTests = node["early_fragment_tests"].as<bool>(false);
        info.DepthWriteMode =
            ParseDepthMode(node["depth_mode"].as<std::string>("Normal"));
        info.DiscardEnabled = node["discard_enabled"].as<bool>(false);
        if (const auto rts = node["render_targets"]; rts && rts.IsSequence()) {
            for (const auto &rt : rts) {
                info.RenderTargets.push_back(RenderTargetInfo{
                    .Location = rt["location"].as<u32>(0),
                    .Format = ParseImageFormat(
                        rt["format"].as<std::string>("Undefined")),
                    .Name = rt["name"].as<std::string>(""),
                });
            }
        }
        return info;
    }
    case ShaderStage::Compute: {
        const auto sz =
            node["local_size"].as<std::vector<u32>>(std::vector<u32>{1, 1, 1});
        return ComputeInfo{
            .LocalSizeX = sz.size() > 0 ? sz[0] : 1u,
            .LocalSizeY = sz.size() > 1 ? sz[1] : 1u,
            .LocalSizeZ = sz.size() > 2 ? sz[2] : 1u,
        };
    }
    case ShaderStage::Task: {
        const auto sz =
            node["local_size"].as<std::vector<u32>>(std::vector<u32>{1, 1, 1});
        return TaskInfo{
            .LocalSizeX = sz.size() > 0 ? sz[0] : 1u,
            .LocalSizeY = sz.size() > 1 ? sz[1] : 1u,
            .LocalSizeZ = sz.size() > 2 ? sz[2] : 1u,
            .TaskPayloadByteSize = node["task_payload_byte_size"].as<u32>(0),
        };
    }
    case ShaderStage::Mesh: {
        const auto sz =
            node["local_size"].as<std::vector<u32>>(std::vector<u32>{1, 1, 1});
        return MeshInfo{
            .LocalSizeX = sz.size() > 0 ? sz[0] : 1u,
            .LocalSizeY = sz.size() > 1 ? sz[1] : 1u,
            .LocalSizeZ = sz.size() > 2 ? sz[2] : 1u,
            .TaskPayloadByteSize = node["task_payload_byte_size"].as<u32>(0),
            .MaxVertices = node["max_vertices"].as<u32>(0),
            .MaxPrimitives = node["max_primitives"].as<u32>(0),
            .OutputTopology = ParseTopology(
                node["output_topology"].as<std::string>("Triangles")),
        };
    }
    case ShaderStage::TessControl: {
        return TesselationControlInfo{
            .PatchControlPoints = node["patch_control_points"].as<u32>(0),
        };
    }
    case ShaderStage::TessEvaluation: {
        return TesselationEvaluationInfo{
            .InputTopology = ParseTopology(
                node["input_topology"].as<std::string>("Triangles")),
            .Spacing =
                ParseTessSpacing(node["spacing"].as<std::string>("Equal")),
            .Winding = ParseWindingOrder(
                node["winding_order"].as<std::string>("CounterClockwise")),
        };
    }
    case ShaderStage::Geometry: {
        return GeometryInfo{
            .InputTopology = ParseTopology(
                node["input_topology"].as<std::string>("Triangles")),
            .OutputTopology = ParseTopology(
                node["output_topology"].as<std::string>("TriangleStrip")),
            .MaxOutputVertices = node["max_output_vertices"].as<u32>(0),
            .Invocations = node["invocations"].as<u32>(1),
        };
    }
    case ShaderStage::RayGen:
    case ShaderStage::RayClosestHit:
    case ShaderStage::RayMiss:
    case ShaderStage::RayAnyHit:
    case ShaderStage::RayIntersection:
    case ShaderStage::RayCallable: {
        return RayTracingInfo{
            .RayPayloadSize = node["ray_payload_size"].as<u32>(0),
            .RayAttributeSize = node["ray_attribute_size"].as<u32>(0),
            .CallableDataSize = node["callable_data_size"].as<u32>(0),
        };
    }
    }
    return std::monostate{};
}

bool AtomicWriteFile(const std::filesystem::path &targetPath, const void *data,
                     size_t byteSize) {
    std::filesystem::create_directories(targetPath.parent_path());
    auto tmpPath = targetPath;
    tmpPath += ".tmp";

    {
        std::ofstream file(tmpPath, std::ios::binary | std::ios::trunc);
        if (!file.is_open())
            return false;
        file.write(reinterpret_cast<const char *>(data),
                   static_cast<std::streamsize>(byteSize));
        if (!file.good())
            return false;
    }

    std::error_code ec;
    std::filesystem::rename(tmpPath, targetPath, ec);
    if (ec) {
        // On Windows rename does not replace an existing file.
        std::filesystem::remove(targetPath, ec);
        ec.clear();
        std::filesystem::rename(tmpPath, targetPath, ec);
    }
    return !ec;
}

std::filesystem::path
GetShaderCacheBasePath(const std::filesystem::path &shaderPath) {
    std::filesystem::path relative = shaderPath;
    if (relative.is_absolute()) {
        // Drop the drive/root so artifacts always stay inside the project.
        relative = relative.relative_path();
    }

    // When the shader lives under an assets/shaders folder, mirror only that
    // subtree so the cache layout stays readable (e.g. gi/placeProbes.comp).
    std::vector<std::filesystem::path> parts(relative.begin(), relative.end());
    for (size_t i = 0; i + 1 < parts.size(); ++i) {
        if (parts[i] == "assets" && parts[i + 1] == "shaders") {
            std::filesystem::path trimmed;
            for (size_t j = i + 2; j < parts.size(); ++j) {
                trimmed /= parts[j];
            }
            if (!trimmed.empty()) {
                relative = std::move(trimmed);
            }
            break;
        }
    }

    return EnginePaths::Resolve("cache://shaders") / relative;
}

b8 IsShaderCacheUpToDate(const std::filesystem::path &shaderPath,
                         const std::filesystem::path &baseOutputPath) {
    std::filesystem::path manifestPath = baseOutputPath;
    manifestPath += ".manifest";

    std::error_code sourceTimeError;
    const std::filesystem::file_time_type sourceTime =
        std::filesystem::last_write_time(shaderPath, sourceTimeError);
    std::error_code cacheTimeError;
    const std::filesystem::file_time_type cacheTime =
        std::filesystem::last_write_time(manifestPath, cacheTimeError);

    return !sourceTimeError && !cacheTimeError && sourceTime <= cacheTime;
}

b8 SaveShaderArtifacts(const std::filesystem::path &baseOutputPath,
                       const ShaderManifest &manifest) {
    std::filesystem::path spvPath = baseOutputPath;
    std::filesystem::path manifestPath = baseOutputPath;
    spvPath += ".spv";
    manifestPath += ".manifest";

    // 1. Pack SPIR-V bytecode into shadername.spv
    // If all entry points share identical bytecode (multi-entry Slang/HLSL),
    // deduplicate automatically.
    std::vector<u32> packedSpv;
    struct BytecodeSlice {
        u32 offset;
        u32 count;
    };
    std::vector<BytecodeSlice> slices;
    slices.reserve(manifest.EntryPoints.size());

    const bool sharedModule =
        (manifest.EntryPoints.size() > 1) &&
        std::all_of(manifest.EntryPoints.begin() + 1,
                    manifest.EntryPoints.end(), [&](const auto &ep) {
                        return ep.Bytecode == manifest.EntryPoints[0].Bytecode;
                    });

    if (sharedModule) {
        packedSpv = manifest.EntryPoints[0].Bytecode;
        for (size_t i = 0; i < manifest.EntryPoints.size(); ++i) {
            slices.push_back({0u, static_cast<u32>(packedSpv.size())});
        }
    } else {
        for (const auto &ep : manifest.EntryPoints) {
            const u32 offset = static_cast<u32>(packedSpv.size());
            const u32 count = static_cast<u32>(ep.Bytecode.size());
            packedSpv.insert(packedSpv.end(), ep.Bytecode.begin(),
                             ep.Bytecode.end());
            slices.push_back({offset, count});
        }
    }

    if (!AtomicWriteFile(spvPath, packedSpv.data(),
                         packedSpv.size() * sizeof(u32))) {
        return false;
    }

    // 2. Emit YAML manifest into shadername.manifest
    YAML::Emitter out;
    out << YAML::BeginMap << YAML::Key << "version" << YAML::Value
        << kYamlManifestVersion << YAML::Key << "path" << YAML::Value
        << manifest.Path << YAML::Key << "hash" << YAML::Value << manifest.Hash
        << YAML::Key << "spv_file" << YAML::Value << spvPath.filename().string()
        << YAML::Key << "entry_points" << YAML::Value << YAML::BeginSeq;

    for (size_t i = 0; i < manifest.EntryPoints.size(); ++i) {
        const auto &ep = manifest.EntryPoints[i];
        out << YAML::BeginMap << YAML::Key << "stage" << YAML::Value
            << std::string(ToString(ep.Stage)) << YAML::Key << "entry_point"
            << YAML::Value << ep.EntryPoint << YAML::Key << "bytecode_offset"
            << YAML::Value << slices[i].offset << YAML::Key
            << "bytecode_word_count" << YAML::Value << slices[i].count;

        EmitStageInfo(out, ep.StageSpecificInfo);

        // Resources
        out << YAML::Key << "resources" << YAML::Value << YAML::BeginSeq;
        for (const auto &res : ep.Resources) {
            out << YAML::BeginMap << YAML::Key << "name" << YAML::Value
                << res.Name << YAML::Key << "set" << YAML::Value << res.Set
                << YAML::Key << "binding" << YAML::Value << res.Binding
                << YAML::Key << "type" << YAML::Value
                << std::string(ToString(res.Type)) << YAML::Key << "count"
                << YAML::Value << res.Count << YAML::Key << "byte_size"
                << YAML::Value << res.ByteSize;

            if (res.Type == ResourceType::CombinedImageSampler ||
                res.Type == ResourceType::SampledImage ||
                res.Type == ResourceType::StorageImage) {
                out << YAML::Key << "image" << YAML::Value << YAML::BeginMap
                    << YAML::Key << "dimension" << YAML::Value
                    << std::string(ToString(res.Image.Dimension)) << YAML::Key
                    << "is_array" << YAML::Value
                    << static_cast<bool>(res.Image.IsArray) << YAML::Key
                    << "is_multisampled" << YAML::Value
                    << static_cast<bool>(res.Image.IsMultisampled) << YAML::Key
                    << "format" << YAML::Value
                    << std::string(ToString(res.Image.Format)) << YAML::EndMap;
            }

            std::vector<std::string> accessList;
            if ((static_cast<u32>(res.Access) &
                 static_cast<u32>(AccessFlags::Read)) != 0)
                accessList.push_back("Read");
            if ((static_cast<u32>(res.Access) &
                 static_cast<u32>(AccessFlags::Write)) != 0)
                accessList.push_back("Write");
            out << YAML::Key << "access" << YAML::Value << YAML::Flow
                << accessList;

            out << YAML::EndMap;
        }
        out << YAML::EndSeq;

        // Push Constants
        out << YAML::Key << "push_constants" << YAML::Value << YAML::BeginSeq;
        for (const auto &pc : ep.PushConstants) {
            out << YAML::BeginMap << YAML::Key << "name" << YAML::Value
                << pc.Name << YAML::Key << "offset" << YAML::Value << pc.Offset
                << YAML::Key << "size" << YAML::Value << pc.Size
                << YAML::EndMap;
        }
        out << YAML::EndSeq;

        // Specialization Constants
        out << YAML::Key << "specialization_constants" << YAML::Value
            << YAML::BeginSeq;
        for (const auto &sc : ep.SpecializationConstants) {
            out << YAML::BeginMap << YAML::Key << "name" << YAML::Value
                << sc.Name << YAML::Key << "id" << YAML::Value << sc.ID
                << YAML::Key << "size" << YAML::Value << sc.Size << YAML::Key
                << "default_value" << YAML::Value << sc.DefaultValue
                << YAML::EndMap;
        }
        out << YAML::EndSeq;

        out << YAML::EndMap;
    }

    out << YAML::EndSeq << YAML::EndMap;

    return AtomicWriteFile(manifestPath, out.c_str(), out.size());
}

std::optional<ShaderManifest>
LoadShaderArtifacts(const std::filesystem::path &baseOutputPath,
                    u64 expectedHash) {
    std::filesystem::path spvPath = baseOutputPath;
    std::filesystem::path manifestPath = baseOutputPath;
    spvPath += ".spv";
    manifestPath += ".manifest";

    if (!std::filesystem::exists(manifestPath) ||
        !std::filesystem::exists(spvPath)) {
        return std::nullopt;
    }

    try {
        const YAML::Node root = YAML::LoadFile(manifestPath.string());
        if (root["version"].as<u32>(0) != kYamlManifestVersion)
            return std::nullopt;

        const u64 storedHash = root["hash"].as<u64>(0);
        if (storedHash != expectedHash)
            return std::nullopt;

        // Read shadername.spv into memory
        std::ifstream spvFile(spvPath, std::ios::binary | std::ios::ate);
        if (!spvFile.is_open())
            return std::nullopt;
        const auto byteSize = static_cast<size_t>(spvFile.tellg());
        if (byteSize == 0 || (byteSize % sizeof(u32)) != 0)
            return std::nullopt;
        spvFile.seekg(0, std::ios::beg);

        std::vector<u32> fullSpv(byteSize / sizeof(u32));
        if (!spvFile.read(reinterpret_cast<char *>(fullSpv.data()),
                          static_cast<std::streamsize>(byteSize))) {
            return std::nullopt;
        }

        ShaderManifest manifest{};
        manifest.Path = root["path"].as<std::string>("");
        manifest.Hash = storedHash;

        const YAML::Node eps = root["entry_points"];
        if (!eps || !eps.IsSequence())
            return std::nullopt;

        for (const auto &epNode : eps) {
            ShaderEntryPoint ep{};
            ep.Stage = ParseShaderStage(epNode["stage"].as<std::string>());
            ep.EntryPoint = epNode["entry_point"].as<std::string>("main");

            const u32 offset = epNode["bytecode_offset"].as<u32>(0);
            const u32 count = epNode["bytecode_word_count"].as<u32>(0);
            if (static_cast<size_t>(offset) + count > fullSpv.size())
                return std::nullopt;
            ep.Bytecode.assign(fullSpv.begin() + offset,
                               fullSpv.begin() + offset + count);

            ep.StageSpecificInfo =
                ParseStageInfo(ep.Stage, epNode["stage_info"]);

            if (const auto resSeq = epNode["resources"];
                resSeq && resSeq.IsSequence()) {
                for (const auto &rNode : resSeq) {
                    ShaderResource res{};
                    res.Name = rNode["name"].as<std::string>("");
                    res.Set = rNode["set"].as<u32>(0);
                    res.Binding = rNode["binding"].as<u32>(0);
                    res.Type =
                        ParseResourceType(rNode["type"].as<std::string>());
                    res.Count = rNode["count"].as<u32>(1);
                    res.ByteSize = rNode["byte_size"].as<u32>(0);

                    if (const auto imgNode = rNode["image"];
                        imgNode && imgNode.IsMap()) {
                        res.Image.Dimension = ParseImageDimension(
                            imgNode["dimension"].as<std::string>("Undefined"));
                        res.Image.IsArray = imgNode["is_array"].as<bool>(false);
                        res.Image.IsMultisampled =
                            imgNode["is_multisampled"].as<bool>(false);
                        res.Image.Format = ParseImageFormat(
                            imgNode["format"].as<std::string>("Undefined"));
                    }

                    if (const auto accSeq = rNode["access"];
                        accSeq && accSeq.IsSequence()) {
                        for (const auto &a : accSeq) {
                            const auto flag = a.as<std::string>("");
                            if (flag == "Read")
                                res.Access = res.Access | AccessFlags::Read;
                            if (flag == "Write")
                                res.Access = res.Access | AccessFlags::Write;
                        }
                    }
                    ep.Resources.push_back(std::move(res));
                }
            }

            if (const auto pcSeq = epNode["push_constants"];
                pcSeq && pcSeq.IsSequence()) {
                for (const auto &pNode : pcSeq) {
                    ep.PushConstants.push_back(PushConstant{
                        .Name = pNode["name"].as<std::string>(""),
                        .Offset = pNode["offset"].as<u32>(0),
                        .Size = pNode["size"].as<u32>(0),
                    });
                }
            }

            if (const auto scSeq = epNode["specialization_constants"];
                scSeq && scSeq.IsSequence()) {
                for (const auto &sNode : scSeq) {
                    ep.SpecializationConstants.push_back(SpecializationConstant{
                        .Name = sNode["name"].as<std::string>(""),
                        .ID = sNode["id"].as<u32>(0),
                        .Size = sNode["size"].as<u32>(0),
                        .DefaultValue = sNode["default_value"].as<u64>(0),
                    });
                }
            }

            manifest.EntryPoints.push_back(std::move(ep));
        }

        return manifest;
    } catch (const std::exception &) {
        return std::nullopt; // Corrupted or malformed YAML -> trigger clean
                             // recompile
    }
}

} // namespace SnowEngine