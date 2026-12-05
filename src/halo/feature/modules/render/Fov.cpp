#include "imgui.h"
#include "src/halo/api/api.h"
#include "src/halo/feature/IModule.h"

class Fov:public IModule {
public:
    Fov() : IModule("Fov") {
    }

    void OnRender() override {
        static int g_fov = 90;

        ImGui::Begin("Fov Setting");

        ImGui::Text("Fov is working");
        ImGui::SliderInt("FOV", &g_fov, 60, 160);
        SetFov(g_fov);

        ImGui::End();
    };
};