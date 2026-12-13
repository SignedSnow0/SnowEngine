#include "InspectorPanel.h"
#include "Controls.h"

namespace SnowEditor {
template <typename TComponent>
b8 DrawComponent(SnowEngine::Entity entity, TComponent &component) {
    if (ImGui::CollapsingHeader(typeid(TComponent).name())) {
    }

    return false;
}

template <>
b8 DrawComponent(SnowEngine::Entity entity,
                 SnowEngine::TagComponent &component) {
    b8 modified = false;

    if (ImGui::CollapsingHeader("Tag")) {
        ImGui::PushID("TagHeader");

        char buffer[256];
        memset(buffer, 0, sizeof(buffer));
        std::string tag = component.Tag;
        strncpy(buffer, tag.c_str(), sizeof(buffer));
        if (ImGui::InputText("Tag", buffer, sizeof(buffer))) {
            component.Tag = std::string(buffer);

            modified = true;
        }

        ImGui::PopID();
    }

    if (modified) {
        entity.NotifyComponentModified<SnowEngine::TagComponent>();
    }

    return modified;
}

template <>
b8 DrawComponent(SnowEngine::Entity entity,
                 SnowEngine::TransformComponent &component) {
    b8 modified = false;

    if (ImGui::CollapsingHeader("Transform")) {
        if (ImGui::BeginTable("TransformTable", 2)) {
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed);
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);

            ImGui::PushID("Position");
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("Position");
            ImGui::TableNextColumn();
            modified |= Controls::Vec3("", component.Position);
            ImGui::PopID();

            ImGui::PushID("Rotation");
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("Rotation");
            ImGui::TableNextColumn();
            modified |= Controls::Vec3("", component.Rotation);
            if (modified) {
                component.Rotation = glm::mod(component.Rotation, 360.0f);
            }
            ImGui::PopID();

            ImGui::PushID("Scale");
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("Scale");
            ImGui::TableNextColumn();
            modified |= Controls::Vec3("", component.Scale, vec3(1.0f));
            ImGui::PopID();

            ImGui::EndTable();
        }
    }

    if (modified) {
        entity.NotifyComponentModified<SnowEngine::TransformComponent>();
    }

    return modified;
}

b8 DrawMaterialSettings(SnowEngine::MaterialSettings &settings) {
    b8 modified = false;

    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::Text("Color");
    ImGui::TableNextColumn();
    ImGui::PushID("Color");
    modified |= Controls::Color("", settings.Color);
    ImGui::PopID();

    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::Text("Emissive Color");
    ImGui::TableNextColumn();
    ImGui::PushID("EmissiveColor");
    modified |= Controls::Color("", settings.EmissiveColor);
    ImGui::PopID();

    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::Text("Metallic Factor");
    ImGui::TableNextColumn();
    ImGui::PushID("MetallicFactor");
    modified |= Controls::Scalar("", settings.MetallicFactor, 0.0f, 0.1f, 0.0f);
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
    modified |= Controls::Scalar("", settings.EmissiveFactor, 0.0f, 0.1f, 0.0f);
    ImGui::PopID();

    return modified;
}

b8 DrawMaterialTextures(SnowEngine::Asset<SnowEngine::Material> &material) {
    b8 modified = false;

    for (auto &[binding, texture] : material->GetBoundTextures()) {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::Text("%s: ", binding.c_str());
        ImGui::TableNextColumn();
        ImGui::Image(texture->GetImGuiTexture(), ImVec2(128, 128));
    }

    return modified;
}

b8 DrawMaterial(SnowEngine::Asset<SnowEngine::Material> &material) {
    b8 modified = false;

    if (ImGui::BeginTable("MaterialSettingsTable", 2)) {
        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);

        if (DrawMaterialSettings(material->GetMaterialSettings())) {
            modified = true;

            material->SetMaterialSettings(material->GetMaterialSettings());
        }

        if (DrawMaterialTextures(material)) {
            modified = true;
        }

        ImGui::EndTable();
    }

    return modified;
}

b8 DrawMaterialList(
    std::vector<SnowEngine::Asset<SnowEngine::Material>> &materials) {
    b8 modified = false;

    for (u32 i = 0; i < materials.size(); ++i) {
        auto &material = materials[i];
        if (!material.IsValid()) {
            continue;
        }

        ImGui::PushID(static_cast<int>(i));
        ImGui::Text("Material %u (slot %u)", i, material->GetMaterialIndex());
        if (ImGui::Button("Make Unique")) {
            SnowEngine::Asset<SnowEngine::Material> clone =
                SnowEngine::AssetLoader::DuplicateMaterial(material);
            if (clone.IsValid()) {
                material = clone;
                modified = true;
            }
        }
        DrawMaterial(material);
        ImGui::PopID();
    }

    return modified;
}

u32 CountMaterialsInHierarchy(
    const SnowEngine::Asset<SnowEngine::Model> &model) {
    if (!model.IsValid()) {
        return 0;
    }

    u32 count = static_cast<u32>(model->Materials().size());
    for (const auto &child : model->Children()) {
        count += CountMaterialsInHierarchy(child);
    }
    return count;
}

// glTF/GLB files are usually deeply nested (scene root, Blender root,
// armature and mesh nodes), so materials can live several children down.
// Walk the whole hierarchy instead of only the first level.
b8 DrawModelMaterials(SnowEngine::Asset<SnowEngine::Model> &model) {
    b8 modified = DrawMaterialList(model->Materials());

    auto &children = model->Children();
    for (u32 i = 0; i < children.size(); ++i) {
        auto &child = children[i];
        if (!child.IsValid() || CountMaterialsInHierarchy(child) == 0) {
            continue;
        }

        ImGui::PushID(static_cast<int>(i));
        std::string label = "Child Model " + std::to_string(i + 1);
        label += " (" + std::to_string(CountMaterialsInHierarchy(child)) +
                 " materials)";
        // Every header drawn here leads to at least one material, so open
        // them by default to make nested glTF materials visible right away.
        if (ImGui::CollapsingHeader(label.c_str(),
                                    ImGuiTreeNodeFlags_DefaultOpen)) {
            modified |= DrawModelMaterials(child);
        }
        ImGui::PopID();
    }

    return modified;
}

template <>
b8 DrawComponent(SnowEngine::Entity entity,
                 SnowEngine::ModelComponent &component) {
    b8 modified = false;

    if (ImGui::CollapsingHeader("Model")) {
        if (!component.Model.IsValid()) {
            ImGui::TextDisabled("Model could not be loaded: %s",
                                component.Path.c_str());
        } else if (ImGui::CollapsingHeader("Materials")) {
            if (CountMaterialsInHierarchy(component.Model) == 0) {
                ImGui::TextDisabled("No materials found in this model.");
            } else {
                modified |= DrawModelMaterials(component.Model);
            }
        }
    }

    if (modified) {
        entity.NotifyComponentModified<SnowEngine::ModelComponent>();
    }

    return modified;
}

template <>
b8 DrawComponent(SnowEngine::Entity entity,
                 SnowEngine::DirectionalLightComponent &component) {
    b8 modified = false;

    if (ImGui::CollapsingHeader("Directional Light")) {
        if (ImGui::BeginTable("DirectionalLightTable", 2)) {
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed);
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);

            ImGui::PushID("Color");
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("Color");
            ImGui::TableNextColumn();
            modified |= Controls::Color("", component.Light.Color);
            ImGui::PopID();

            ImGui::PushID("Intensity");
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("Intensity");
            ImGui::TableNextColumn();
            modified |= Controls::Scalar("", component.Light.Intensity, 1.0f,
                                         0.1f, 0.0f);
            ImGui::PopID();

            ImGui::EndTable();

            if (modified) {
                entity.NotifyComponentModified<
                    SnowEngine::DirectionalLightComponent>();
            }
        }
    }

    return modified;
}

template <>
b8 DrawComponent(SnowEngine::Entity entity,
                 SnowEngine::PointLightComponent &component) {
    b8 modified = false;

    if (ImGui::CollapsingHeader("Point Light")) {
        if (ImGui::BeginTable("PointLightTable", 2)) {
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed);
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);

            ImGui::PushID("Color");
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("Color");
            ImGui::TableNextColumn();
            modified |= Controls::Color("", component.Light.Color);
            ImGui::PopID();

            ImGui::PushID("Intensity");
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("Intensity");
            ImGui::TableNextColumn();
            modified |= Controls::Scalar("", component.Light.Intensity, 1.0f,
                                         0.1f, 0.0f);
            ImGui::PopID();

            ImGui::PushID("Falloff");
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("Falloff");
            ImGui::TableNextColumn();
            modified |=
                Controls::Scalar("", component.Light.Falloff, 1.0f, 0.1f, 0.0f);
            ImGui::PopID();

            ImGui::EndTable();

            if (modified) {
                entity
                    .NotifyComponentModified<SnowEngine::PointLightComponent>();
            }
        }
    }

    return modified;
}

b8 DrawComponent(SnowEngine::Entity entity,
                 SnowEngine::SpotLightComponent &component) {
    b8 modified = false;

    if (ImGui::CollapsingHeader("Spot Light")) {
        if (ImGui::BeginTable("SpotLightTable", 2)) {
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed);
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);

            ImGui::PushID("Color");
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("Color");
            ImGui::TableNextColumn();
            modified |= Controls::Color("", component.Light.Color);
            ImGui::PopID();

            ImGui::PushID("InnerCutoff");
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("Inner Cutoff");
            ImGui::TableNextColumn();
            modified |= Controls::Scalar("", component.Light.InnerCutoff, 0.0f,
                                         0.01f, 0.0f, 1.0f);
            ImGui::PopID();

            ImGui::PushID("OuterCutoff");
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("Outer Cutoff");
            ImGui::TableNextColumn();
            modified |= Controls::Scalar("", component.Light.OuterCutoff, 0.0f,
                                         0.01f, 0.0f, 1.0f);
            ImGui::PopID();

            ImGui::PushID("Intensity");
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("Intensity");
            ImGui::TableNextColumn();
            modified |= Controls::Scalar("", component.Light.Intensity, 2.0f,
                                         0.1f, 0.0f);
            ImGui::PopID();

            ImGui::PushID("Falloff");
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("Falloff");
            ImGui::TableNextColumn();
            modified |=
                Controls::Scalar("", component.Light.Falloff, 1.0f, 0.1f, 0.0f);
            ImGui::PopID();

            ImGui::EndTable();

            if (modified) {
                entity
                    .NotifyComponentModified<SnowEngine::SpotLightComponent>();
            }
        }
    }

    return modified;
}

void InspectorPanel::Render(
    const std::optional<SnowEngine::Entity> &selectedEntity) {
    if (ImGui::Begin("Inspector") && selectedEntity.has_value()) {
        auto &entity = selectedEntity.value();

        if (entity.HasComponent<SnowEngine::TagComponent>()) {
            auto &tag = entity.GetComponent<SnowEngine::TagComponent>();
            DrawComponent(entity, tag);
        }
        if (entity.HasComponent<SnowEngine::TransformComponent>()) {
            auto &transform =
                entity.GetComponent<SnowEngine::TransformComponent>();
            DrawComponent(entity, transform);
        }
        if (entity.HasComponent<SnowEngine::ModelComponent>()) {
            auto &model = entity.GetComponent<SnowEngine::ModelComponent>();
            DrawComponent(entity, model);
        }
        if (entity.HasComponent<SnowEngine::DirectionalLightComponent>()) {
            auto &light =
                entity.GetComponent<SnowEngine::DirectionalLightComponent>();
            DrawComponent(entity, light);
        }
        if (entity.HasComponent<SnowEngine::PointLightComponent>()) {
            auto &light =
                entity.GetComponent<SnowEngine::PointLightComponent>();
            DrawComponent(entity, light);
        }
        if (entity.HasComponent<SnowEngine::SpotLightComponent>()) {
            auto &light = entity.GetComponent<SnowEngine::SpotLightComponent>();
            DrawComponent(entity, light);
        }
    }

    ImGui::End();
}
} // namespace SnowEditor