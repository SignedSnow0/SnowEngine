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
    explicit Asset() : mId(0), mAsset(nullptr) {}

    b8 IsValid() const { return mAsset != nullptr; }
    TAsset *Get() { return mAsset.get(); }
    const TAsset *Get() const { return mAsset.get(); }
    u64 GetId() const { return mId; }

    b8 operator==(const Asset<TAsset> &other) const {
        if (!IsValid() || !other.IsValid()) {
            return false;
        }

        return mAsset == other.mAsset;
    }

    TAsset *operator->() { return mAsset.get(); }
    const TAsset *operator->() const { return mAsset.get(); }

    TAsset &operator*() { return *mAsset; }
    const TAsset &operator*() const { return *mAsset; }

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

    Asset<TAsset> Add(const std::string &key, std::shared_ptr<TAsset> asset) {
        if (!asset) {
            return Asset<TAsset>();
        }

        std::lock_guard<std::mutex> lock(mMutex);

        mAssets[key] = asset;
        return Asset<TAsset>(std::hash<std::string>{}(key), std::move(asset));
    }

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
