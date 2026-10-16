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

            const char *debugViews[] = {
                "Final",         "Motion Vectors", "Albedo (G-Buffer)",
                "Normal (G-Buffer)", "G-Buffer Depth", "Scene Color",
                "Scene Depth",   "Bloom",          "Indirect Light"};
            static_assert(IM_ARRAYSIZE(debugViews) ==
                              static_cast<size_t>(
                                  SnowEngine::CompositeDebugView::Indirect) +
                                  1,
                          "Debug view list out of sync with CompositeDebugView");
            ImGui::Combo("Debug View", &compositeSettings.DebugView,
                         debugViews, IM_ARRAYSIZE(debugViews));
            if (compositeSettings.DebugView ==
                static_cast<::i32>(
                    SnowEngine::CompositeDebugView::Motion)) {
                Controls::Scalar("Motion Scale",
                                 compositeSettings.MotionScale, 20.0f, 0.5f,
                                 0.0f, FLT_MAX, 0, "%.1f");
            }
            graphics->SetCompositeSettings(compositeSettings);
        }

        if (ImGui::CollapsingHeader("Lighting")) {
            SnowEngine::Graphics *graphics =
                SnowEngine::Application::Get()->GetGraphicsLayer();

            SnowEngine::AmbientLight ambientLight =
                graphics->GetAmbientLightSettings();
            Controls::Color("Color", ambientLight.Color);
            Controls::Scalar("Intensity", ambientLight.Intensity, 1.0f, 0.1f,
                             0.0f);
            graphics->SetAmbientLightSettings(ambientLight);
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
    }
    ImGui::End();
}
} // namespace SnowEditor