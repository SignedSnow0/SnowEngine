#include "ScenePanel.h"

#include "ComponentPanel.hpp"

std::vector<SnowEngine::Vertex> cubeVertices = {
    // --- BACK FACE (Normal: 0, 0, -1) ---
    {{-0.5f, -0.5f, -0.5f}, {0.0f, 0.0f, -1.0f}, {0.0f, 0.0f}},
    {{0.5f, -0.5f, -0.5f}, {0.0f, 0.0f, -1.0f}, {1.0f, 0.0f}},
    {{0.5f, 0.5f, -0.5f}, {0.0f, 0.0f, -1.0f}, {1.0f, 1.0f}},
    {{-0.5f, 0.5f, -0.5f}, {0.0f, 0.0f, -1.0f}, {0.0f, 1.0f}},

    // --- FRONT FACE (Normal: 0, 0, 1) ---
    {{-0.5f, -0.5f, 0.5f}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f}},
    {{0.5f, -0.5f, 0.5f}, {0.0f, 0.0f, 1.0f}, {1.0f, 0.0f}},
    {{0.5f, 0.5f, 0.5f}, {0.0f, 0.0f, 1.0f}, {1.0f, 1.0f}},
    {{-0.5f, 0.5f, 0.5f}, {0.0f, 0.0f, 1.0f}, {0.0f, 1.0f}},

    // --- LEFT FACE (Normal: -1, 0, 0) ---
    {{-0.5f, -0.5f, 0.5f}, {-1.0f, 0.0f, 0.0f}, {0.0f, 0.0f}},
    {{-0.5f, -0.5f, -0.5f}, {-1.0f, 0.0f, 0.0f}, {1.0f, 0.0f}},
    {{-0.5f, 0.5f, -0.5f}, {-1.0f, 0.0f, 0.0f}, {1.0f, 1.0f}},
    {{-0.5f, 0.5f, 0.5f}, {-1.0f, 0.0f, 0.0f}, {0.0f, 1.0f}},

    // --- RIGHT FACE (Normal: 1, 0, 0) ---
    {{0.5f, -0.5f, -0.5f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f}},
    {{0.5f, -0.5f, 0.5f}, {1.0f, 0.0f, 0.0f}, {1.0f, 0.0f}},
    {{0.5f, 0.5f, 0.5f}, {1.0f, 0.0f, 0.0f}, {1.0f, 1.0f}},
    {{0.5f, 0.5f, -0.5f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f}},

    // --- BOTTOM FACE (Normal: 0, -1, 0) ---
    {{-0.5f, -0.5f, -0.5f}, {0.0f, -1.0f, 0.0f}, {0.0f, 0.0f}},
    {{0.5f, -0.5f, -0.5f}, {0.0f, -1.0f, 0.0f}, {1.0f, 0.0f}},
    {{0.5f, -0.5f, 0.5f}, {0.0f, -1.0f, 0.0f}, {1.0f, 1.0f}},
    {{-0.5f, -0.5f, 0.5f}, {0.0f, -1.0f, 0.0f}, {0.0f, 1.0f}},

    // --- TOP FACE (Normal: 0, 1, 0) ---
    {{-0.5f, 0.5f, 0.5f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}},
    {{0.5f, 0.5f, 0.5f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f}},
    {{0.5f, 0.5f, -0.5f}, {0.0f, 1.0f, 0.0f}, {1.0f, 1.0f}},
    {{-0.5f, 0.5f, -0.5f}, {0.0f, 1.0f, 0.0f}, {0.0f, 1.0f}}};

std::vector<uint32_t> cubeIndices = {
    // Back face
    0, 1, 2, 2, 3, 0,
    // Front face
    4, 5, 6, 6, 7, 4,
    // Left face
    8, 9, 10, 10, 11, 8,
    // Right face
    12, 13, 14, 14, 15, 12,
    // Bottom face
    16, 17, 18, 18, 19, 16,
    // Top face
    20, 21, 22, 22, 23, 20};

SnowEngine::Mesh *cubeMesh = nullptr;

SnowEngine::Texture *cubeTexture = nullptr;
SnowEngine::Material *cubeMaterial = nullptr;

void initializeTmp() {
    cubeMesh = new SnowEngine::Mesh(cubeVertices.data(), cubeVertices.size(),
                                    cubeIndices.data(), cubeIndices.size());

    cubeTexture =
        new SnowEngine::Texture(SnowEngine::Application::Get()->GraphicsCore(),
                                "SnowEditor/assets/images/obama.png");

    cubeMaterial = new SnowEngine::Material(
        SnowEngine::Application::Get()->GraphicsLayer()->Pipeline(), 1);
    cubeMaterial->SetTexture("albedo", cubeTexture);
}

void destroyTmp() {
    delete cubeMaterial;
    delete cubeTexture;
    delete cubeMesh;
}

static bool tmpInitialized = false;

namespace SnowEditor {

void ScenePanel::Render() {
    if (!tmpInitialized) {
        initializeTmp();
        tmpInitialized = true;
    }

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
                        if (!entity.HasComponent<SnowEngine::MeshComponent>() &&
                            ImGui::MenuItem("Mesh Component")) {
                            entity.AddComponent<SnowEngine::MeshComponent>(
                                cubeMesh);
                            mComponentPanel.SetSelectedComponent<
                                SnowEngine::MeshComponent>();
                        }
                        if (!entity.HasComponent<
                                SnowEngine::MaterialComponent>() &&
                            ImGui::MenuItem("Material Component")) {
                            entity.AddComponent<SnowEngine::MaterialComponent>(
                                cubeMaterial);
                            mComponentPanel.SetSelectedComponent<
                                SnowEngine::MaterialComponent>();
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

                if (entity.HasComponent<SnowEngine::MeshComponent>()) {
                    ImGui::Text("Mesh");
                    if (ImGui::IsItemClicked()) {
                        mComponentPanel
                            .SetSelectedComponent<SnowEngine::MeshComponent>();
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