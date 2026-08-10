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
            } else if (std::any_cast<SnowEngine::MaterialComponent>(
                           &mSelectedComponent) &&
                       entity.HasComponent<SnowEngine::MaterialComponent>()) {
                SnowEngine::MaterialComponent &materialComponent =
                    entity.GetComponent<SnowEngine::MaterialComponent>();
                modified |= Draw(entity, materialComponent);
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

    template <>
    bool
    Draw<SnowEngine::ModelComponent>(SnowEngine::Entity entity,
                                     SnowEngine::ModelComponent &component) {
        bool modified = false;

        if (ImGui::Button("Change Model")) {
            std::string filePath;
            if (SnowEngine::OpenFileDialog(filePath)) {
                SnowEngine::Model *model =
                    SnowEngine::AssetLoader::LoadModel(filePath.c_str());
            }
        }

        return modified;
    }

    template <>
    bool Draw<SnowEngine::MaterialComponent>(
        SnowEngine::Entity entity, SnowEngine::MaterialComponent &component) {
        bool modified = false;

        if (ImGui::Button("Change Material")) {
        }

        return modified;
    }

    std::any mSelectedComponent;
    std::optional<SnowEngine::Entity> *mSelectedEntity;
};
} // namespace SnowEditor