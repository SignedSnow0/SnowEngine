#include "Model.h"

#include "Graphics/Material.h"
#include "Graphics/Mesh.h"

namespace SnowEngine {

void Model::Draw(std::shared_ptr<CommandBuffer> commandBuffer,
                 const Pipeline *pipeline,
                 const std::shared_ptr<ICamera> &camera, b8 bindMeshes,
                 b8 bindMaterials) const {
    for (u32 i = 0; i < mMeshes.size(); i++) {
        if (bindMaterials) {
            mMaterials[i]->Bind(commandBuffer);
        }

        if (bindMeshes) {
            mMeshes[i]->Bind(commandBuffer, pipeline, camera);
        }
        mMeshes[i]->Draw(commandBuffer, pipeline);
    }

    for (const auto &child : mChildren) {
        child->Draw(commandBuffer, pipeline, camera, bindMeshes, bindMaterials);
    }
}
} // namespace SnowEngine