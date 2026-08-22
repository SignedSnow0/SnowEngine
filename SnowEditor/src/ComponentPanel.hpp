#pragma once

#include <any>

#include <SnowEngine.h>

#include "Controls.h"

namespace SnowEditor {
class ComponentPanel {
public:
    ComponentPanel(std::optional<SnowEngine::Entity> *selectedEntity)
        : mSelectedEntity(selectedEntity) {}

    bool Draw() {
        bool modified = false;

        if (ImGui::Begin("Component") && mSelectedEntity->has_value()) {
            SnowEngine::Entity entity = mSelectedEntity->value();
            if (std::any_cast<SnowEngine::TransformComponent>(
                    &mSelectedComponent) &&
                entity.HasComponent<SnowEngine::TransformComponent>()) {
                SnowEngine::TransformComponent &transformComponent =
                    entity.GetComponent<SnowEngine::TransformComponent>();
                modified |= Draw(entity, transformComponent);
            } else if (std::any_cast<SnowEngine::ModelComponent>(
                           &mSelectedComponent) &&
                       entity.HasComponent<SnowEngine::ModelComponent>()) {
                SnowEngine::ModelComponent &modelComponent =
                    entity.GetComponent<SnowEngine::ModelComponent>();
                modified |= Draw(entity, modelComponent);
            }
        }
        ImGui::End();

        return modified;
    }

    template <typename TComponent> void SetSelectedComponent() {
        if (!mSelectedEntity->has_value()) {
            return;
        }

        SnowEngine::Entity entity = mSelectedEntity->value();
        if (!entity.HasComponent<TComponent>()) {
            return;
        }

        std::any component = entity.GetComponent<TComponent>();
        mSelectedComponent = component;
    }

private:
    template <typename TComponent>
    bool Draw(SnowEngine::Entity entity, TComponent &component) {
        return false;
    }

    template <>
    bool Draw<SnowEngine::TransformComponent>(
        SnowEngine::Entity entity, SnowEngine::TransformComponent &component) {
        bool modified = false;

        ImGui::Text("Transform Component");

        if (ImGui::BeginTable("TransformTable", 2,
                              ImGuiTableFlags_SizingFixedFit)) {
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed);
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);

            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("Translation");
            ImGui::TableNextColumn();
            ImGui::PushID("Translation");
            modified |= Controls::Vec3("", component.Position);
            ImGui::PopID();

            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("Rotation");
            ImGui::TableNextColumn();
            ImGui::PushID("Rotation");
            modified |=
                Controls::Vec3("", component.Rotation, glm::vec3(0.0f), 1.0f,
                               -360.0f, 360.0f, ImGuiSliderFlags_WrapAround);
            ImGui::PopID();

            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("Scale");
            ImGui::TableNextColumn();
            ImGui::PushID("Scale");
            modified |= Controls::Vec3("", component.Scale, glm::vec3(1.0f),
                                       1.0f, 0.0f, FLT_MAX);
            ImGui::PopID();

            ImGui::EndTable();
        }

        return modified;
    }

    static b8 DrawMaterialSettings(SnowEngine::MaterialSettings &settings) {
        b8 modified = false;

        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::Text("Material Settings");
        ImGui::TableNextColumn();
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::Text("Color");
        ImGui::TableNextColumn();
        ImGui::PushID("Color");
        modified |= Controls::Vec3("", settings.Color, vec3(1.0f));
        ImGui::PopID();
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::Text("Emissive Color");
        ImGui::TableNextColumn();
        ImGui::PushID("EmissiveColor");
        modified |= Controls::Vec3("", settings.EmissiveColor, vec3(1.0f));
        ImGui::PopID();
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::Text("Metallic Factor");
        ImGui::TableNextColumn();
        ImGui::PushID("MetallicFactor");
        modified |=
            Controls::Scalar("", settings.MetallicFactor, 0.0f, 0.1f, 0.0f);
        ImGui::PopID();
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::Text("Roughness Factor");
        ImGui::TableNextColumn();
        ImGui::PushID("RoughnessFactor");
        modified |=
            Controls::Scalar("", settings.RoughnessFactor, 0.0f, 0.1f, 0.0f);
        ImGui::PopID();
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::Text("Emissive Factor");
        ImGui::TableNextColumn();
        ImGui::PushID("EmissiveFactor");
        modified |=
            Controls::Scalar("", settings.EmissiveFactor, 0.0f, 0.1f, 0.0f);
        ImGui::PopID();

        return modified;
    }

    template <>
    bool
    Draw<SnowEngine::ModelComponent>(SnowEngine::Entity entity,
                                     SnowEngine::ModelComponent &component) {
        bool modified = false;

        if (ImGui::Button("Change Model")) {
            std::string filePath;
            if (SnowEngine::OpenFileDialog(filePath)) {
                SnowEngine::Asset<SnowEngine::Model> model =
                    SnowEngine::AssetLoader::LoadModel(filePath.c_str());

                component.Model = model;
                component.Path = filePath;

                modified = true;
            }
        }

        if (ImGui::BeginTable("MaterialsTable", 2)) {
            SnowEngine::Asset<SnowEngine::Model> model = component.Model;
            for (SnowEngine::Asset<SnowEngine::Material> &material :
                 model->Materials()) {
                SnowEngine::MaterialSettings &settings =
                    material->GetMaterialSettings();

                if (DrawMaterialSettings(settings)) {
                    material->SetMaterialSettings(settings);
                    modified = true;
                }

                for (auto &[binding, texture] : material->GetBoundTextures()) {
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    ImGui::Text("%s: ", binding.c_str());
                    ImGui::TableNextColumn();
                    ImGui::Image(texture->GetImGuiTexture(), ImVec2(128, 128));
                }
            }

            uint32_t childIndex = 0;
            for (SnowEngine::Asset<SnowEngine::Model> &child :
                 model->Children()) {
                ImGui::PushID(childIndex);

                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::Text("Child Model %d: ", childIndex++);
                ImGui::TableNextColumn();

                for (SnowEngine::Asset<SnowEngine::Material> &material :
                     child->Materials()) {
                    ImGui::TableNextRow();

                    SnowEngine::MaterialSettings &settings =
                        material->GetMaterialSettings();

                    if (DrawMaterialSettings(settings)) {
                        material->SetMaterialSettings(settings);
                        modified = true;
                    }

                    for (auto &[binding, texture] :
                         material->GetBoundTextures()) {
                        ImGui::TableNextRow();
                        ImGui::TableNextColumn();
                        ImGui::Text("%s: ", binding.c_str());
                        ImGui::TableNextColumn();
                        ImGui::Image(texture->GetImGuiTexture(),
                                     ImVec2(128, 128));
                    }
                }

                ImGui::PopID();
            }

            ImGui::EndTable();
        }

        return modified;
    }

    std::any mSelectedComponent;
    std::optional<SnowEngine::Entity> *mSelectedEntity;
};
} // namespace SnowEditor