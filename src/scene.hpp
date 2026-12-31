#ifndef SCENE_HPP
#define SCENE_HPP

#include <SDL3/SDL.h>
#include <SDL3/SDL_gpu.h>
#include <glm/glm.hpp>
#include <span>
#include <string>
#include "app_state.hpp"

SDL_AppResult Init(AppState *state);
SDL_AppResult Iterate(AppState *state);
SDL_AppResult Quit(AppState *state);
SDL_AppResult OnEvent(AppState *state, SDL_Event *event);

SDL_GPUShader *LoadShader(SDL_GPUDevice *device, SDL_GPUShaderStage stage, std::string_view shaderFilename);
SDL_GPUGraphicsPipeline *CreatePipeline(SDL_GPUDevice *device, SDL_Window *window,
                                        std::string_view vertexShaderFilename, std::string_view fragmentShaderFilename);
SDL_GPUBuffer *CreateVertexBuffer(SDL_GPUDevice *device, std::span<glm::vec3> vertices);

#endif // SCENE_HPP