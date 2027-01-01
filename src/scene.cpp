#include "scene.hpp"

#include <SDL3/SDL.h>
#include <array>
#include <fastgltf/core.hpp>
#include <fastgltf/glm_element_traits.hpp>
#include <fastgltf/tools.hpp>
#include <filesystem>
#include <format>

#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

SDL_GPUShader *LoadShader(SDL_GPUDevice *device, SDL_GPUShaderStage stage, std::string_view shaderFilename,
                          Uint32 numUniformBuffers)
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
        .num_samplers = 0,
        .num_storage_textures = 0,
        .num_storage_buffers = 0,
        .num_uniform_buffers = numUniformBuffers,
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

    scene.pipeline = CreatePipeline(state->device, state->window, "positions.vert", 2, "solidcolor.frag", 1 );
    if (!scene.pipeline)
    {
        SDL_Log("Failed to create graphics pipeline!");
        return SDL_APP_FAILURE;
    }

    auto gltfData = LoadGLTF("assets/cube.glb");
    if (!gltfData)
    {
        SDL_Log("Failed to load glTF model!");
        return SDL_APP_FAILURE;
    }
    std::tie(scene.vertices, scene.indices) = *gltfData;

    scene.vertexBuffer = CreateVertexBuffer(state->device, std::span<Vertex>(scene.vertices));
    if (!scene.vertexBuffer)
    {
        SDL_Log("Failed to create vertex buffer!");
        return SDL_APP_FAILURE;
    }

    scene.indexBuffer = CreateIndexBuffer(state->device, std::span<uint32_t>(scene.indices));
    if (!scene.indexBuffer)
    {
        SDL_Log("Failed to create index buffer!");
        return SDL_APP_FAILURE;
    }

    int w, h;
    SDL_GetWindowSize(state->window, &w, &h);

    scene.model = glm::mat4(1.0f);
    scene.cameraPosition = glm::vec3(10.0f, 10.0f, 10.0f);

    glm::mat4 view = glm::lookAt(scene.cameraPosition, glm::vec3(0.0f, 0.0f, -1.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    glm::mat4 proj = glm::perspective(glm::radians(45.0f), static_cast<float>(w) / static_cast<float>(h), 0.1f, 100.0f);

    scene.viewProj = proj * view;

    return SDL_APP_CONTINUE;
}

SDL_AppResult UI(AppState *state)
{
    auto &scene = std::any_cast<SceneState &>(state->scene);

    if (ImGui::Begin("Scene"))
    {
        ImGui::Text("Camera Position: (%.2f, %.2f, %.2f)", scene.cameraPosition.x, scene.cameraPosition.y,
                    scene.cameraPosition.z);
        ImGui::SliderFloat3("Light Position", glm::value_ptr(scene.light.position), -10.0f, 10.0f);
        ImGui::ColorEdit3("Light Color", glm::value_ptr(scene.light.color));
    }
    ImGui::End();

    return SDL_APP_CONTINUE;
}

SDL_AppResult Quit(AppState *state)
{
    auto &scene = std::any_cast<SceneState &>(state->scene);

    SDL_ReleaseGPUGraphicsPipeline(state->device, scene.pipeline);
    SDL_ReleaseGPUBuffer(state->device, scene.vertexBuffer);
    SDL_ReleaseGPUBuffer(state->device, scene.indexBuffer);

    return SDL_APP_CONTINUE;
}

SDL_AppResult OnEvent(AppState *state, SDL_Event *event) { return SDL_APP_CONTINUE; }

SDL_GPUGraphicsPipeline *CreatePipeline(SDL_GPUDevice *device, SDL_Window *window,
                                        std::string_view vertexShaderFilename, uint32_t numVertexUniformBuffers,
                                        std::string_view fragmentShaderFilename, uint32_t numFragmentUniformBuffers)
{
    auto vertexShader = LoadShader(device, SDL_GPU_SHADERSTAGE_VERTEX, vertexShaderFilename, numVertexUniformBuffers);
    if (!vertexShader)
    {
        SDL_Log("Failed to load vertex shader!");
        return nullptr;
    }
    auto fragmentShader =
        LoadShader(device, SDL_GPU_SHADERSTAGE_FRAGMENT, fragmentShaderFilename, numFragmentUniformBuffers);
    if (!fragmentShader)
    {
        SDL_Log("Failed to load fragment shader!");
        SDL_ReleaseGPUShader(device, vertexShader);
        return nullptr;
    }

    std::array vertexBufferDescriptions{
        SDL_GPUVertexBufferDescription{
            .slot = 0,
            .pitch = sizeof(Vertex),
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
        SDL_GPUVertexAttribute{
            .location = 1,
            .buffer_slot = 0,
            .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
            .offset = 3 * sizeof(float),
        },
        SDL_GPUVertexAttribute{
            .location = 2,
            .buffer_slot = 0,
            .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
            .offset = 6 * sizeof(float),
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
                .cull_mode = SDL_GPU_CULLMODE_BACK,
                .front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE,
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

SDL_GPUBuffer *CreateVertexBuffer(SDL_GPUDevice *device, std::span<Vertex> vertices)
{
    Uint32 verticesSize = vertices.size() * sizeof(Vertex);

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

    Vertex *transferData = static_cast<Vertex *>(SDL_MapGPUTransferBuffer(device, transferBuffer, false));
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

SDL_GPUBuffer *CreateIndexBuffer(SDL_GPUDevice *device, std::span<uint32_t> indices)
{
    Uint32 indicesSize = indices.size() * sizeof(uint32_t);
    SDL_GPUBufferCreateInfo indexBufferCreateInfo = SDL_GPUBufferCreateInfo{
        .usage = SDL_GPU_BUFFERUSAGE_INDEX,
        .size = indicesSize,
    };
    auto indexBuffer = SDL_CreateGPUBuffer(device, &indexBufferCreateInfo);
    if (indexBuffer == nullptr)
    {
        SDL_Log("Couldn't create index buffer: %s", SDL_GetError());
        return nullptr;
    }

    SDL_GPUTransferBufferCreateInfo transferBufferCreateInfo = SDL_GPUTransferBufferCreateInfo{
        .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD,
        .size = indicesSize,
    };
    SDL_GPUTransferBuffer *transferBuffer = SDL_CreateGPUTransferBuffer(device, &transferBufferCreateInfo);
    if (transferBuffer == nullptr)
    {
        SDL_Log("Couldn't create transfer buffer: %s", SDL_GetError());
        return nullptr;
    }

    uint32_t *transferData = static_cast<uint32_t *>(SDL_MapGPUTransferBuffer(device, transferBuffer, false));
    if (transferData == nullptr)
    {
        SDL_Log("Couldn't map transfer buffer: %s", SDL_GetError());
        SDL_ReleaseGPUTransferBuffer(device, transferBuffer);
        return nullptr;
    }
    memcpy(transferData, indices.data(), indicesSize);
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
        .buffer = indexBuffer,
        .offset = 0,
        .size = indicesSize,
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

    return indexBuffer;
}

SDL_AppResult Iterate(AppState *state)
{
    auto &scene = std::any_cast<SceneState &>(state->scene);
    SDL_GPUColorTargetInfo target_info = {.texture = state->swapchainTexture,
                                          .mip_level = 0,
                                          .layer_or_depth_plane = 0,
                                          .clear_color = scene.clearColor,
                                          .load_op = SDL_GPU_LOADOP_CLEAR,
                                          .store_op = SDL_GPU_STOREOP_STORE,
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

    SDL_GPUBufferBinding indexBuffer = {
        .buffer = scene.indexBuffer,
        .offset = 0,
    };

    SDL_BindGPUIndexBuffer(renderPass, &indexBuffer, SDL_GPU_INDEXELEMENTSIZE_32BIT);
    SDL_PushGPUVertexUniformData(state->command_buffer, 0, &scene.viewProj, sizeof(glm::mat4));
    SDL_PushGPUVertexUniformData(state->command_buffer, 1, &scene.model, sizeof(glm::mat4));

    SDL_PushGPUFragmentUniformData(state->command_buffer, 0, &scene.light, sizeof(Light));

    SDL_DrawGPUIndexedPrimitives(renderPass, scene.indices.size(), 1, 0, 0, 0);

    SDL_EndGPURenderPass(renderPass);

    return SDL_APP_CONTINUE;
}

std::optional<std::tuple<std::vector<Vertex>, std::vector<uint32_t>>> LoadGLTF(std::string_view path)
{
    std::filesystem::path fullPath = std::filesystem::path(SDL_GetBasePath()) / path;
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;

    auto data = fastgltf::GltfDataBuffer::FromPath(fullPath);

    if (data.error() != fastgltf::Error::None)
    {
        SDL_Log("Failed to load GLTF file: %s", fullPath.string().c_str());
        return std::nullopt;
    }

    constexpr auto options = fastgltf::Options::LoadExternalBuffers | fastgltf::Options::GenerateMeshIndices;

    fastgltf::Parser parser;
    auto asset = parser.loadGltf(data.get(), fullPath.parent_path(), options);
    if (auto error = asset.error(); error != fastgltf::Error::None)
    {
        SDL_Log("Failed to parse glTF: %s", std::string(fastgltf::getErrorMessage(error)).c_str());
        return std::nullopt;
    }

    fastgltf::Asset &gltf = asset.get();
    if (gltf.meshes.empty())
    {
        SDL_Log("No meshes found in GLTF file: %s", fullPath.string().c_str());
        return std::nullopt;
    }

    auto &mesh = gltf.meshes[0];
    auto posIt = mesh.primitives[0].findAttribute("POSITION");

    if (posIt == mesh.primitives[0].attributes.end())
    {
        SDL_Log("No POSITION attribute found in mesh: %s", fullPath.string().c_str());
        return std::nullopt;
    }
    const auto &posAccessor = gltf.accessors[posIt->accessorIndex];

    vertices.resize(posAccessor.count);
    fastgltf::iterateAccessorWithIndex<glm::vec3>(gltf, posAccessor, [&](glm::vec3 pos, std::size_t idx)
                                                  { vertices[idx].position = pos; });


    if (auto normIt = mesh.primitives[0].findAttribute("NORMAL"); normIt != mesh.primitives[0].attributes.end())
    {
        const auto &normAccessor = gltf.accessors[normIt->accessorIndex];
        fastgltf::iterateAccessorWithIndex<glm::vec3>(gltf, normAccessor, [&](glm::vec3 normal, std::size_t idx)
                                                      { vertices[idx].normal = normal; });
    }

    if (auto uvIt = mesh.primitives[0].findAttribute("TEXCOORD_0"); uvIt != mesh.primitives[0].attributes.end())
    {
        const auto &uvAccessor = gltf.accessors[uvIt->accessorIndex];
        fastgltf::iterateAccessorWithIndex<glm::vec2>(gltf, uvAccessor, [&](glm::vec2 uv, std::size_t idx)
                                                      { vertices[idx].texcoord = uv; });
    }

    // 4. Indices (Optional)
    if (mesh.primitives[0].indicesAccessor.has_value())
    {
        const auto &indexAccessor = gltf.accessors[*mesh.primitives[0].indicesAccessor];
        indices.resize(indexAccessor.count);

        fastgltf::iterateAccessorWithIndex<std::uint32_t>(gltf, indexAccessor, [&](std::uint32_t index, std::size_t idx)
                                                          { indices[idx] = index; });
    }

    return std::make_tuple(vertices, indices);
}