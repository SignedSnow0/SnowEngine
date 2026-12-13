#include "SettingsPanel.h"

#include "Controls.h"

namespace SnowEditor {
void SettingsPanel::Render() {
    if (ImGui::Begin("Settings")) {
        if (ImGui::CollapsingHeader("Sky")) {
            SnowEngine::Graphics *graphics =
                SnowEngine::Application::Get()->GetGraphicsLayer();
            SnowEngine::SkySettings skySettings = graphics->GetSkySettings();

            Controls::PointOnSphere("Sun direction", skySettings.SunPosition);

            Controls::Scalar("Sun intensity", skySettings.SunIntensity, 1.0f,
                             0.1f, 0.0f);

            Controls::Scalar("Time", skySettings.Time, 0.0f, 0.1f, 0.0f,
                             FLT_MAX);

            graphics->SetSkySettings(skySettings);
        }

        if (ImGui::CollapsingHeader("Post Processing")) {
            SnowEngine::Graphics *graphics =
                SnowEngine::Application::Get()->GetGraphicsLayer();

            SnowEngine::BloomSettings bloomSettings =
                graphics->GetBloomSettings();
            Controls::Scalar("Treshold", bloomSettings.Threshold, 1.0f, 0.01f,
                             0.0f, FLT_MAX, 0, "%.3f");
            Controls::Scalar("Bloom Radius", bloomSettings.Radius, 0.005f,
                             0.01f, 0.0f, FLT_MAX, 0, "%.3f");
            graphics->SetBloomSettings(bloomSettings);

            SnowEngine::CompositeSettings compositeSettings =
                graphics->GetCompositeSettings();
            Controls::Scalar("Bloom Intensity",
                             compositeSettings.BloomIntensity, 1.0f, 0.1f,
                             0.0f);
            Controls::Scalar("Exposure", compositeSettings.Exposure, 1.0f,
                             0.01f, 0.0, FLT_MAX, 0, "%.3f");

            const char *debugViews[] = {"Final",
                                        "Motion",
                                        "Albedo",
                                        "Normal",
                                        "Metallic/Roughness/AO",
                                        "Emissive",
                                        "Indirect Light"};
            static_assert(
                IM_ARRAYSIZE(debugViews) ==
                    static_cast<size_t>(
                        SnowEngine::CompositeDebugView::Indirect) +
                        1,
                "Debug view list out of sync with CompositeDebugView");
            ImGui::Combo("Debug View", &compositeSettings.DebugView, debugViews,
                         IM_ARRAYSIZE(debugViews));
            if (compositeSettings.DebugView ==
                static_cast<::i32>(SnowEngine::CompositeDebugView::Motion)) {
                Controls::Scalar("Motion Scale", compositeSettings.MotionScale,
                                 20.0f, 0.5f, 0.0f, FLT_MAX, 0, "%.1f");
            }
            if (compositeSettings.DebugView ==
                static_cast<::i32>(
                    SnowEngine::CompositeDebugView::MetallicRoughnessAo)) {
                bool showAO = compositeSettings.ShowAOMetalnessRoughness.x != 0;
                bool showMetalness =
                    compositeSettings.ShowAOMetalnessRoughness.y != 0;
                bool showRoughness =
                    compositeSettings.ShowAOMetalnessRoughness.z != 0;
                if ( ImGui::Checkbox("Show Ambient Occlusion", &showAO)) {
                    compositeSettings.ShowAOMetalnessRoughness.x =
                        showAO ? 1 : 0;
                }
                if ( ImGui::Checkbox("Show Metalness", &showMetalness)) {
                    compositeSettings.ShowAOMetalnessRoughness.y =
                        showMetalness ? 1 : 0;
                }
                if ( ImGui::Checkbox("Show Roughness", &showRoughness)) {
                    compositeSettings.ShowAOMetalnessRoughness.z =
                        showRoughness ? 1 : 0;
                }
            }
            graphics->SetCompositeSettings(compositeSettings);
        }

        if (ImGui::CollapsingHeader("Shadows")) {
            SnowEngine::Graphics *graphics =
                SnowEngine::Application::Get()->GetGraphicsLayer();

            SnowEngine::ShadowMapping *shadowMapping =
                graphics->GetShadowMapping();

            f32 splitLambda = shadowMapping->GetSplitLambda();
            Controls::Scalar("Split Lambda", splitLambda, 0.95f, 0.01f, 0.0f,
                             1.0f);
            shadowMapping->SetSplitLambda(splitLambda);
        }

        if (ImGui::CollapsingHeader("Rendering")) {
            SnowEngine::Graphics *graphics =
                SnowEngine::Application::Get()->GetGraphicsLayer();

            bool gpuCulling = graphics->IsGpuCullingEnabled();
            if (ImGui::Checkbox("GPU Culling", &gpuCulling)) {
                graphics->SetGpuCullingEnabled(gpuCulling);
            }
            bool occlusionCulling = graphics->IsOcclusionCullingEnabled();
            if (ImGui::Checkbox("HZB Occlusion Culling", &occlusionCulling)) {
                graphics->SetOcclusionCullingEnabled(occlusionCulling);
            }
            ImGui::TextDisabled(
                "Unchecked GPU Culling uses the CPU draw-list path.");
        }
    }
    ImGui::End();
}
} // namespace SnowEditor