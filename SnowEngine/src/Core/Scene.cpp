#include "Scene.h"

#include <random>
#include <vector>

#include "Core/Components.h"

namespace SnowEngine {
u64 Scene::GenerateUUID() {
    static thread_local std::mt19937_64 rng{std::random_device{}()};
    static thread_local std::uniform_int_distribution<u64> dist(
        1, std::numeric_limits<u64>::max());
    return dist(rng);
}

Entity Scene::CreateEntity() { return CreateEntityWithUUID(GenerateUUID()); }

Entity Scene::CreateEntityWithUUID(u64 uuid) {
    if (uuid == 0 || mUuidMap.contains(uuid)) {
        do {
            uuid = GenerateUUID();
        } while (mUuidMap.contains(uuid));
    }

    entt::entity entityHandle = mRegistry.create();
    mRegistry.emplace<UUIDComponent>(entityHandle, UUIDComponent{.Id = uuid});
    mUuidMap[uuid] = entityHandle;
    return Entity(entityHandle, mRegistry);
}

entt::entity Scene::FindEntityByUUID(u64 uuid) const {
    auto it = mUuidMap.find(uuid);
    if (it == mUuidMap.end() || !mRegistry.valid(it->second)) {
        return entt::null;
    }
    return it->second;
}

b8 Scene::IsAncestorOf(entt::entity candidateAncestor,
                       entt::entity node) const {
    if (candidateAncestor == entt::null || node == entt::null) {
        return false;
    }
    entt::entity curr = node;
    u32 guard = 0;
    while (curr != entt::null && mRegistry.valid(curr) && guard++ < 4096) {
        if (curr == candidateAncestor) {
            return true;
        }
        const auto *rel = mRegistry.try_get<RelationshipComponent>(curr);
        curr = rel ? rel->Parent : entt::null;
    }
    return false;
}

void Scene::UnlinkFromParent(entt::entity childHandle) {
    auto *childRel = mRegistry.try_get<RelationshipComponent>(childHandle);
    if (!childRel) {
        return;
    }

    const entt::entity parentHandle = childRel->Parent;
    const entt::entity prevSib = childRel->PrevSibling;
    const entt::entity nextSib = childRel->NextSibling;

    if (parentHandle != entt::null && mRegistry.valid(parentHandle)) {
        if (auto *parentRel =
                mRegistry.try_get<RelationshipComponent>(parentHandle)) {
            if (parentRel->FirstChild == childHandle) {
                parentRel->FirstChild = nextSib;
            }
        }
    }

    if (prevSib != entt::null && mRegistry.valid(prevSib)) {
        if (auto *prevRel = mRegistry.try_get<RelationshipComponent>(prevSib)) {
            prevRel->NextSibling = nextSib;
        }
    }
    if (nextSib != entt::null && mRegistry.valid(nextSib)) {
        if (auto *nextRel = mRegistry.try_get<RelationshipComponent>(nextSib)) {
            nextRel->PrevSibling = prevSib;
        }
    }

    childRel->Parent = entt::null;
    childRel->PrevSibling = entt::null;
    childRel->NextSibling = entt::null;
}

b8 Scene::SetParent(Entity child, Entity parent) {
    const entt::entity childHandle = child.mHandle;
    const entt::entity parentHandle = parent.mHandle;

    if (!mRegistry.valid(childHandle)) {
        return false;
    }
    if (parentHandle == entt::null) {
        UnlinkFromParent(childHandle);
        return true;
    }
    if (!mRegistry.valid(parentHandle) || childHandle == parentHandle) {
        return false;
    }
    if (IsAncestorOf(childHandle, parentHandle)) {
        return false;
    }

    UnlinkFromParent(childHandle);

    auto &childRel = mRegistry.get_or_emplace<RelationshipComponent>(childHandle);
    auto &parentRel =
        mRegistry.get_or_emplace<RelationshipComponent>(parentHandle);

    childRel.Parent = parentHandle;
    childRel.PrevSibling = entt::null;
    childRel.NextSibling = parentRel.FirstChild;

    if (parentRel.FirstChild != entt::null &&
        mRegistry.valid(parentRel.FirstChild)) {
        auto &oldFirstRel =
            mRegistry.get_or_emplace<RelationshipComponent>(parentRel.FirstChild);
        oldFirstRel.PrevSibling = childHandle;
    }
    parentRel.FirstChild = childHandle;
    return true;
}

void Scene::Unparent(Entity child) {
    if (mRegistry.valid(child.mHandle)) {
        UnlinkFromParent(child.mHandle);
    }
}

void Scene::RemoveEntity(Entity entity, b8 destroyChildren) {
    const entt::entity handle = entity.mHandle;
    if (!mRegistry.valid(handle)) {
        return;
    }

    // Collect children first because destroying/unlinking mutates sibling links.
    std::vector<entt::entity> children;
    if (const auto *rel = mRegistry.try_get<RelationshipComponent>(handle)) {
        entt::entity curr = rel->FirstChild;
        u32 guard = 0;
        while (curr != entt::null && mRegistry.valid(curr) && guard++ < 65536) {
            children.push_back(curr);
            const auto *cRel = mRegistry.try_get<RelationshipComponent>(curr);
            curr = cRel ? cRel->NextSibling : entt::null;
        }
    }

    UnlinkFromParent(handle);

    for (entt::entity childHandle : children) {
        if (!mRegistry.valid(childHandle)) {
            continue;
        }
        if (destroyChildren) {
            RemoveEntity(Entity(childHandle, mRegistry), true);
        } else {
            UnlinkFromParent(childHandle);
        }
    }

    if (const auto *uuid = mRegistry.try_get<UUIDComponent>(handle)) {
        mUuidMap.erase(uuid->Id);
    }

    mRegistry.destroy(handle);
}

std::shared_ptr<Scene> Scene::Clone() const {
    auto cloned = std::make_shared<Scene>();

    std::unordered_map<entt::entity, entt::entity> handleMap;
    if (const auto *entityStorage = mRegistry.storage<entt::entity>()) {
        for (auto srcHandle : *entityStorage) {
            if (!mRegistry.valid(srcHandle)) {
                continue;
            }
            u64 uuid = 0;
            if (const auto *u = mRegistry.try_get<UUIDComponent>(srcHandle)) {
                uuid = u->Id;
            }
            Entity dst = cloned->CreateEntityWithUUID(uuid);
            handleMap[srcHandle] = dst.GetHandle();

            if (const auto *tag = mRegistry.try_get<TagComponent>(srcHandle)) {
                dst.AddComponent<TagComponent>(*tag);
            }
            if (const auto *tf =
                    mRegistry.try_get<TransformComponent>(srcHandle)) {
                dst.AddComponent<TransformComponent>(*tf);
            }
            if (const auto *wtf =
                    mRegistry.try_get<WorldTransformComponent>(srcHandle)) {
                dst.AddComponent<WorldTransformComponent>(*wtf);
            }
            if (const auto *mc = mRegistry.try_get<ModelComponent>(srcHandle)) {
                dst.AddComponent<ModelComponent>(*mc);
            }
            if (const auto *dl =
                    mRegistry.try_get<DirectionalLightComponent>(srcHandle)) {
                auto &dstDl = dst.AddComponent<DirectionalLightComponent>();
                dstDl.Light = dl->Light;
            }
            if (const auto *pl =
                    mRegistry.try_get<PointLightComponent>(srcHandle)) {
                auto &dstPl = dst.AddComponent<PointLightComponent>();
                dstPl.Light = pl->Light;
            }
            if (const auto *sl =
                    mRegistry.try_get<SpotLightComponent>(srcHandle)) {
                auto &dstSl = dst.AddComponent<SpotLightComponent>();
                dstSl.Light = sl->Light;
            }
        }
    }

    // Reconstruct parent-child hierarchy with remapped handles.
    for (const auto &[srcHandle, dstHandle] : handleMap) {
        const auto *rel = mRegistry.try_get<RelationshipComponent>(srcHandle);
        if (!rel || rel->Parent == entt::null) {
            continue;
        }
        auto parentIt = handleMap.find(rel->Parent);
        if (parentIt != handleMap.end()) {
            cloned->SetParent(cloned->GetEntity(dstHandle),
                              cloned->GetEntity(parentIt->second));
        }
    }

    return cloned;
}
} // namespace SnowEngine
