#include "PerformancePanel.h"

namespace SnowEditor {
void PerformancePanel::Render() {
    if (ImGui::Begin("Performance")) {

        f32 gpuWaitTime = SnowEngine::Profiler::Get().GetElapsed("GPU wait");
        f32 globalUpdateTime =
            SnowEngine::Profiler::Get().GetElapsed("Global Update");
        f32 globalRenderTime =
            SnowEngine::Profiler::Get().GetElapsed("Global Render");
        f32 graphicsUpdateTime =
            SnowEngine::Profiler::Get().GetElapsed("Graphics Update");
        f32 graphicsRenderTime =
            SnowEngine::Profiler::Get().GetElapsed("Graphics Render");

        ImGui::Text("GPU Wait Time: %.3f ms", gpuWaitTime * 1000.0f);
        ImGui::Text("Global Update Time: %.3f ms", globalUpdateTime * 1000.0f);
        ImGui::Text("Global Render Time: %.3f ms", globalRenderTime * 1000.0f);
        ImGui::Text("Graphics Update Time: %.3f ms",
                    graphicsUpdateTime * 1000.0f);
        ImGui::Text("Graphics Render Time: %.3f ms",
                    graphicsRenderTime * 1000.0f);
    }
    ImGui::End();
}
} // namespace SnowEditor