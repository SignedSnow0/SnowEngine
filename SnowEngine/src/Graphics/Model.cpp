#include "Model.h"

namespace SnowEngine {
Model::~Model() {
    for (Mesh *mesh : mMeshes) {
        delete mesh;
    }

    for (Material *material : mMaterials) {
        delete material;
    }

    for (Model *child : mChildren) {
        delete child;
    }
}

void Model::Draw(VkCommandBuffer *commandBuffer) const {
    for (size_t i = 0; i < mMeshes.size(); i++) {
        Material *material = mMaterials[i];
        Mesh *mesh = mMeshes[i];

        material->Bind(commandBuffer);
        mesh->Draw(commandBuffer);
    }

    for (Model *child : mChildren) {
        child->Draw(commandBuffer);
    }
}
} // namespace SnowEngine