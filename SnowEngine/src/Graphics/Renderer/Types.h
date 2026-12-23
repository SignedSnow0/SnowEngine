#pragma once

#include <vector>

#include "Core/Types.h"

namespace SnowEngine {
class Image;
class Texture;
class ImageSampler;
class CommandBuffer;
class Framebuffer;

/**
 * @brief Rendering stage a pipeline executes in.
 */
enum class RenderStage {
    Graphics, ///< Rasterization graphics stage.
    Compute,  ///< Compute shader stage.
    Present,  ///< Present stage.
};

/**
 * @brief Layout of an image resource during command execution.
 */
enum class ImageLayout {
    Undefined,              ///< Layout is undefined / not tracked.
    General,                ///< General purpose layout.
    ShaderReadOnly,         ///< Sampled from shaders.
    ColorAttachment,        ///< Bound as a color render target.
    DepthStencilAttachment, ///< Bound as a depth/stencil render target.
    Present,                ///< Ready to be presented.
};

/**
 * @brief Color space used to interpret image data.
 */
enum class ColorSpace { Linear, sRGB };

/**
 * @brief Vertex attribute component type and count.
 */
enum class VertexAttributeType {
    Float,  ///< Single 32-bit float.
    Float2, ///< Two 32-bit floats.
    Float3, ///< Three 32-bit floats.
    Float4, ///< Four 32-bit floats.
    Int,    ///< Single 32-bit integer.
    Int2,   ///< Two 32-bit integers.
    Int3,   ///< Three 32-bit integers.
    Int4    ///< Four 32-bit integers.
};

/**
 * @brief Layout description of a vertex buffer.
 */
struct VertexDescription {
    std::vector<VertexAttributeType>
        Attributes{}; ///< Attribute types in order.
    u32 Stride{0};    ///< Size of a vertex in bytes.

    VertexDescription() = default;
    /**
     * @brief Constructs a description from a list of attributes.
     *
     * @param attributes The attribute types in order.
     */
    VertexDescription(const std::vector<VertexAttributeType> &attributes);
    /**
     * @brief Constructs a description from attributes and an explicit stride.
     *
     * @param attributes The attribute types in order.
     * @param stride The size of a vertex in bytes.
     */
    VertexDescription(const std::vector<VertexAttributeType> &attributes,
                      u32 stride);
};

/**
 * @brief Pixel format of an image.
 */
enum class ImageFormat {
    Undefined,           ///< Unspecified format.
    R8_UNORM,            ///< 8-bit normalized red.
    R8_UINT,             ///< 8-bit unsigned integer red.
    R8G8B8A8_UNORM,      ///< 8-bit normalized RGBA.
    R8G8B8A8_SRGB,       ///< 8-bit sRGB RGBA.
    B8G8R8A8_UNORM,      ///< 8-bit normalized BGRA.
    B8G8R8A8_SRGB,       ///< 8-bit sRGB BGRA.
    R16_SFLOAT,          ///< 16-bit float red.
    R16G16_SFLOAT,       ///< 16-bit float RG.
    R16G16B16_SFLOAT,    ///< 16-bit float RGB.
    R16G16B16A16_UNORM,  ///< 16-bit normalized RGBA.
    R16G16B16A16_SFLOAT, ///< 16-bit float RGBA.
    R16G16B16A16_UINT,   ///< 16-bit unsigned integer RGBA.
    R32_UINT,            ///< 32-bit unsigned integer red.
    R32_SINT,            ///< 32-bit signed integer red.
    R32_SFLOAT,          ///< 32-bit float red.
    R32G32_UINT,         ///< 32-bit unsigned integer RG.
    R32G32_SINT,         ///< 32-bit signed integer RG.
    R32G32_SFLOAT,       ///< 32-bit float RG.
    R32G32B32_UINT,      ///< 32-bit unsigned integer RGB.
    R32G32B32_SINT,      ///< 32-bit signed integer RGB.
    R32G32B32_SFLOAT,    ///< 32-bit float RGB.
    R32G32B32A32_UINT,   ///< 32-bit unsigned integer RGBA.
    R32G32B32A32_SINT,   ///< 32-bit signed integer RGBA.
    R32G32B32A32_SFLOAT, ///< 32-bit float RGBA.
    R11G11B10_UFLOAT,    ///< Packed 11/11/10-bit unsigned float RGB.
    D16_UNORM,           ///< 16-bit normalized depth.
    D32_SFLOAT,          ///< 32-bit float depth.
    D24_UNORM_S8_UINT    ///< 24-bit depth with 8-bit stencil.
};

/**
 * @brief Maps a color space to its 8-bit image format.
 *
 * @param colorSpace The color space to convert.
 * @return ImageFormat The corresponding image format.
 */
ImageFormat ColorSpaceToImageFormat(ColorSpace colorSpace);

/**
 * @brief Texture filtering mode.
 */
enum class FilterMode {
    Nearest, ///< Nearest-neighbor filtering.
    Linear,  ///< Linear filtering.
};

/**
 * @brief Texture coordinate addressing mode.
 */
enum class AddressMode {
    Repeat,         ///< Wrap coordinates.
    MirroredRepeat, ///< Mirror and wrap coordinates.
    ClampToEdge,    ///< Clamp coordinates to the edge.
    ClampToBorder,  ///< Clamp coordinates to the border color.
};

/**
 * @brief Color returned outside the texture when using ClampToBorder.
 */
enum class BorderColor {
    TransparentBlack, ///< RGBA (0, 0, 0, 0).
    OpaqueBlack,      ///< RGBA (0, 0, 0, 1).
    OpaqueWhite,      ///< RGBA (1, 1, 1, 1).
};

/**
 * @brief Depth/stencil comparison operation.
 */
enum class CompareOp {
    Never,          ///< Comparison always fails.
    Less,           ///< Less than.
    Equal,          ///< Equal to.
    LessOrEqual,    ///< Less than or equal.
    Greater,        ///< Greater than.
    NotEqual,       ///< Not equal.
    GreaterOrEqual, ///< Greater than or equal.
    Always,         ///< Comparison always passes.
};

/**
 * @brief Clear value for color attachments and images.
 */
union ClearColorValue {
    f32 float32[4]; ///< Floating-point RGBA components.
    i32 int32[4];   ///< Signed integer RGBA components.
    u32 uint32[4];  ///< Unsigned integer RGBA components.

    /// Default clear color (all zeros).
    constexpr ClearColorValue() : float32{0.0f, 0.0f, 0.0f, 0.0f} {}
    /**
     * @brief Constructs a floating-point clear color.
     *
     * @param r Red component.
     * @param g Green component.
     * @param b Blue component.
     * @param a Alpha component.
     */
    constexpr ClearColorValue(float r, float g, float b, float a)
        : float32{r, g, b, a} {}
    /**
     * @brief Constructs a signed integer clear color.
     *
     * @param r Red component.
     * @param g Green component.
     * @param b Blue component.
     * @param a Alpha component.
     */
    constexpr ClearColorValue(int32_t r, int32_t g, int32_t b, int32_t a)
        : int32{r, g, b, a} {}
    /**
     * @brief Constructs an unsigned integer clear color.
     *
     * @param r Red component.
     * @param g Green component.
     * @param b Blue component.
     * @param a Alpha component.
     */
    constexpr ClearColorValue(uint32_t r, uint32_t g, uint32_t b, uint32_t a)
        : uint32{r, g, b, a} {}
};

/**
 * @brief Clear value for depth/stencil attachments.
 */
struct ClearDepthStencilValue {
    f32 depth;   ///< Depth clear value.
    u32 stencil; ///< Stencil clear value.
};

/**
 * @brief Clear value for a render attachment or image clear.
 */
union ClearValue {
    ClearColorValue color;               ///< Color clear value.
    ClearDepthStencilValue depthStencil; ///< Depth/stencil clear value.

    /// Default clear value (zero color).
    constexpr ClearValue() : color{} {}
    /**
     * @brief Constructs a clear value from a color.
     *
     * @param col The color clear value.
     */
    constexpr ClearValue(const ClearColorValue &col) : color(col) {}
    /**
     * @brief Constructs a clear value from a depth/stencil value.
     *
     * @param ds The depth/stencil clear value.
     */
    constexpr ClearValue(const ClearDepthStencilValue &ds) : depthStencil(ds) {}
    /**
     * @brief Constructs a depth/stencil clear value.
     *
     * @param depth The depth clear value.
     * @param stencil The stencil clear value.
     */
    constexpr ClearValue(float depth, uint32_t stencil)
        : depthStencil{depth, stencil} {}
};

/**
 * @brief Polygon culling mode.
 */
enum class CullMode { None, Front, Back };
/**
 * @brief Winding order considered front-facing.
 */
enum class FrontFace { Clockwise, CounterClockwise };
/**
 * @brief Depth test function.
 */
enum class DepthTest { None, Less, LessEqual, Greater, GreaterEqual, Equal };
/**
 * @brief Depth write enable state.
 */
enum class DepthWrite { None, Write };

/**
 * @brief Fixed-function state used to create a graphics pipeline.
 */
struct PipelineSettings {
    SnowEngine::CullMode CullMode{CullMode::Back}; ///< Cull mode.
    SnowEngine::FrontFace FrontFace{
        FrontFace::CounterClockwise}; ///< Front face winding.
    SnowEngine::DepthTest DepthTest{
        DepthTest::LessEqual}; ///< Depth test function.
    SnowEngine::DepthWrite DepthWrite{
        DepthWrite::Write};      ///< Depth write state.
    b8 BlendEnable{false};        ///< Enables alpha blending.
    b8 PremultipliedAlpha{false}; ///< Uses ONE / ONE_MINUS_SRC_ALPHA blending.
    b8 DepthClampEnable{false};   ///< Enables depth clamping.
    f32 DepthBiasConstant{0.0f};  ///< Constant depth bias.
    f32 DepthBiasSlope{0.0f};     ///< Slope-scaled depth bias.

    SnowEngine::VertexDescription VertexDescription{
        ///< Input vertex layout.
        {VertexAttributeType::Float3, VertexAttributeType::Float3,
         VertexAttributeType::Float4, VertexAttributeType::Float2}};
};

/**
 * @brief Dynamic attachment formats supplied when creating a graphics
 * pipeline.
 */
struct PipelineDynamicInfo {
    std::vector<ImageFormat>
        ColorAttachmentFormats{}; ///< Color attachment formats.
    ImageFormat DepthAttachmentFormat{
        ImageFormat::Undefined}; ///< Depth format.
    ImageFormat StencilAttachmentFormat{
        ImageFormat::Undefined}; ///< Stencil format.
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
    None = 0,                        ///< No usage flags.
    Sampled = 1 << 0,                ///< Sampled from shaders.
    Storage = 1 << 1,                ///< Used as a storage image.
    ColorAttachment = 1 << 2,        ///< Used as a color attachment.
    DepthStencilAttachment = 1 << 3, ///< Used as a depth/stencil attachment.
    InputAttachment = 1 << 4,        ///< Used as an input attachment.
    TransferSrc = 1 << 5,            ///< Used as a transfer source.
    TransferDst = 1 << 6,            ///< Used as a transfer destination.
};

/**
 * @brief Combines two image usage flags.
 *
 * @param lhs The left-hand flags.
 * @param rhs The right-hand flags.
 * @return ImageUsage The combined flags.
 */
inline ImageUsage operator|(ImageUsage lhs, ImageUsage rhs) {
    return static_cast<ImageUsage>(static_cast<u32>(lhs) |
                                   static_cast<u32>(rhs));
}

/**
 * @brief Adds image usage flags in place.
 *
 * @param lhs The flags to modify.
 * @param rhs The flags to add.
 * @return ImageUsage& A reference to @p lhs.
 */
inline ImageUsage &operator|=(ImageUsage &lhs, ImageUsage rhs) {
    lhs = lhs | rhs;
    return lhs;
}

/**
 * @brief Checks whether a usage flag is present.
 *
 * @param usage The usage flags to test.
 * @param flag The flag to look for.
 * @return b8 True if the flag is set.
 */
inline b8 HasImageUsage(ImageUsage usage, ImageUsage flag) {
    return (static_cast<u32>(usage) & static_cast<u32>(flag)) != 0;
}

/**
 * @brief Load operation applied to an attachment at the start of rendering.
 */
enum class AttachmentLoadOp {
    Load,     ///< Preserve existing contents.
    Clear,    ///< Clear the attachment.
    DontCare, ///< Contents may be discarded.
};

/**
 * @brief Store operation applied to an attachment at the end of rendering.
 */
enum class AttachmentStoreOp {
    Store,    ///< Keep the rendered contents.
    DontCare, ///< Contents may be discarded.
};

/**
 * @brief A single render attachment bound during a rendering scope.
 */
struct RenderImage {
    SnowEngine::Image *Image{nullptr};   ///< The attachment image.
    SnowEngine::ClearValue ClearValue{}; ///< Clear value when LoadOp is Clear.
    u32 MipLevel{0};                     ///< Target mip level.
    u32 ArrayLayer{0};                   ///< Target array layer.
    AttachmentLoadOp LoadOp{AttachmentLoadOp::Clear};    ///< Load operation.
    AttachmentStoreOp StoreOp{AttachmentStoreOp::Store}; ///< Store operation.
    SnowEngine::Image *ResolveImage{nullptr}; ///< Multisample resolve target.
};

/**
 * @brief Set of color, depth, and stencil targets for a rendering scope.
 */
struct RenderTargets {
    std::vector<RenderImage> ColorTargets{}; ///< Color attachments.
    RenderImage DepthTarget{};               ///< Depth attachment.
    RenderImage StencilTarget{};             ///< Stencil attachment.
};

/**
 * @brief Parameters of a non-indexed indirect draw command.
 */
struct DrawIndirectCommand {
    u32 VertexCount{0};   ///< Number of vertices to draw.
    u32 InstanceCount{1}; ///< Number of instances to draw.
    u32 FirstVertex{0};   ///< Index of the first vertex.
    u32 FirstInstance{0}; ///< Index of the first instance.
};

/**
 * @brief Parameters of an indexed indirect draw command.
 */
struct DrawIndexedIndirectCommand {
    u32 IndexCount{0};    ///< Number of indices to draw.
    u32 InstanceCount{1}; ///< Number of instances to draw.
    u32 FirstIndex{0};    ///< Index of the first index.
    i32 VertexOffset{0};  ///< Offset added to each index.
    u32 FirstInstance{0}; ///< Index of the first instance.
};

/**
 * @brief Parameters of a mesh task indirect dispatch command.
 */
struct MeshTasksIndirectCommand {
    u32 GroupCountX{1}; ///< Number of thread groups along X.
    u32 GroupCountY{1}; ///< Number of thread groups along Y.
    u32 GroupCountZ{1}; ///< Number of thread groups along Z.
};
} // namespace SnowEngine
