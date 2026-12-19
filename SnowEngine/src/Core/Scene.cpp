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
    return Entity(entityHandle, &mRegistry);
}

Entity Scene::FindEntityByUUID(u64 uuid) const {
    auto it = mUuidMap.find(uuid);
    if (it == mUuidMap.end() || !mRegistry.valid(it->second)) {
        return Entity{};
    }
    return Entity(it->second, const_cast<entt::registry *>(&mRegistry));
}

b8 Scene::IsAncestorOf(Entity candidateAncestor, Entity node) const {
    Entity curr = node;
    u32 guard = 0;
    while (curr.IsValid() && guard++ < 4096) {
        if (curr == candidateAncestor) {
            return true;
        }
        const auto *rel =
            mRegistry.try_get<RelationshipComponent>(curr.GetHandle());

        if (!rel || !rel->Parent.has_value()) {
            return false;
        }
        curr = rel->Parent.value();
    }
    return false;
}

void Scene::UnlinkFromParent(Entity child) {
    auto *childRel =
        mRegistry.try_get<RelationshipComponent>(child.GetHandle());
    if (!childRel) {
        return;
    }

    const auto parentHandle = childRel->Parent;
    const auto prevSib = childRel->PrevSibling;
    const auto nextSib = childRel->NextSibling;

    if (parentHandle && parentHandle->IsValid()) {
        if (auto *parentRel = mRegistry.try_get<RelationshipComponent>(
                parentHandle->GetHandle())) {
            if (parentRel->FirstChild == child) {
                parentRel->FirstChild = nextSib;
            }
        }
    }

    if (prevSib && prevSib->IsValid()) {
        if (auto *prevRel = mRegistry.try_get<RelationshipComponent>(
                prevSib->GetHandle())) {
            prevRel->NextSibling = nextSib;
        }
    }
    if (nextSib && nextSib->IsValid()) {
        if (auto *nextRel = mRegistry.try_get<RelationshipComponent>(
                nextSib->GetHandle())) {
            nextRel->PrevSibling = prevSib;
        }
    }

    childRel->Parent = std::nullopt;
    childRel->PrevSibling = std::nullopt;
    childRel->NextSibling = std::nullopt;
}

b8 Scene::SetParent(Entity child, Entity parent) {
    if (!child.IsValid()) {
        return false;
    }
    if (parent.GetHandle() == entt::null) {
        UnlinkFromParent(child);
        return true;
    }
    if (!parent.IsValid() || child == parent) {
        return false;
    }
    if (IsAncestorOf(child, parent)) {
        return false;
    }

    UnlinkFromParent(child);

    auto &childRel =
        mRegistry.get_or_emplace<RelationshipComponent>(child.GetHandle());
    auto &parentRel =
        mRegistry.get_or_emplace<RelationshipComponent>(parent.GetHandle());

    childRel.Parent = parent;
    childRel.PrevSibling = std::nullopt;
    childRel.NextSibling = parentRel.FirstChild;

    if (parentRel.FirstChild && parentRel.FirstChild->IsValid()) {
        auto &oldFirstRel = mRegistry.get_or_emplace<RelationshipComponent>(
            parentRel.FirstChild->GetHandle());
        oldFirstRel.PrevSibling = child;
    }
    parentRel.FirstChild = child;
    return true;
}

void Scene::Unparent(Entity child) {
    if (child.IsValid()) {
        UnlinkFromParent(child);
    }
}

void Scene::RemoveEntity(Entity entity, b8 destroyChildren) {
    const entt::entity handle = entity.GetHandle();
    if (!mRegistry.valid(handle)) {
        return;
    }

    // Collect children first because destroying/unlinking mutates sibling
    // links.
    std::vector<Entity> children;
    if (const auto *rel = mRegistry.try_get<RelationshipComponent>(handle)) {
        if (rel->FirstChild) {
            Entity curr = *rel->FirstChild;
            u32 guard = 0;
            while (curr.IsValid() && guard++ < 65536) {
                children.push_back(curr);
                const auto *cRel =
                    mRegistry.try_get<RelationshipComponent>(curr.GetHandle());
                curr =
                    (cRel && cRel->NextSibling) ? *cRel->NextSibling : Entity{};
            }
        }
    }

    UnlinkFromParent(entity);

    for (Entity child : children) {
        if (!child.IsValid()) {
            continue;
        }
        if (destroyChildren) {
            RemoveEntity(child, true);
        } else {
            UnlinkFromParent(child);
        }
    }

    if (const auto *uuid = mRegistry.try_get<UUIDComponent>(handle)) {
        mUuidMap.erase(uuid->Id);
    }

    mRegistry.destroy(handle);
}

std::shared_ptr<Scene> Scene::Clone() const {
    auto cloned = std::make_shared<Scene>();

    std::unordered_map<entt::entity, Entity> handleMap;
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
            handleMap.emplace(srcHandle, dst);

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
    for (const auto &[srcHandle, dstEntity] : handleMap) {
        const auto *rel = mRegistry.try_get<RelationshipComponent>(srcHandle);
        if (!rel || !rel->Parent) {
            continue;
        }
        auto parentIt = handleMap.find(rel->Parent->GetHandle());
        if (parentIt != handleMap.end()) {
            cloned->SetParent(dstEntity, parentIt->second);
        }
    }

    return cloned;
}
} // namespace SnowEngine
