#include "Model.h"

namespace SnowEngine {

void Model::Draw(std::shared_ptr<CommandBuffer> commandBuffer) const {
    for (u32 i = 0; i < mMeshes.size(); i++) {
        mMaterials[i]->Bind(commandBuffer);
        mMeshes[i]->Draw(commandBuffer);
    }

    for (const auto &child : mChildren) {
        child->Draw(commandBuffer);
    }
}
} // namespace SnowEngine