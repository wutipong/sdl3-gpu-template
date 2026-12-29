#ifndef SCENE_HPP
#define SCENE_HPP

#include <SDL3/SDL.h>
#include <SDL3/SDL_gpu.h>
#include <string>
#include <span>
#include <glm/glm.hpp>

SDL_AppResult Init(SDL_GPUDevice* device, SDL_Window* window);
SDL_AppResult Iterate(SDL_GPUDevice* device, SDL_GPURenderPass* renderPass);
SDL_AppResult Quit(SDL_GPUDevice* device);

SDL_GPUShader* LoadShader(SDL_GPUDevice* device, std::string_view shaderFilename);
SDL_GPUGraphicsPipeline* CreatePipeline(SDL_GPUDevice* device, SDL_Window* window);
SDL_GPUBuffer* CreateVertexBuffer(SDL_GPUDevice* device, std::span<glm::vec3> vertices);

#endif // SCENE_HPP