#include "EngineCmake.h"   // заголовок из подпроекта (доступен благодар€ PUBLIC include dirs)
#include "Application/Application.h"
#include <iostream>

int main()
{
    auto renderer = std::make_unique<MyApplication>();
    
    Engine engine(std::move(renderer), 1280, 720, "My Engine");
    engine.Initialize();
    engine.Run();
    std::cout << "App done.\n";
    return 0;
}