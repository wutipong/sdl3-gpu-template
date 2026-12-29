#define SDL_MAIN_USE_CALLBACKS

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlgpu3.h>
#include "scene.hpp"

constexpr int WINDOW_MINIMUM_WIDTH = 1280;
constexpr int WINDOW_MINIMUM_HEIGHT = 720;
constexpr char WINDOW_TITLE[] = "SDL3 GPU template";
constexpr auto WINDOW_FLAGS = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
constexpr SDL_FColor clear_color = {0.1f, 0.1f, 0.1f, 1.0f};

namespace
{
    SDL_Window *window;
    SDL_GPUDevice *device;
    ImGuiStyle unscaled_style;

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
    SDL_SetGPUSwapchainParameters(device, window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, SDL_GPU_PRESENTMODE_VSYNC);

    IMGUI_CHECKVERSION();

    ImGui::CreateContext();
    unscaled_style = ImGui::GetStyle();

    ImGui_ImplSDL3_InitForSDLGPU(window);
    ImGui_ImplSDLGPU3_InitInfo init_info = {.Device = device,
                                            .ColorTargetFormat = SDL_GetGPUSwapchainTextureFormat(device, window),
                                            .MSAASamples = SDL_GPU_SAMPLECOUNT_1,
                                            .SwapchainComposition = SDL_GPU_SWAPCHAINCOMPOSITION_SDR,
                                            .PresentMode = SDL_GPU_PRESENTMODE_VSYNC};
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
    }

    ImGui::EndFrame();
    ImGui::Render();

    if (hello)
    {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Hello", "Hello World", window);
    }

    ImDrawData *draw_data = ImGui::GetDrawData();

    SDL_GPUCommandBuffer *command_buffer = SDL_AcquireGPUCommandBuffer(device); // Acquire a GPU command buffer

    SDL_GPUTexture *swapchain_texture;
    SDL_WaitAndAcquireGPUSwapchainTexture(command_buffer, window, &swapchain_texture, nullptr,
                                          nullptr); // Acquire a swapchain texture

    if (swapchain_texture != nullptr)
    {
        // This is mandatory: call ImGui_ImplSDLGPU3_PrepareDrawData() to upload the vertex/index buffer!
        ImGui_ImplSDLGPU3_PrepareDrawData(draw_data, command_buffer);

        // Setup and start a render pass
        SDL_GPUColorTargetInfo target_info = {.texture = swapchain_texture,
                                              .clear_color = clear_color,
                                              .load_op = SDL_GPU_LOADOP_CLEAR,
                                              .store_op = SDL_GPU_STOREOP_STORE,
                                              .mip_level = 0,
                                              .layer_or_depth_plane = 0,
                                              .cycle = false};
        SDL_GPURenderPass *render_pass = SDL_BeginGPURenderPass(command_buffer, &target_info, 1, nullptr);

        Iterate(device, render_pass);

        // Render ImGui
        ImGui_ImplSDLGPU3_RenderDrawData(draw_data, command_buffer, render_pass);

        SDL_EndGPURenderPass(render_pass);
    }

    // Submit the command buffer
    SDL_SubmitGPUCommandBuffer(command_buffer);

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

    return SDL_APP_CONTINUE;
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