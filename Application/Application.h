#pragma once
#include "Renderer.h"
#include "ApplicationInterface.h"

static const std::vector<Vertex> vertices = {
    {{-0.5f, -0.5f,  0.0f}, {1.0f, 0.0f, 0.0f}, {1.0f, 0.0f}},
    {{ 0.5f, -0.5f,  0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}},
    {{ 0.5f,  0.5f,  0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 1.0f}},
    {{-0.5f,  0.5f,  0.0f}, {1.0f, 1.0f, 1.0f}, {1.0f, 1.0f}},
    {{-0.5f, -0.5f, -0.5f}, {1.0f, 0.0f, 0.0f}, {1.0f, 0.0f}},
    {{ 0.5f, -0.5f, -0.5f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f}},
    {{ 0.5f,  0.5f, -0.5f}, {0.0f, 0.0f, 1.0f}, {0.0f, 1.0f}},
    {{-0.5f,  0.5f, -0.5f}, {1.0f, 1.0f, 1.0f}, {1.0f, 1.0f}} };

static const std::vector<uint16_t> indices = {
    0, 1, 2, 2, 3, 0,
    4, 5, 6, 6, 7, 4 };

class MyApplication: public IApplication
{
public:

    void init(Renderer* pRender) override;

    void update() override;
    void drawUI() override;

    // вызывается внутри beginRendering()/endRendering()
    virtual void draw() override;

private:

    Renderer* pRenderer = nullptr;

    vk::raii::Buffer        m_vertexBuffer = nullptr;
    vk::raii::DeviceMemory  m_vertexBufferMemory = nullptr;
    vk::raii::Buffer        m_indexBuffer = nullptr;
    vk::raii::DeviceMemory  m_indexBufferMemory = nullptr;

    vk::raii::Image         m_textureImage = nullptr;
    vk::raii::DeviceMemory  m_textureImageMemory = nullptr;
    vk::raii::ImageView     m_textureImageView = nullptr;
    vk::raii::Sampler       m_textureSampler = nullptr;

    std::vector<vk::raii::Buffer>       m_uniformBuffers;
    std::vector<vk::raii::DeviceMemory> m_uniformBuffersMemory;
    std::vector<void*>                  m_uniformBuffersMapped;

    vk::raii::DescriptorSetLayout       m_descriptorSetLayout = nullptr;
    vk::raii::PipelineLayout            m_pipelineLayout = nullptr;
    vk::raii::Pipeline                  m_pipeline = nullptr;
    vk::raii::DescriptorPool            m_descriptorPool = nullptr;
    std::vector<vk::raii::DescriptorSet> m_descriptorSets;

    VkDescriptorPool m_imguiDescriptorPool = VK_NULL_HANDLE;

    void initImGui();
    
    void createVertexBuffer();
    void createIndexBuffer();
    void createTexture();
    void createUniformBuffers();
    void createDescriptorSetLayout();
    void createPipeline();
    void createDescriptorPool();
    void createDescriptorSets();

    bool showDemo = true;

    static std::vector<char> readFile(const std::string& filename);

};