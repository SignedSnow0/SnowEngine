#pragma once

#include <memory>
#include <string>
#include <vector>

#include "Core/AssetPool.hpp"
#include "Core/Types.h"

namespace SnowEngine {
class Mesh;
class Material;

class Model {
public:
    std::vector<Asset<Mesh>> &Meshes() { return mMeshes; }
    const std::vector<Asset<Mesh>> &Meshes() const { return mMeshes; }
    std::vector<Asset<Material>> &Materials() { return mMaterials; }
    const std::vector<Asset<Material>> &Materials() const { return mMaterials; }
    std::vector<Asset<Model>> &Children() { return mChildren; }
    const std::vector<Asset<Model>> &Children() const { return mChildren; }

    const std::string &ManifestPath() const { return mManifestPath; }
    const std::string &SourcePath() const { return mSourcePath; }
    const std::string &NodePath() const { return mNodePath; }
    const std::string &Name() const { return mName; }
    b8 IsLegacy() const { return mManifestPath.empty(); }
    b8 IsShell() const { return mIsShell; }

private:
    Model() = default;

    std::vector<Asset<Mesh>> mMeshes;
    std::vector<Asset<Material>> mMaterials;

    std::vector<Asset<Model>> mChildren;

    std::string mManifestPath;
    std::string mSourcePath;
    std::string mNodePath;
    std::string mName;
    b8 mIsShell{false};

    friend class AssetLoader;
};

class ModelVisitor {
public:
    template <typename T, typename Func>
    static std::vector<T> TraverseModel(const Asset<Model> &model,
                                        Func &&func) {
        std::vector<T> result = func(model);

        for (const auto &child : model->Children()) {
            auto childResult = TraverseModel<T>(child, func);
            result.insert(result.end(), childResult.begin(),
                          childResult.end());
        }
        return result;
    }

    /** Finds a node by its manifest node path (e.g. "Root/Chair"). */
    static Asset<Model> FindNode(const Asset<Model> &model,
                                 const std::string &nodePath);
};
} // namespace SnowEngine
