#ifndef APP_STATE_HPP
#define APP_STATE_HPP

#include <SDL3/SDL.h>
#include <SDL3/SDL_gpu.h>
#include <any>
#include <imgui.h>
#include "frame_time_history.hpp"

struct AppState
{
    SDL_Window *window;
    SDL_GPUDevice *device;
    SDL_GPUCommandBuffer *command_buffer;
    SDL_GPUTexture *swapchainTexture;

    ImGuiStyle unscaled_style;
    FrameTimeHistory<> frameTimeHistory;

    std::any scene;
};

#endif // APP_STATE_HPP