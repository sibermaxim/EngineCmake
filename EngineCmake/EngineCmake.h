// EngineCmake.h : включаемый файл для стандартных системных включаемых файлов
// или включаемые файлы для конкретного проекта.

#pragma once
#include "Platform.h"
#include "Renderer.h"
#include "ApplicationInterface.h"


#include <memory>

class Engine
{
public:
    Engine();
    Engine(std::unique_ptr<IApplication> renderer,
        int width, int height, const std::string& title = "Engine");

    void Run();
    void Initialize();
    int GetVersion() const;

private:
    int m_version = 1;
    bool running = false;
    bool initialized = false;

    int width = 800, height = 600;
    std::string titlWindow = "Engine";

    std::unique_ptr<Renderer> pRenderer;
    std::unique_ptr<Platform> platform;
    std::unique_ptr<IApplication> pApplicat;

    void Render();
};