#include "Project.h"

#include <yaml-cpp/yaml.h>

#include "Editor.h"

namespace YAML {
template <> struct convert<glm::vec3> {
    static Node encode(const glm::vec3 &rhs) {
        Node node;
        node.push_back(rhs.x);
        node.push_back(rhs.y);
        node.push_back(rhs.z);
        return node;
    }

    static bool decode(const Node &node, glm::vec3 &rhs) {
        if (!node.IsSequence() || node.size() != 3) {
            return false;
        }

        rhs.x = node[0].as<f32>();
        rhs.y = node[1].as<f32>();
        rhs.z = node[2].as<f32>();
        return true;
    }
};
} // namespace YAML

namespace SnowEditor {
namespace {
YAML::Node SerializeMaterialNode(const SnowEngine::Asset<SnowEngine::Material> &material) {
    YAML::Node node;
    node["unique"] = material->IsUnique();
    node["isPbr"] = material->IsPbr();
    if (material->IsPbr()) {
        const auto &settings = material->GetMaterialSettings().Pbr;
        node["color"] = settings.Color;
        node["metallicFactor"] = settings.MetallicFactor;
        node["emissiveColor"] = settings.EmissiveColor;
        node["roughnessFactor"] = settings.RoughnessFactor;
        node["emissiveFactor"] = settings.EmissiveFactor;
    } else {
        const auto &settings = material->GetMaterialSettings().Default;
        node["albedoColor"] = settings.AlbedoColor;
        node["specularColor"] = settings.SpecularColor;
        node["shininess"] = settings.Shininess;
    }
    return node;
}

void SerializeModelMaterials(YAML::Node &node,
                             const SnowEngine::Asset<SnowEngine::Model> &model) {
    node["materials"] = YAML::Node(YAML::NodeType::Sequence);
    for (const auto &material : model->Materials()) {
        node["materials"].push_back(SerializeMaterialNode(material));
    }
    node["children"] = YAML::Node(YAML::NodeType::Sequence);
    for (const auto &child : model->Children()) {
        YAML::Node childNode;
        SerializeModelMaterials(childNode, child);
        node["children"].push_back(childNode);
    }
}

b8 ApplyMaterialSettings(SnowEngine::Material &material,
                         const YAML::Node &node) {
    if (!node["isPbr"] || node["isPbr"].as<b8>() != material.IsPbr()) {
        return false;
    }
    if (material.IsPbr()) {
        if (!node["color"] || !node["metallicFactor"] ||
            !node["emissiveColor"] || !node["roughnessFactor"] ||
            !node["emissiveFactor"]) {
            return false;
        }
        SnowEngine::PbrMaterialSettings settings;
        settings.Color = node["color"].as<vec3>();
        settings.MetallicFactor = node["metallicFactor"].as<f32>();
        settings.EmissiveColor = node["emissiveColor"].as<vec3>();
        settings.RoughnessFactor = node["roughnessFactor"].as<f32>();
        settings.EmissiveFactor = node["emissiveFactor"].as<f32>();
        material.SetMaterialSettings(settings);
    } else {
        if (!node["albedoColor"] || !node["specularColor"] ||
            !node["shininess"]) {
            return false;
        }
        SnowEngine::DefaultMaterialSettings settings;
        settings.AlbedoColor = node["albedoColor"].as<vec3>();
        settings.SpecularColor = node["specularColor"].as<vec3>();
        settings.Shininess = node["shininess"].as<f32>();
        material.SetMaterialSettings(settings);
    }
    return true;
}

void ApplyModelOverrides(SnowEngine::Asset<SnowEngine::Model> &model,
                         const YAML::Node &node) {
    if (node["materials"] && node["materials"].IsSequence()) {
        auto &materials = model->Materials();
        u32 count = static_cast<u32>(node["materials"].size());
        if (count > materials.size()) {
            count = static_cast<u32>(materials.size());
        }
        for (u32 i = 0; i < count; ++i) {
            const YAML::Node &entry = node["materials"][i];
            if (!entry.IsMap() || !materials[i].IsValid()) {
                continue;
            }
            if (entry["unique"] && entry["unique"].as<b8>()) {
                SnowEngine::Asset<SnowEngine::Material> clone =
                    SnowEngine::AssetLoader::DuplicateMaterial(materials[i]);
                if (!clone.IsValid()) {
                    continue;
                }
                materials[i] = clone;
            }
            ApplyMaterialSettings(*materials[i], entry);
        }
    }
    if (node["children"] && node["children"].IsSequence()) {
        auto &children = model->Children();
        u32 count = static_cast<u32>(node["children"].size());
        if (count > children.size()) {
            count = static_cast<u32>(children.size());
        }
        for (u32 i = 0; i < count; ++i) {
            if (node["children"][i].IsMap() && children[i].IsValid()) {
                ApplyModelOverrides(children[i], node["children"][i]);
            }
        }
    }
}
} // namespace

Project Project::Create(const std::filesystem::path &path,
                        const std::string &name) {
    Project project;
    project.mProjectPath = path;
    project.mName = name;

    std::filesystem::create_directories(path / ".snow");
    std::filesystem::create_directories(path / "Assets");

    return project;
}

Project Project::Load(const std::filesystem::path &path) {
    Project project;
    project.mProjectPath = path;

    YAML::Node config = YAML::LoadFile((path / ".snow/project.yaml").string());
    project.mName = config["name"].as<std::string>();
    for (const auto &sceneNode : config["scenes"]) {
        std::shared_ptr<SnowEngine::Scene> scene =
            std::make_shared<SnowEngine::Scene>();
        project.mScenes.push_back(scene);
        if (sceneNode["active"].as<b8>()) {
            project.mActiveScene = scene;

            SnowEngine::Application::Get()->SetActiveScene(scene);

            if (sceneNode["settings"]) {
                auto *graphics =
                    SnowEngine::Application::Get()->GetGraphicsLayer();

                SnowEngine::SkySettings skySettings;
                if (sceneNode["settings"]["sky"]) {
                    skySettings.SunPosition =
                        sceneNode["settings"]["sky"]["sunPosition"].as<vec3>();
                    skySettings.SunIntensity =
                        sceneNode["settings"]["sky"]["sunIntensity"].as<f32>();
                    skySettings.Time =
                        sceneNode["settings"]["sky"]["time"].as<f32>();
                }
                graphics->SetSkySettings(skySettings);

                SnowEngine::BloomSettings bloomSettings;
                if (sceneNode["settings"]["bloom"]) {
                    bloomSettings.Threshold =
                        sceneNode["settings"]["bloom"]["threshold"].as<f32>();
                    bloomSettings.Radius =
                        sceneNode["settings"]["bloom"]["radius"].as<f32>();
                }
                graphics->SetBloomSettings(bloomSettings);

                SnowEngine::CompositeSettings compositeSettings;
                if (sceneNode["settings"]["composite"]) {
                    compositeSettings.BloomIntensity =
                        sceneNode["settings"]["composite"]["bloomIntensity"]
                            .as<f32>();

                    compositeSettings.Exposure =
                        sceneNode["settings"]["composite"]["exposure"]
                            .as<f32>();
                }
                graphics->SetCompositeSettings(compositeSettings);

                if (sceneNode["settings"]["ambientLight"]) {
                    SnowEngine::AmbientLight ambientLight;
                    ambientLight.Color =
                        sceneNode["settings"]["ambientLight"]["color"]
                            .as<vec3>();
                    ambientLight.Intensity =
                        sceneNode["settings"]["ambientLight"]["intensity"]
                            .as<f32>();
                    graphics->SetAmbientLightSettings(ambientLight);
                }
            }

            if (sceneNode["editorCamera"]) {
                auto editorCamera = reinterpret_cast<SnowEditor::Editor *>(
                                        SnowEngine::Application::Get())
                                        ->GetEditorCamera();

                editorCamera->Target =
                    sceneNode["editorCamera"]["target"].as<vec3>();
                editorCamera->Distance =
                    sceneNode["editorCamera"]["distance"].as<f32>();
                editorCamera->Yaw = sceneNode["editorCamera"]["yaw"].as<f32>();
                editorCamera->Pitch =
                    sceneNode["editorCamera"]["pitch"].as<f32>();

                editorCamera->Fov = sceneNode["editorCamera"]["fov"].as<f32>();
                editorCamera->Width =
                    sceneNode["editorCamera"]["width"].as<f32>();
                editorCamera->Height =
                    sceneNode["editorCamera"]["height"].as<f32>();
            }

            for (const auto &entityNode : sceneNode["entities"]) {
                SnowEngine::Entity entity = scene->CreateEntity();
                for (const auto &componentNode : entityNode) {
                    std::string componentType =
                        componentNode.first.as<std::string>();
                    if (componentType == "tag") {
                        std::string tag =
                            componentNode.second.as<std::string>();
                        entity.AddComponent<SnowEngine::TagComponent>(tag);
                    } else if (componentType == "transform") {
                        auto &transform =
                            entity
                                .AddComponent<SnowEngine::TransformComponent>();
                        transform.Position =
                            componentNode.second["position"].as<vec3>();
                        transform.Rotation =
                            componentNode.second["rotation"].as<vec3>();
                        transform.Scale =
                            componentNode.second["scale"].as<vec3>();
                    } else if (componentType == "model") {
                        // Legacy project files store the model as a plain
                        // path string; newer files use a map with the path
                        // plus per-mesh material overrides.
                        std::string modelPath;
                        const YAML::Node *overrides = nullptr;
                        if (componentNode.second.IsMap()) {
                            if (!componentNode.second["path"]) {
                                continue;
                            }
                            modelPath = componentNode.second["path"]
                                            .as<std::string>();
                            overrides = &componentNode.second;
                        } else {
                            modelPath =
                                componentNode.second.as<std::string>();
                        }

                        std::filesystem::path absoluteModelPath =
                            project.mProjectPath / modelPath;

                        SnowEngine::Asset<SnowEngine::Model> model =
                            SnowEngine::AssetLoader::LoadModel(
                                absoluteModelPath.string());
                        if (model.IsValid() && overrides != nullptr &&
                            ((*overrides)["materials"] ||
                             (*overrides)["children"])) {
                            // Give this entity an independent materials
                            // vector so overrides do not leak into other
                            // entities loading the same model file.
                            model =
                                SnowEngine::AssetLoader::CloneModelShell(model);
                            if (model.IsValid()) {
                                ApplyModelOverrides(model, *overrides);
                            }
                        }
                        entity.AddComponent<SnowEngine::ModelComponent>(
                            model, absoluteModelPath.string());
                    } else if (componentType == "directionalLight") {
                        SnowEngine::DirectionalLight lightData{
                            .Direction =
                                componentNode.second["direction"].as<vec3>(),
                            .Color = componentNode.second["color"].as<vec3>(),
                            .Intensity =
                                componentNode.second["intensity"].as<f32>()};

                        auto light = SnowEngine::Application::Get()
                                         ->GetGraphicsLayer()
                                         ->GetLightManager()
                                         .AddDirectionalLight(lightData);

                        entity.AddComponent<
                            SnowEngine::DirectionalLightComponent>(light);
                    } else if (componentType == "pointLight") {
                        SnowEngine::PointLight lightData{
                            .Position =
                                componentNode.second["position"].as<vec3>(),
                            .Color = componentNode.second["color"].as<vec3>(),
                            .Radius = componentNode.second["radius"].as<f32>(),
                            .Intensity =
                                componentNode.second["intensity"].as<f32>(),
                            .Falloff =
                                componentNode.second["falloff"].as<f32>()};

                        auto light = SnowEngine::Application::Get()
                                         ->GetGraphicsLayer()
                                         ->GetLightManager()
                                         .AddPointLight(lightData);

                        entity.AddComponent<SnowEngine::PointLightComponent>(
                            light);
                    } else if (componentType == "spotLight") {
                        SnowEngine::SpotLight lightData{
                            .Position =
                                componentNode.second["position"].as<vec3>(),
                            .Direction =
                                componentNode.second["direction"].as<vec3>(),
                            .Color = componentNode.second["color"].as<vec3>(),
                            .InnerCutoff =
                                componentNode.second["innerCutoff"].as<f32>(),
                            .OuterCutoff =
                                componentNode.second["outerCutoff"].as<f32>(),
                            .Intensity =
                                componentNode.second["intensity"].as<f32>(),
                            .Radius = componentNode.second["radius"].as<f32>(),
                            .Falloff =
                                componentNode.second["falloff"].as<f32>()};

                        auto light = SnowEngine::Application::Get()
                                         ->GetGraphicsLayer()
                                         ->GetLightManager()
                                         .AddSpotLight(lightData);

                        entity.AddComponent<SnowEngine::SpotLightComponent>(
                            light);
                    }
                }
            }
        }
    }

    return project;
}

std::shared_ptr<SnowEngine::Scene> Project::AddScene() {
    auto scene = std::make_shared<SnowEngine::Scene>();
    mActiveScene = scene;
    mScenes.push_back(scene);
    return mActiveScene;
}

void Project::SetActiveScene(std::shared_ptr<SnowEngine::Scene> scene) {
    mActiveScene = scene;
}

void Project::Serialize() const {
    std::filesystem::create_directories(mProjectPath / ".snow");
    std::filesystem::create_directories(mProjectPath / "Assets");

    YAML::Node config;
    config["name"] = mName;
    for (const auto &scene : mScenes) {
        YAML::Node sceneNode;
        sceneNode["active"] = (scene == mActiveScene);

        {
            const auto *graphics =
                SnowEngine::Application::Get()->GetGraphicsLayer();

            const auto skySettings = graphics->GetSkySettings();
            sceneNode["settings"]["sky"]["sunPosition"] =
                skySettings.SunPosition;
            sceneNode["settings"]["sky"]["sunIntensity"] =
                skySettings.SunIntensity;
            sceneNode["settings"]["sky"]["time"] = skySettings.Time;

            const auto compositeSettings = graphics->GetCompositeSettings();
            sceneNode["settings"]["composite"]["exposure"] =
                compositeSettings.Exposure;
            sceneNode["settings"]["composite"]["bloomIntensity"] =
                compositeSettings.BloomIntensity;

            const auto ambientLight = graphics->GetAmbientLightSettings();
            sceneNode["settings"]["ambientLight"]["color"] = ambientLight.Color;
            sceneNode["settings"]["ambientLight"]["intensity"] =
                ambientLight.Intensity;

            const auto bloomSettings = graphics->GetBloomSettings();
            sceneNode["settings"]["bloom"]["radius"] = bloomSettings.Radius;
            sceneNode["settings"]["bloom"]["threshold"] =
                bloomSettings.Threshold;
        }
        {
            const auto editorCamera = reinterpret_cast<SnowEditor::Editor *>(
                                          SnowEngine::Application::Get())
                                          ->GetEditorCamera();

            sceneNode["editorCamera"]["target"] = editorCamera->Target;
            sceneNode["editorCamera"]["distance"] = editorCamera->Distance;
            sceneNode["editorCamera"]["yaw"] = editorCamera->Yaw;
            sceneNode["editorCamera"]["pitch"] = editorCamera->Pitch;
            sceneNode["editorCamera"]["fov"] = editorCamera->Fov;
            sceneNode["editorCamera"]["width"] = editorCamera->Width;
            sceneNode["editorCamera"]["height"] = editorCamera->Height;
        }
        sceneNode["entities"] = YAML::Node(YAML::NodeType::Sequence);
        scene->ForEach<SnowEngine::TagComponent>([&](SnowEngine::Entity entity,
                                                     SnowEngine::TagComponent
                                                         &tag) {
            YAML::Node entityNode;

            entityNode["tag"] = tag.Tag;

            if (entity.HasComponent<SnowEngine::TransformComponent>()) {
                auto &transform =
                    entity.GetComponent<SnowEngine::TransformComponent>();
                entityNode["transform"]["position"] = transform.Position;
                entityNode["transform"]["rotation"] = transform.Rotation;
                entityNode["transform"]["scale"] = transform.Scale;
            }
            if (entity.HasComponent<SnowEngine::ModelComponent>()) {
                auto &model = entity.GetComponent<SnowEngine::ModelComponent>();
                YAML::Node modelNode;
                modelNode["path"] =
                    std::filesystem::relative(model.Path, mProjectPath)
                        .string();
                SerializeModelMaterials(modelNode, model.Model);
                entityNode["model"] = modelNode;
            }
            if (entity.HasComponent<SnowEngine::DirectionalLightComponent>()) {
                auto &light =
                    entity
                        .GetComponent<SnowEngine::DirectionalLightComponent>();
                entityNode["directionalLight"]["direction"] =
                    light.Light.Direction;
                entityNode["directionalLight"]["color"] = light.Light.Color;
                entityNode["directionalLight"]["intensity"] =
                    light.Light.Intensity;
            }
            if (entity.HasComponent<SnowEngine::PointLightComponent>()) {
                auto &light =
                    entity.GetComponent<SnowEngine::PointLightComponent>();
                entityNode["pointLight"]["position"] = light.Light.Position;
                entityNode["pointLight"]["color"] = light.Light.Color;
                entityNode["pointLight"]["radius"] = light.Light.Radius;
                entityNode["pointLight"]["intensity"] = light.Light.Intensity;
                entityNode["pointLight"]["falloff"] = light.Light.Falloff;
            }
            if (entity.HasComponent<SnowEngine::SpotLightComponent>()) {
                auto &light =
                    entity.GetComponent<SnowEngine::SpotLightComponent>();
                entityNode["spotLight"]["position"] = light.Light.Position;
                entityNode["spotLight"]["direction"] = light.Light.Direction;
                entityNode["spotLight"]["color"] = light.Light.Color;
                entityNode["spotLight"]["innerCutoff"] =
                    light.Light.InnerCutoff;
                entityNode["spotLight"]["outerCutoff"] =
                    light.Light.OuterCutoff;
                entityNode["spotLight"]["intensity"] = light.Light.Intensity;
                entityNode["spotLight"]["radius"] = light.Light.Radius;
                entityNode["spotLight"]["falloff"] = light.Light.Falloff;
            }

            sceneNode["entities"].push_back(entityNode);
        });

        config["scenes"].push_back(sceneNode);
    }

    std::ofstream fout((mProjectPath / ".snow/project.yaml").string());
    fout << config;
}

void Project::ImportAsset(const std::filesystem::path &path) {
    std::filesystem::path destination =
        mProjectPath / "Assets" / path.filename().string();

    for (auto &item : std::filesystem::recursive_directory_iterator(path)) {
        if (item.is_regular_file()) {
            std::filesystem::path relativePath =
                std::filesystem::relative(item.path(), path);
            std::filesystem::path destinationPath = destination / relativePath;
            std::filesystem::create_directories(destinationPath.parent_path());
            std::filesystem::copy_file(
                item.path(), destinationPath,
                std::filesystem::copy_options::overwrite_existing);
        }
    }
}
} // namespace SnowEditor