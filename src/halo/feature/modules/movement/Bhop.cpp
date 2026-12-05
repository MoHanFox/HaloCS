#include "imgui.h"
#include "src/halo/feature/IModule.h"

class Bhop:public IModule {
public:
    Bhop() : IModule("Bhop") {
    }

    void OnRender() override {
        ImGui::Begin("Bhop Setting");

        ImGui::Text("Bhop is working");

        ImGui::End();
    };
};