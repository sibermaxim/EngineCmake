#pragma once

class Renderer;

class IApplication
{
public:
    virtual ~IApplication() = default;
    virtual void init(Renderer* pRender) = 0;

    //virtual void shutdown() = 0;

    // вызываетс€ до ImGui::Render() Ч здесь строитс€ UI
    virtual void update() = 0;
    virtual void drawUI() = 0;

    // вызываетс€ внутри beginRendering()/endRendering()
    virtual void draw() = 0;
};