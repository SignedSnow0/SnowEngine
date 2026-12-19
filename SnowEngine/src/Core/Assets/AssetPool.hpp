#pragma once

#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

#include "Core/Types.h"

namespace SnowEngine {
template <typename TAsset> class AssetPool;

/**
 * @brief An asset is an atomic reference counted container to a resource with
 * an id. It is used with an AssetPool to reutilize already present assets and
 * avoid creating multiple copies of the same resource.
 */
template <typename TAsset> class Asset {
public:
    /// Constructs an invalid asset handle.
    explicit Asset() : mId(0), mAsset(nullptr) {}

    /**
     * @brief Checks whether the asset references a live resource.
     *
     * @return b8 True if the asset is valid.
     */
    b8 IsValid() const { return mAsset != nullptr; }
    /**
     * @brief Gets a mutable pointer to the referenced asset.
     *
     * @return TAsset* The asset pointer, or nullptr if invalid.
     */
    TAsset *Get() { return mAsset.get(); }
    /**
     * @brief Gets a const pointer to the referenced asset.
     *
     * @return const TAsset* The asset pointer, or nullptr if invalid.
     */
    const TAsset *Get() const { return mAsset.get(); }
    /**
     * @brief Gets the stable identifier of the asset.
     *
     * @return u64 The asset id.
     */
    u64 GetId() const { return mId; }

    /**
     * @brief Compares two asset handles for equality.
     *
     * @param other The asset to compare with.
     * @return b8 True if both handles reference the same resource.
     */
    b8 operator==(const Asset<TAsset> &other) const {
        if (!IsValid() || !other.IsValid()) {
            return false;
        }

        return mAsset == other.mAsset;
    }

    /**
     * @brief Member access operator.
     *
     * @return TAsset* The referenced asset.
     */
    TAsset *operator->() { return mAsset.get(); }
    /**
     * @brief Const member access operator.
     *
     * @return const TAsset* The referenced asset.
     */
    const TAsset *operator->() const { return mAsset.get(); }

    /**
     * @brief Dereference operator.
     *
     * @return TAsset& The referenced asset.
     */
    TAsset &operator*() { return *mAsset; }
    /**
     * @brief Const dereference operator.
     *
     * @return const TAsset& The referenced asset.
     */
    const TAsset &operator*() const { return *mAsset; }

    /**
     * @brief Returns the asset id, allowing the handle to be used as a key.
     *
     * @return u64 The asset id.
     */
    u64 operator()() const { return mId; }

private:
    Asset(u64 id, std::shared_ptr<TAsset> asset) : mId(id), mAsset(asset) {}

    u64 mId{0};
    std::shared_ptr<TAsset> mAsset;

    friend class AssetPool<TAsset>;
};

/**
 * @brief The AssetPool is a thread-safe container that stores assets added to
 * the pool.
 *
 * The pool does not maintain ownership of the asset. If the asset is not
 * referenced elsewhere, the pool will not contain the item and trying to get
 * it will return an invalid asset.
 */
template <typename TAsset> class AssetPool {
public:
    /**
     * @brief Looks up an asset in the pool by key.
     *
     * @param key The key the asset was added under.
     * @return Asset<TAsset> The asset handle, or an invalid asset if not
     * found or already released.
     */
    Asset<TAsset> Get(const std::string &key) {
        std::lock_guard<std::mutex> lock(mMutex);

        auto it = mAssets.find(key);
        if (it != mAssets.end()) {
            if (auto sharedAsset = it->second.lock()) {
                return Asset<TAsset>(std::hash<std::string>{}(key),
                                     sharedAsset);
            }

            mAssets.erase(it);
        }

        return Asset<TAsset>();
    }

    /**
     * @brief Checks whether a live asset is stored under the given key.
     *
     * @param key The key to look up.
     * @return b8 True if the pool holds a live asset for the key.
     */
    b8 Contains(const std::string &key) {
        std::lock_guard<std::mutex> lock(mMutex);
        auto it = mAssets.find(key);
        if (it != mAssets.end()) {
            if (!it->second.expired()) {
                return true;
            }
            mAssets.erase(it);
        }
        return false;
    }

    /**
     * @brief Adds an asset to the pool, replacing any entry with the same key.
     *
     * @param key The key to store the asset under.
     * @param asset The shared asset to store.
     * @return Asset<TAsset> A handle to the stored asset, or an invalid asset
     * if @p asset is null.
     */
    Asset<TAsset> Add(const std::string &key, std::shared_ptr<TAsset> asset) {
        if (!asset) {
            return Asset<TAsset>();
        }

        std::lock_guard<std::mutex> lock(mMutex);

        mAssets[key] = asset;
        return Asset<TAsset>(std::hash<std::string>{}(key), std::move(asset));
    }

    /**
     * @brief Removes all assets from the pool.
     */
    void Clear() {
        std::lock_guard<std::mutex> lock(mMutex);
        mAssets.clear();
    }

private:
    std::unordered_map<std::string, std::weak_ptr<TAsset>> mAssets;

    std::mutex mMutex;
};
} // namespace SnowEngine

namespace std {
template <typename TAsset> struct hash<SnowEngine::Asset<TAsset>> {
    size_t operator()(const SnowEngine::Asset<TAsset> &asset) const {
        return std::hash<u64>{}(asset.GetId());
    }
};
} // namespace std
