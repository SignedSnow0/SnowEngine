#include "Scene.h"

namespace SnowEngine {
Entity Scene::CreateEntity() {
    entt::entity entityHandle = mRegistry.create();
    return Entity(entityHandle, mRegistry);
}

void Scene::RemoveEntity(Entity entity) { mRegistry.destroy(entity.mHandle); }
} // namespace SnowEngine