#pragma once

#include <string>
#include <vector>

#include "Core/Assets/AssetPool.hpp"
#include "Core/Types.h"

namespace SnowEngine {
class Mesh;
class Material;

/**
 * @brief Node in a loaded model hierarchy, holding meshes, materials, and
 * child nodes.
 */
class Model {
public:
    /**
     * @brief Gets the meshes of this node (mutable).
     *
     * @return std::vector<Asset<Mesh>>& The mesh list.
     */
    std::vector<Asset<Mesh>> &Meshes() { return mMeshes; }
    /**
     * @brief Gets the meshes of this node.
     *
     * @return const std::vector<Asset<Mesh>>& The mesh list.
     */
    const std::vector<Asset<Mesh>> &Meshes() const { return mMeshes; }
    /**
     * @brief Gets the materials of this node (mutable).
     *
     * @return std::vector<Asset<Material>>& The material list.
     */
    std::vector<Asset<Material>> &Materials() { return mMaterials; }
    /**
     * @brief Gets the materials of this node.
     *
     * @return const std::vector<Asset<Material>>& The material list.
     */
    const std::vector<Asset<Material>> &Materials() const { return mMaterials; }
    /**
     * @brief Gets the child nodes of this node (mutable).
     *
     * @return std::vector<Asset<Model>>& The child node list.
     */
    std::vector<Asset<Model>> &Children() { return mChildren; }
    /**
     * @brief Gets the child nodes of this node.
     *
     * @return const std::vector<Asset<Model>>& The child node list.
     */
    const std::vector<Asset<Model>> &Children() const { return mChildren; }

    /**
     * @brief Gets the manifest path of the model.
     *
     * @return const std::string& The manifest path, empty for legacy models.
     */
    const std::string &ManifestPath() const { return mManifestPath; }
    /**
     * @brief Gets the source file path of the model.
     *
     * @return const std::string& The source model path.
     */
    const std::string &SourcePath() const { return mSourcePath; }
    /**
     * @brief Gets the slash-separated node path within the model hierarchy.
     *
     * @return const std::string& The node path.
     */
    const std::string &NodePath() const { return mNodePath; }
    /**
     * @brief Gets the display name of the node.
     *
     * @return const std::string& The node name.
     */
    const std::string &Name() const { return mName; }
    /**
     * @brief Gets the local transform of the node relative to its parent.
     *
     * @return const mat4& The local transform matrix.
     */
    const mat4 &LocalTransform() const { return mLocalTransform; }
    /**
     * @brief Checks whether the model was loaded without a manifest.
     *
     * @return b8 True if the model is a legacy raw-path model.
     */
    b8 IsLegacy() const { return mManifestPath.empty(); }
    /**
     * @brief Checks whether the model is a shallow shell clone.
     *
     * @return b8 True if the model is a shell.
     */
    b8 IsShell() const { return mIsShell; }

private:
    Model() = default;

    std::vector<Asset<Mesh>> mMeshes;
    std::vector<Asset<Material>> mMaterials;

    std::vector<Asset<Model>> mChildren;

    mat4 mLocalTransform{1.0f};
    std::string mManifestPath;
    std::string mSourcePath;
    std::string mNodePath;
    std::string mName;
    b8 mIsShell{false};

    friend class AssetLoader;
};

/**
 * @brief Utility helpers for recursively visiting model node hierarchies.
 */
class ModelVisitor {
public:
    /**
     * @brief Visits every node in the model hierarchy, depth-first.
     *
     * @tparam Func The visitor callable type, invoked with each node.
     * @param model The root model to traverse.
     * @param func The visitor applied to every node.
     */
    template <typename Func>
    static void ForEachNode(const Asset<Model> &model, Func &&func) {
        if (!model.IsValid()) {
            return;
        }
        func(model);
        for (const auto &child : model->Children()) {
            ForEachNode(child, func);
        }
    }

    /**
     * @brief Visits every node with its accumulated world transform.
     *
     * @tparam Func The visitor callable type, invoked with each node and its
     * world transform.
     * @param model The root model to traverse.
     * @param parentTransform The transform of the parent of @p model.
     * @param func The visitor applied to every node.
     */
    template <typename Func>
    static void ForEachNodeWithTransform(const Asset<Model> &model,
                                         const mat4 &parentTransform,
                                         Func &&func) {
        if (!model.IsValid()) {
            return;
        }
        const mat4 worldTransform = parentTransform * model->LocalTransform();
        func(model, worldTransform);
        for (const auto &child : model->Children()) {
            ForEachNodeWithTransform(child, worldTransform, func);
        }
    }

    /**
     * @brief Traverses the model and collects a value from every node.
     *
     * @tparam T The element type collected from each node.
     * @tparam Func The visitor callable type, returning a range of T per node.
     * @param model The root model to traverse.
     * @param func The visitor applied to every node.
     * @return std::vector<T> The concatenated results of all visitors.
     */
    template <typename T, typename Func>
    static std::vector<T> TraverseModel(const Asset<Model> &model,
                                        Func &&func) {
        std::vector<T> result;
        ForEachNode(model, [&](const Asset<Model> &node) {
            auto nodeResult = func(node);
            result.insert(result.end(),
                          std::make_move_iterator(nodeResult.begin()),
                          std::make_move_iterator(nodeResult.end()));
        });
        return result;
    }

    /** Finds a node by its manifest node path (e.g. "Root/Chair"). */
    static Asset<Model> FindNode(const Asset<Model> &model,
                                 const std::string &nodePath);
};
} // namespace SnowEngine
