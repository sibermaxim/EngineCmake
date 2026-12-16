#include "Renderer.h"

#include <iostream>

Renderer::Renderer(Platform* pPlatform)
    :platform(pPlatform)
{
    m_apiVersion = m_context.enumerateInstanceVersion();
    std::cout << "Supported Vulkan API Version: "
        << VK_VERSION_MAJOR(m_apiVersion) << "."
        << VK_VERSION_MINOR(m_apiVersion) << "."
        << VK_VERSION_PATCH(m_apiVersion) << std::endl;
}

Renderer::~Renderer()
{
}

void Renderer::init()
{
    createInstance();
    setupDebugMessenger();
    createSurface();
    pickPhysicalDevice();
    createLogicalDevice();
    createSwapChain();
    createImageViews();
    createCommandPool();
    createDepthResources();
    createCommandBuffers();
    createSyncObjects();

    initialized = true;
}

void Renderer::cleanupSwapChain()
{
    m_swapChainImageViews.clear();
    m_depthImageView = nullptr;
    m_depthImage = nullptr;
    m_depthImageMemory = nullptr;
    m_swapChain = nullptr;
}

bool Renderer::beginFrame()
{
    auto fenceResult = m_device.waitForFences(*m_inFlightFences[m_currentFrame], vk::True, UINT64_MAX);
    if (fenceResult != vk::Result::eSuccess)
        throw std::runtime_error("failed to wait for fence!");

    auto [result, imageIndex] = m_swapChain.acquireNextImage(
        UINT64_MAX, *m_presentCompleteSemaphores[m_currentFrame], nullptr);

    if (result == vk::Result::eErrorOutOfDateKHR) {
        recreateSwapChain();
        return false;
    }
    if (result != vk::Result::eSuccess && result != vk::Result::eSuboptimalKHR) {
        assert(result == vk::Result::eTimeout || result == vk::Result::eNotReady);
        throw std::runtime_error("failed to acquire swap chain image!");
    }

    m_imageIndex = imageIndex;
    m_frameStarted = true;

    m_device.resetFences(*m_inFlightFences[m_currentFrame]);
    m_commandBuffers[m_currentFrame].reset();
    m_commandBuffers[m_currentFrame].begin({});

    //ImGui_ImplGlfw_NewFrame();
    //ImGui_ImplVulkan_NewFrame();
    //ImGui::NewFrame();

    return true;
}

void Renderer::beginRendering()
{
    auto& cmd = m_commandBuffers[m_currentFrame];

    transition_image_layout(
        m_swapChainImages[m_imageIndex],
        vk::ImageLayout::eUndefined,
        vk::ImageLayout::eColorAttachmentOptimal,
        {}, vk::AccessFlagBits2::eColorAttachmentWrite,
        vk::PipelineStageFlagBits2::eColorAttachmentOutput,
        vk::PipelineStageFlagBits2::eColorAttachmentOutput,
        vk::ImageAspectFlagBits::eColor);

    transition_image_layout(
        *m_depthImage,
        vk::ImageLayout::eUndefined,
        vk::ImageLayout::eDepthAttachmentOptimal,
        vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
        vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
        vk::PipelineStageFlagBits2::eEarlyFragmentTests | vk::PipelineStageFlagBits2::eLateFragmentTests,
        vk::PipelineStageFlagBits2::eEarlyFragmentTests | vk::PipelineStageFlagBits2::eLateFragmentTests,
        vk::ImageAspectFlagBits::eDepth);

    vk::ClearValue clearColor = { vk::ClearColorValue(std::array<float, 4>{0.0f, 0.0f, 0.0f, 1.0f}) };
    vk::ClearValue clearDepth{};
    clearDepth.depthStencil = vk::ClearDepthStencilValue(1.0f, 0u);

    vk::RenderingAttachmentInfo colorAttachmentInfo{
        .imageView = m_swapChainImageViews[m_imageIndex],
        .imageLayout = vk::ImageLayout::eColorAttachmentOptimal,
        .loadOp = vk::AttachmentLoadOp::eClear,
        .storeOp = vk::AttachmentStoreOp::eStore,
        .clearValue = clearColor };

    vk::RenderingAttachmentInfo depthAttachmentInfo{
        .imageView = m_depthImageView,
        .imageLayout = vk::ImageLayout::eDepthAttachmentOptimal,
        .loadOp = vk::AttachmentLoadOp::eClear,
        .storeOp = vk::AttachmentStoreOp::eDontCare,
        .clearValue = clearDepth };

    vk::RenderingInfo renderingInfo{
        .renderArea = {.offset = {0, 0}, .extent = m_swapChainExtent},
        .layerCount = 1,
        .colorAttachmentCount = 1,
        .pColorAttachments = &colorAttachmentInfo,
        .pDepthAttachment = &depthAttachmentInfo };

    cmd.beginRendering(renderingInfo);

    cmd.setViewport(0, vk::Viewport(0.0f, 0.0f,
        static_cast<float>(m_swapChainExtent.width),
        static_cast<float>(m_swapChainExtent.height), 0.0f, 1.0f));
    cmd.setScissor(0, vk::Rect2D(vk::Offset2D(0, 0), m_swapChainExtent));
}

void Renderer::endRendering()
{
    auto& cmd = m_commandBuffers[m_currentFrame];
    cmd.endRendering();

    transition_image_layout(
        m_swapChainImages[m_imageIndex],
        vk::ImageLayout::eColorAttachmentOptimal,
        vk::ImageLayout::ePresentSrcKHR,
        vk::AccessFlagBits2::eColorAttachmentWrite, {},
        vk::PipelineStageFlagBits2::eColorAttachmentOutput,
        vk::PipelineStageFlagBits2::eBottomOfPipe,
        vk::ImageAspectFlagBits::eColor);

    cmd.end();
}

void Renderer::endFrame()
{
    vk::PipelineStageFlags waitStage(vk::PipelineStageFlagBits::eColorAttachmentOutput);
    const vk::SubmitInfo submitInfo{
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &*m_presentCompleteSemaphores[m_currentFrame],
        .pWaitDstStageMask = &waitStage,
        .commandBufferCount = 1,
        .pCommandBuffers = &*m_commandBuffers[m_currentFrame],
        .signalSemaphoreCount = 1,
        .pSignalSemaphores = &*m_renderFinishedSemaphores[m_imageIndex] };

    m_queue.submit(submitInfo, *m_inFlightFences[m_currentFrame]);

    const vk::PresentInfoKHR presentInfo{
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &*m_renderFinishedSemaphores[m_imageIndex],
        .swapchainCount = 1,
        .pSwapchains = &*m_swapChain,
        .pImageIndices = &m_imageIndex };

    auto result = m_queue.presentKHR(presentInfo);

    if (result == vk::Result::eSuboptimalKHR || result == vk::Result::eErrorOutOfDateKHR || m_framebufferResized) {
        m_framebufferResized = false;
        recreateSwapChain();
    }
    else {
        assert(result == vk::Result::eSuccess);
    }

    m_currentFrame = (m_currentFrame + 1) % MAX_FRAMES_IN_FLIGHT;
}

void Renderer::recreateSwapChain()
{
    int width = 0, height = 0;
    platform->GetFrameBufferSize(width, height);
    while (width == 0 || height == 0) {
        platform->GetFrameBufferSize(width, height);
        glfwWaitEvents();
    }

    m_device.waitIdle();

    cleanupSwapChain();
    createSwapChain();
    createImageViews();
    createDepthResources();
    //recreateImGuiDeviceObjects();
}

BufferWithMemory Renderer::createBufferWithMemory(vk::DeviceSize size, vk::BufferUsageFlags usage, vk::MemoryPropertyFlags props)
{
    vk::BufferCreateInfo bufferInfo{.size = size, .usage = usage, .sharingMode = vk::SharingMode::eExclusive };
    vk::raii::Buffer buffer(m_device, bufferInfo);
    auto memReq = buffer.getMemoryRequirements();
    vk::MemoryAllocateInfo allocInfo{.allocationSize = memReq.size,
        .memoryTypeIndex = findMemoryType(memReq.memoryTypeBits, props) };
    vk::raii::DeviceMemory memory(m_device, allocInfo);
    buffer.bindMemory(memory, 0);
    return { std::move(buffer), std::move(memory) };
}

void Renderer::copyBufferToImage(vk::raii::CommandBuffer& cmd, vk::raii::Buffer& buffer, vk::raii::Image& image, uint32_t width, uint32_t height)
{
    vk::BufferImageCopy region{
        .bufferOffset = 0,
        .bufferRowLength = 0,
        .bufferImageHeight = 0,
        .imageSubresource = { .aspectMask = vk::ImageAspectFlagBits::eColor, .mipLevel = 0,
                                .baseArrayLayer = 0, .layerCount = 1 },
        .imageOffset = { 0, 0, 0 },
        .imageExtent = { width, height, 1 }};

    cmd.copyBufferToImage(buffer, image, vk::ImageLayout::eTransferDstOptimal, region);
}

ImageWithMemory Renderer::createImageWithMemory(uint32_t w, uint32_t h, vk::Format format, vk::ImageTiling tiling, vk::ImageUsageFlags usage, vk::MemoryPropertyFlags props)
{
    vk::ImageCreateInfo imageInfo{
        .imageType = vk::ImageType::e2D,
            .format = format,
            .extent = { w, h, 1 },
            .mipLevels = 1,
            .arrayLayers = 1,
            .samples = vk::SampleCountFlagBits::e1,
            .tiling = tiling,
            .usage = usage,
            .sharingMode = vk::SharingMode::eExclusive};
    vk::raii::Image image(m_device, imageInfo);
    auto memReq = image.getMemoryRequirements();
    vk::MemoryAllocateInfo allocInfo{.allocationSize = memReq.size,
        .memoryTypeIndex = findMemoryType(memReq.memoryTypeBits, props) };
    vk::raii::DeviceMemory memory(m_device, allocInfo);
    image.bindMemory(memory, 0);
    return { std::move(image), std::move(memory) };
}

vk::raii::ImageView Renderer::createImageView(vk::Image image, vk::Format format, vk::ImageAspectFlags aspect)
{
    vk::ImageViewCreateInfo viewInfo{
        .image = image,
            .viewType = vk::ImageViewType::e2D,
            .format = format,
            .subresourceRange = { .aspectMask = aspect, .baseMipLevel = 0, .levelCount = 1,
                                 .baseArrayLayer = 0, .layerCount = 1 }};
    return vk::raii::ImageView(m_device, viewInfo);
}

vk::Format Renderer::findDepthFormat()
{
    return findSupportedFormat(
        { vk::Format::eD32Sfloat, vk::Format::eD32SfloatS8Uint, vk::Format::eD24UnormS8Uint },
        vk::ImageTiling::eOptimal,
        vk::FormatFeatureFlagBits::eDepthStencilAttachment);
}

vk::raii::DescriptorSetLayout Renderer::createDescriptorSetLayout(const std::vector<vk::DescriptorSetLayoutBinding>& bindings)
{
    vk::DescriptorSetLayoutCreateInfo ci{.bindingCount = static_cast<uint32_t>(bindings.size()),
        .pBindings = bindings.data() };
    return vk::raii::DescriptorSetLayout(m_device, ci);
}

vk::raii::DescriptorPool Renderer::createDescriptorPool(const std::vector<vk::DescriptorPoolSize>& sizes, uint32_t maxSets)
{
    vk::DescriptorPoolCreateInfo ci{.flags = vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet,
        .maxSets = maxSets,
        .poolSizeCount = static_cast<uint32_t>(sizes.size()),
        .pPoolSizes = sizes.data() };
    return vk::raii::DescriptorPool(m_device, ci);
}

vk::raii::PipelineLayout Renderer::createPipelineLayout(const std::vector<vk::DescriptorSetLayout>& setLayouts)
{
    std::vector<vk::DescriptorSetLayout> raw(setLayouts.begin(), setLayouts.end());
    vk::PipelineLayoutCreateInfo ci{.setLayoutCount = static_cast<uint32_t>(raw.size()),
        .pSetLayouts = raw.data() };
    return vk::raii::PipelineLayout(m_device, ci);
}

vk::raii::Pipeline Renderer::createGraphicsPipeline(const vk::PipelineShaderStageCreateInfo* stages, uint32_t stageCount, const vk::PipelineVertexInputStateCreateInfo* vertexInput, const vk::PipelineInputAssemblyStateCreateInfo* inputAssembly, const vk::PipelineViewportStateCreateInfo* viewportState, const vk::PipelineRasterizationStateCreateInfo* rasterizer, const vk::PipelineMultisampleStateCreateInfo* multisampling, const vk::PipelineDepthStencilStateCreateInfo* depthStencil, const vk::PipelineColorBlendStateCreateInfo* colorBlending, const vk::PipelineDynamicStateCreateInfo* dynamicState, vk::PipelineLayout layout)
{
    vk::StructureChain<vk::GraphicsPipelineCreateInfo, vk::PipelineRenderingCreateInfo> chain = {
            {.stageCount = stageCount,
             .pStages = stages,
             .pVertexInputState = vertexInput,
             .pInputAssemblyState = inputAssembly,
             .pViewportState = viewportState,
             .pRasterizationState = rasterizer,
             .pMultisampleState = multisampling,
             .pDepthStencilState = depthStencil,
             .pColorBlendState = colorBlending,
             .pDynamicState = dynamicState,
             .layout = layout,
             .renderPass = nullptr},
            {.colorAttachmentCount = 1,
             .pColorAttachmentFormats = &m_swapChainSurfaceFormat.format,
             .depthAttachmentFormat = m_depthFormat} };
    return vk::raii::Pipeline(m_device, nullptr, chain.get<vk::GraphicsPipelineCreateInfo>());
}

void Renderer::copyBuffer(vk::raii::Buffer& src, vk::raii::Buffer& dst, vk::DeviceSize size)
{
    auto cmd = beginSingleTimeCommands();
    cmd.copyBuffer(*src, *dst, vk::BufferCopy{.size = size });
    endSingleTimeCommands(std::move(cmd));
}

void Renderer::transitionImageLayout(vk::raii::CommandBuffer& cmd, vk::Image image, vk::ImageLayout oldLayout, vk::ImageLayout newLayout, vk::ImageAspectFlags aspect)
{
    vk::ImageMemoryBarrier barrier{
        .oldLayout = oldLayout,
            .newLayout = newLayout,
            .srcQueueFamilyIndex = vk::QueueFamilyIgnored,
            .dstQueueFamilyIndex = vk::QueueFamilyIgnored,
            .image = image,
            .subresourceRange = { .aspectMask = aspect, .levelCount = 1, .layerCount = 1 }};

    vk::PipelineStageFlags srcStage, dstStage;
    if (oldLayout == vk::ImageLayout::eUndefined && newLayout == vk::ImageLayout::eTransferDstOptimal) {
        barrier.srcAccessMask = {};
        barrier.dstAccessMask = vk::AccessFlagBits::eTransferWrite;
        srcStage = vk::PipelineStageFlagBits::eTopOfPipe;
        dstStage = vk::PipelineStageFlagBits::eTransfer;
    }
    else if (oldLayout == vk::ImageLayout::eTransferDstOptimal &&
        newLayout == vk::ImageLayout::eShaderReadOnlyOptimal) {
        barrier.srcAccessMask = vk::AccessFlagBits::eTransferWrite;
        barrier.dstAccessMask = vk::AccessFlagBits::eShaderRead;
        srcStage = vk::PipelineStageFlagBits::eTransfer;
        dstStage = vk::PipelineStageFlagBits::eFragmentShader;
    }
    else {
        throw std::invalid_argument("unsupported layout transition!");
    }
    cmd.pipelineBarrier(srcStage, dstStage, {}, {}, {}, barrier);
}

vk::raii::CommandBuffer Renderer::beginSingleTimeCommands()
{
    vk::CommandBufferAllocateInfo ai{.commandPool = m_commandPool,
        .level = vk::CommandBufferLevel::ePrimary,
        .commandBufferCount = 1 };
    vk::raii::CommandBuffer cmd = std::move(vk::raii::CommandBuffers(m_device, ai).front());
    cmd.begin({ .flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit });
    return cmd;
}

void Renderer::endSingleTimeCommands(vk::raii::CommandBuffer&& cmd)
{
    cmd.end();
    vk::SubmitInfo si{.commandBufferCount = 1, .pCommandBuffers = &*cmd };
    m_queue.submit(si, nullptr);
    m_queue.waitIdle();
}

uint32_t Renderer::findMemoryType(uint32_t typeFilter, vk::MemoryPropertyFlags props)
{
    auto memProps = m_physicalDevice.getMemoryProperties();
    for (uint32_t i = 0; i < memProps.memoryTypeCount; ++i) {
        if ((typeFilter & (1u << i)) && (memProps.memoryTypes[i].propertyFlags & props) == props)
            return i;
    }
    throw std::runtime_error("failed to find suitable memory type!");
}

void Renderer::createInstance()
{
    constexpr vk::ApplicationInfo appInfo{
        .pApplicationName = "Engine", .applicationVersion = VK_MAKE_VERSION(1, 0, 0),
            .pEngineName = "No Engine", .engineVersion = VK_MAKE_VERSION(1, 0, 0),
            .apiVersion = vk::ApiVersion13};

    std::vector<char const*> requiredLayers;
    if (enableValidationLayers) requiredLayers.assign(validationLayers.begin(), validationLayers.end());

    auto layerProps = m_context.enumerateInstanceLayerProperties();
    for (auto rl : requiredLayers) {
        bool found = false;
        for (auto& lp : layerProps) if (strcmp(lp.layerName, rl) == 0) { found = true; break; }
        if (!found) throw std::runtime_error("Required layer not supported: " + std::string(rl));
    }

    auto exts = getRequiredInstanceExtensions();
    auto extProps = m_context.enumerateInstanceExtensionProperties();
    for (auto re : exts) {
        bool found = false;
        for (auto& ep : extProps) if (strcmp(ep.extensionName, re) == 0) { found = true; break; }
        if (!found) throw std::runtime_error("Required extension not supported: " + std::string(re));
    }

    vk::InstanceCreateInfo ci{
        .pApplicationInfo = &appInfo,
            .enabledLayerCount = static_cast<uint32_t>(requiredLayers.size()),
            .ppEnabledLayerNames = requiredLayers.data(),
            .enabledExtensionCount = static_cast<uint32_t>(exts.size()),
            .ppEnabledExtensionNames = exts.data()};
    m_instance = vk::raii::Instance(m_context, ci);
}

void Renderer::setupDebugMessenger()
{
    if (!enableValidationLayers) return;
    vk::DebugUtilsMessageSeverityFlagsEXT sev(
        vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning |
        vk::DebugUtilsMessageSeverityFlagBitsEXT::eError);
    vk::DebugUtilsMessageTypeFlagsEXT type(
        vk::DebugUtilsMessageTypeFlagBitsEXT::eGeneral |
        vk::DebugUtilsMessageTypeFlagBitsEXT::ePerformance |
        vk::DebugUtilsMessageTypeFlagBitsEXT::eValidation);
    vk::DebugUtilsMessengerCreateInfoEXT ci{
        .messageSeverity = sev, .messageType = type, .pfnUserCallback = &debugCallback};
    m_debugMessenger = m_instance.createDebugUtilsMessengerEXT(ci);
}

void Renderer::createSurface()
{
    try {
        // Create surface
        VkSurfaceKHR _surface;
        if (!platform->CreateVulkanSurface(*m_instance, &_surface)) {
            std::cerr << "Failed to create window surface" << std::endl;
            return;
        }

        m_surface = vk::raii::SurfaceKHR(m_instance, _surface);
        return;
    }
    catch (const std::exception& e) {
        std::cerr << "Failed to create surface: " << e.what() << std::endl;
        return;
    }
}

bool Renderer::isDeviceSuitable(vk::raii::PhysicalDevice const& pd)
{
    if (pd.getProperties().apiVersion < VK_API_VERSION_1_3) return false;
    auto qf = pd.getQueueFamilyProperties();
    bool graphics = std::ranges::any_of(qf, [](auto const& q) { return !!(q.queueFlags & vk::QueueFlagBits::eGraphics); });
    if (!graphics) return false;
    auto availExt = pd.enumerateDeviceExtensionProperties();
    for (auto req : m_requiredDeviceExtensions) {
        bool found = false;
        for (auto& ae : availExt) if (strcmp(ae.extensionName, req) == 0) { found = true; break; }
        if (!found) return false;
    }
    auto features = pd.getFeatures2<vk::PhysicalDeviceFeatures2,
        vk::PhysicalDeviceVulkan13Features,
        vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT>();
    return features.get<vk::PhysicalDeviceFeatures2>().features.samplerAnisotropy &&
        features.get<vk::PhysicalDeviceVulkan13Features>().dynamicRendering &&
        features.get<vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT>().extendedDynamicState;
}

void Renderer::pickPhysicalDevice()
{
    auto devices = m_instance.enumeratePhysicalDevices();
    auto it = std::ranges::find_if(devices, [&](auto const& pd) { return isDeviceSuitable(pd); });
    if (it == devices.end()) throw std::runtime_error("failed to find a suitable GPU!");
    m_physicalDevice = *it;
}

void Renderer::createLogicalDevice()
{
    auto qfProps = m_physicalDevice.getQueueFamilyProperties();
    for (uint32_t i = 0; i < qfProps.size(); ++i) {
        if ((qfProps[i].queueFlags & vk::QueueFlagBits::eGraphics) &&
            m_physicalDevice.getSurfaceSupportKHR(i, *m_surface)) {
            m_queueIndex = i; break;
        }
    }
    if (m_queueIndex == ~0) throw std::runtime_error("no graphics+present queue");

    vk::StructureChain<vk::PhysicalDeviceFeatures2,
        vk::PhysicalDeviceVulkan13Features,
        vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT> chain = {
{.features = {.samplerAnisotropy = true}},
{.synchronization2 = true, .dynamicRendering = true},
{.extendedDynamicState = true} };

    float prio = 0.5f;
    vk::DeviceQueueCreateInfo qci{ .queueFamilyIndex = m_queueIndex, .queueCount = 1, .pQueuePriorities = &prio };
    vk::DeviceCreateInfo dci{
        .pNext = &chain.get<vk::PhysicalDeviceFeatures2>(),
        .queueCreateInfoCount = 1,
        .pQueueCreateInfos = &qci,
        .enabledExtensionCount = static_cast<uint32_t>(m_requiredDeviceExtensions.size()),
        .ppEnabledExtensionNames = m_requiredDeviceExtensions.data() };
    m_device = vk::raii::Device(m_physicalDevice, dci);
    m_queue = vk::raii::Queue(m_device, m_queueIndex, 0);
}

void Renderer::createSwapChain()
{
    auto caps = m_physicalDevice.getSurfaceCapabilitiesKHR(*m_surface);
    m_swapChainExtent = chooseSwapExtent(caps);
    uint32_t minImages = chooseSwapMinImageCount(caps);
    auto formats = m_physicalDevice.getSurfaceFormatsKHR(*m_surface);
    m_swapChainSurfaceFormat = chooseSwapSurfaceFormat(formats);
    auto modes = m_physicalDevice.getSurfacePresentModesKHR(*m_surface);
    auto mode = chooseSwapPresentMode(modes);

    vk::SwapchainCreateInfoKHR ci{
        .surface = *m_surface,
        .minImageCount = minImages,
        .imageFormat = m_swapChainSurfaceFormat.format,
        .imageColorSpace = m_swapChainSurfaceFormat.colorSpace,
        .imageExtent = m_swapChainExtent,
        .imageArrayLayers = 1,
        .imageUsage = vk::ImageUsageFlagBits::eColorAttachment,
        .imageSharingMode = vk::SharingMode::eExclusive,
        .preTransform = caps.currentTransform,
        .compositeAlpha = vk::CompositeAlphaFlagBitsKHR::eOpaque,
        .presentMode = mode,
        .clipped = true };
    m_swapChain = vk::raii::SwapchainKHR(m_device, ci);
    m_swapChainImages = m_swapChain.getImages();
}

void Renderer::createImageViews()
{
    m_swapChainImageViews.clear();
    m_swapChainImageViews.reserve(m_swapChainImages.size());
    for (auto& img : m_swapChainImages)
        m_swapChainImageViews.emplace_back(
            createImageView(img, m_swapChainSurfaceFormat.format, vk::ImageAspectFlagBits::eColor));
}

void Renderer::createCommandPool()
{
    vk::CommandPoolCreateInfo ci{.flags = vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
        .queueFamilyIndex = m_queueIndex };
    m_commandPool = vk::raii::CommandPool(m_device, ci);
}

void Renderer::createDepthResources()
{
    m_depthFormat = findDepthFormat();
    auto [img, mem] = createImageWithMemory(
        m_swapChainExtent.width, m_swapChainExtent.height, m_depthFormat,
        vk::ImageTiling::eOptimal,
        vk::ImageUsageFlagBits::eDepthStencilAttachment,
        vk::MemoryPropertyFlagBits::eDeviceLocal);
    m_depthImage = std::move(img);
    m_depthImageMemory = std::move(mem);
    m_depthImageView = createImageView(*m_depthImage, m_depthFormat, vk::ImageAspectFlagBits::eDepth);
}

void Renderer::createCommandBuffers()
{
    m_commandBuffers.clear();
    vk::CommandBufferAllocateInfo ai{.commandPool = m_commandPool,
        .level = vk::CommandBufferLevel::ePrimary,
        .commandBufferCount = MAX_FRAMES_IN_FLIGHT };
    m_commandBuffers = vk::raii::CommandBuffers(m_device, ai);
}

void Renderer::createSyncObjects()
{
    m_presentCompleteSemaphores.clear();
    m_renderFinishedSemaphores.clear();
    m_inFlightFences.clear();
    for (size_t i = 0; i < m_swapChainImages.size(); ++i)
        m_renderFinishedSemaphores.emplace_back(m_device, vk::SemaphoreCreateInfo());
    for (int i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        m_presentCompleteSemaphores.emplace_back(m_device, vk::SemaphoreCreateInfo());
        m_inFlightFences.emplace_back(m_device,
            vk::FenceCreateInfo{.flags = vk::FenceCreateFlagBits::eSignaled });
    }
}

void Renderer::transition_image_layout(vk::Image image, vk::ImageLayout oldL, vk::ImageLayout newL, vk::AccessFlags2 srcA, vk::AccessFlags2 dstA, vk::PipelineStageFlags2 srcS, vk::PipelineStageFlags2 dstS, vk::ImageAspectFlags aspect)
{
    vk::ImageMemoryBarrier2 barrier{
        .srcStageMask = srcS, .srcAccessMask = srcA,
            .dstStageMask = dstS, .dstAccessMask = dstA,
            .oldLayout = oldL, .newLayout = newL,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image = image,
            .subresourceRange = { .aspectMask = aspect, .baseMipLevel = 0, .levelCount = 1,
                                 .baseArrayLayer = 0, .layerCount = 1 }};
    vk::DependencyInfo dep{.imageMemoryBarrierCount = 1, .pImageMemoryBarriers = &barrier };
    m_commandBuffers[m_currentFrame].pipelineBarrier2(dep);
}

vk::Format Renderer::findSupportedFormat(const std::vector<vk::Format>& candidates, vk::ImageTiling tiling, vk::FormatFeatureFlags features)
{
    for (auto f : candidates) {
        auto props = m_physicalDevice.getFormatProperties(f);
        if (((tiling == vk::ImageTiling::eLinear) && ((props.linearTilingFeatures & features) == features)) ||
            ((tiling == vk::ImageTiling::eOptimal) && ((props.optimalTilingFeatures & features) == features)))
            return f;
    }
    throw std::runtime_error("failed to find supported format!");
}

uint32_t Renderer::chooseSwapMinImageCount(vk::SurfaceCapabilitiesKHR const& caps)
{
    uint32_t n = std::max(3u, caps.minImageCount);
    if (caps.maxImageCount > 0 && caps.maxImageCount < n) 
        n = caps.maxImageCount;

    return n;
}

vk::SurfaceFormatKHR Renderer::chooseSwapSurfaceFormat(const std::vector<vk::SurfaceFormatKHR>& formats)
{
    for (auto& f : formats)
        if (f.format == vk::Format::eB8G8R8A8Srgb && f.colorSpace == vk::ColorSpaceKHR::eSrgbNonlinear)
            return f;

    return formats[0];
}

vk::PresentModeKHR Renderer::chooseSwapPresentMode(const std::vector<vk::PresentModeKHR>& modes)
{
    for (auto m : modes) 
        if (m == vk::PresentModeKHR::eMailbox) 
            return m;

    return vk::PresentModeKHR::eFifo;
}

vk::Extent2D Renderer::chooseSwapExtent(vk::SurfaceCapabilitiesKHR const& caps)
{
    if (caps.currentExtent.width != std::numeric_limits<uint32_t>::max()) return caps.currentExtent;
    int w, h; 

    platform->GetFrameBufferSize(w, h);

    return { std::clamp<uint32_t>(w, caps.minImageExtent.width,  caps.maxImageExtent.width),
             std::clamp<uint32_t>(h, caps.minImageExtent.height, caps.maxImageExtent.height) };
}

std::vector<const char*> Renderer::getRequiredInstanceExtensions()
{
    uint32_t n = 0; auto ext = glfwGetRequiredInstanceExtensions(&n);
    std::vector<const char*> v(ext, ext + n);
    if (enableValidationLayers) v.push_back(vk::EXTDebugUtilsExtensionName);
    return v;
}

VKAPI_ATTR vk::Bool32 VKAPI_CALL Renderer::debugCallback(vk::DebugUtilsMessageSeverityFlagBitsEXT severity, 
    vk::DebugUtilsMessageTypeFlagsEXT type, const vk::DebugUtilsMessengerCallbackDataEXT* data, void*)
{
    if (severity & vk::DebugUtilsMessageSeverityFlagBitsEXT::eError || 
        severity & vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning)
    {
        std::cerr << "validation layer: type " << to_string(type) << " msg: " << data->pMessage;
    }

    return vk::False;
}
