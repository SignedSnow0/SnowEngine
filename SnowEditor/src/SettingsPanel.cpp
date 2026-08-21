#include "SettingsPanel.h"

#include "Controls.h"

namespace SnowEditor {
void SettingsPanel::Render() {
    if (ImGui::Begin("Settings")) {
        if (ImGui::CollapsingHeader("Sky")) {
            SnowEngine::Graphics *graphics =
                SnowEngine::Application::Get()->GetGraphicsLayer();
            SnowEngine::SkySettings skySettings = graphics->GetSkySettings();

            Controls::Vec3("Sun direction", skySettings.SunDirection,
                           glm::vec3(0.0f), 0.01f, -1.0f, 1.0f);

            Controls::Scalar("Time", skySettings.Time, 0.0f, 0.1f, 0.0f,
                             FLT_MAX);

            graphics->SetSkySettings(skySettings);
        }

        if (ImGui::CollapsingHeader("Post Processing")) {
            SnowEngine::Graphics *graphics =
                SnowEngine::Application::Get()->GetGraphicsLayer();
            b8 enablePostProcessing = graphics->GetEnablePostProcessing();

            if (ImGui::Checkbox("Enable Post Processing",
                                &enablePostProcessing)) {
                graphics->SetEnablePostProcessing(enablePostProcessing);
            }
        }
    }
    ImGui::End();
}
} // namespace SnowEditor