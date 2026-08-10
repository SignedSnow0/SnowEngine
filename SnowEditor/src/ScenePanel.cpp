#include "ScenePanel.h"

#include "ComponentPanel.hpp"

namespace SnowEditor {

void ScenePanel::Render() {
    if (!mScene) {
        return;
    }

    if (ImGui::Begin("Scene")) {
        if (ImGui::Button("Add Entity")) {
            SnowEngine::Entity entity = mScene->CreateEntity();
            entity.AddComponent<SnowEngine::TagComponent>("New Entity");

            mSelectedEntity.emplace(entity);
        }

        uint32_t i{0};
        mScene->ForEach<SnowEngine::TagComponent>([&](SnowEngine::Entity entity,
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
                                SnowEngine::Model *model =
                                    SnowEngine::AssetLoader::LoadModel(
                                        filePath.c_str());
                                entity.AddComponent<SnowEngine::ModelComponent>(
                                    model);
                            }
                        }
                        ImGui::EndMenu();
                    }
                    if (ImGui::MenuItem("Delete Entity")) {
                        mScene->RemoveEntity(entity);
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

                if (entity.HasComponent<SnowEngine::MaterialComponent>()) {
                    ImGui::Text("Material");
                    if (ImGui::IsItemClicked()) {
                        mComponentPanel.SetSelectedComponent<
                            SnowEngine::MaterialComponent>();
                        mSelectedEntity.emplace(entity);
                    }
                }

                ImGui::TreePop();
            }
            ImGui::PopID();
        });
        ImGui::End();

        mComponentPanel.Draw();
    }
}
} // namespace SnowEditor