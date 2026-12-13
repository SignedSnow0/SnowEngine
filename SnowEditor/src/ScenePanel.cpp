#include "ScenePanel.h"

namespace SnowEditor {
void ScenePanel::Render() {
    std::shared_ptr<SnowEngine::Scene> scene =
        SnowEngine::Application::Get()->GetActiveScene();

    if (ImGui::Begin("Scene")) {
        if (ImGui::BeginPopupContextWindow("SceneContextMenu",
                                           ImGuiPopupFlags_MouseButtonRight)) {
            if (ImGui::MenuItem("Add entity")) {
                SnowEngine::Entity newEntity = scene->CreateEntity();
                newEntity.AddComponent<SnowEngine::TagComponent>("New Entity");
                newEntity.AddComponent<SnowEngine::TransformComponent>();
                mSelectedEntity.emplace(newEntity);
            }
            ImGui::EndPopup();
        }

        uint32_t i{0};
        scene->ForEach<SnowEngine::TagComponent>([&](SnowEngine::Entity entity,
                                                     SnowEngine::TagComponent
                                                         &tagComponent) {
            ImGui::PushID(i++);
            if (ImGui::TreeNode(tagComponent.Tag.c_str())) {
                if (ImGui::IsItemClicked()) {
                    mSelectedEntity.emplace(entity);
                }

                if (ImGui::BeginPopupContextItem()) {
                    if (ImGui::BeginMenu("Add Component")) {
                        if (!entity.HasComponent<
                                SnowEngine::TransformComponent>() &&
                            ImGui::MenuItem("Transform Component")) {
                            entity
                                .AddComponent<SnowEngine::TransformComponent>();
                            mSelectedEntity.emplace(entity);
                        }
                        if (!entity
                                 .HasComponent<SnowEngine::ModelComponent>() &&
                            ImGui::MenuItem("Model Component")) {
                            std::string filePath;
                            if (SnowEngine::OpenFileDialog(filePath)) {
                                SnowEngine::Asset<SnowEngine::Model> model =
                                    SnowEngine::AssetLoader::LoadModel(
                                        filePath.c_str());
                                entity.AddComponent<SnowEngine::ModelComponent>(
                                    model, filePath);
                                mSelectedEntity.emplace(entity);
                            }
                        }
                        if (!entity.HasComponent<
                                SnowEngine::DirectionalLightComponent>() &&
                            ImGui::MenuItem("Directional Light Component")) {
                            auto light = SnowEngine::Application::Get()
                                             ->GetGraphicsLayer()
                                             ->GetLightManager()
                                             .AddDirectionalLight(
                                                 SnowEngine::DirectionalLight{});
                            entity.AddComponent<
                                SnowEngine::DirectionalLightComponent>(light);

                            mSelectedEntity.emplace(entity);
                        }
                        if (!entity.HasComponent<
                                SnowEngine::PointLightComponent>() &&
                            ImGui::MenuItem("Point Light Component")) {
                            auto light = SnowEngine::Application::Get()
                                             ->GetGraphicsLayer()
                                             ->GetLightManager()
                                             .AddPointLight(
                                                 SnowEngine::PointLight{});
                            entity
                                .AddComponent<SnowEngine::PointLightComponent>(
                                    light);
                            mSelectedEntity.emplace(entity);
                        }
                        if (!entity.HasComponent<
                                SnowEngine::SpotLightComponent>() &&
                            ImGui::MenuItem("Spot Light Component")) {
                            auto light = SnowEngine::Application::Get()
                                             ->GetGraphicsLayer()
                                             ->GetLightManager()
                                             .AddSpotLight(
                                                 SnowEngine::SpotLight{});
                            entity.AddComponent<SnowEngine::SpotLightComponent>(
                                light);
                            mSelectedEntity.emplace(entity);
                        }
                        ImGui::EndMenu();
                    }
                    if (ImGui::MenuItem("Delete Entity")) {
                        scene->RemoveEntity(entity);
                        if (mSelectedEntity == entity) {
                            mSelectedEntity.reset();
                        }
                    }
                    ImGui::EndPopup();
                }
                ImGui::TreePop();
            }
            ImGui::PopID();
        });
    }
    ImGui::End();
}
} // namespace SnowEditor