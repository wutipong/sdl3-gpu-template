#ifndef SCENE_HPP
#define SCENE_HPP

#include <SDL3/SDL.h>
#include <SDL3/SDL_gpu.h>
#include <glm/glm.hpp>
#include <span>
#include <string>

SDL_AppResult Init(SDL_GPUDevice *device, SDL_Window *window);
SDL_AppResult Iterate(SDL_GPUDevice *device, SDL_GPUTexture *swapchain_texture, SDL_GPUCommandBuffer *command_buffer);
SDL_AppResult Quit(SDL_GPUDevice *device);
SDL_AppResult OnEvent(void *appstate, SDL_Event *event);

SDL_GPUShader *LoadShader(SDL_GPUDevice *device, SDL_GPUShaderStage stage, std::string_view shaderFilename);
SDL_GPUGraphicsPipeline *CreatePipeline(SDL_GPUDevice *device, SDL_Window *window);
SDL_GPUBuffer *CreateVertexBuffer(SDL_GPUDevice *device, std::span<glm::vec3> vertices);

#endif // SCENE_HPP