#pragma once

#include <cstdint>
#include <cstddef>
#include <string>

namespace orbit::ir {

// Platform rendering boundary for native ORBIT IR graphics instructions.
// This is deliberately a typed graphics backend, not a dynamic host-call registry.
class GraphicsDevice {
public:
    virtual ~GraphicsDevice() = default;
    virtual std::int64_t createWindow(const std::string&, int, int, std::string&) = 0;
    virtual bool clear(std::int64_t, int, int, int, std::string&) = 0;
    virtual bool rectangle(std::int64_t, int, int, int, int, int, int, int, std::string&) = 0;
    virtual bool text(std::int64_t, int, int, const std::string&, int, int, int, std::string&) = 0;
    virtual bool present(std::int64_t, std::string&) = 0;
    virtual bool setTitle(std::int64_t, const std::string&, std::string&) = 0;
    virtual bool setSize(std::int64_t, int, int, std::string&) = 0;
    virtual bool poll(std::int64_t, bool&, std::string&) = 0;
    virtual bool keyDown(std::int64_t, const std::string&, bool&, std::string&) = 0;
    virtual bool keyPressed(std::int64_t, const std::string&, bool&, std::string&) = 0;
    virtual bool mousePosition(std::int64_t, int&, int&, std::string&) = 0;
    virtual bool mouseDown(std::int64_t, int, bool&, std::string&) = 0;
    virtual bool mousePressed(std::int64_t, int, bool&, std::string&) = 0;
    virtual bool takeTextInput(std::int64_t, std::string&, std::string&) = 0;
    virtual bool close(std::int64_t, std::string&) = 0;
    virtual bool setCamera3D(std::int64_t,double,double,double,double,double,double,std::string&) = 0;
    virtual bool line3D(std::int64_t,double,double,double,double,double,double,int,int,int,std::string&) = 0;
    virtual bool cube3D(std::int64_t,double,double,double,double,int,int,int,std::string&) = 0;
    virtual bool triangle3D(std::int64_t,double,double,double,double,double,double,double,double,double,int,int,int,std::string&) = 0;
    virtual bool solidCube3D(std::int64_t,double,double,double,double,int,int,int,std::string&) = 0;
    virtual bool setRenderDistance3D(std::int64_t,double,std::string&) = 0;
    virtual bool setWireframe3D(std::int64_t,bool,std::string&) = 0;
    virtual bool setVsync3D(std::int64_t,bool,std::string&) = 0;
    virtual bool setFpsLimit3D(std::int64_t,int,std::string&) = 0;
    virtual void delay(int) = 0;
    virtual std::size_t windowCount() const noexcept { return 0; }
    virtual std::size_t estimatedMemoryBytes() const noexcept { return 0; }
};

} // namespace orbit::ir
