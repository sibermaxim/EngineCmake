#include "Application.h"

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <cstring>
#include <fstream>
#include <iostream>
#include <chrono> 

#include <ImgUtil.h>
#include <imgui_impl_vulkan.h>
#include <imgui_impl_glfw.h> 

void MyApplication::init(Renderer* pRender)
{
 	this->pRenderer = pRender;

    createVertexBuffer();
    createIndexBuffer();
    createTexture();
    createUniformBuffers();
    createDescriptorSetLayout();
    createPipeline();
    createDescriptorPool();
    createDescriptorSets();

    initImGui();
}

void MyApplication::draw()
{
    auto& cmd = pRenderer->currentCommandBuffer();
    auto fi = pRenderer->currentFrameIndex();

    cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, *m_pipeline);
    cmd.bindVertexBuffers(0, *m_vertexBuffer, { 0 });
    cmd.bindIndexBuffer(*m_indexBuffer, 0, vk::IndexType::eUint16);
    cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics,
        m_pipelineLayout, 0, *m_descriptorSets[fi], nullptr);
    cmd.drawIndexed(static_cast<uint32_t>(indices.size()), 1, 0, 0, 0);
}

void MyApplication::update()
{
    static auto start = std::chrono::high_resolution_clock::now();
    float t = std::chrono::duration<float>(
        std::chrono::high_resolution_clock::now() - start).count();

    UniformBufferObject ubo{};
    ubo.model = glm::rotate(glm::mat4(1.0f), t * glm::radians(90.0f), glm::vec3(0, 0, 1));
    ubo.view = glm::lookAt(glm::vec3(2), glm::vec3(0), glm::vec3(0, 0, 1));
    ubo.proj = glm::perspective(glm::radians(45.0f),
        static_cast<float>(pRenderer->swapChainExtent().width) /
        static_cast<float>(pRenderer->swapChainExtent().height), 0.1f, 10.0f);
    ubo.proj[1][1] *= -1;
    memcpy(m_uniformBuffersMapped[pRenderer->currentFrameIndex()], &ubo, sizeof(ubo));
}

void MyApplication::drawUI()
{
    ImGui_ImplGlfw_NewFrame();
    ImGui_ImplVulkan_NewFrame();
    ImGui::NewFrame();

    if (showDemo)
        ImGui::ShowDemoWindow(&showDemo);

    ImGui::Begin("Debug");
    ImGui::Text("FPS: %.1f", ImGui::GetIO().Framerate);
    ImGui::Text("Frame: %.3f ms", 1000.0f / ImGui::GetIO().Framerate);
    ImGui::Checkbox("Demo Window", &showDemo);
    ImGui::End();

    ImGui::Render();
    ImGui_ImplVulkan_RenderDrawData(
        ImGui::GetDrawData(),
        static_cast<VkCommandBuffer>(*pRenderer->currentCommandBuffer()));
}

void MyApplication::initImGui()
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();

    // Кириллица: подставьте свой TTF (Roboto/Noto/DejaVu)
//    ImGui::GetIO().Fonts->AddFontFromFileTTF("fonts/Roboto-Regular.ttf");


    GLFWwindow* m_window = pRenderer->nativeWindow();
    ImGui_ImplGlfw_InitForVulkan(m_window, true);

    VkDescriptorPoolSize poolSizes[] = {
        {VK_DESCRIPTOR_TYPE_SAMPLER, 1000}, {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1000},
        {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1000}, {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1000},
        {VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER, 1000}, {VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER, 1000},
        {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1000}, {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1000},
        {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1000}, {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, 1000},
        {VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT, 1000} };
    VkDescriptorPoolCreateInfo pi{};
    pi.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    pi.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    pi.maxSets = 1000;
    pi.poolSizeCount = static_cast<uint32_t>(std::size(poolSizes));
    pi.pPoolSizes = poolSizes;

    if (vkCreateDescriptorPool(static_cast<VkDevice>(*pRenderer->device()), &pi, nullptr, &m_imguiDescriptorPool) != VK_SUCCESS)
    {
        throw std::runtime_error("failed to create ImGui descriptor pool!");
    }

    static VkFormat colorFmt = static_cast<VkFormat>(pRenderer->swapChainFormat());
    static VkFormat depthFmt = static_cast<VkFormat>(pRenderer->depthFormat());

    VkPipelineRenderingCreateInfo rci{};
    rci.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    rci.colorAttachmentCount = 1;
    rci.pColorAttachmentFormats = &colorFmt;
    rci.depthAttachmentFormat = depthFmt;

    ImGui_ImplVulkan_InitInfo info{};
    info.ApiVersion = VK_API_VERSION_1_3;
    info.Instance = static_cast<VkInstance>(*pRenderer->instance());
    info.PhysicalDevice = static_cast<VkPhysicalDevice>(*pRenderer->physicalDevice());
    info.Device = static_cast<VkDevice>(*pRenderer->device());
    info.QueueFamily = pRenderer->queueFamily();
    info.Queue = static_cast<VkQueue>(*pRenderer->queue());
    info.DescriptorPool = m_imguiDescriptorPool;
    info.MinImageCount = 2;
    info.ImageCount = pRenderer->swapChainImageCount();
    info.UseDynamicRendering = true;
    info.PipelineInfoMain.PipelineRenderingCreateInfo = rci;
    info.PipelineInfoMain.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
    info.CheckVkResultFn = [](VkResult r) { if (r != VK_SUCCESS) throw std::runtime_error("ImGui Vulkan error"); };

    ImGui_ImplVulkan_Init(&info);
}

void MyApplication::createVertexBuffer()
{
    vk::DeviceSize size = sizeof(vertices[0]) * vertices.size();
    auto [staging, stagingMem] = pRenderer->createBufferWithMemory(
        size, vk::BufferUsageFlagBits::eTransferSrc,
        vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
    void* data = stagingMem.mapMemory(0, size);
    memcpy(data, vertices.data(), size);
    stagingMem.unmapMemory();

    auto [vb, vbm] = pRenderer->createBufferWithMemory(
        size, vk::BufferUsageFlagBits::eTransferDst | vk::BufferUsageFlagBits::eVertexBuffer,
        vk::MemoryPropertyFlagBits::eDeviceLocal);

    m_vertexBuffer = std::move(vb);
    m_vertexBufferMemory = std::move(vbm);
    pRenderer->copyBuffer(staging, m_vertexBuffer, size);
}

void MyApplication::createIndexBuffer()
{
    vk::DeviceSize size = sizeof(indices[0]) * indices.size();
    auto [staging, stagingMem] = pRenderer->createBufferWithMemory(
        size, vk::BufferUsageFlagBits::eTransferSrc,
        vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
    void* data = stagingMem.mapMemory(0, size);
    memcpy(data, indices.data(), size);
    stagingMem.unmapMemory();

    auto [ib, ibm] = pRenderer->createBufferWithMemory(
        size, vk::BufferUsageFlagBits::eTransferDst | vk::BufferUsageFlagBits::eIndexBuffer,
        vk::MemoryPropertyFlagBits::eDeviceLocal);
    m_indexBuffer = std::move(ib);
    m_indexBufferMemory = std::move(ibm);
    pRenderer->copyBuffer(staging, m_indexBuffer, size);
}

void MyApplication::createTexture()
{
    int w, h, ch;
    stbi_uc* pixels = stbi_load("textures/texture.jpg", &w, &h, &ch, STBI_rgb_alpha);
    if (!pixels) throw std::runtime_error("failed to load texture image!");
    vk::DeviceSize imageSize = w * h * 4;

    auto [staging, stagingMem] = pRenderer->createBufferWithMemory(
        imageSize, vk::BufferUsageFlagBits::eTransferSrc,
        vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
    void* data = stagingMem.mapMemory(0, imageSize);
    memcpy(data, pixels, imageSize);
    stagingMem.unmapMemory();
    stbi_image_free(pixels);

    auto [img, mem] = pRenderer->createImageWithMemory(
        w, h, vk::Format::eR8G8B8A8Srgb, vk::ImageTiling::eOptimal,
        vk::ImageUsageFlagBits::eTransferDst | vk::ImageUsageFlagBits::eSampled,
        vk::MemoryPropertyFlagBits::eDeviceLocal);
    m_textureImage = std::move(img);
    m_textureImageMemory = std::move(mem);

    auto cmd = pRenderer->beginSingleTimeCommands();
    pRenderer->transitionImageLayout(cmd, *m_textureImage,
        vk::ImageLayout::eUndefined, vk::ImageLayout::eTransferDstOptimal);
    pRenderer->copyBufferToImage(cmd, staging, m_textureImage, w, h);
    pRenderer->transitionImageLayout(cmd, *m_textureImage,
        vk::ImageLayout::eTransferDstOptimal, vk::ImageLayout::eShaderReadOnlyOptimal);
    pRenderer->endSingleTimeCommands(std::move(cmd));

    m_textureImageView = pRenderer->createImageView(*m_textureImage, vk::Format::eR8G8B8A8Srgb,
        vk::ImageAspectFlagBits::eColor);

    auto props = pRenderer->physicalDevice().getProperties();
    vk::SamplerCreateInfo si{
        .magFilter = vk::Filter::eLinear, .minFilter = vk::Filter::eLinear,
            .mipmapMode = vk::SamplerMipmapMode::eLinear,
            .addressModeU = vk::SamplerAddressMode::eRepeat,
            .addressModeV = vk::SamplerAddressMode::eRepeat,
            .addressModeW = vk::SamplerAddressMode::eRepeat,
            .anisotropyEnable = vk::True,
            .maxAnisotropy = props.limits.maxSamplerAnisotropy,
            .compareEnable = vk::False, .compareOp = vk::CompareOp::eAlways};
    m_textureSampler = pRenderer->createSampler(si);
}

void MyApplication::createUniformBuffers()
{
    for (int i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        auto [b, m] = pRenderer->createBufferWithMemory(
            sizeof(UniformBufferObject), vk::BufferUsageFlagBits::eUniformBuffer,
            vk::MemoryPropertyFlagBits::eHostVisible | 
            vk::MemoryPropertyFlagBits::eHostCoherent);

        m_uniformBuffers.emplace_back(std::move(b));
        m_uniformBuffersMemory.emplace_back(std::move(m));
        m_uniformBuffersMapped.emplace_back(
            m_uniformBuffersMemory.back().mapMemory(0, sizeof(UniformBufferObject)));
    }
}

void MyApplication::createDescriptorSetLayout()
{
    std::array<vk::DescriptorSetLayoutBinding, 2> bindings{{
        {.binding = 0, .descriptorType = vk::DescriptorType::eUniformBuffer,
            .descriptorCount = 1, .stageFlags = vk::ShaderStageFlagBits::eVertex},
        { .binding = 1, .descriptorType = vk::DescriptorType::eCombinedImageSampler,
         .descriptorCount = 1, .stageFlags = vk::ShaderStageFlagBits::eFragment }}};
   
    m_descriptorSetLayout = pRenderer->createDescriptorSetLayout({ bindings.begin(), bindings.end() });
    m_pipelineLayout = pRenderer->createPipelineLayout({ *m_descriptorSetLayout });
}

void MyApplication::createPipeline()
{
    auto code = readFile("shaders/slang.spv");
    auto module = pRenderer->createShaderModule(code);

    vk::PipelineShaderStageCreateInfo stages[] = {
        {.stage = vk::ShaderStageFlagBits::eVertex,   .module = module, .pName = "vertMain"},
        {.stage = vk::ShaderStageFlagBits::eFragment, .module = module, .pName = "fragMain"} };

    auto bindingDesc = Vertex::getBindingDescription();
    auto attrDesc = Vertex::getAttributeDescriptions();
    vk::PipelineVertexInputStateCreateInfo vertexInput{
        .vertexBindingDescriptionCount = 1, .pVertexBindingDescriptions = &bindingDesc,
            .vertexAttributeDescriptionCount = static_cast<uint32_t>(attrDesc.size()),
            .pVertexAttributeDescriptions = attrDesc.data()};
    vk::PipelineInputAssemblyStateCreateInfo inputAssembly{.topology = vk::PrimitiveTopology::eTriangleList };
    vk::PipelineViewportStateCreateInfo viewportState{.viewportCount = 1, .scissorCount = 1 };
    vk::PipelineRasterizationStateCreateInfo rasterizer{
        .depthClampEnable = vk::False, .rasterizerDiscardEnable = vk::False,
            .polygonMode = vk::PolygonMode::eFill, .cullMode = vk::CullModeFlagBits::eBack,
            .frontFace = vk::FrontFace::eCounterClockwise, .depthBiasEnable = vk::False, .lineWidth = 1.0f};
    vk::PipelineMultisampleStateCreateInfo multisampling{
        .rasterizationSamples = vk::SampleCountFlagBits::e1, .sampleShadingEnable = vk::False};
    vk::PipelineDepthStencilStateCreateInfo depthStencil{
        .depthTestEnable = vk::True, .depthWriteEnable = vk::True,
            .depthCompareOp = vk::CompareOp::eLess, .depthBoundsTestEnable = vk::False,
            .stencilTestEnable = vk::False};
    vk::PipelineColorBlendAttachmentState blendAttachment{
        .blendEnable = vk::False,
            .colorWriteMask = vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG |
            vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA};
    vk::PipelineColorBlendStateCreateInfo colorBlending{
        .logicOpEnable = vk::False, .logicOp = vk::LogicOp::eCopy,
            .attachmentCount = 1, .pAttachments = &blendAttachment};
    vk::DynamicState dynStates[] = { vk::DynamicState::eViewport, vk::DynamicState::eScissor };
    vk::PipelineDynamicStateCreateInfo dynamicState{
        .dynamicStateCount = 2, .pDynamicStates = dynStates};

    m_pipeline = pRenderer->createGraphicsPipeline(
        stages, 2, &vertexInput, &inputAssembly, &viewportState, &rasterizer,
        &multisampling, &depthStencil, &colorBlending, &dynamicState, m_pipelineLayout);
}

 std::vector<char> MyApplication::readFile(const std::string& filename)
{
     std::ifstream file(filename, std::ios::ate | std::ios::binary);
     if (!file.is_open()) throw std::runtime_error("failed to open file!");
     std::vector<char> buf(file.tellg());
     file.seekg(0, std::ios::beg);
     file.read(buf.data(), static_cast<std::streamsize>(buf.size()));
     return buf;
}

void MyApplication::createDescriptorPool()
{
     std::vector<vk::DescriptorPoolSize> sizes = {
            {vk::DescriptorType::eUniformBuffer, MAX_FRAMES_IN_FLIGHT},
            {vk::DescriptorType::eCombinedImageSampler, MAX_FRAMES_IN_FLIGHT} };

     m_descriptorPool = pRenderer->createDescriptorPool(sizes, MAX_FRAMES_IN_FLIGHT);
}

void MyApplication::createDescriptorSets()
{
    std::vector<vk::DescriptorSetLayout> layouts(MAX_FRAMES_IN_FLIGHT, *m_descriptorSetLayout);
    vk::DescriptorSetAllocateInfo ai{
        .descriptorPool = m_descriptorPool,
            .descriptorSetCount = static_cast<uint32_t>(layouts.size()),
            .pSetLayouts = layouts.data()};
    m_descriptorSets = pRenderer->device().allocateDescriptorSets(ai);

    for (int i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        vk::DescriptorBufferInfo bufferInfo{
            .buffer = m_uniformBuffers[i], .offset = 0, .range = sizeof(UniformBufferObject)};
        vk::DescriptorImageInfo imageInfo{
            .sampler = m_textureSampler, .imageView = m_textureImageView,
                .imageLayout = vk::ImageLayout::eShaderReadOnlyOptimal};
        
        std::array<vk::WriteDescriptorSet, 2> writes{{
            {.dstSet = m_descriptorSets[i], .dstBinding = 0, .dstArrayElement = 0,
                .descriptorCount = 1, .descriptorType = vk::DescriptorType::eUniformBuffer,
                .pBufferInfo = &bufferInfo},
            { .dstSet = m_descriptorSets[i], .dstBinding = 1, .dstArrayElement = 0,
             .descriptorCount = 1, .descriptorType = vk::DescriptorType::eCombinedImageSampler,
             .pImageInfo = &imageInfo }}};

        pRenderer->device().updateDescriptorSets(writes, {});
    }
}