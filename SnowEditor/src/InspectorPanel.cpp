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

b8 DrawPbrMaterialSettings(SnowEngine::PbrMaterialSettings &settings) {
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

b8 DrawDefaultMaterialSettings(SnowEngine::DefaultMaterialSettings &settings) {
    b8 modified = false;

    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::Text("Albedo Color");
    ImGui::TableNextColumn();
    ImGui::PushID("AlbedoColor");
    modified |= Controls::Color("", settings.AlbedoColor);
    ImGui::PopID();

    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::Text("Specular Color");
    ImGui::TableNextColumn();
    ImGui::PushID("SpecularColor");
    modified |= Controls::Color("", settings.SpecularColor);
    ImGui::PopID();

    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::Text("Shininess");
    ImGui::TableNextColumn();
    ImGui::PushID("Shininess");
    modified |= Controls::Scalar("", settings.Shininess, 1.0f, 1.0f, 0.0f);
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

        if (material->IsPbr()) {
            if (DrawPbrMaterialSettings(material->GetMaterialSettings().Pbr)) {
                modified = true;

                material->SetMaterialSettings(
                    material->GetMaterialSettings().Pbr);
            }
        } else {
            if (DrawDefaultMaterialSettings(
                    material->GetMaterialSettings().Default)) {
                modified = true;

                material->SetMaterialSettings(
                    material->GetMaterialSettings().Default);
            }
        }

        if (DrawMaterialTextures(material)) {
            modified = true;
        }

        ImGui::EndTable();
    }

    return modified;
}

template <>
b8 DrawComponent(SnowEngine::Entity entity,
                 SnowEngine::ModelComponent &component) {
    b8 modified = false;

    if (ImGui::CollapsingHeader("Model")) {
        if (ImGui::CollapsingHeader("Materials")) {
            auto &materials = component.Model->Materials();
            for (u32 i = 0; i < materials.size(); ++i) {
                ImGui::PushID(static_cast<int>(i));
                ImGui::Text("Material %u (slot %u)", i,
                            materials[i]->GetMaterialIndex());
                if (ImGui::Button("Make Unique")) {
                    SnowEngine::Asset<SnowEngine::Material> clone =
                        SnowEngine::AssetLoader::DuplicateMaterial(
                            materials[i]);
                    if (clone.IsValid()) {
                        materials[i] = clone;
                        modified = true;
                    }
                }
                DrawMaterial(materials[i]);
                ImGui::PopID();
            }
        }

        u32 childIndex = 0;
        for (auto &child : component.Model->Children()) {
            ImGui::PushID(childIndex++);
            if (ImGui::CollapsingHeader(
                    ("Child Model " + std::to_string(childIndex)).c_str())) {

                auto &childMaterials = child->Materials();
                for (u32 i = 0; i < childMaterials.size(); ++i) {
                    ImGui::PushID(static_cast<int>(i));
                    ImGui::Text("Material %u (slot %u)", i,
                                childMaterials[i]->GetMaterialIndex());
                    if (ImGui::Button("Make Unique")) {
                        SnowEngine::Asset<SnowEngine::Material> clone =
                            SnowEngine::AssetLoader::DuplicateMaterial(
                                childMaterials[i]);
                        if (clone.IsValid()) {
                            childMaterials[i] = clone;
                            modified = true;
                        }
                    }
                    DrawMaterial(childMaterials[i]);
                    ImGui::PopID();
                }
            }
            ImGui::PopID();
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