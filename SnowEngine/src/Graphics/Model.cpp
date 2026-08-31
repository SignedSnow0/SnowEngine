#include "Model.h"

namespace SnowEngine {

void Model::Draw(std::shared_ptr<CommandBuffer> commandBuffer, b8 bindMeshes,
                 b8 bindMaterials) const {
    for (u32 i = 0; i < mMeshes.size(); i++) {
        if (bindMaterials) {
            mMaterials[i]->Bind(commandBuffer);
        }

        if (bindMeshes) {
            mMeshes[i]->Bind(commandBuffer);
        }
        mMeshes[i]->Draw(commandBuffer);
    }

    for (const auto &child : mChildren) {
        child->Draw(commandBuffer, bindMeshes, bindMaterials);
    }
}
} // namespace SnowEngine