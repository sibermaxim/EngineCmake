#include "EngineCmake.h"
#include <iostream>

Engine::Engine() : m_version(1) {}

Engine::Engine(std::unique_ptr<IApplication> renderer,
    int width, int height, const std::string& title)
    : pApplicat(std::move(renderer))
{
    if (!pApplicat)
        throw std::invalid_argument("Renderer must not be null");

    if (width != 0)
        this->width = width;

    if (height != 0)
        this->height = height;

    if (title != "")
        titlWindow = title;
}

void Engine::Run()
{
    if (!initialized) {
        throw std::runtime_error("Engine not initialized");
    }

    running = true;
    while (running) {

        // Process platform events
        if (!platform->ProcessEvents()) {
            running = false;
            break;
        }

        Render();
    }

    // Дождаться, пока GPU завершит все последние команды,
    // прежде чем разрушать приложение и рендерер.
    if (pRenderer && pRenderer->IsInitialized()) {
        pRenderer->device().waitIdle();
    }
}

void Engine::Initialize()
{
    platform = CreatePlatform();
    platform->Initialize(titlWindow, width, height);

    platform->SetResizeCallback([this](int width, int height) {
        HandleResize(width, height);
        });

    pRenderer = std::make_unique<Renderer>(platform.get());
    pRenderer->init();

    pApplicat->init(pRenderer.get());

    initialized = true;
}

int Engine::GetVersion() const
{
    return m_version;
}

void Engine::Render()
{
    if (!pRenderer || !pRenderer->IsInitialized()) {
        return;
    }

    if (!pRenderer->beginFrame())
        return;

    pApplicat->update();

    pRenderer->beginRendering();
    pApplicat->draw();
    pApplicat->drawUI();       // <-- внутри beginRendering/endRendering
    pRenderer->endRendering();
    
    pRenderer->endFrame();
}

void Engine::HandleResize(int width, int height) const
{
    LOGI("Engine: HandleResize %dx%d", width, height);
}
