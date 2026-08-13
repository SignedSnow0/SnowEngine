#pragma once

#include <cstdint>
#include <memory>
#include <mutex>
#include <unordered_map>

#include "Graphics/Texture.h"
#include "Logger.h"

namespace SnowEngine {
template <typename TAsset> class AssetPool;

template <typename TAsset> class Asset {
public:
    explicit Asset() : mId(0), mAsset(nullptr) {}

    bool IsValid() const { return mId != 0; }
    TAsset *Get() { return mAsset.get(); }
    const TAsset *Get() const { return mAsset.get(); }
    uint64_t GetId() const { return mId; }

    bool operator==(const Asset<TAsset> &other) const {
        if (!IsValid() || !other.IsValid()) {
            return false;
        }

        return mId == other.mId;
    }

    TAsset *operator->() { return mAsset.get(); }
    const TAsset *operator->() const { return mAsset.get(); }

    TAsset &operator*() { return *mAsset; }
    const TAsset &operator*() const { return *mAsset; }

    uint64_t operator()() const { return mId; }

private:
    Asset(uint64_t id, std::shared_ptr<TAsset> asset)
        : mId(id), mAsset(asset) {}

    uint64_t mId{0};
    std::shared_ptr<TAsset> mAsset;

    friend class AssetPool<TAsset>;
};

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

    bool Contains(const std::string &key) {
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
        std::lock_guard<std::mutex> lock(mMutex);

        mAssets[key] = asset;
        return Asset<TAsset>(std::hash<std::string>{}(key), asset);
    }

private:
    std::unordered_map<std::string, std::weak_ptr<TAsset>> mAssets;

    std::mutex mMutex;
};
} // namespace SnowEngine