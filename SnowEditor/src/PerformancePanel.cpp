#include "PerformancePanel.h"

#include "Graphics/Graphics.h"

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

        // Display render statistics
        SnowEngine::Graphics *graphics =
            SnowEngine::Application::Get()->GetGraphicsLayer();
        if (graphics && graphics->IsGpuCullingEnabled()) {
            const auto &stats = graphics->GetRenderStats();

            ImGui::Separator();
            ImGui::Text("Render Statistics");
            ImGui::TextDisabled("GPU counters from the last completed frame");

            const auto drawPass =
                [](const char *label,
                   const SnowEngine::RenderStats::PassStats &pass) {
                    if (!pass.Valid) {
                        ImGui::Text("%s: waiting for GPU stats", label);
                        return;
                    }
                    ImGui::Text(
                        "%s: %u/%u verts, %u/%u inst, %u/%u meshlets",
                        label, pass.DrawnVertices, pass.TotalVertices,
                        pass.DrawnInstances, pass.TotalInstances,
                        pass.DrawnMeshlets, pass.TotalMeshlets);
                };

            drawPass("Main View", stats.MainView);

            if (stats.Prepass.Valid) {
                drawPass("Depth Prepass", stats.Prepass);
            } else {
                ImGui::Text("Depth Prepass: %s",
                            graphics->IsOcclusionCullingEnabled()
                                ? "waiting for GPU stats"
                                : "disabled (occlusion culling off)");
            }

            drawPass("Shadows", stats.Shadows);
            if (stats.Shadows.Valid) {
                ImGui::Text("  Cascades recorded: %u", stats.Shadows.DrawCalls);
            }

            // Totals
            ImGui::Text("Total Drawn: %u verts, %u inst, %u meshlets",
                        stats.TotalVerticesDrawn, stats.TotalInstancesDrawn,
                        stats.TotalMeshletsDrawn);

            if (ImGui::IsItemHovered()) {
                ImGui::BeginTooltip();
                ImGui::TextUnformatted(
                    "Drawn vertices are the sum of the vertexCount of every "
                    "meshlet emitted by the task shader.\nTotals cover every "
                    "meshlet in the scene. Shadow totals are per cascade.");
                ImGui::EndTooltip();
            }
        } else {
            ImGui::Separator();
            ImGui::Text("Render Statistics");
            ImGui::TextDisabled("GPU culling disabled");
        }
    }
    ImGui::End();
}
} // namespace SnowEditor