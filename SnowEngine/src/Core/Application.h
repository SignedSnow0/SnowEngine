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

    Window *GetWindow() const { return mWindow; }
    VkCommandBuffer *CommandBuffer() const { return mCommandBuffer; }
    VkSurface *Surface() const { return mSurface; }
    VkRenderPass *RenderPass() const { return mRenderPass; }
    std::vector<VkFramebuffer *> Framebuffers() const {
        return mSurface->Framebuffers();
    }
    VkCore *GraphicsCore() const { return mVulkan; }
    Scene *ActiveScene() const { return mScene; }
    Graphics *GraphicsLayer() const { return mGraphicsLayer; }

    void Run();

    static Application *Get() { return sInstance; }

protected:
    virtual void OnUpdate(float dt) {};
    virtual void OnRender(float dt) {};

    virtual void OnInit() {};
    virtual void OnShutdown() {};

    void AddGraphicsLayer(Graphics *graphicsLayer);

    void AddLayer(ILayer *layer);
    void RemoveLayer(ILayer *layer);

    virtual ApplicationSettings CreateSettings() {
        return ApplicationSettings();
    };

private:
    void Init(ApplicationSettings settings);
    void Shutdown();

    Window *mWindow;

    VkCore *mVulkan;
    VkSurface *mSurface;
    VkRenderPass *mRenderPass;
    VkCommandBuffer *mCommandBuffer;

    Scene *mScene;

    std::vector<ILayer *> mLayers;
    Graphics *mGraphicsLayer;

    static Application *sInstance;
};

Application *CreateApplication();
} // namespace SnowEngine