#include "Model.h"

namespace SnowEngine {
Asset<Model> ModelVisitor::FindNode(const Asset<Model> &model,
                                    const std::string &nodePath) {
    if (!model.IsValid()) {
        return Asset<Model>();
    }
    if (model->NodePath() == nodePath) {
        return model;
    }
    for (const auto &child : model->Children()) {
        Asset<Model> result = FindNode(child, nodePath);
        if (result.IsValid()) {
            return result;
        }
    }
    return Asset<Model>();
}
} // namespace SnowEngine
