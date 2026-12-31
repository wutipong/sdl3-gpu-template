#include "scene.hpp"
#include <SDL3/SDL.h>
#include <array>
#include <filesystem>
#include <format>

struct SceneState
{
    SDL_GPUGraphicsPipeline *pipeline = nullptr;
    SDL_GPUBuffer *vertexBuffer = nullptr;
    std::array<glm::vec3, 3> vertices{
        glm::vec3{-1.0f, -1.0f, 0.0f}, // Bottom-Left
        glm::vec3{1.0f, -1.0f, 0.0f}, // Bottom-Right
        glm::vec3{0.0f, 1.0f, 0.0f}, // Top-Middle
    };

    SDL_FColor clearColor = {0.1f, 0.1f, 0.1f, 1.0f};
};


SDL_GPUShader *LoadShader(SDL_GPUDevice *device, SDL_GPUShaderStage stage, std::string_view shaderFilename)
{
    std::filesystem::path fullPath = std::filesystem::path(SDL_GetBasePath()) / "shaders";
    SDL_GPUShaderFormat format = SDL_GPU_SHADERFORMAT_INVALID;
    const char *entrypoint;

    SDL_GPUShaderFormat backendFormats = SDL_GetGPUShaderFormats(device);
    if (backendFormats & SDL_GPU_SHADERFORMAT_SPIRV)
    {
        fullPath /= std::format("{}.spv", shaderFilename);
        format = SDL_GPU_SHADERFORMAT_SPIRV;
        entrypoint = "main";
    }
    else if (backendFormats & SDL_GPU_SHADERFORMAT_MSL)
    {
        fullPath /= std::format("{}.msl", shaderFilename);
        format = SDL_GPU_SHADERFORMAT_MSL;
        entrypoint = "main0";
    }
    else if (backendFormats & SDL_GPU_SHADERFORMAT_DXIL)
    {
        fullPath /= std::format("{}.dxil", shaderFilename);
        format = SDL_GPU_SHADERFORMAT_DXIL;
        entrypoint = "main";
    }
    else
    {
        SDL_Log("Couldn't find a supported shader format for backend %s!", SDL_GetGPUDeviceDriver(device));
        return nullptr;
    }

    size_t fileSize;
    void *code = SDL_LoadFile(fullPath.string().c_str(), &fileSize);
    if (code == nullptr)
    {
        SDL_Log("Couldn't load shader file from disk!\n\t%s", SDL_GetError());
        return nullptr;
    }

    SDL_GPUShaderCreateInfo shaderInfo = SDL_GPUShaderCreateInfo{
        .code_size = fileSize,
        .code = static_cast<Uint8 *>(code),
        .entrypoint = entrypoint,
        .format = format,
        .stage = stage,
    };
    SDL_GPUShader *shader = SDL_CreateGPUShader(device, &shaderInfo);
    if (shader == nullptr)
    {
        SDL_Log("Couldn't create shader from file %s: %s", fullPath.c_str(), SDL_GetError());
        SDL_free(code);
        return nullptr;
    }
    SDL_free(code);
    return shader;
}

SDL_AppResult Init(AppState *state)
{
    state->scene = SceneState{};
    auto &scene = std::any_cast<SceneState &>(state->scene);

    scene.pipeline = CreatePipeline(state->device, state->window, "positions.vert", "solidcolor.frag");
    if (!scene.pipeline)
    {
        SDL_Log("Failed to create graphics pipeline!");
        return SDL_APP_FAILURE;
    }

    scene.vertexBuffer = CreateVertexBuffer(state->device, std::span<glm::vec3>(scene.vertices));
    if (!scene.vertexBuffer)
    {
        SDL_Log("Failed to create vertex buffer!");
        return SDL_APP_FAILURE;
    }
    return SDL_APP_CONTINUE;
}

SDL_AppResult Quit(AppState *state)
{
    auto &scene = std::any_cast<SceneState &>(state->scene);

    SDL_ReleaseGPUGraphicsPipeline(state->device, scene.pipeline);
    SDL_ReleaseGPUBuffer(state->device, scene.vertexBuffer);
    return SDL_APP_CONTINUE;
}

SDL_AppResult OnEvent(AppState *state, SDL_Event *event) { return SDL_APP_CONTINUE; }

SDL_GPUGraphicsPipeline *CreatePipeline(SDL_GPUDevice *device, SDL_Window *window,
                                        std::string_view vertexShaderFilename, std::string_view fragmentShaderFilename)
{
    auto vertexShader = LoadShader(device, SDL_GPU_SHADERSTAGE_VERTEX, vertexShaderFilename);
    if (!vertexShader)
    {
        SDL_Log("Failed to load vertex shader!");
        return nullptr;
    }
    auto fragmentShader = LoadShader(device, SDL_GPU_SHADERSTAGE_FRAGMENT, fragmentShaderFilename);
    if (!fragmentShader)
    {
        SDL_Log("Failed to load fragment shader!");
        SDL_ReleaseGPUShader(device, vertexShader);
        return nullptr;
    }

    std::array vertexBufferDescriptions{
        SDL_GPUVertexBufferDescription{
            .slot = 0,
            .pitch = sizeof(glm::vec3),
            .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX,
            .instance_step_rate = 0,
        },
    };

    std::array vertexAttributes{
        SDL_GPUVertexAttribute{
            .location = 0,
            .buffer_slot = 0,
            .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
            .offset = 0 * sizeof(float),
        },
    };

    std::array colorTargetDescriptions{
        SDL_GPUColorTargetDescription{.format = SDL_GetGPUSwapchainTextureFormat(device, window)}};

    SDL_GPUGraphicsPipelineCreateInfo pipelineCreateInfo = SDL_GPUGraphicsPipelineCreateInfo{
        .vertex_shader = vertexShader,
        .fragment_shader = fragmentShader,
        .vertex_input_state =
            SDL_GPUVertexInputState{
                .vertex_buffer_descriptions = vertexBufferDescriptions.data(),
                .num_vertex_buffers = vertexBufferDescriptions.size(),
                .vertex_attributes = vertexAttributes.data(),
                .num_vertex_attributes = vertexAttributes.size(),
            },
        .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
        .rasterizer_state =
            SDL_GPURasterizerState{
                .fill_mode = SDL_GPU_FILLMODE_FILL,
            },
        .target_info =
            SDL_GPUGraphicsPipelineTargetInfo{
                .color_target_descriptions = colorTargetDescriptions.data(),
                .num_color_targets = colorTargetDescriptions.size(),
            },
    };
    auto pipeline = SDL_CreateGPUGraphicsPipeline(device, &pipelineCreateInfo);
    if (pipeline == nullptr)
    {
        SDL_Log("Couldn't create graphics pipeline! %s", SDL_GetError());
        return nullptr;
    }

    SDL_ReleaseGPUShader(device, vertexShader);
    SDL_ReleaseGPUShader(device, fragmentShader);

    // Implement pipeline creation logic here
    return pipeline;
}

SDL_GPUBuffer *CreateVertexBuffer(SDL_GPUDevice *device, std::span<glm::vec3> vertices)
{
    Uint32 verticesSize = vertices.size() * sizeof(glm::vec3);

    SDL_GPUBufferCreateInfo vertexBufferCreateInfo = SDL_GPUBufferCreateInfo{
        .usage = SDL_GPU_BUFFERUSAGE_VERTEX,
        .size = verticesSize,
    };
    auto vertexBuffer = SDL_CreateGPUBuffer(device, &vertexBufferCreateInfo);
    if (vertexBuffer == nullptr)
    {
        SDL_Log("Couldn't create vertex buffer: %s", SDL_GetError());
        return nullptr;
    }

    SDL_GPUTransferBufferCreateInfo transferBufferCreateInfo = SDL_GPUTransferBufferCreateInfo{
        .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,
        .size = verticesSize,
    };
    SDL_GPUTransferBuffer *transferBuffer = SDL_CreateGPUTransferBuffer(device, &transferBufferCreateInfo);
    if (transferBuffer == nullptr)
    {
        SDL_Log("Couldn't create transfer buffer: %s", SDL_GetError());
        return nullptr;
    }

    glm::vec3 *transferData = static_cast<glm::vec3 *>(SDL_MapGPUTransferBuffer(device, transferBuffer, false));
    if (transferData == nullptr)
    {
        SDL_Log("Couldn't map transfer buffer: %s", SDL_GetError());
        SDL_ReleaseGPUTransferBuffer(device, transferBuffer);
        return nullptr;
    }
    memcpy(transferData, vertices.data(), verticesSize);
    SDL_UnmapGPUTransferBuffer(device, transferBuffer);

    SDL_GPUCommandBuffer *uploadCmdBuf = SDL_AcquireGPUCommandBuffer(device);
    if (uploadCmdBuf == nullptr)
    {
        SDL_Log("Couldn't acquire GPU command buffer: %s", SDL_GetError());
        return nullptr;
    }

    SDL_GPUCopyPass *copyPass = SDL_BeginGPUCopyPass(uploadCmdBuf);
    SDL_GPUTransferBufferLocation bufferLocation = SDL_GPUTransferBufferLocation{
        .transfer_buffer = transferBuffer,
        .offset = 0,
    };

    SDL_GPUBufferRegion bufferRegion = SDL_GPUBufferRegion{
        .buffer = vertexBuffer,
        .offset = 0,
        .size = verticesSize,
    };

    SDL_UploadToGPUBuffer(copyPass, &bufferLocation, &bufferRegion, false);

    SDL_EndGPUCopyPass(copyPass);
    if (!SDL_SubmitGPUCommandBuffer(uploadCmdBuf))
    {
        SDL_Log("Couldn't submit GPU command buffer: %s", SDL_GetError());
        SDL_ReleaseGPUTransferBuffer(device, transferBuffer);
        return nullptr;
    }

    SDL_ReleaseGPUTransferBuffer(device, transferBuffer);

    return vertexBuffer;
}

SDL_AppResult Iterate(AppState *state)
{
    auto &scene = std::any_cast<SceneState &>(state->scene);
    SDL_GPUColorTargetInfo target_info = {.texture = state->swapchainTexture,
                                          .clear_color = scene.clearColor,
                                          .load_op = SDL_GPU_LOADOP_CLEAR,
                                          .store_op = SDL_GPU_STOREOP_STORE,
                                          .mip_level = 0,
                                          .layer_or_depth_plane = 0,
                                          .cycle = false};

    SDL_GPURenderPass *renderPass = SDL_BeginGPURenderPass(state->command_buffer, &target_info, 1, nullptr);

    SDL_BindGPUGraphicsPipeline(renderPass, scene.pipeline);
    std::array vertexBuffers{
        SDL_GPUBufferBinding{
            .buffer = scene.vertexBuffer,
            .offset = 0,
        },
    };
    SDL_BindGPUVertexBuffers(renderPass, 0, vertexBuffers.data(), vertexBuffers.size());

    SDL_DrawGPUPrimitives(renderPass, scene.vertices.size(), 1, 0, 0);

    SDL_EndGPURenderPass(renderPass);

    return SDL_APP_CONTINUE;
}