#include "Project.h"

#include <yaml-cpp/yaml.h>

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

        rhs.x = node[0].as<float>();
        rhs.y = node[1].as<float>();
        rhs.z = node[2].as<float>();
        return true;
    }
};
} // namespace YAML

namespace SnowEditor {
Project Project::Create(const std::filesystem::path &path,
                        const std::string &name) {
    Project project;
    project.mProjectPath = path;
    project.mName = name;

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
        if (sceneNode["active"].as<bool>()) {
            project.mActiveScene = scene;
        }

        for (const auto &entityNode : sceneNode["entities"]) {
            SnowEngine::Entity entity = scene->CreateEntity();
            for (const auto &componentNode : entityNode) {
                std::string componentType =
                    componentNode.first.as<std::string>();
                if (componentType == "tag") {
                    std::string tag = componentNode.second.as<std::string>();
                    entity.AddComponent<SnowEngine::TagComponent>(tag);
                } else if (componentType == "transform") {
                    auto &transform =
                        entity.AddComponent<SnowEngine::TransformComponent>();
                    transform.Position =
                        componentNode.second["position"].as<glm::vec3>();
                    transform.Rotation =
                        componentNode.second["rotation"].as<glm::vec3>();
                    transform.Scale =
                        componentNode.second["scale"].as<glm::vec3>();
                } else if (componentType == "model") {
                    std::string modelPath =
                        componentNode.second.as<std::string>();

                    std::filesystem::path absoluteModelPath =
                        project.mProjectPath / modelPath;

                    SnowEngine::Asset<SnowEngine::Model> model =
                        SnowEngine::AssetLoader::LoadModel(
                            absoluteModelPath.string());
                    entity.AddComponent<SnowEngine::ModelComponent>(
                        model, absoluteModelPath.string());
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
    std::filesystem::create_directories(mProjectPath / "Imported");

    YAML::Node config;
    config["name"] = mName;
    for (const auto &scene : mScenes) {
        YAML::Node sceneNode;
        sceneNode["active"] = (scene == mActiveScene);
        sceneNode["entities"] = YAML::Node(YAML::NodeType::Sequence);

        scene->ForEach<SnowEngine::TagComponent>(
            [&](SnowEngine::Entity entity, SnowEngine::TagComponent &tag) {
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
                    auto &model =
                        entity.GetComponent<SnowEngine::ModelComponent>();
                    entityNode["model"] =
                        std::filesystem::relative(model.Path, mProjectPath)
                            .string();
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
        mProjectPath / "Imported" / path.filename().string();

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