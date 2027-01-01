#ifndef SCENE_HPP
#define SCENE_HPP

#include <SDL3/SDL.h>
#include <SDL3/SDL_gpu.h>
#include <glm/glm.hpp>
#include <span>
#include <string>
#include "app_state.hpp"

struct Vertex
{
    glm::vec3 position;
    glm::vec3 normal;
    glm::vec2 texcoord;
};

struct Light
{
    alignas(16) glm::vec3 position{};
    alignas(16) glm::vec3 color{};
};

struct SceneState
{
    SDL_GPUGraphicsPipeline *pipeline = nullptr;

    SDL_GPUBuffer *vertexBuffer = nullptr;
    SDL_GPUBuffer *indexBuffer = nullptr;

    Light light = {.position = glm::vec3(5.0f, 3.0f, 2.0f), .color = glm::vec3(1.0f, 0.0f, 0.5f)};

    std::vector<Vertex> vertices = {};
    std::vector<uint32_t> indices = {};

    glm::vec3 cameraPosition = glm::vec3(0.0f, 0.0f, 0.0f);
    glm::mat4 viewProj = glm::mat4(1.0f);
    glm::mat4 model = glm::mat4(1.0f);

    glm::vec3 lightPosition = glm::vec3(0.0f, 0.0f, 0.0f);
    glm::vec3 lightColor = glm::vec3(1.0f);

    SDL_FColor clearColor = {0.1f, 0.1f, 0.1f, 1.0f};
};

SDL_AppResult Init(AppState *state);
SDL_AppResult UI(AppState *state);
SDL_AppResult Iterate(AppState *state);
SDL_AppResult Quit(AppState *state);
SDL_AppResult OnEvent(AppState *state, SDL_Event *event);

SDL_GPUShader *LoadShader(SDL_GPUDevice *device, SDL_GPUShaderStage stage, std::string_view shaderFilename,
                          Uint32 numUniformBuffers);
SDL_GPUGraphicsPipeline *CreatePipeline(SDL_GPUDevice *device, SDL_Window *window,
                                        std::string_view vertexShaderFilename, uint32_t numVertexUniformBuffers,
                                        std::string_view fragmentShaderFilename, uint32_t numFragmentUniformBuffers);

SDL_GPUBuffer *CreateVertexBuffer(SDL_GPUDevice *device, std::span<Vertex> vertices);
SDL_GPUBuffer *CreateIndexBuffer(SDL_GPUDevice *device, std::span<uint32_t> indices);

std::optional<std::tuple<std::vector<Vertex>, std::vector<uint32_t>>> LoadGLTF(std::string_view path);

#endif // SCENE_HPP