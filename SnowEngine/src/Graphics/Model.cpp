#include "Model.h"

namespace SnowEngine {

void Model::Draw(VkCommandBuffer *commandBuffer) const {
    for (size_t i = 0; i < mMeshes.size(); i++) {
        mMaterials[i]->Bind(commandBuffer);
        mMeshes[i]->Draw(commandBuffer);
    }

    for (const std::unique_ptr<Model> &child : mChildren) {
        child->Draw(commandBuffer);
    }
}
} // namespace SnowEngine