#pragma once
#include <string>

struct AgdGuiImpl;

class AgdGuiEngine {
    AgdGuiImpl* impl = nullptr;

public:
    AgdGuiEngine();
    ~AgdGuiEngine();

    AgdGuiEngine(const AgdGuiEngine&) = delete;
    AgdGuiEngine& operator=(const AgdGuiEngine&) = delete;

    bool openWindow(const std::string& title, int w, int h);
    bool isOpen() const;
    void close();
    void poll();

    void clear(int r, int g, int b);
    void rect(int x, int y, int w, int h, int r, int g, int b);
    void rectOutline(int x, int y, int w, int h, int thickness, int r, int g, int b);
    void roundRect(int x, int y, int w, int h, int radius, int r, int g, int b);
    void line(int x1, int y1, int x2, int y2, int thickness, int r, int g, int b);
    void circle(int cx, int cy, int radius, int r, int g, int b);
    void text(int x, int y, const std::string& msg, int size, int r, int g, int b);
    void present();

    int mouseX() const;
    int mouseY() const;
    bool mouseDown() const;
    bool mouseClicked() const;
    bool keyDown(int vk) const;
    int lastKey() const;
    void sleepMs(int ms);
};