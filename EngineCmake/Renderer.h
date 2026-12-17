#pragma once

constexpr int      MAX_FRAMES_IN_FLIGHT = 2;

#if defined(__INTELLISENSE__) || !defined(USE_CPP20_MODULES)

// 1. ¬ключаем макрос дл€ designated initializers (важно ƒќ include)
#define VULKAN_HPP_NO_CONSTRUCTORS
#define VULKAN_HPP_HANDLE_ERROR_OUT_OF_DATE_AS_SUCCESS

#include <vulkan/vulkan_raii.hpp>
#else
import vulkan_hpp;
#endif

#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#define GLM_FORCE_RADIANS
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "Platform.h"

struct Vertex {
    glm::vec3 pos;
    glm::vec3 color;
    glm::vec2 texCoord;

    static vk::VertexInputBindingDescription getBindingDescription() {
        return { .binding = 0, .stride = sizeof(Vertex), .inputRate = vk::VertexInputRate::eVertex };
    }
    static std::array<vk::VertexInputAttributeDescription, 3> getAttributeDescriptions() {
        return { {
            {.location = 0, .binding = 0, .format = vk::Format::eR32G32B32Sfloat, .offset = offsetof(Vertex, pos)},
            {.location = 1, .binding = 0, .format = vk::Format::eR32G32B32Sfloat, .offset = offsetof(Vertex, color)},
            {.location = 2, .binding = 0, .format = vk::Format::eR32G32Sfloat,    .offset = offsetof(Vertex, texCoord)}} };
    }
};

struct UniformBufferObject {
    alignas(16) glm::mat4 model;
    alignas(16) glm::mat4 view;
    alignas(16) glm::mat4 proj;
};

struct BufferWithMemory {
    vk::raii::Buffer       buffer;
    vk::raii::DeviceMemory memory;
};

struct ImageWithMemory {
    vk::raii::Image        image;
    vk::raii::DeviceMemory memory;
};

const std::vector<char const*> validationLayers = { "VK_LAYER_KHRONOS_validation" };

#ifdef NDEBUG
    constexpr bool enableValidationLayers = false;
#else
    constexpr bool enableValidationLayers = true;
#endif

class Renderer
{
public:
	Renderer(Platform *pPlatform);
	~Renderer();

    void init();
    void cleanupSwapChain();

    // ---------- кадровый цикл ----------

    bool beginFrame();
    void beginRendering();
    void endRendering();
    void endFrame();

    // ---------- resize ----------

    void notifyResize() { m_framebufferResized = true; }

    void recreateSwapChain();

    // ---------- фабрики ресурсов дл€ Scene ----------
    BufferWithMemory createBufferWithMemory(vk::DeviceSize size, vk::BufferUsageFlags usage,
        vk::MemoryPropertyFlags props);
    void copyBufferToImage(vk::raii::CommandBuffer& cmd, vk::raii::Buffer& buffer,
        vk::raii::Image& image, uint32_t width, uint32_t height);
    ImageWithMemory createImageWithMemory(uint32_t w, uint32_t h, vk::Format format, vk::ImageTiling tiling,
        vk::ImageUsageFlags usage, vk::MemoryPropertyFlags props);

    vk::raii::ImageView createImageView(vk::Image image, vk::Format format, vk::ImageAspectFlags aspect);

    vk::Format findDepthFormat();
    
    vk::raii::Sampler createSampler(const vk::SamplerCreateInfo& info) {
        return vk::raii::Sampler(m_device, info);
    }

    vk::raii::ShaderModule createShaderModule(const std::vector<char>& code) {
        vk::ShaderModuleCreateInfo ci{.codeSize = code.size(),
            .pCode = reinterpret_cast<const uint32_t*>(code.data()) };
        return vk::raii::ShaderModule(m_device, ci);
    }

    vk::raii::DescriptorSetLayout createDescriptorSetLayout(
        const std::vector<vk::DescriptorSetLayoutBinding>& bindings);

    vk::raii::DescriptorPool createDescriptorPool(
        const std::vector<vk::DescriptorPoolSize>& sizes, uint32_t maxSets);

    vk::raii::PipelineLayout createPipelineLayout(
        const std::vector<vk::DescriptorSetLayout>& setLayouts);

    // Pipeline с автоматическими color/depth форматами из swapchain
    vk::raii::Pipeline createGraphicsPipeline(
        const vk::PipelineShaderStageCreateInfo* stages, uint32_t stageCount,
        const vk::PipelineVertexInputStateCreateInfo* vertexInput,
        const vk::PipelineInputAssemblyStateCreateInfo* inputAssembly,
        const vk::PipelineViewportStateCreateInfo* viewportState,
        const vk::PipelineRasterizationStateCreateInfo* rasterizer,
        const vk::PipelineMultisampleStateCreateInfo* multisampling,
        const vk::PipelineDepthStencilStateCreateInfo* depthStencil,
        const vk::PipelineColorBlendStateCreateInfo* colorBlending,
        const vk::PipelineDynamicStateCreateInfo* dynamicState,
        vk::PipelineLayout layout);

    // ---------- утилиты ----------
    void copyBuffer(vk::raii::Buffer& src, vk::raii::Buffer& dst, vk::DeviceSize size);
    void transitionImageLayout(vk::raii::CommandBuffer& cmd, vk::Image image,
        vk::ImageLayout oldLayout, vk::ImageLayout newLayout,
        vk::ImageAspectFlags aspect = vk::ImageAspectFlagBits::eColor);


    vk::raii::CommandBuffer beginSingleTimeCommands();
    void endSingleTimeCommands(vk::raii::CommandBuffer&& cmd);

    uint32_t findMemoryType(uint32_t typeFilter, vk::MemoryPropertyFlags props);

    // ---------- геттеры дл€ Scene ----------

    vk::raii::Instance& instance() { return m_instance; }
    
    vk::raii::Device& device() { return m_device; }
    vk::raii::PhysicalDevice& physicalDevice() { return m_physicalDevice; }

    vk::raii::CommandBuffer& currentCommandBuffer() { return m_commandBuffers[m_currentFrame]; }
    uint32_t currentFrameIndex() const { return m_currentFrame; }
    vk::Extent2D swapChainExtent() const { return m_swapChainExtent; }
    vk::Format swapChainFormat() const { return m_swapChainSurfaceFormat.format; }

    vk::Format depthFormat() { return m_depthFormat; }
    vk::raii::Queue queue() { return m_queue; }
    uint32_t queueFamily() { return m_queueIndex; }
    
    uint32_t swapChainImageCount() const {
        return static_cast<uint32_t>(m_swapChainImages.size());
    }

    // Renderer.h Ч public
    GLFWwindow* nativeWindow() const { return platform ? platform->GetNativeWindow() : nullptr; }
    /**
     * @brief Check if the renderer is initialized.
     * @return True if the renderer is initialized, false otherwise.
     */
    bool IsInitialized() const {
        return initialized;
    }
private:

    Platform* platform = nullptr;
    bool initialized = false;

    vk::raii::Context                m_context;
    vk::raii::Instance               m_instance = nullptr;
    vk::raii::DebugUtilsMessengerEXT m_debugMessenger = nullptr;
    vk::raii::SurfaceKHR             m_surface = nullptr;
    vk::raii::PhysicalDevice         m_physicalDevice = nullptr;
    vk::raii::Device                 m_device = nullptr;
    vk::raii::Queue                  m_queue = nullptr;
    uint32_t                         m_queueIndex = ~0;
    uint32_t                         m_apiVersion = 0;

    vk::raii::SwapchainKHR           m_swapChain = nullptr;
    std::vector<vk::Image>           m_swapChainImages;
    vk::SurfaceFormatKHR             m_swapChainSurfaceFormat;
    vk::Extent2D                     m_swapChainExtent;
    std::vector<vk::raii::ImageView> m_swapChainImageViews;

    vk::Format                       m_depthFormat = vk::Format::eUndefined;
    vk::raii::Image                  m_depthImage = nullptr;
    vk::raii::DeviceMemory           m_depthImageMemory = nullptr;
    vk::raii::ImageView              m_depthImageView = nullptr;

    vk::raii::CommandPool                m_commandPool = nullptr;
    std::vector<vk::raii::CommandBuffer> m_commandBuffers;

    std::vector<vk::raii::Semaphore> m_presentCompleteSemaphores;
    std::vector<vk::raii::Semaphore> m_renderFinishedSemaphores;
    std::vector<vk::raii::Fence>     m_inFlightFences;

    uint32_t m_currentFrame = 0;
    uint32_t m_imageIndex = 0;
    bool     m_frameStarted = false;
    bool     m_framebufferResized = false;

    VkDescriptorPool m_imguiDescriptorPool = VK_NULL_HANDLE;

    std::vector<const char*> m_requiredDeviceExtensions = {
    vk::KHRSwapchainExtensionName,
    vk::KHRSpirv14ExtensionName,
    vk::KHRSynchronization2ExtensionName };


    // ---------- init-методы (перенос из вашего кода) ----------
    void createInstance();
    void setupDebugMessenger();
    void createSurface();
    bool isDeviceSuitable(vk::raii::PhysicalDevice const& pd);
    void pickPhysicalDevice();
    void createLogicalDevice();
    void createSwapChain();
    void createImageViews();
    void createCommandPool();
    void createDepthResources();
    void createCommandBuffers();
    void createSyncObjects();

    void transition_image_layout(vk::Image image, vk::ImageLayout oldL, vk::ImageLayout newL,
        vk::AccessFlags2 srcA, vk::AccessFlags2 dstA,
        vk::PipelineStageFlags2 srcS, vk::PipelineStageFlags2 dstS,
        vk::ImageAspectFlags aspect);

    vk::Format findSupportedFormat(const std::vector<vk::Format>& candidates,
        vk::ImageTiling tiling, vk::FormatFeatureFlags features);

    static uint32_t chooseSwapMinImageCount(vk::SurfaceCapabilitiesKHR const& caps);
    static vk::SurfaceFormatKHR chooseSwapSurfaceFormat(const std::vector<vk::SurfaceFormatKHR>& formats);
    static vk::PresentModeKHR chooseSwapPresentMode(const std::vector<vk::PresentModeKHR>& modes);
    vk::Extent2D chooseSwapExtent(vk::SurfaceCapabilitiesKHR const& caps);
    
    std::vector<const char*> getRequiredInstanceExtensions();
    static VKAPI_ATTR vk::Bool32 VKAPI_CALL debugCallback(
        vk::DebugUtilsMessageSeverityFlagBitsEXT sev, vk::DebugUtilsMessageTypeFlagsEXT type,
        const vk::DebugUtilsMessengerCallbackDataEXT* data, void*);
};

