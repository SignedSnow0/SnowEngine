#include "Core/TransformPropagationSystem.h"

#include <cmath>
#include <vector>

#include "Core/Application.h"
#include "Core/Components.h"
#include "Core/JobSystem.h"
#include "Core/Scene.h"

namespace SnowEngine {
namespace {
constexpr u32 kMaxHierarchyDepth = 512;
constexpr u32 kParallelRootThreshold = 64;
constexpr u32 kParallelRootBatchSize = 32;

// Disjoint subtree propagation: only reads stable component storage and writes
// WorldTransformComponent belonging to nodes in this root's subtree. Safe to
// execute concurrently across independent roots once all
// WorldTransformComponents have been emplaced on the main thread.
void PropagateSubtree(entt::registry &registry, entt::entity handle,
                      const mat4 &parentWorld, u32 depth) {
    if (handle == entt::null || !registry.valid(handle) ||
        depth >= kMaxHierarchyDepth) {
        return;
    }

    mat4 currentWorld = parentWorld;
    if (const auto *tf = registry.try_get<TransformComponent>(handle)) {
        if (auto *wtf = registry.try_get<WorldTransformComponent>(handle)) {
            const mat4 newWorld = parentWorld * tf->LocalMatrix();
            const b8 changed = !wtf->HasPrevious || (newWorld != wtf->Current);

            wtf->Previous = wtf->HasPrevious ? wtf->Current : newWorld;
            wtf->Current = newWorld;
            wtf->HasPrevious = true;

            if (changed || wtf->Version == 0) {
                const f32 det = glm::determinant(mat3(newWorld));
                wtf->InverseTranspose =
                    std::abs(det) > 1e-12f
                        ? glm::transpose(glm::inverse(newWorld))
                        : mat4(1.0f);
                wtf->Version++;
            }
            currentWorld = newWorld;
        }
    }

    if (const auto *rel = registry.try_get<RelationshipComponent>(handle)) {
        entt::entity child =
            rel->FirstChild
                ? static_cast<entt::entity>(rel->FirstChild->GetId())
                : entt::null;
        u32 siblingGuard = 0;
        while (child != entt::null && registry.valid(child) &&
               siblingGuard++ < 65536) {
            PropagateSubtree(registry, child, currentWorld, depth + 1);
            const auto *childRel =
                registry.try_get<RelationshipComponent>(child);
            child =
                (childRel && childRel->NextSibling)
                    ? static_cast<entt::entity>(childRel->NextSibling->GetId())
                    : entt::null;
        }
    }
}
} // namespace

void TransformPropagationSystem::OnPostUpdate(const StepContext &ctx) {
    if (!ctx.ActiveScene) {
        return;
    }
    Propagate(*ctx.ActiveScene);
}

void TransformPropagationSystem::Propagate(Scene &scene) {
    entt::registry &registry = scene.GetRegistry();

    // Ensure every TransformComponent has a WorldTransformComponent on the
    // main thread before any worker threads traverse the registry.
    std::vector<entt::entity> roots;
    auto tfView = registry.view<TransformComponent>();
    roots.reserve(tfView.size());

    for (entt::entity handle : tfView) {
        (void)registry.get_or_emplace<WorldTransformComponent>(handle);
        const auto *rel = registry.try_get<RelationshipComponent>(handle);
        if (!rel || !rel->Parent || !rel->Parent->IsValid()) {
            roots.push_back(handle);
        }
    }

    // Also handle any root entity that has children with transforms even if
    // the root itself does not have a TransformComponent.
    auto relView = registry.view<RelationshipComponent>();
    for (entt::entity handle : relView) {
        if (registry.all_of<TransformComponent>(handle)) {
            continue;
        }
        const auto &rel = relView.get<RelationshipComponent>(handle);
        if (!rel.Parent || !rel.Parent->IsValid()) {
            roots.push_back(handle);
        }
    }

    const mat4 identity(1.0f);
    const auto &app = Application::Get();
    JobSystem *jobs = app ? app->GetJobSystem() : nullptr;

    if (jobs && roots.size() >= kParallelRootThreshold) {
        JobHandle done = jobs->ParallelFor(
            static_cast<u32>(roots.size()), kParallelRootBatchSize,
            [&registry, &roots, identity](u32 begin, u32 end) {
                for (u32 i = begin; i < end; ++i) {
                    PropagateSubtree(registry, roots[i], identity, 0);
                }
            });
        done.Wait();
    } else {
        for (entt::entity root : roots) {
            PropagateSubtree(registry, root, identity, 0);
        }
    }
}
} // namespace SnowEngine
