// A property editor window. Two unrelated classes are edited by the same
// function, property_editor::edit_properties, in property_editor.h.
//
//     props-example-imgui_editor              open the window
//     props-example-imgui_editor --frames 60  close it after 60 frames
//     props-example-imgui_editor --headless   build the interface without a window
#include "property_editor.h"

#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>

#include <GLFW/glfw3.h>

#include <cstdlib>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>

struct Light {
    std::string name = "key light";
    bool enabled = true;
    double intensity = 0.8;
    int shadow_map = 1024;
    float range = 25.0f;
    const int id = 7;

    static void reg() {
        props::registry::class_<Light>()
            .prop("name", &Light::name, "help=shown in the scene tree")
            .prop("enabled", &Light::enabled)
            .prop("intensity", &Light::intensity, "min=0;max=1;help=0 is off, 1 is full")
            .prop("shadow_map", &Light::shadow_map, "min=256;max=4096;help=shadow map size in pixels")
            .prop("range", &Light::range, "min=0;step=0.1;help=distance the light reaches")
            .prop("id", &Light::id, "help=fixed when the light is created");
    }
};

class Player {
public:
    static void reg() {
        props::registry::class_<Player>()
            .prop("name", &Player::name)
            .reg("level", &Player::get_level, &Player::set_level, "min=1;max=99")
            .prop("health", &Player::health, "min=0;max=100")
            .prop("invincible", &Player::invincible)
            .reg("power", &Player::power, "help=level times health, computed");
    }

    std::string name = "Ada";
    double health = 72.5;
    bool invincible = false;

    int get_level() const { return level; }
    void set_level(int v) { level = v; }
    double power() const { return level * health; }

private:
    int level = 42;
};

template <class T>
std::string dump(const T& object) {
    std::ostringstream out;
    props::registry::for_each<T>([&](const props::property& p) {
        out << p.name << " = " << p.template get<T, std::string>(&object) << '\n';
    });
    return out.str();
}

// One frame of the interface. Returns the number of property widgets drawn.
int draw(Light& light, Player& player) {
    int widgets = 0;
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::Begin("Properties", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse);

    if (ImGui::CollapsingHeader("Light", ImGuiTreeNodeFlags_DefaultOpen)) {
        widgets += property_editor::edit_properties(light);
    }
    if (ImGui::CollapsingHeader("Player", ImGuiTreeNodeFlags_DefaultOpen)) {
        widgets += property_editor::edit_properties(player);
    }
    if (ImGui::CollapsingHeader("Current values", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::TextUnformatted(dump(light).c_str());
        ImGui::Separator();
        ImGui::TextUnformatted(dump(player).c_str());
    }

    ImGui::End();
    return widgets;
}

// Builds the interface for a few frames with no window and no graphics.
int run_headless(Light& light, Player& player) {
    ImGuiIO& io = ImGui::GetIO();
    unsigned char* pixels = nullptr;
    int width = 0, height = 0;
    io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);

    int widgets = 0;
    for (int frame = 0; frame < 3; ++frame) {
        io.DisplaySize = ImVec2(640, 720);
        io.DeltaTime = 1.0f / 60.0f;
        ImGui::NewFrame();
        widgets = draw(light, player);
        ImGui::Render();
    }
    std::cout << "drew " << widgets << " property widgets without a window\n";
    return widgets == 11 ? 0 : 1; // 6 of Light and 5 of Player
}

int run_window(Light& light, Player& player, long max_frames) {
    if (!glfwInit()) {
        std::cerr << "cannot initialise GLFW; try --headless\n";
        return 1;
    }
#ifdef __APPLE__
    const char* glsl_version = "#version 150";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#else
    const char* glsl_version = "#version 130";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
#endif
    GLFWwindow* window = glfwCreateWindow(640, 720, "props: property editor", nullptr, nullptr);
    if (!window) {
        std::cerr << "cannot open a window; try --headless\n";
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init(glsl_version);

    for (long frame = 0; !glfwWindowShouldClose(window) && (max_frames <= 0 || frame < max_frames); ++frame) {
        glfwPollEvents();
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        draw(light, player);
        ImGui::Render();

        int width = 0, height = 0;
        glfwGetFramebufferSize(window, &width, &height);
        glViewport(0, 0, width, height);
        glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}

int main(int argc, char** argv) {
    bool headless = false;
    long max_frames = 0;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--headless") == 0) {
            headless = true;
        } else if (std::strcmp(argv[i], "--frames") == 0 && i + 1 < argc) {
            max_frames = std::strtol(argv[++i], nullptr, 10);
        } else {
            std::cerr << "usage: " << argv[0] << " [--headless] [--frames N]\n";
            return 2;
        }
    }

    Light::reg();
    Player::reg();
    Light light;
    Player player;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr; // do not write imgui.ini next to the program
    ImGui::StyleColorsDark();

    const int result = headless ? run_headless(light, player) : run_window(light, player, max_frames);

    ImGui::DestroyContext();
    return result;
}
