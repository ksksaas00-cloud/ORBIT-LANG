#pragma once

#include "orbit/ir/graphics_device.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace orbit {

class GraphicsRuntime : public ir::GraphicsDevice {
public:
    GraphicsRuntime();
    ~GraphicsRuntime();

    std::int64_t createWindow(const std::string& title, int width, int height, std::string& error) override;
    bool clear(std::int64_t id, int red, int green, int blue, std::string& error) override;
    bool rectangle(std::int64_t id, int x, int y, int width, int height,
                   int red, int green, int blue, std::string& error) override;
    bool text(std::int64_t id, int x, int y, const std::string& value,
              int red, int green, int blue, std::string& error) override;
    bool present(std::int64_t id, std::string& error) override;
    bool setTitle(std::int64_t id, const std::string& title, std::string& error) override;
    bool setSize(std::int64_t id, int width, int height, std::string& error) override;
    bool setCamera3D(std::int64_t id, double x, double y, double z,
                     double yawDegrees, double pitchDegrees, double fovDegrees,
                     std::string& error) override;
    bool line3D(std::int64_t id, double x1, double y1, double z1,
                double x2, double y2, double z2,
                int red, int green, int blue, std::string& error) override;
    bool cube3D(std::int64_t id, double x, double y, double z, double size,
                int red, int green, int blue, std::string& error) override;
    bool triangle3D(std::int64_t id,
                    double x1, double y1, double z1,
                    double x2, double y2, double z2,
                    double x3, double y3, double z3,
                    int red, int green, int blue, std::string& error) override;
    bool solidCube3D(std::int64_t id, double x, double y, double z, double size,
                     int red, int green, int blue, std::string& error) override;
    bool setRenderDistance3D(std::int64_t id, double distance, std::string& error) override;
    bool setWireframe3D(std::int64_t id, bool enabled, std::string& error) override;
    bool setVsync3D(std::int64_t id, bool enabled, std::string& error) override;
    bool setFpsLimit3D(std::int64_t id, int fps, std::string& error) override;
    bool poll(std::int64_t id, bool& open, std::string& error) override;
    bool keyDown(std::int64_t id, const std::string& key, bool& down, std::string& error) override;
    bool keyPressed(std::int64_t id, const std::string& key, bool& pressed, std::string& error) override;
    bool mousePosition(std::int64_t id, int& x, int& y, std::string& error) override;
    bool mouseDown(std::int64_t id, int button, bool& down, std::string& error) override;
    bool mousePressed(std::int64_t id, int button, bool& pressed, std::string& error) override;
    bool takeTextInput(std::int64_t id, std::string& text, std::string& error) override;
    bool close(std::int64_t id, std::string& error) override;
    void delay(int milliseconds) override;
    void shutdown();
    std::size_t windowCount() const noexcept { return windows_.size(); }
    std::size_t estimatedMemoryBytes() const noexcept;

private:
    struct WindowState;
    bool prepare3DBuffer(WindowState& state, int width, int height, std::string& error);
    std::unordered_map<std::int64_t, std::unique_ptr<WindowState>> windows_;
    std::int64_t nextId_{1};
    bool initialized_{false};
};

} // namespace orbit
