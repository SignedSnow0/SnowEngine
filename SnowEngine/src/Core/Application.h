#pragma once

#include <glm/glm.hpp>

#include "Core/Scene.h"
#include "Core/Window.h"
#include "Graphics/Graphics.h"
#include "Graphics/Texture.h"


namespace SnowEngine {
namespace Vulkan {
class VkCore;
class VkSurface;
class VkRenderPass;
class VkCommandBuffer;
} // namespace Vulkan

enum class ColorSpace { Linear, sRGB };

struct ApplicationSettings {
    std::string WindowTitle{"SnowEngine App"};
    uint32_t WindowWidth{1280};
    uint32_t WindowHeight{720};
    bool WindowResizable{true};
    bool WindowDecorated{true};
    ColorSpace WindowColorSpace{ColorSpace::sRGB};

    bool UseDepth{false};
};

class Application {
public:
    virtual ~Application() = default;

    std::shared_ptr<Window> GetWindow() const { return mWindow; }
    std::shared_ptr<Vulkan::VkCommandBuffer> GetCommandBuffer() const {
        return mCommandBuffer;
    }
    std::shared_ptr<Vulkan::VkSurface> GetSurface() const { return mSurface; }
    std::shared_ptr<Vulkan::VkRenderPass> GetRenderPass() const {
        return mRenderPass;
    }
    std::shared_ptr<Vulkan::VkCore> GetGraphicsCore() const { return mVulkan; }
    std::shared_ptr<Scene> GetActiveScene() const { return mScene; }
    void SetActiveScene(std::shared_ptr<Scene> scene) { mScene = scene; }
    Graphics *GetGraphicsLayer() const { return mGraphicsLayer; }

    void Run();

    static Application *Get() { return sInstance; }

protected:
    virtual void OnUpdate(float dt) {};
    virtual void OnRender(float dt) {};

    virtual void OnInit() {};
    virtual void OnShutdown() {};

    void AddGraphicsLayer(Graphics *qgraphicsLayer);

    void AddLayer(ILayer *layer);
    void RemoveLayer(ILayer *layer);

    virtual ApplicationSettings CreateSettings() {
        return ApplicationSettings();
    };

private:
    void Init(ApplicationSettings settings);
    void Shutdown();

    std::shared_ptr<Window> mWindow;

    std::shared_ptr<Vulkan::VkCore> mVulkan;
    std::shared_ptr<Vulkan::VkSurface> mSurface;
    std::shared_ptr<Vulkan::VkRenderPass> mRenderPass;
    std::shared_ptr<Vulkan::VkCommandBuffer> mCommandBuffer;

    std::shared_ptr<Scene> mScene;

    std::vector<ILayer *> mLayers;
    Graphics *mGraphicsLayer;

    static Application *sInstance;
};

Application *CreateApplication();
} // namespace SnowEngine