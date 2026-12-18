#pragma once

#include <vector>

#include "Core/Types.h"

namespace SnowEngine {
class Image;
class Texture;
class ImageSampler;
class CommandBuffer;
class Framebuffer;

enum class RenderStage {
    Graphics,
    Compute,
    Present,
};

enum class ImageLayout {
    Undefined,
    General,
    ShaderReadOnly,
    ColorAttachment,
    DepthStencilAttachment,
    Present,
};

enum class ColorSpace { Linear, sRGB };

enum class VertexAttributeType {
    Float,
    Float2,
    Float3,
    Float4,
    Int,
    Int2,
    Int3,
    Int4
};

struct VertexDescription {
    std::vector<VertexAttributeType> Attributes{};
    u32 Stride{0};

    VertexDescription() = default;
    VertexDescription(const std::vector<VertexAttributeType> &attributes);
    VertexDescription(const std::vector<VertexAttributeType> &attributes,
                      u32 stride);
};

enum class ImageFormat {
    Undefined,
    R8_UNORM,
    R8_UINT,
    R8G8B8A8_UNORM,
    R8G8B8A8_SRGB,
    B8G8R8A8_UNORM,
    B8G8R8A8_SRGB,
    R16_SFLOAT,
    R16G16_SFLOAT,
    R16G16B16_SFLOAT,
    R16G16B16A16_UNORM,
    R16G16B16A16_SFLOAT,
    R16G16B16A16_UINT,
    R32_UINT,
    R32_SINT,
    R32_SFLOAT,
    R32G32_UINT,
    R32G32_SINT,
    R32G32_SFLOAT,
    R32G32B32_UINT,
    R32G32B32_SINT,
    R32G32B32_SFLOAT,
    R32G32B32A32_UINT,
    R32G32B32A32_SINT,
    R32G32B32A32_SFLOAT,
    R11G11B10_UFLOAT,
    D16_UNORM,
    D32_SFLOAT,
    D24_UNORM_S8_UINT
};

ImageFormat ColorSpaceToImageFormat(ColorSpace colorSpace);

enum class FilterMode {
    Nearest,
    Linear,
};

enum class AddressMode {
    Repeat,
    MirroredRepeat,
    ClampToEdge,
    ClampToBorder,
};

enum class BorderColor {
    TransparentBlack,
    OpaqueBlack,
    OpaqueWhite,
};

enum class CompareOp {
    Never,
    Less,
    Equal,
    LessOrEqual,
    Greater,
    NotEqual,
    GreaterOrEqual,
    Always,
};

union ClearColorValue {
    f32 float32[4];
    i32 int32[4];
    u32 uint32[4];

    constexpr ClearColorValue() : float32{0.0f, 0.0f, 0.0f, 0.0f} {}
    constexpr ClearColorValue(float r, float g, float b, float a)
        : float32{r, g, b, a} {}
    constexpr ClearColorValue(int32_t r, int32_t g, int32_t b, int32_t a)
        : int32{r, g, b, a} {}
    constexpr ClearColorValue(uint32_t r, uint32_t g, uint32_t b, uint32_t a)
        : uint32{r, g, b, a} {}
};

struct ClearDepthStencilValue {
    f32 depth;
    u32 stencil;
};

union ClearValue {
    ClearColorValue color;
    ClearDepthStencilValue depthStencil;

    constexpr ClearValue() : color{} {}
    constexpr ClearValue(const ClearColorValue &col) : color(col) {}
    constexpr ClearValue(const ClearDepthStencilValue &ds) : depthStencil(ds) {}
    constexpr ClearValue(float depth, uint32_t stencil)
        : depthStencil{depth, stencil} {}
};

enum class CullMode { None, Front, Back };
enum class FrontFace { Clockwise, CounterClockwise };
enum class DepthTest { None, Less, LessEqual, Greater, GreaterEqual, Equal };
enum class DepthWrite { None, Write };

struct PipelineSettings {
    SnowEngine::CullMode CullMode{CullMode::Back};
    SnowEngine::FrontFace FrontFace{FrontFace::CounterClockwise};
    SnowEngine::DepthTest DepthTest{DepthTest::LessEqual};
    SnowEngine::DepthWrite DepthWrite{DepthWrite::Write};
    b8 BlendEnable{false};
    b8 DepthClampEnable{false};
    f32 DepthBiasConstant{0.0f};
    f32 DepthBiasSlope{0.0f};

    SnowEngine::VertexDescription VertexDescription{
        {VertexAttributeType::Float3, VertexAttributeType::Float3,
         VertexAttributeType::Float3, VertexAttributeType::Float2}};
};

struct PipelineDynamicInfo {
    std::vector<ImageFormat> ColorAttachmentFormats{};
    ImageFormat DepthAttachmentFormat{ImageFormat::Undefined};
    ImageFormat StencilAttachmentFormat{ImageFormat::Undefined};
};

/**
 * @brief Describes how an image is going to be used during its lifetime.
 *
 * The graph derives the usage of transient images from the accesses of the
 * passes, but callers can also request additional usages explicitly when they
 * know that the image will be used outside of the graph's tracking (for
 * example as a transfer source).
 */
enum class ImageUsage : u32 {
    None = 0,
    Sampled = 1 << 0,
    Storage = 1 << 1,
    ColorAttachment = 1 << 2,
    DepthStencilAttachment = 1 << 3,
    InputAttachment = 1 << 4,
    TransferSrc = 1 << 5,
    TransferDst = 1 << 6,
};

inline ImageUsage operator|(ImageUsage lhs, ImageUsage rhs) {
    return static_cast<ImageUsage>(static_cast<u32>(lhs) |
                                   static_cast<u32>(rhs));
}

inline ImageUsage &operator|=(ImageUsage &lhs, ImageUsage rhs) {
    lhs = lhs | rhs;
    return lhs;
}

inline b8 HasImageUsage(ImageUsage usage, ImageUsage flag) {
    return (static_cast<u32>(usage) & static_cast<u32>(flag)) != 0;
}

enum class AttachmentLoadOp {
    Load,
    Clear,
    DontCare,
};

enum class AttachmentStoreOp {
    Store,
    DontCare,
};

struct RenderImage {
    SnowEngine::Image *Image{nullptr};
    SnowEngine::ClearValue ClearValue{};
    u32 MipLevel{0};
    u32 ArrayLayer{0};
    AttachmentLoadOp LoadOp{AttachmentLoadOp::Clear};
    AttachmentStoreOp StoreOp{AttachmentStoreOp::Store};
    SnowEngine::Image *ResolveImage{nullptr};
};

struct RenderTargets {
    std::vector<RenderImage> ColorTargets{};
    RenderImage DepthTarget{};
    RenderImage StencilTarget{};
};

struct DrawIndirectCommand {
    u32 VertexCount{0};
    u32 InstanceCount{1};
    u32 FirstVertex{0};
    u32 FirstInstance{0};
};

struct DrawIndexedIndirectCommand {
    u32 IndexCount{0};
    u32 InstanceCount{1};
    u32 FirstIndex{0};
    i32 VertexOffset{0};
    u32 FirstInstance{0};
};

struct MeshTasksIndirectCommand {
    u32 GroupCountX{1};
    u32 GroupCountY{1};
    u32 GroupCountZ{1};
};
} // namespace SnowEngine