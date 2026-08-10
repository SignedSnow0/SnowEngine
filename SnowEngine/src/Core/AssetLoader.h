#pragma once

#include <cstdint>
#include <string>

#include "Graphics/Model.h"

class aiNode;
struct aiScene;
class aiMesh;

namespace SnowEngine {
class AssetLoader {
public:
    AssetLoader() = delete;

    static std::shared_ptr<Model> LoadModel(const std::string &path);

private:
    static Model *ProcessNode(aiNode *node, const aiScene *scene);
    static std::shared_ptr<Mesh> ProcessMesh(aiMesh *mesh,
                                             const aiScene *scene);
};
} // namespace SnowEngine