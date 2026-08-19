#pragma once

#include <filesystem>

#include <SnowEngine.h>

namespace SnowEditor {
class Project {
public:
    static Project Create(const std::filesystem::path &path,
                          const std::string &name);
    static Project Load(const std::filesystem::path &path);
    ~Project() = default;

    std::shared_ptr<SnowEngine::Scene> ActiveScene() const {
        return mActiveScene;
    }

    std::shared_ptr<SnowEngine::Scene> AddScene();
    void SetActiveScene(std::shared_ptr<SnowEngine::Scene> scene);
    std::shared_ptr<SnowEngine::Scene> ActiveScene() { return mActiveScene; }
    const std::string &Name() const { return mName; }
    const std::filesystem::path &Path() const { return mProjectPath; }

    void Serialize() const;

    void ImportAsset(const std::filesystem::path &path);

private:
    Project() = default;

    std::filesystem::path mProjectPath;

    std::vector<std::shared_ptr<SnowEngine::Scene>> mScenes;
    std::shared_ptr<SnowEngine::Scene> mActiveScene;

    std::string mName;
};
} // namespace SnowEditor