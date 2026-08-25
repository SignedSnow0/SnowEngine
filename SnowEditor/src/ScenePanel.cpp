#include "ScenePanel.h"

#include "ComponentPanel.hpp"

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
                            mComponentPanel.SetSelectedComponent<
                                SnowEngine::TransformComponent>();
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
                            }
                        }
                        if (!entity.HasComponent<
                                SnowEngine::DirectionalLightComponent>() &&
                            ImGui::MenuItem("Directional Light Component")) {
                            auto light = SnowEngine::Application::Get()
                                             ->GetGraphicsLayer()
                                             ->AddDirectionalLight();
                            entity.AddComponent<
                                SnowEngine::DirectionalLightComponent>(light);

                            mComponentPanel.SetSelectedComponent<
                                SnowEngine::DirectionalLightComponent>();
                        }
                        if (!entity.HasComponent<
                                SnowEngine::PointLightComponent>() &&
                            ImGui::MenuItem("Point Light Component")) {
                            auto light = SnowEngine::Application::Get()
                                             ->GetGraphicsLayer()
                                             ->AddPointLight();
                            entity
                                .AddComponent<SnowEngine::PointLightComponent>(
                                    light);
                            mComponentPanel.SetSelectedComponent<
                                SnowEngine::PointLightComponent>();
                        }
                        if (!entity.HasComponent<
                                SnowEngine::SpotLightComponent>() &&
                            ImGui::MenuItem("Spot Light Component")) {
                            auto light = SnowEngine::Application::Get()
                                             ->GetGraphicsLayer()
                                             ->AddSpotLight();
                            entity.AddComponent<SnowEngine::SpotLightComponent>(
                                light);
                            mComponentPanel.SetSelectedComponent<
                                SnowEngine::SpotLightComponent>();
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

                if (entity.HasComponent<SnowEngine::TransformComponent>()) {
                    ImGui::Text("Transform");
                    if (ImGui::IsItemClicked()) {
                        mComponentPanel.SetSelectedComponent<
                            SnowEngine::TransformComponent>();
                        mSelectedEntity.emplace(entity);
                    }
                }

                if (entity.HasComponent<SnowEngine::ModelComponent>()) {
                    ImGui::Text("Model");
                    if (ImGui::IsItemClicked()) {
                        mComponentPanel
                            .SetSelectedComponent<SnowEngine::ModelComponent>();
                        mSelectedEntity.emplace(entity);
                    }
                }

                if (entity.HasComponent<
                        SnowEngine::DirectionalLightComponent>()) {
                    ImGui::Text("Directional Light");
                    if (ImGui::IsItemClicked()) {
                        mComponentPanel.SetSelectedComponent<
                            SnowEngine::DirectionalLightComponent>();
                        mSelectedEntity.emplace(entity);
                    }
                }

                if (entity.HasComponent<SnowEngine::PointLightComponent>()) {
                    ImGui::Text("Point Light");
                    if (ImGui::IsItemClicked()) {
                        mComponentPanel.SetSelectedComponent<
                            SnowEngine::PointLightComponent>();
                        mSelectedEntity.emplace(entity);
                    }
                }

                if (entity.HasComponent<SnowEngine::SpotLightComponent>()) {
                    ImGui::Text("Spot Light");
                    if (ImGui::IsItemClicked()) {
                        mComponentPanel.SetSelectedComponent<
                            SnowEngine::SpotLightComponent>();
                        mSelectedEntity.emplace(entity);
                    }
                }

                ImGui::TreePop();
            }
            ImGui::PopID();
        });
    }
    ImGui::End();

    mComponentPanel.Draw();
}
} // namespace SnowEditor