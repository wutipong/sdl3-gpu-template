#define SDL_MAIN_USE_CALLBACKS

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <algorithm>
#include <array>
#include <cstddef>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlgpu3.h>
#include <numeric>
#include "scene.hpp"

constexpr int WINDOW_MINIMUM_WIDTH = 1280;
constexpr int WINDOW_MINIMUM_HEIGHT = 720;
constexpr char WINDOW_TITLE[] = "SDL3 GPU template";
constexpr auto WINDOW_FLAGS = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;

namespace
{
    template <std::size_t Capacity = 120>
    struct FrameTimeHistory
    {
        std::array<float, Capacity> samples{};
        std::size_t offset = 0;

        void push(float ms)
        {
            samples[offset] = ms;
            offset = (offset + 1) % Capacity;
        }

        float average() const
        {
            float sum = std::accumulate(samples.begin(), samples.end(), 0.0f);
            return sum / static_cast<float>(Capacity);
        }

        float max_sample() const { return *std::max_element(samples.begin(), samples.end()); }
    };

    SDL_Window *window;
    SDL_GPUDevice *device;
    ImGuiStyle unscaled_style;
    FrameTimeHistory<> frameTimeHistory;

    bool UpdateDisplayScale()
    {
        const float display_scale = SDL_GetWindowDisplayScale(window);
        const float pixel_density = SDL_GetWindowPixelDensity(window);
        if (display_scale <= 0.0f || pixel_density <= 0.0f)
        {
            SDL_LogError(SDL_LOG_CATEGORY_VIDEO, "Unable to get window display scale: %s", SDL_GetError());
            return false;
        }

        const float scale = display_scale / pixel_density;
        ImGuiStyle &style = ImGui::GetStyle();
        style = unscaled_style;
        style.ScaleAllSizes(scale);
        style.FontScaleDpi = scale;
        return true;
    }
} // namespace

SDL_AppResult SDL_AppInit(void **appstate, int argc, char **argv)
{
    SDL_Init(SDL_INIT_VIDEO);

    window = SDL_CreateWindow(WINDOW_TITLE, WINDOW_MINIMUM_WIDTH, WINDOW_MINIMUM_HEIGHT, WINDOW_FLAGS);
    if (window == nullptr)
    {
        SDL_LogError(SDL_LOG_CATEGORY_VIDEO, "Unable to create a new window.");
        return SDL_APP_FAILURE;
    }

    SDL_SetWindowMinimumSize(window, WINDOW_MINIMUM_WIDTH, WINDOW_MINIMUM_HEIGHT);

    device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL | SDL_GPU_SHADERFORMAT_MSL,
                                 true, nullptr);
    if (device == nullptr)
    {
        SDL_LogError(SDL_LOG_CATEGORY_GPU, "Unable to create a new renderer.");
        return SDL_APP_FAILURE;
    }

    if (!SDL_ClaimWindowForGPUDevice(device, window))
    {
        printf("Error: SDL_ClaimWindowForGPUDevice(): %s\n", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    SDL_SetGPUSwapchainParameters(device, window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, SDL_GPU_PRESENTMODE_IMMEDIATE);

    IMGUI_CHECKVERSION();

    ImGui::CreateContext();
    unscaled_style = ImGui::GetStyle();

    ImGui_ImplSDL3_InitForSDLGPU(window);
    ImGui_ImplSDLGPU3_InitInfo init_info = {.Device = device,
                                            .ColorTargetFormat = SDL_GetGPUSwapchainTextureFormat(device, window),
                                            .MSAASamples = SDL_GPU_SAMPLECOUNT_1,
                                            .SwapchainComposition = SDL_GPU_SWAPCHAINCOMPOSITION_SDR,
                                            .PresentMode = SDL_GPU_PRESENTMODE_IMMEDIATE};
    ImGui_ImplSDLGPU3_Init(&init_info);

    if (!UpdateDisplayScale())
    {
        return SDL_APP_FAILURE;
    }


    if (Init(device, window) != SDL_APP_CONTINUE)
    {
        return SDL_APP_FAILURE;
    }
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppIterate(void *appstate)
{
    auto startTime = SDL_GetTicksNS();

    ImGui_ImplSDLGPU3_NewFrame();
    ImGui_ImplSDL3_NewFrame();

    auto hello = false;
    ImGui::NewFrame();
    {
        if (ImGui::Begin("Hello"))
        {
            ImGui::Text("Hello, world!");
            if (ImGui::Button("Hello World"))
            {
                hello = true;
            }
        }
        ImGui::End();

        if (ImGui::Begin("Performance"))
        {
            float avg = frameTimeHistory.average();
            float max_ms = frameTimeHistory.max_sample();
            float fps = (avg > 0.0f) ? (1000.0f / avg) : 0.0f;

            char overlay[64];
            std::snprintf(overlay, sizeof(overlay), "Avg: %.2f ms (%.0f FPS) | Max: %.2f ms", avg, fps, max_ms);

            // Scale 0.0 ms to 33.3 ms (30 FPS ceiling) so 16.67 ms (60 FPS) sits right in the middle
            ImGui::PlotLines("##frametime", frameTimeHistory.samples.data(),
                             static_cast<int>(frameTimeHistory.samples.size()),
                             static_cast<int>(frameTimeHistory.offset), overlay, 0.0f, 33.33f, ImVec2(300.0f, 80.0f));
        }
        ImGui::End();
    }

    ImGui::EndFrame();
    ImGui::Render();

    if (hello)
    {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Hello", "Hello World", window);
    }


    SDL_GPUCommandBuffer *commandBuffer = SDL_AcquireGPUCommandBuffer(device); // Acquire a GPU command buffer

    SDL_GPUTexture *swapchainTexture;
    SDL_WaitAndAcquireGPUSwapchainTexture(commandBuffer, window, &swapchainTexture, nullptr,
                                          nullptr); // Acquire a swapchain texture

    if (swapchainTexture != nullptr)
    {

        if (Iterate(device, swapchainTexture, commandBuffer) != SDL_APP_CONTINUE)
        {
            SDL_Log("Iterate returned failure");
            return SDL_APP_FAILURE;
        }

        ImDrawData *drawData = ImGui::GetDrawData();

        // This is mandatory: call ImGui_ImplSDLGPU3_PrepareDrawData() to upload the vertex/index buffer!
        ImGui_ImplSDLGPU3_PrepareDrawData(drawData, commandBuffer);

        // Setup and start a render pass
        std::array targetInfo = {SDL_GPUColorTargetInfo{.texture = swapchainTexture,
                                                        .load_op = SDL_GPU_LOADOP_LOAD,
                                                        .store_op = SDL_GPU_STOREOP_STORE,
                                                        .mip_level = 0,
                                                        .layer_or_depth_plane = 0,
                                                        .cycle = false}};

        auto *renderPass = SDL_BeginGPURenderPass(commandBuffer, targetInfo.data(), targetInfo.size(), nullptr);

        // Render ImGui
        ImGui_ImplSDLGPU3_RenderDrawData(drawData, commandBuffer, renderPass);

        SDL_EndGPURenderPass(renderPass);
    }

    // Submit the command buffer
    SDL_SubmitGPUCommandBuffer(commandBuffer);

    auto endTime = SDL_GetTicksNS();
    frameTimeHistory.push((endTime - startTime) / 1'000'000.0f); // Convert nanoseconds to milliseconds

    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppEvent(void *appstate, SDL_Event *event)
{
    ImGui_ImplSDL3_ProcessEvent(event);
    if (event->type == SDL_EVENT_QUIT)
    {
        return SDL_APP_SUCCESS;
    }
    if (event->type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED && event->window.windowID == SDL_GetWindowID(window))
    {
        if (!UpdateDisplayScale())
        {
            return SDL_APP_FAILURE;
        }
    }

    return OnEvent(appstate, event);
}

void SDL_AppQuit(void *appstate, SDL_AppResult result)
{
    SDL_WaitForGPUIdle(device);
    Quit(device);

    ImGui_ImplSDL3_Shutdown();
    ImGui_ImplSDLGPU3_Shutdown();
    ImGui::DestroyContext();

    SDL_ReleaseWindowFromGPUDevice(device, window);
    SDL_DestroyGPUDevice(device);

    SDL_DestroyWindow(window);

    SDL_Quit();
}