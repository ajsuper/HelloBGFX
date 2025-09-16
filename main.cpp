#include "bgfx/bgfx.h"
#include "bgfx/platform.h"
#include <GLFW/glfw3.h>
#define GLFW_EXPOSE_NATIVE_WAYLAND
#include <GLFW/glfw3native.h>
#include <string.h>
#include <fstream>
#include <vector>
#define BX_CONFIG_DEBUG 1
#include "bx/math.h"
#include <iostream>
#include <unordered_map>
#include "json.hpp"

#define WINDOW_WIDTH 1600
#define WINDOW_HEIGHT 900

struct PosColorVertex {
    float x;
    float y;
    float z;
    uint32_t abgr;
};

using json = nlohmann::json;

enum UniformType {
    Float,
    Int,
    Vec2,
    Vec3,
    Bool,
    Vec4
};

enum UniformFlow {
    Input,
    Output
};

struct Uniform {
    uint uniformID;
    UniformType type;
    std::string name;
    UniformFlow flow;
};

struct Shader {
    uint shaderID;
    std::string filePath;
    std::vector<char> shaderFileContents;
};

enum TextureFormat {
    R1_BOOL,
    R8_INT,
    R8_UINT,
    R16_INT,
    R16_UINT,
    R16_FLOAT,
    R32_INT,
    R32_UINT,
    R32_FLOAT,

    RG8_INT,
    RG8_UINT,
    RG16_INT,
    RG16_UINT,
    RG16_FLOAT,
    RG32_INT,
    RG32_UINT,
    RG32_FLOAT,

    RGB8_INT,
    RGB8_UINT,

    RGBA8_INT,
    RGBA8_UINT,
    RGBA16_INT,
    RGBA16_UINT,
    RGBA16_FLOAT,
    RGBA32_INT,
    RGBA32_UINT,
    RGBA32_FLOAT
};

enum TextureOrigin {
    CreateNew,
    CPUBuffer
};

struct Texture {
    uint textureID;
    std::string name;
    bgfx::TextureFormat::Enum format;
    int resolutionX;
    int resolutionY;
    bool resizable;
    TextureOrigin origin;
};

struct FrameBuffer {
    uint frameBufferID;
    std::vector<uint> TextureIDs;
};

struct Resources {
    std::vector<Uniform> uniforms;
    std::vector<Shader> shaders;
    std::vector<Texture> textures;
    std::vector<FrameBuffer> FrameBuffers;
};

struct RenderPass {
    uint shaderID;
    std::vector<uint> frameBufferInputIDs;
    int frameBufferOutputID;
    std::vector<std::string> uniformInputNames;
    std::vector<std::string> uniformOutputNames;
};

struct DependencyGraph {
    std::vector<RenderPass> renderPasses;
};

struct RendererSpecification {
    std::ifstream resourceJSON;
    std::ifstream dependencyGraphJSON;
    Resources resources;
    DependencyGraph dependencyGraph;
};

const std::string RENDERER_PATH = "./renderer";

UniformType getUniformType(std::string type) {
    const std::unordered_map<std::string, UniformType> typeMap = {
        {"float", UniformType::Float},
        {"int", UniformType::Int},
        {"vec2", UniformType::Vec2},
        {"vec3", UniformType::Vec3},
        {"bool", UniformType::Bool},
        {"vec4", UniformType::Vec4}
    };

    auto it = typeMap.find(type);
    if(it != typeMap.end()) {
        return it->second;
    }
    throw std::invalid_argument("Unkown type: " + type);
}

UniformFlow getUniformFlow(std::string flow) {
    if(flow == "input") {
        return UniformFlow::Input;
    } else if(flow == "output") {
        return UniformFlow::Output;
    }

    throw std::invalid_argument("Unkown flow:" + flow + ". Use input or output");
}

static std::vector<char> readFile(const std::string& filename) {
    std::ifstream file(filename, std::ios::ate | std::ios::binary);

    if(!file.is_open()) {
        throw std::runtime_error("failed to open file!");
    }
    // ios::ate means read at the bottom of the file.
    size_t fileSize = (size_t) file.tellg();
    std::vector<char> buffer(fileSize);

    file.seekg(0);
    file.read(buffer.data(), fileSize);

    file.close();

    return buffer;
}

bgfx::TextureFormat::Enum getFormat(std::string format) {
    const std::unordered_map<std::string, bgfx::TextureFormat::Enum> formatMap = {
        // Single-channel formats (R)
        {"R1_INT",     bgfx::TextureFormat::R1},
        {"R8_INT",     bgfx::TextureFormat::R8I},
        {"R8_UINT",    bgfx::TextureFormat::R8U},
        {"R16_INT",    bgfx::TextureFormat::R16I},
        {"R16_UINT",   bgfx::TextureFormat::R16U},
        {"R16_FLOAT",  bgfx::TextureFormat::R16F},
        {"R32_INT",    bgfx::TextureFormat::R32I},
        {"R32_UINT",   bgfx::TextureFormat::R32U},
        {"R32_FLOAT",  bgfx::TextureFormat::R32F},

        // Two-channel formats (RG)
        {"RG8_INT",    bgfx::TextureFormat::RG8I},
        {"RG8_UINT",   bgfx::TextureFormat::RG8U},
        {"RG16_INT",   bgfx::TextureFormat::RG16I},
        {"RG16_UINT",  bgfx::TextureFormat::RG16U},
        {"RG16_FLOAT", bgfx::TextureFormat::RG16F},
        {"RG32_INT",   bgfx::TextureFormat::RG32I},
        {"RG32_UINT",  bgfx::TextureFormat::RG32U},
        {"RG32_FLOAT", bgfx::TextureFormat::RG32F},

        // Three-channel formats (RGB)
        {"RGB8_INT",   bgfx::TextureFormat::RGB8I},
        {"RGB8_UINT",  bgfx::TextureFormat::RGB8U},
        {"RGBA8_INT",  bgfx::TextureFormat::RGBA8I},
        {"RGBA8_UINT", bgfx::TextureFormat::RGBA8U},

        // Four-channel formats (RGBA)
        {"RGBA16_INT", bgfx::TextureFormat::RGBA16I},
        {"RGBA16_UINT", bgfx::TextureFormat::RGBA16U},
        {"RGBA16_FLOAT", bgfx::TextureFormat::RGBA16F},
        {"RGBA32_INT", bgfx::TextureFormat::RGBA32I},
        {"RGBA32_UINT", bgfx::TextureFormat::RGBA32U},
        {"RGBA32_FLOAT", bgfx::TextureFormat::RGBA32F}
    };

    auto it = formatMap.find(format);
    if(it != formatMap.end()) {
        return it->second;
    }
    throw std::invalid_argument("Unkown format: " + format);
}

TextureOrigin getOrigin(std::string origin) {
    const std::unordered_map<std::string, TextureOrigin> originMap = {
        {"CPUBuffer", TextureOrigin::CPUBuffer},
        {"CreateNew", TextureOrigin::CreateNew}
    };

    auto it = originMap.find(origin);
    if(it != originMap.end()) {
        return it->second;
    }
    throw std::invalid_argument("Unkown origin: " + origin);
}

RendererSpecification loadRenderer(std::string rendererPath) {
    RendererSpecification renderer;
    renderer.resourceJSON.open(rendererPath + "/resources.json");
    renderer.dependencyGraphJSON.open(rendererPath + "/render.json");

    nlohmann::json resourceData = json::parse(renderer.resourceJSON);
    nlohmann::json dependencyGraphData = json::parse(renderer.dependencyGraphJSON);

    for(const auto& uniform : resourceData["uniforms"]) {
        std::cout << "Uniform:: name: " << uniform["name"] << ", Type: " << uniform["type"] << ", flow: " << uniform["flow"] << std::endl;
        Uniform uniformResource;
        uniformResource.type = getUniformType(uniform["type"]);
        uniformResource.name = uniform["name"];
        uniformResource.flow = getUniformFlow(uniform["flow"]);
        renderer.resources.uniforms.emplace_back(uniformResource);
    }

    for(const auto& shader : resourceData["shaders"]) {
        std::cout << "Shader:: shaderID: " << shader["shaderID"] << ", path: " << shader["path"] << std::endl;
        Shader shaderResource;
        shaderResource.shaderID = shader["shaderID"];
        shaderResource.filePath = shader["path"];
        shaderResource.shaderFileContents = readFile(rendererPath);
        renderer.resources.shaders.emplace_back(shaderResource);
    }

    for(const auto& texture : resourceData["textures"]) {
        std::cout << "Uniform:: texID: " << texture["texID"] << 
                     ", name: " << texture["name"] << 
                     ", format: " << texture["format"] << 
                     ", resolution: (" << texture["resX"] << ", " << texture["resY"] << 
                     ") , resizable: " << texture["resizable"] << 
                     ", origin: " << texture["origin"] << std::endl;
        Texture textureResource;
        textureResource.textureID = texture["texID"];
        textureResource.name = texture["name"];
        textureResource.format = getFormat(texture["format"]);
        textureResource.resolutionX = texture["resX"];
        textureResource.resolutionY = texture["resY"];
        textureResource.resizable = texture["resizable"];
        textureResource.origin = getOrigin(texture["origin"]);
        renderer.resources.textures.emplace_back(textureResource);
    }

    for(const auto& frameBuffer : resourceData["framebuffers"]) {
        std::cout << "FrameBuffer:: fboID: " << frameBuffer["fboID"] <<
                     ", textureIDs: " << frameBuffer["textureIDs"] << std::endl;
        FrameBuffer frameBufferResource;
        frameBufferResource.frameBufferID = frameBuffer["fboID"];
        for(auto& textureID : frameBuffer["textureIDs"]) {
            frameBufferResource.TextureIDs.emplace_back(textureID);
        }
        renderer.resources.FrameBuffers.emplace_back(frameBufferResource);
    }
    std::cout << "Succesfully loaded frame buffers" << std::endl;

    for(const auto& renderPass : dependencyGraphData["renderer"]) {
        std::cout << "RenderPass:: shaderID: " << renderPass["shaderID"] << 
                     ", frameBufferInputIDs: " << renderPass["frameBufferInputIDs"] <<
                     ", frameBufferOutputIDs: " << renderPass["frameBufferOutputID"] <<
                     ", uniformInputNames: " << renderPass["uniformInputNames"] << std::endl;
        RenderPass renderPassDescription;
        renderPassDescription.shaderID = renderPass["shaderID"];
        
        for(auto& frameBufferInputID : renderPass["frameBufferInputIDs"]) {
            renderPassDescription.frameBufferInputIDs.emplace_back(frameBufferInputID);
        }
        
        renderPassDescription.frameBufferOutputID = renderPass["frameBufferOutputID"];

        for(auto& uniformInputName : renderPass["uniformInputNames"]) {
            renderPassDescription.uniformInputNames.emplace_back(uniformInputName);
        }
        renderer.dependencyGraph.renderPasses.emplace_back(renderPassDescription);
    }
    std::cout << "Succesfully loaded renderer!" << std::endl;
    return renderer;
}

struct Vec3Struct {
    int x;
};


// Full-screen quad vertices (NDC space: -1..1)
static PosColorVertex quadVertices[] = {
    { -1.0f,  1.0f, 0.0f, 0xffffffff }, // top-left
    {  1.0f,  1.0f, 0.0f, 0xffffffff }, // top-right
    { -1.0f, -1.0f, 0.0f, 0xffffffff }, // bottom-left
    {  1.0f, -1.0f, 0.0f, 0xffffffff }, // bottom-right
};

// Two triangles to cover the screen
static const uint16_t quadTriList[] = {
    0, 2, 1, // first triangle (top-left, bottom-left, top-right)
    1, 2, 3, // second triangle (top-right, bottom-left, bottom-right)
};

bgfx::ShaderHandle loadShader(const std::string& path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        fprintf(stderr, "Failed to open shader: %s\n", path.c_str());
        return BGFX_INVALID_HANDLE;
    }

    std::streamsize size = file.tellg();
    if (size <= 0) {
        fprintf(stderr, "Shader file is empty or error reading size: %s\n", path.c_str());
        return BGFX_INVALID_HANDLE;
    }
    file.seekg(0, std::ios::beg);

    std::vector<char> buffer(size);
    if (!file.read(buffer.data(), size)) {
        fprintf(stderr, "Failed to read shader: %s\n", path.c_str());
        return BGFX_INVALID_HANDLE;
    }

    const bgfx::Memory* mem = bgfx::copy(buffer.data(), static_cast<uint32_t>(size));
    return bgfx::createShader(mem);
}

struct BGFXResources {
    bgfx::ShaderHandle defaultVertexShader;
    std::unordered_map<uint, bgfx::UniformHandle> uniformHandles;
    std::unordered_map<uint, bgfx::ShaderHandle> shaderHandles;
    std::unordered_map<uint, bgfx::TextureHandle> textureHandles;
    std::unordered_map<uint, bgfx::UniformHandle> textureSamplerHandles;
    std::vector<int> texturesResizedWithWindow;
    std::unordered_map<uint, bgfx::TextureFormat::Enum> textureFormats;
    std::unordered_map<int, bgfx::FrameBufferHandle> frameBufferHandles;
    std::unordered_map<int, std::vector<uint>> frameBufferTextureMapping;
};

struct BGFXDependencyGraph {
    std::vector<std::pair<bgfx::UniformHandle, uint>> depdendencies;
    int windowWidth;
    int windowHeight;
    bgfx::FrameBufferHandle targetFrameBuffer;
    bgfx::ProgramHandle shaderProgram;
    uint renderPassID;
};

struct ConstructedRenderer {
    BGFXResources resources;
    std::vector<BGFXDependencyGraph> dependencyGraph;
};

struct RenderInstance {
    std::unordered_map<uint, RendererSpecification> renderers;    
    ConstructedRenderer constructedRenderer;
    GLFWwindow* window;
};

RenderInstance initializeRenderInstance(int width, int height, std::string name) {
    RenderInstance renderInstance;
    glfwInit();
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    GLFWwindow* window = glfwCreateWindow(width, height, name.c_str(), NULL, NULL);
    
    bgfx::PlatformData platformData;
    platformData.nwh = glfwGetWaylandWindow(window);
    platformData.type = bgfx::NativeWindowHandleType::Wayland;
    platformData.ndt = glfwGetWaylandDisplay();
    bgfx::setPlatformData(platformData);

    bgfx::Init bgfxInit;
    bgfxInit.type = bgfx::RendererType::Vulkan;
    bgfxInit.resolution.width = width;
    bgfxInit.resolution.height = height;
    bgfxInit.resolution.reset = BGFX_RESET_VSYNC;
    bgfxInit.platformData = platformData;
    bgfx::init(bgfxInit);

    renderInstance.window = window;
    return renderInstance;
}

RendererSpecification loadRendererSpecification(std::string rendererFilePath) {
    return loadRenderer(rendererFilePath); 
}

std::vector<bgfx::Attachment> getTextureAttachments(ConstructedRenderer& constructedRenderer, std::vector<uint> textureIDs) {
    std::vector<bgfx::TextureHandle> textures;
    for(size_t i = 0; i < textureIDs.size(); i++) {
        textures.emplace_back(constructedRenderer.resources.textureHandles.at(textureIDs[i]));
    }
    
    std::vector<bgfx::Attachment> attachments;
    for(auto texture : textures) {
        bgfx::Attachment attachment;
        attachment.init(texture);
        attachments.emplace_back(attachment);
    }

    return attachments;
}

bgfx::UniformType::Enum mapUniformType(UniformType uniformType) {
    bgfx::UniformType bgfxUniformType;
    return bgfx::UniformType::Vec4;       
};

std::vector<std::pair<bgfx::UniformHandle, uint>> getDependenciesList(RendererSpecification& rendererSpecification, ConstructedRenderer& constructedRenderer, RenderPass& renderPass) {
    std::cout << "Getting dependencies!" << std::endl;
    std::vector<std::pair<bgfx::UniformHandle, uint>> dependencies; 
    if(renderPass.frameBufferInputIDs.size() == 0) {
        return dependencies;
    }
    uint frameBufferInputID = renderPass.frameBufferInputIDs[0];
    std::vector<uint> textureIDs;
    for(size_t i = 0; i < rendererSpecification.resources.FrameBuffers.size(); i++) {
        if(rendererSpecification.resources.FrameBuffers[i].frameBufferID == frameBufferInputID) {
            textureIDs = rendererSpecification.resources.FrameBuffers[i].TextureIDs;
        }
    }

    for(size_t i = 0; i < textureIDs.size(); i++) {
        dependencies.emplace_back(
            constructedRenderer.resources.textureSamplerHandles[textureIDs[i]],
            textureIDs[i]
        );
    }
    std::cout << "Acquired Dependencies!!" << std::endl;
    return dependencies;
}

bgfx::ProgramHandle createShaderProgram(bgfx::ShaderHandle vertexShader, bgfx::ShaderHandle fragmentShaderHandle) {
    bgfx::ProgramHandle shaderProgram = bgfx::createProgram(vertexShader, fragmentShaderHandle, true);
    return shaderProgram;
}

ConstructedRenderer constructRendererSpecification(RendererSpecification& renderer, bgfx::ShaderHandle vertexShader) {
    ConstructedRenderer constructedRenderer;
    constructedRenderer.resources.defaultVertexShader = vertexShader;
    Resources& resources = renderer.resources;
    std::vector<RenderPass>& renderPasses = renderer.dependencyGraph.renderPasses;

    // Resources:
    for(size_t i = 0; i < resources.textures.size(); i++) {
        Texture texture = resources.textures[i];
        uint resX = texture.resolutionX;
        uint resY = texture.resolutionY;
        if(resX <= 0 || resY <= 0) {
            resX = 1;
            resY = 1;
        }

        if(texture.resizable == true) {
            constructedRenderer.resources.texturesResizedWithWindow.push_back(texture.textureID);
        }

        constructedRenderer.resources.textureHandles[texture.textureID] = bgfx::createTexture2D(
            uint16_t(std::max(1, texture.resolutionX)),
            uint16_t(std::max(1, texture.resolutionY)),
            false,
            1,
            texture.format, 
            BGFX_TEXTURE_RT
        );
        constructedRenderer.resources.textureSamplerHandles[texture.textureID] = bgfx::createUniform(texture.name.c_str(), bgfx::UniformType::Sampler);
        constructedRenderer.resources.textureFormats[texture.textureID] = texture.format;
    }

    std::cout << "Created textures!" << std::endl;

    for(size_t i = 0; i < resources.FrameBuffers.size(); i++) {
        FrameBuffer frameBuffer = resources.FrameBuffers[i];
        std::vector<bgfx::Attachment> attachments = getTextureAttachments(constructedRenderer, frameBuffer.TextureIDs);
        std::cout << "XCV textureIDs[0]: " << frameBuffer.TextureIDs[0] << std::endl;
        constructedRenderer.resources.frameBufferHandles[frameBuffer.frameBufferID] = bgfx::createFrameBuffer(
        uint16_t(frameBuffer.TextureIDs.size()),
        attachments.data(), // Bindings in GLSL are determined by the textureID order.
        true
        );
        constructedRenderer.resources.frameBufferTextureMapping[frameBuffer.frameBufferID] = frameBuffer.TextureIDs;
    }
    constructedRenderer.resources.frameBufferHandles[-1] = BGFX_INVALID_HANDLE;

    std::cout << "Created framebuffers!" << std::endl;

    for(size_t i = 0; i < resources.uniforms.size(); i++) {
        Uniform uniform = resources.uniforms[i];
        constructedRenderer.resources.uniformHandles[uniform.uniformID] = bgfx::createUniform(
            uniform.name.c_str(), 
            mapUniformType(uniform.type) // Not fully implemented.   
        );
    }
    std::cout << "Created uniforms!" << std::endl;
    
    for(size_t i = 0; i < resources.shaders.size(); i++) {
        Shader shader = resources.shaders[i];
        constructedRenderer.resources.shaderHandles[shader.shaderID] = loadShader(shader.filePath);
    }
    std::cout << "Created shaders!" << std::endl;

    // Render Passes:
    for(size_t i = 0; i < renderPasses.size(); i++) {
        RenderPass& renderPass = renderPasses[i];
        if(constructedRenderer.resources.frameBufferHandles[renderPass.frameBufferOutputID].idx != bgfx::kInvalidHandle) {
            std::cout << "XCV Notcorrect!!" << std::endl;
        }

        constructedRenderer.dependencyGraph.push_back({
            .depdendencies = getDependenciesList(renderer, constructedRenderer, renderPass),                                                                                                                                                
            .windowWidth = 1,
            .windowHeight = 1, 
            .targetFrameBuffer = constructedRenderer.resources.frameBufferHandles[renderPass.frameBufferOutputID],
            .shaderProgram = createShaderProgram(constructedRenderer.resources.defaultVertexShader, constructedRenderer.resources.shaderHandles[renderPass.shaderID]), 
            .renderPassID = uint(i)
        });
    }
    std::cout << "Created render passes!" << std::endl;
    return constructedRenderer;
}

void useConstructedRenderer(RenderInstance& renderInstance, ConstructedRenderer& constructedRenderer) {
    renderInstance.constructedRenderer = constructedRenderer;
}

void moveRendererSpecification(RenderInstance& renderInstance, RendererSpecification& rendererSpecification, uint rendererID) {
    RendererSpecification& renderer = rendererSpecification;
    renderInstance.renderers[rendererID] = std::move(renderer);
}

RendererSpecification& getRendererSpecification(RenderInstance& renderInstance, uint rendererID) {
    return renderInstance.renderers[rendererID];
}

void renderIt(RenderInstance& renderInstance, ConstructedRenderer& constructedRenderer, bgfx::VertexBufferHandle& vbh, bgfx::IndexBufferHandle& ibh, void* viewMat, void* projvMat, bgfx::ProgramHandle program) {
    static int windowWidth = 0;
    static int windowHeight = 0;
    static int prevWindowWidth = 0;
    static int prevWindowHeight = 0;
    glfwGetWindowSize(renderInstance.window, &windowWidth, &windowHeight);

    if(true && (prevWindowWidth != windowWidth || prevWindowHeight != windowHeight)) {
        for(size_t i = 0; i < constructedRenderer.resources.texturesResizedWithWindow.size(); i++) {
            uint textureID = constructedRenderer.resources.texturesResizedWithWindow[i];
            std::cout << "Error not here!1" << std::endl;
            bgfx::TextureHandle handle = constructedRenderer.resources.textureHandles.at(textureID);
            if (bgfx::isValid(handle)) {
                //bgfx::destroy(handle);
            }
            std::cout << "Error not here!2" << std::endl;
            bgfx::TextureFormat::Enum textureFormat = constructedRenderer.resources.textureFormats[textureID];
            constructedRenderer.resources.textureHandles[textureID] = bgfx::createTexture2D(
                windowWidth,
                windowHeight,
                false,
                1,
                textureFormat, 
                BGFX_TEXTURE_RT
            );
        }
        for(auto& frameBuffer : constructedRenderer.resources.frameBufferTextureMapping) {
            int frameBufferID = frameBuffer.first;
            std::vector<bgfx::Attachment> attachments = getTextureAttachments(constructedRenderer, frameBuffer.second);
            constructedRenderer.resources.frameBufferHandles[frameBufferID] = bgfx::createFrameBuffer(
            uint16_t(frameBuffer.second.size()),
            attachments.data(), // Bindings in GLSL are determined by the textureID order.
            true
        );
        constructedRenderer.resources.frameBufferTextureMapping[frameBufferID] = frameBuffer.second;

        }
    }

    prevWindowWidth = windowWidth;
    prevWindowHeight = windowHeight;

    for(size_t i = 0; i < constructedRenderer.dependencyGraph.size(); i++) {
        BGFXDependencyGraph& renderPass = constructedRenderer.dependencyGraph[i];
        std::cout << "RenderPassID: " << renderPass.renderPassID << std::endl;
        bgfx::setViewTransform(renderPass.renderPassID, viewMat, projvMat);
        bgfx::setViewRect(renderPass.renderPassID, 0, 0, WINDOW_WIDTH, WINDOW_HEIGHT);
        std::cout << "Check1" << std::endl;
        bgfx::setViewFrameBuffer(renderPass.renderPassID, renderPass.targetFrameBuffer);
        bgfx::setViewClear(renderPass.renderPassID, BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH, 0x000000FF, 1.0f, 0);
        bgfx::setVertexBuffer(0, vbh);
        bgfx::setIndexBuffer(ibh);
        std::cout << "Check2" << std::endl;
        //bgfx::setTexture(0, u_texColor, colorTexture);
        for(size_t j = 0; j < renderPass.depdendencies.size(); j++) {
            std::cout << "Sampling from texture index:" << j << std::endl;
            bgfx::setTexture(0, renderPass.depdendencies[j].first, constructedRenderer.resources.textureHandles.at(renderPass.depdendencies[j].second));
        } 
        std::cout << "Check3" << std::endl;
        bgfx::submit(renderPass.renderPassID, renderPass.shaderProgram);
    }
}

int main() {
    RenderInstance renderInstance = initializeRenderInstance(WINDOW_WIDTH, WINDOW_HEIGHT, "jim");

    RendererSpecification rendererSpec = loadRendererSpecification("./renderer/");
    moveRendererSpecification(renderInstance, rendererSpec, 1); // Optional step for storing the rendererSpec in our renderInstance for management purpouses.

    bgfx::ShaderHandle vsh = loadShader("/home/amartin/Development/CPP/BGFXLearn/HelloBGFX/shadersLocal/vs_quad.bin");
    ConstructedRenderer constructedRenderer = constructRendererSpecification(getRendererSpecification(renderInstance, 1), vsh);
    useConstructedRenderer(renderInstance, constructedRenderer);

//    bgfx::TextureHandle colorTexture = bgfx::createTexture2D(
//        WINDOW_WIDTH,
//        WINDOW_HEIGHT,
//        false,
//        1,
//        bgfx::TextureFormat::RGBA8,
//        BGFX_TEXTURE_RT
//    );

//    bgfx::FrameBufferHandle offscreenFB = bgfx::createFrameBuffer(1, &colorTexture, true);

    bgfx::setViewClear(0, BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH, 0x443355FF, 1.0f, 0);
    bgfx::setViewRect(0, 0, 0, WINDOW_WIDTH, WINDOW_HEIGHT);

    bgfx::VertexLayout pcvDecl;
    pcvDecl.begin()
        .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
        .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
        .end();
    bgfx::VertexBufferHandle vertexBufferHandle = bgfx::createVertexBuffer(bgfx::makeRef(quadVertices, sizeof(quadVertices)), pcvDecl);
    bgfx::IndexBufferHandle indexBufferHandle = bgfx::createIndexBuffer(bgfx::makeRef(quadTriList, sizeof(quadTriList)));

    bgfx::ShaderHandle fsh = loadShader("/home/amartin/Development/CPP/BGFXLearn/HelloBGFX/shadersLocal/fs_quad.bin");
    bgfx::ProgramHandle program = bgfx::createProgram(vsh, fsh, false);

    bgfx::ShaderHandle fragPost = loadShader("/home/amartin/Development/CPP/BGFXLearn/HelloBGFX/shadersLocal/post.bin");
    bgfx::ProgramHandle postProcessProgram = bgfx::createProgram(vsh, fragPost, true);

    bgfx::UniformHandle u_texColor = bgfx::createUniform("u_texColor", bgfx::UniformType::Sampler);

    unsigned int counter = 0;
    while(!glfwWindowShouldClose(renderInstance.window)) {
        glfwPollEvents();
        const bx::Vec3 at = {0.0f, 0.0f, 0.0f};
        const bx::Vec3 eye = {0.0f, 0.0f, -5.0f};
        float view[16];
        bx::mtxLookAt(view, eye, at);
        float proj[16];
        bx::mtxProj(proj, 60.0f, float(WINDOW_WIDTH)/ float(WINDOW_HEIGHT), 0.1f, 100.0f, bgfx::getCaps()->homogeneousDepth);
        
/*
        // Pass 1: Raymarch → offscreen texture
        bgfx::setViewTransform(0, view, proj);
        bgfx::setViewRect(0, 0, 0, WINDOW_WIDTH, WINDOW_HEIGHT);
        bgfx::setViewFrameBuffer(0, BGFX_INVALID_HANDLE);
        bgfx::setViewClear(0, BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH, 0x000000FF, 1.0f, 0);
        bgfx::setVertexBuffer(0, vertexBufferHandle);
        bgfx::setIndexBuffer(indexBufferHandle);
        bgfx::submit(0, program);

        // Pass 2: Postprocess → backbuffer
        bgfx::setViewTransform(1, nullptr, nullptr);
        bgfx::setViewRect(1, 0, 0, WINDOW_WIDTH, WINDOW_HEIGHT);
        bgfx::setViewFrameBuffer(1, BGFX_INVALID_HANDLE);
        bgfx::setViewClear(1, BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH, 0x000000FF, 1.0f, 0);
        bgfx::setVertexBuffer(0, vertexBufferHandle);
        bgfx::setIndexBuffer(indexBufferHandle);
        bgfx::setTexture(0, u_texColor, colorTexture);
        bgfx::submit(1, postProcessProgram);
*/
        renderIt(renderInstance, constructedRenderer, vertexBufferHandle, indexBufferHandle, view, proj, program);
        bgfx::frame();

        counter++;
    }

    return 0;
}
