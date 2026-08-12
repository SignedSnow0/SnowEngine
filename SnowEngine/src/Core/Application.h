#pragma once

#include <glm/glm.hpp>

#include "Graphics/Graphics.h"
#include "Graphics/Texture.h"
#include "RHI/VkCommandBuffer.h"
#include "RHI/VkCore.h"
#include "RHI/VkSurface.h"
#include "Scene.h"
#include "Window.h"

namespace SnowEngine {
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
    std::shared_ptr<VkCommandBuffer> CommandBuffer() const {
        return mCommandBuffer;
    }
    std::shared_ptr<VkSurface> Surface() const { return mSurface; }
    std::shared_ptr<VkRenderPass> RenderPass() const { return mRenderPass; }
    std::vector<std::shared_ptr<VkFramebuffer>> Framebuffers() const {
        return mSurface->Framebuffers();
    }
    std::shared_ptr<VkCore> GraphicsCore() const { return mVulkan; }
    std::shared_ptr<Scene> ActiveScene() const { return mScene; }
    void SetActiveScene(std::shared_ptr<Scene> scene) { mScene = scene; }
    Graphics *GraphicsLayer() const { return mGraphicsLayer; }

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

    std::shared_ptr<VkCore> mVulkan;
    std::shared_ptr<VkSurface> mSurface;
    std::shared_ptr<VkRenderPass> mRenderPass;
    std::shared_ptr<VkCommandBuffer> mCommandBuffer;

    std::shared_ptr<Scene> mScene;

    std::vector<ILayer *> mLayers;
    Graphics *mGraphicsLayer;

    static Application *sInstance;
};

Application *CreateApplication();
} // namespace SnowEngine