#include "Mesh.h"

#include <meshoptimizer.h>

#include "Core/Application.h"

#include "RHI/VkBuffers.h"
#include "RHI/VkCore.h"

namespace SnowEngine {

struct MeshletData {
    std::vector<Meshlet> meshlets;
    std::vector<MeshletBound> bounds;
    std::vector<u32> vertices;
    std::vector<u8> triangles;
};

MeshletData OptimizeMesh(Vertex *vertices, u32 vertexCount, u32 *indices,
                         u32 indexCount) {
    static constexpr u32 MAX_VERTICES = 64;
    static constexpr u32 MAX_TRIANGLES = 124;
    static constexpr f32 CONE_WEIGHT = 0.0f;

    u64 maxMeshlets =
        meshopt_buildMeshletsBound(indexCount, MAX_VERTICES, MAX_TRIANGLES);
    std::vector<meshopt_Meshlet> meshlets(maxMeshlets);
    std::vector<u32> meshletVertices(indexCount * MAX_VERTICES);
    std::vector<u8> meshletTriangles(indexCount * MAX_TRIANGLES * 3);

    u64 meshletCount = meshopt_buildMeshlets(
        meshlets.data(), meshletVertices.data(), meshletTriangles.data(),
        indices, indexCount, glm::value_ptr(vertices[0].Position), vertexCount,
        sizeof(Vertex), MAX_VERTICES, MAX_TRIANGLES, CONE_WEIGHT);

    MeshletData result;
    result.meshlets.resize(meshletCount);
    result.bounds.resize(meshletCount);
    for (u32 i = 0; i < meshletCount; i++) {
        result.meshlets[i] = Meshlet{
            .vertexOffset = meshlets[i].vertex_offset,
            .triangleOffset = meshlets[i].triangle_offset,
            .vertexCount = meshlets[i].vertex_count,
            .triangleCount = meshlets[i].triangle_count,
        };

        meshopt_Bounds bounds = meshopt_computeMeshletBounds(
            &meshletVertices[meshlets[i].vertex_offset],
            &meshletTriangles[meshlets[i].triangle_offset],
            meshlets[i].triangle_count, glm::value_ptr(vertices[0].Position),
            vertexCount, sizeof(Vertex));

        result.bounds[i] = MeshletBound{
            .center =
                vec3(bounds.center[0], bounds.center[1], bounds.center[2]),
            .radius = bounds.radius,
        };
    }

    if (meshletCount > 0) {
        const meshopt_Meshlet &last = meshlets[meshletCount - 1];

        u32 totalVertices = last.vertex_offset + last.vertex_count;
        result.vertices.assign(meshletVertices.begin(),
                               meshletVertices.begin() + totalVertices);

        u32 totalTriangleIndices =
            last.triangle_offset + last.triangle_count * 3;

        u32 alignedTriangleBytes = (totalTriangleIndices + 3) & ~3;

        result.triangles.assign(meshletTriangles.begin(),
                                meshletTriangles.begin() +
                                    alignedTriangleBytes);
    }

    return result;
}

std::array<vec4, 6> GetFrustumPlanes(const std::shared_ptr<ICamera> &camera) {
    std::array<vec4, 6> planes;

    mat4 view = camera->GetViewMatrix();
    mat4 projection = camera->GetProjectionMatrix();

    mat4 viewProjection = projection * view;
    mat4 transposed = glm::transpose(viewProjection);

    planes[0] = transposed[3] + transposed[0]; // Left
    planes[1] = transposed[3] - transposed[0]; // Right
    planes[2] = transposed[3] + transposed[1]; // Bottom
    planes[3] = transposed[3] - transposed[1]; // Top
    planes[4] = transposed[2];                 // Near
    planes[5] = transposed[3] - transposed[2]; // Far

    for (u32 i = 0; i < 6; i++) {
        f32 length = glm::length(vec3(planes[i]));
        if (length > 0.0f) {
            planes[i] /= length;
        }
    }

    return planes;
}

// Mesh::Mesh(const Vertex *vertices, u32 vertexCount) {
//     auto vkCore = Application::Get()->GetGraphicsCore();
//
//     mVertexBuffer =
//         std::make_shared<Vulkan::VkVertexBuffer>(vkCore, vertices,
//         vertexCount);
// }

Mesh::Mesh(const Vertex *vertices, u32 vertexCount, const u32 *indices,
           u32 indexCount, const Pipeline *pipeline) {
    auto vkCore = Application::Get()->GetGraphicsCore();

    MeshletData meshletData =
        OptimizeMesh(const_cast<Vertex *>(vertices), vertexCount,
                     const_cast<u32 *>(indices), indexCount);

    mVertexBuffer = std::shared_ptr<StorageBuffer<Vertex>>(
        StorageBuffer<Vertex>::Create(vertices, vertexCount));

    mMeshletBuffer =
        std::shared_ptr<StorageBuffer<Meshlet>>(StorageBuffer<Meshlet>::Create(
            meshletData.meshlets.data(),
            static_cast<u32>(meshletData.meshlets.size())));

    mMeshletVertexBuffer =
        std::shared_ptr<StorageBuffer<u32>>(StorageBuffer<u32>::Create(
            meshletData.vertices.data(),
            static_cast<u32>(meshletData.vertices.size())));

    mMeshletTriangleBuffer =
        std::shared_ptr<StorageBuffer<u8>>(StorageBuffer<u8>::Create(
            meshletData.triangles.data(),
            static_cast<u32>(meshletData.triangles.size())));

    mMeshletBoundsBuffer = std::shared_ptr<StorageBuffer<MeshletBound>>(
        StorageBuffer<MeshletBound>::Create(
            meshletData.bounds.data(),
            static_cast<u32>(meshletData.bounds.size())));

    // mVertexBuffer =
    //     std::make_shared<Vulkan::VkVertexBuffer>(vkCore, vertices,
    //     vertexCount);
    // mIndexBuffer =
    //     std::make_shared<Vulkan::VkIndexBuffer>(vkCore, indices,
    //     indexCount);

    u32 imageCount = Application::Get()->GetSurface()->GetImageCount();

    mMeshDescriptorSet = std::shared_ptr<DescriptorSet>(
        DescriptorSet::Create(pipeline, 2, imageCount));

    mTaskCameraUniforms.resize(imageCount);
    for (u32 i = 0; i < imageCount; i++) {
        mMeshDescriptorSet->BindStorageBuffer("VertexBuffer",
                                              mVertexBuffer.get(), i);
        mMeshDescriptorSet->BindStorageBuffer("MeshletBuffer",
                                              mMeshletBuffer.get(), i);
        mMeshDescriptorSet->BindStorageBuffer("MeshletVertices",
                                              mMeshletVertexBuffer.get(), i);
        mMeshDescriptorSet->BindStorageBuffer("MeshletTriangles",
                                              mMeshletTriangleBuffer.get(), i);

        mMeshDescriptorSet->BindStorageBuffer("MeshletBoundsBuffer",
                                              mMeshletBoundsBuffer.get(), i);

        mTaskCameraUniforms[i] = std::shared_ptr<UniformBuffer<TaskCameraData>>(
            UniformBuffer<TaskCameraData>::Create());

        mMeshDescriptorSet->BindUniformBuffer("CameraMesh",
                                              mTaskCameraUniforms[i].get(), i);
    }
}

void Mesh::Bind(std::shared_ptr<CommandBuffer> commandBuffer,
                const Asset<Pipeline> &pipeline,
                const std::shared_ptr<ICamera> &camera) const {
    // mVertexBuffer->Bind(commandBuffer);
    // if (mIndexBuffer) {
    //     mIndexBuffer->Bind(commandBuffer);
    // }

    std::array<vec4, 6> frustumPlanes = GetFrustumPlanes(camera);
    TaskCameraData data = {.view = camera->GetViewMatrix(),
                           .projection = camera->GetProjectionMatrix(),
                           .frustumPlanes = frustumPlanes};

    mTaskCameraUniforms[commandBuffer->GetCurrentFrameIndex()]->Update(&data);

    pipeline->BindDescriptorSet(commandBuffer, mMeshDescriptorSet, 0);
}

void Mesh::Draw(std::shared_ptr<CommandBuffer> commandBuffer,
                const Asset<Pipeline> &pipeline) const {
    // if (mIndexBuffer) {
    //     mIndexBuffer->DrawIndexed(commandBuffer);
    // } else {
    //     mVertexBuffer->Draw(commandBuffer);
    // }

    pipeline->DrawMeshTasks(commandBuffer,
                            uvec3(mMeshletBuffer->GetCapacity(), 1, 1));
}
} // namespace SnowEngine