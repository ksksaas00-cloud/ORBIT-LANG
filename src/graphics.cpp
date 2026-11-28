#include "orbit/graphics.hpp"
#include "orbit/input_state.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <new>
#include <string>
#include <limits>

namespace orbit {

struct GraphicsRuntime::WindowState {
    SDL_Window* window{nullptr};
    SDL_Renderer* renderer{nullptr};
    SDL_Texture* frameTexture{nullptr};
    int frameWidth{0};
    int frameHeight{0};
    std::vector<Uint8> colorBuffer;
    std::vector<double> depthBuffer;
    bool has3D{false};
    bool wireframe{false};
    bool vsync{false};
    int fpsLimit{0};
    Uint64 lastPresentTicks{0};
    double renderDistance{100000.0};
    bool open{true};
    double cameraX{0.0};
    double cameraY{0.0};
    double cameraZ{0.0};
    double cameraYaw{0.0};
    double cameraPitch{0.0};
    double cameraFov{90.0};
    detail::InputEdgeState input;
};

GraphicsRuntime::GraphicsRuntime() = default;

GraphicsRuntime::~GraphicsRuntime() {
    shutdown();
}

bool GraphicsRuntime::prepare3DBuffer(WindowState& state, int width, int height, std::string& error) {
    if (width <= 0 || height <= 0 || width > 16384 || height > 16384 ||
        static_cast<std::uint64_t>(width) * static_cast<std::uint64_t>(height) > 16777216ull) {
        error = "3D render target is invalid or exceeds the 16-megapixel safety limit";
        return false;
    }
    if (state.frameWidth == width && state.frameHeight == height && state.frameTexture) return true;
    if (state.frameTexture) SDL_DestroyTexture(state.frameTexture);
    state.frameTexture = SDL_CreateTexture(state.renderer, SDL_PIXELFORMAT_RGBA32,
                                            SDL_TEXTUREACCESS_STREAMING, width, height);
    if (!state.frameTexture) {
        error = std::string("could not create 3D frame texture: ") + SDL_GetError();
        state.frameWidth = state.frameHeight = 0;
        return false;
    }
    SDL_SetTextureBlendMode(state.frameTexture, SDL_BLENDMODE_BLEND);
    state.frameWidth = width;
    state.frameHeight = height;
    const std::size_t pixels = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    try {
        state.colorBuffer.assign(pixels * 4u, 0);
        state.depthBuffer.assign(pixels, std::numeric_limits<double>::infinity());
    } catch (const std::bad_alloc&) {
        SDL_DestroyTexture(state.frameTexture);
        state.frameTexture = nullptr;
        state.frameWidth = state.frameHeight = 0;
        state.colorBuffer.clear();
        state.depthBuffer.clear();
        error = "not enough memory for the 3D color/depth buffers";
        return false;
    }
    state.has3D = false;
    return true;
}

std::int64_t GraphicsRuntime::createWindow(const std::string& title, int width, int height,
                                           std::string& error) {
    if (width <= 0 || height <= 0 || width > 16384 || height > 16384) {
        error = "gfx_window dimensions must be between 1 and 16384";
        return 0;
    }

    if (!initialized_) {
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
            error = std::string("SDL video initialization failed: ") + SDL_GetError();
            return 0;
        }
        initialized_ = true;
    }

    auto state = std::make_unique<WindowState>();
    state->window = SDL_CreateWindow(title.c_str(), width, height, SDL_WINDOW_RESIZABLE);
    if (!state->window) {
        error = std::string("could not create graphics window: ") + SDL_GetError();
        return 0;
    }

    state->renderer = SDL_CreateRenderer(state->window, nullptr);
    if (!state->renderer) {
        error = std::string("could not create graphics renderer: ") + SDL_GetError();
        SDL_DestroyWindow(state->window);
        return 0;
    }

    const auto id = nextId_++;
    windows_.emplace(id, std::move(state));
    SDL_StartTextInput(windows_.at(id)->window);
    return id;
}

bool GraphicsRuntime::clear(std::int64_t id, int red, int green, int blue, std::string& error) {
    auto it = windows_.find(id);
    if (it == windows_.end() || !it->second->open) {
        error = "invalid or closed graphics window";
        return false;
    }
    SDL_SetRenderDrawColor(it->second->renderer,
        static_cast<Uint8>(std::clamp(red, 0, 255)),
        static_cast<Uint8>(std::clamp(green, 0, 255)),
        static_cast<Uint8>(std::clamp(blue, 0, 255)), 255);
    if (!SDL_RenderClear(it->second->renderer)) {
        error = std::string("could not clear graphics window: ") + SDL_GetError();
        return false;
    }
    auto& state = *it->second;
    if (state.frameTexture) {
        std::fill(state.colorBuffer.begin(), state.colorBuffer.end(), Uint8{0});
        std::fill(state.depthBuffer.begin(), state.depthBuffer.end(), std::numeric_limits<double>::infinity());
        state.has3D = false;
    }
    return true;
}

bool GraphicsRuntime::rectangle(std::int64_t id, int x, int y, int width, int height,
                                int red, int green, int blue, std::string& error) {
    auto it = windows_.find(id);
    if (it == windows_.end() || !it->second->open) {
        error = "invalid or closed graphics window";
        return false;
    }
    if (width < 0 || height < 0) {
        error = "gfx_rect width and height cannot be negative";
        return false;
    }
    SDL_SetRenderDrawColor(it->second->renderer,
        static_cast<Uint8>(std::clamp(red, 0, 255)),
        static_cast<Uint8>(std::clamp(green, 0, 255)),
        static_cast<Uint8>(std::clamp(blue, 0, 255)), 255);
    SDL_FRect rect{static_cast<float>(x), static_cast<float>(y),
                   static_cast<float>(width), static_cast<float>(height)};
    if (!SDL_RenderFillRect(it->second->renderer, &rect)) {
        error = std::string("could not draw rectangle: ") + SDL_GetError();
        return false;
    }
    return true;
}

bool GraphicsRuntime::text(std::int64_t id, int x, int y, const std::string& value,
                           int red, int green, int blue, std::string& error) {
    auto it = windows_.find(id);
    if (it == windows_.end() || !it->second->open) {
        error = "invalid or closed graphics window";
        return false;
    }
    if (value.size() > 4096) {
        error = "og_window.text is limited to 4096 bytes per call";
        return false;
    }
    SDL_SetRenderDrawColor(it->second->renderer,
        static_cast<Uint8>(std::clamp(red, 0, 255)),
        static_cast<Uint8>(std::clamp(green, 0, 255)),
        static_cast<Uint8>(std::clamp(blue, 0, 255)), 255);
    if (!SDL_RenderDebugText(it->second->renderer, static_cast<float>(x),
                             static_cast<float>(y), value.c_str())) {
        error = std::string("could not draw window text: ") + SDL_GetError();
        return false;
    }
    return true;
}

bool GraphicsRuntime::present(std::int64_t id, std::string& error) {
    auto it = windows_.find(id);
    if (it == windows_.end() || !it->second->open) {
        error = "invalid or closed graphics window";
        return false;
    }
    auto& state = *it->second;
    if (state.has3D && state.frameTexture) {
        if (!SDL_UpdateTexture(state.frameTexture, nullptr, state.colorBuffer.data(), state.frameWidth * 4)) {
            error = std::string("could not upload 3D frame: ") + SDL_GetError();
            return false;
        }
        SDL_SetTextureBlendMode(state.frameTexture, SDL_BLENDMODE_BLEND);
        if (!SDL_RenderTexture(state.renderer, state.frameTexture, nullptr, nullptr)) {
            error = std::string("could not composite 3D frame: ") + SDL_GetError();
            return false;
        }
    }
    if (state.fpsLimit > 0 && !state.vsync) {
        const Uint64 now=SDL_GetTicks();
        const Uint64 frameMs=static_cast<Uint64>(1000/state.fpsLimit);
        if(state.lastPresentTicks!=0 && now-state.lastPresentTicks<frameMs)
            SDL_Delay(static_cast<Uint32>(frameMs-(now-state.lastPresentTicks)));
        state.lastPresentTicks=SDL_GetTicks();
    }
    SDL_RenderPresent(state.renderer);
    return true;
}

bool GraphicsRuntime::setTitle(std::int64_t id, const std::string& title, std::string& error) {
    auto it = windows_.find(id);
    if (it == windows_.end() || !it->second->open) {
        error = "invalid or closed graphics window";
        return false;
    }
    if (!SDL_SetWindowTitle(it->second->window, title.c_str())) {
        error = std::string("could not set window title: ") + SDL_GetError();
        return false;
    }
    return true;
}

bool GraphicsRuntime::setSize(std::int64_t id, int width, int height, std::string& error) {
    auto it = windows_.find(id);
    if (it == windows_.end() || !it->second->open) {
        error = "invalid or closed graphics window";
        return false;
    }
    if (width <= 0 || height <= 0 || width > 16384 || height > 16384) {
        error = "window dimensions must be between 1 and 16384";
        return false;
    }
    if (!SDL_SetWindowSize(it->second->window, width, height)) {
        error = std::string("could not resize window: ") + SDL_GetError();
        return false;
    }
    return true;
}

bool GraphicsRuntime::setCamera3D(std::int64_t id, double x, double y, double z,
                                  double yawDegrees, double pitchDegrees, double fovDegrees,
                                  std::string& error) {
    auto it = windows_.find(id);
    if (it == windows_.end() || !it->second->open) {
        error = "invalid or closed graphics window";
        return false;
    }
    const auto finite = [](double value) { return std::isfinite(value) && std::abs(value) <= 1000000.0; };
    if (!finite(x) || !finite(y) || !finite(z) || !finite(yawDegrees) || !finite(pitchDegrees) ||
        !std::isfinite(fovDegrees) || fovDegrees < 10.0 || fovDegrees > 150.0 ||
        pitchDegrees < -89.0 || pitchDegrees > 89.0) {
        error = "og3d.camera values are out of range (FOV 10..150, pitch -89..89)";
        return false;
    }
    auto& state = *it->second;
    state.cameraX = x;
    state.cameraY = y;
    state.cameraZ = z;
    state.cameraYaw = yawDegrees;
    state.cameraPitch = pitchDegrees;
    state.cameraFov = fovDegrees;
    return true;
}

bool GraphicsRuntime::line3D(std::int64_t id, double x1, double y1, double z1,
                             double x2, double y2, double z2,
                             int red, int green, int blue, std::string& error) {
    auto it = windows_.find(id);
    if (it == windows_.end() || !it->second->open) { error = "invalid or closed graphics window"; return false; }
    const std::array<double, 6> values{x1,y1,z1,x2,y2,z2};
    for (double value : values) {
        if (!std::isfinite(value) || std::abs(value) > 1000000.0) {
            error = "og3d.line coordinates must be finite and within +/-1000000"; return false;
        }
    }
    auto& state=*it->second;
    int width=0,height=0;
    if (!SDL_GetRenderOutputSize(state.renderer,&width,&height)||width<=0||height<=0) {
        error=std::string("could not get 3D render size: ")+SDL_GetError(); return false;
    }
    if (!prepare3DBuffer(state,width,height,error)) return false;
    constexpr double pi=3.14159265358979323846;
    const double yaw=state.cameraYaw*pi/180.0, pitch=state.cameraPitch*pi/180.0;
    const double cy=std::cos(yaw),sy=std::sin(yaw),cp=std::cos(pitch),sp=std::sin(pitch);
    struct V{double x,y,z;};
    const auto camera=[&](double x,double y,double z){double dx=x-state.cameraX,dy=y-state.cameraY,dz=z-state.cameraZ;double xx=dx*cy-dz*sy;double yd=dx*sy+dz*cy;return V{xx,dy*cp-yd*sp,dy*sp+yd*cp};};
    V a=camera(x1,y1,z1), b=camera(x2,y2,z2);
    constexpr double nearPlane=0.1;
    if (a.z<=nearPlane && b.z<=nearPlane) return true;
    if (a.z<=nearPlane || b.z<=nearPlane) {
        const double t=(nearPlane+1e-9-a.z)/(b.z-a.z);
        V q{a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,nearPlane+1e-9};
        if(a.z<=nearPlane)a=q;else b=q;
    }
    if (a.z>state.renderDistance && b.z>state.renderDistance) return true;
    const double focal=(width*0.5)/std::tan(state.cameraFov*pi/360.0);
    const auto project=[&](const V& v){return std::array<double,3>{width*0.5+v.x*focal/v.z,height*0.5-v.y*focal/v.z,1.0/v.z};};
    auto pa=project(a),pb=project(b);
    const double dx0=pb[0]-pa[0],dy0=pb[1]-pa[1];
    double t0=0.0,t1=1.0;
    const auto clipTest=[&](double p,double q){if(std::abs(p)<1e-15)return q>=0.0;const double r=q/p;if(p<0.0){if(r>t1)return false;if(r>t0)t0=r;}else{if(r<t0)return false;if(r<t1)t1=r;}return true;};
    if(!clipTest(-dx0,pa[0])||!clipTest(dx0,(width-1)-pa[0])||!clipTest(-dy0,pa[1])||!clipTest(dy0,(height-1)-pa[1]))return true;
    const auto originalA=pa,originalB=pb;
    pa[0]=originalA[0]+dx0*t0;pa[1]=originalA[1]+dy0*t0;pa[2]=originalA[2]+(originalB[2]-originalA[2])*t0;
    pb[0]=originalA[0]+dx0*t1;pb[1]=originalA[1]+dy0*t1;pb[2]=originalA[2]+(originalB[2]-originalA[2])*t1;
    const double dx=pb[0]-pa[0],dy=pb[1]-pa[1];
    const int steps=std::max(1,static_cast<int>(std::ceil(std::max(std::abs(dx),std::abs(dy)))));
    const Uint8 rr=static_cast<Uint8>(std::clamp(red,0,255)),gg=static_cast<Uint8>(std::clamp(green,0,255)),bb=static_cast<Uint8>(std::clamp(blue,0,255));
    for(int i=0;i<=steps;++i){double t=static_cast<double>(i)/steps;int px=static_cast<int>(std::lround(pa[0]+dx*t)),py=static_cast<int>(std::lround(pa[1]+dy*t));if(px<0||py<0||px>=width||py>=height)continue;
        double invZ=pa[2]+(pb[2]-pa[2])*t;if(invZ<=0.0)continue;double depth=1.0/invZ;if(depth>state.renderDistance)continue;
        std::size_t index=static_cast<std::size_t>(py)*static_cast<std::size_t>(width)+static_cast<std::size_t>(px);if(depth>state.depthBuffer[index]+1e-9)continue;
        state.depthBuffer[index]=depth;std::size_t off=index*4u;state.colorBuffer[off]=rr;state.colorBuffer[off+1]=gg;state.colorBuffer[off+2]=bb;state.colorBuffer[off+3]=255;
    }
    state.has3D=true;return true;
}

bool GraphicsRuntime::cube3D(std::int64_t id, double x, double y, double z, double size,
                             int red, int green, int blue, std::string& error) {
    if (!std::isfinite(size) || size <= 0.0 || size > 100000.0 ||
        !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) {
        error = "og3d.cube expects finite coordinates and size in range (0, 100000]";
        return false;
    }
    const double h = size * 0.5;
    const std::array<std::array<double, 3>, 8> vertices{{
        {{x-h,y-h,z-h}}, {{x+h,y-h,z-h}}, {{x+h,y+h,z-h}}, {{x-h,y+h,z-h}},
        {{x-h,y-h,z+h}}, {{x+h,y-h,z+h}}, {{x+h,y+h,z+h}}, {{x-h,y+h,z+h}}
    }};
    constexpr std::array<std::array<int, 2>, 12> edges{{
        {{0,1}},{{1,2}},{{2,3}},{{3,0}},{{4,5}},{{5,6}},{{6,7}},{{7,4}},
        {{0,4}},{{1,5}},{{2,6}},{{3,7}}
    }};
    for (const auto& edge : edges) {
        const auto& a = vertices[static_cast<std::size_t>(edge[0])];
        const auto& b = vertices[static_cast<std::size_t>(edge[1])];
        if (!line3D(id, a[0], a[1], a[2], b[0], b[1], b[2], red, green, blue, error)) return false;
    }
    return true;
}

bool GraphicsRuntime::triangle3D(std::int64_t id,
                                 double x1, double y1, double z1,
                                 double x2, double y2, double z2,
                                 double x3, double y3, double z3,
                                 int red, int green, int blue, std::string& error) {
    auto it = windows_.find(id);
    if (it == windows_.end() || !it->second->open) { error = "invalid or closed graphics window"; return false; }
    const std::array<double, 9> values{x1,y1,z1,x2,y2,z2,x3,y3,z3};
    for (double value : values) {
        if (!std::isfinite(value) || std::abs(value) > 1000000.0) {
            error = "og3d.triangle coordinates must be finite and within +/-1000000";
            return false;
        }
    }
    auto& state = *it->second;
    int width = 0, height = 0;
    if (!SDL_GetRenderOutputSize(state.renderer, &width, &height) || width <= 0 || height <= 0) {
        error = std::string("could not get 3D render size: ") + SDL_GetError(); return false;
    }
    if (!prepare3DBuffer(state, width, height, error)) return false;

    constexpr double pi = 3.14159265358979323846;
    const double yaw = state.cameraYaw * pi / 180.0;
    const double pitch = state.cameraPitch * pi / 180.0;
    const double cy = std::cos(yaw), sy = std::sin(yaw);
    const double cp = std::cos(pitch), sp = std::sin(pitch);
    const double focal = (static_cast<double>(width) * 0.5) / std::tan(state.cameraFov * pi / 360.0);
    struct CameraVertex { double x, y, z; };
    const auto toCamera = [&](double x, double y, double z) {
        const double dx=x-state.cameraX, dy=y-state.cameraY, dz=z-state.cameraZ;
        const double cameraX=dx*cy-dz*sy;
        const double yawDepth=dx*sy+dz*cy;
        return CameraVertex{cameraX, dy*cp-yawDepth*sp, dy*sp+yawDepth*cp};
    };
    std::vector<CameraVertex> polygon{toCamera(x1,y1,z1),toCamera(x2,y2,z2),toCamera(x3,y3,z3)};
    if (std::all_of(polygon.begin(), polygon.end(), [&](const CameraVertex& v) { return v.z > state.renderDistance; })) return true;
    constexpr double nearPlane = 0.1;
    std::vector<CameraVertex> clipped;
    for (std::size_t i=0; i<polygon.size(); ++i) {
        const auto& a=polygon[i]; const auto& b=polygon[(i+1)%polygon.size()];
        const bool aIn=a.z>nearPlane, bIn=b.z>nearPlane;
        if (aIn) clipped.push_back(a);
        if (aIn != bIn) {
            const double t=(nearPlane-a.z)/(b.z-a.z);
            clipped.push_back({a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,nearPlane+1e-9});
        }
    }
    if (clipped.size()<3) return true;
    struct ScreenVertex { double x,y,invZ; };
    const auto project=[&](const CameraVertex& v) {
        return ScreenVertex{width*0.5+v.x*focal/v.z,
                            height*0.5-v.y*focal/v.z,1.0/v.z};
    };
    const auto edge=[](const ScreenVertex& a,const ScreenVertex& b,double x,double y) {
        return (x-a.x)*(b.y-a.y)-(y-a.y)*(b.x-a.x);
    };
    const Uint8 r=static_cast<Uint8>(std::clamp(red,0,255));
    const Uint8 g=static_cast<Uint8>(std::clamp(green,0,255));
    const Uint8 b=static_cast<Uint8>(std::clamp(blue,0,255));
    for (std::size_t tri=1; tri+1<clipped.size(); ++tri) {
        const ScreenVertex a=project(clipped[0]), bV=project(clipped[tri]), c=project(clipped[tri+1]);
        const double area=edge(a,bV,c.x,c.y);
        if (std::abs(area)<1e-12) continue;
        const double minXd=std::min({a.x,bV.x,c.x}), maxXd=std::max({a.x,bV.x,c.x});
        const double minYd=std::min({a.y,bV.y,c.y}), maxYd=std::max({a.y,bV.y,c.y});
        if(maxXd<0.0||maxYd<0.0||minXd>=width||minYd>=height)continue;
        const int minX=static_cast<int>(std::floor(std::clamp(minXd,0.0,static_cast<double>(width-1))));
        const int maxX=static_cast<int>(std::ceil(std::clamp(maxXd,0.0,static_cast<double>(width-1))));
        const int minY=static_cast<int>(std::floor(std::clamp(minYd,0.0,static_cast<double>(height-1))));
        const int maxY=static_cast<int>(std::ceil(std::clamp(maxYd,0.0,static_cast<double>(height-1))));
        for (int py=minY; py<=maxY; ++py) for (int px=minX; px<=maxX; ++px) {
            const double sx=px+0.5, syy=py+0.5;
            const double w0=edge(bV,c,sx,syy)/area;
            const double w1=edge(c,a,sx,syy)/area;
            const double w2=edge(a,bV,sx,syy)/area;
            if (w0 < -1e-9 || w1 < -1e-9 || w2 < -1e-9) continue;
            const double invZ=w0*a.invZ+w1*bV.invZ+w2*c.invZ;
            if (invZ<=0.0) continue;
            const double depth=1.0/invZ;
            if (depth > state.renderDistance) continue;
            const std::size_t index=static_cast<std::size_t>(py)*static_cast<std::size_t>(width)+static_cast<std::size_t>(px);
            if (depth>=state.depthBuffer[index]) continue;
            state.depthBuffer[index]=depth;
            const std::size_t offset=index*4u;
            state.colorBuffer[offset]=r; state.colorBuffer[offset+1]=g;
            state.colorBuffer[offset+2]=b; state.colorBuffer[offset+3]=255;
        }
    }
    state.has3D=true;
    return true;
}

bool GraphicsRuntime::solidCube3D(std::int64_t id, double x, double y, double z, double size,
                                  int red, int green, int blue, std::string& error) {
    if (!std::isfinite(size) || size<=0.0 || size>100000.0 ||
        !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) {
        error="og3d.solid_cube expects finite coordinates and size in range (0, 100000]"; return false;
    }
    auto it = windows_.find(id);
    if (it == windows_.end() || !it->second->open) { error = "invalid or closed graphics window"; return false; }
    if (it->second->wireframe) return cube3D(id,x,y,z,size,red,green,blue,error);
    const double h=size*0.5;
    const std::array<std::array<double,3>,8> v{{
        {{x-h,y-h,z-h}},{{x+h,y-h,z-h}},{{x+h,y+h,z-h}},{{x-h,y+h,z-h}},
        {{x-h,y-h,z+h}},{{x+h,y-h,z+h}},{{x+h,y+h,z+h}},{{x-h,y+h,z+h}}
    }};
    constexpr std::array<std::array<int,3>,12> faces{{
        {{0,2,1}},{{0,3,2}},{{4,5,6}},{{4,6,7}},
        {{0,1,5}},{{0,5,4}},{{3,7,6}},{{3,6,2}},
        {{0,4,7}},{{0,7,3}},{{1,2,6}},{{1,6,5}}
    }};
    for (const auto& f:faces) {
        const auto& a=v[static_cast<std::size_t>(f[0])];
        const auto& bV=v[static_cast<std::size_t>(f[1])];
        const auto& c=v[static_cast<std::size_t>(f[2])];
        if (!triangle3D(id,a[0],a[1],a[2],bV[0],bV[1],bV[2],c[0],c[1],c[2],red,green,blue,error)) return false;
    }
    return true;
}

bool GraphicsRuntime::setRenderDistance3D(std::int64_t id,double distance,std::string& error){
    auto it=windows_.find(id);if(it==windows_.end()||!it->second->open){error="invalid or closed graphics window";return false;}
    if(!std::isfinite(distance)||distance<0.1||distance>1000000.0){error="og3d.set_render_distance expects a value from 0.1 to 1000000";return false;}
    it->second->renderDistance=distance;return true;
}
bool GraphicsRuntime::setWireframe3D(std::int64_t id,bool enabled,std::string& error){auto it=windows_.find(id);if(it==windows_.end()||!it->second->open){error="invalid or closed graphics window";return false;}it->second->wireframe=enabled;return true;}
bool GraphicsRuntime::setVsync3D(std::int64_t id,bool enabled,std::string& error){auto it=windows_.find(id);if(it==windows_.end()||!it->second->open){error="invalid or closed graphics window";return false;}if(!SDL_SetRenderVSync(it->second->renderer,enabled?1:0)){error=std::string("could not change VSync: ")+SDL_GetError();return false;}it->second->vsync=enabled;return true;}
bool GraphicsRuntime::setFpsLimit3D(std::int64_t id,int fps,std::string& error){auto it=windows_.find(id);if(it==windows_.end()||!it->second->open){error="invalid or closed graphics window";return false;}if(fps<0||fps>1000){error="og3d.set_fps_limit expects 0 (unlimited) or 1..1000";return false;}it->second->fpsLimit=fps;it->second->lastPresentTicks=0;return true;}

bool GraphicsRuntime::poll(std::int64_t id, bool& open, std::string& error) {
    auto it = windows_.find(id);
    if (it == windows_.end()) {
        error = "invalid graphics window";
        return false;
    }

    // Advance only this window's edge state. Events for other windows are
    // queued there and survive until their own poll() call.
    it->second->input.beginPoll();

    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT) {
            for (auto& entry : windows_) entry.second->open = false;
        } else if (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
            for (auto& entry : windows_) {
                if (entry.second->window && SDL_GetWindowID(entry.second->window) == event.window.windowID)
                    entry.second->open = false;
            }
        } else if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
            for (auto& entry : windows_) {
                if (entry.second->window && SDL_GetWindowID(entry.second->window) == event.key.windowID) {
                    if (entry.first == id)
                        entry.second->input.pressKeyNow(static_cast<int>(event.key.scancode));
                    else
                        entry.second->input.queueKeyPress(static_cast<int>(event.key.scancode));
                    break;
                }
            }
        } else if (event.type == SDL_EVENT_TEXT_INPUT) {
            for (auto& entry : windows_) {
                if (entry.second->window && SDL_GetWindowID(entry.second->window) == event.text.windowID) {
                    if (event.text.text) {
                        if (entry.first == id)
                            entry.second->input.appendTextInput(event.text.text);
                        else
                            entry.second->input.queueTextInput(event.text.text);
                    }
                    break;
                }
            }
        } else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
            for (auto& entry : windows_) {
                if (entry.second->window && SDL_GetWindowID(entry.second->window) == event.button.windowID) {
                    if (entry.first == id)
                        entry.second->input.pressMouseButtonNow(static_cast<int>(event.button.button));
                    else
                        entry.second->input.queueMousePress(static_cast<int>(event.button.button));
                    break;
                }
            }
        } else if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
            for (auto& entry : windows_) {
                if (entry.second->window && SDL_GetWindowID(entry.second->window) == event.window.windowID) {
                    entry.second->input.clearAll();
                    break;
                }
            }
        } else if (event.type == SDL_EVENT_WINDOW_MOUSE_LEAVE) {
            for (auto& entry : windows_) {
                if (entry.second->window && SDL_GetWindowID(entry.second->window) == event.window.windowID) {
                    entry.second->input.clearMouse();
                    break;
                }
            }
        }
    }
    open = it->second->open;
    return true;
}

bool GraphicsRuntime::keyDown(std::int64_t id, const std::string& key, bool& down, std::string& error) {
    auto it = windows_.find(id);
    if (it == windows_.end() || !it->second->open) { error = "invalid or closed graphics window"; return false; }
    const SDL_Scancode code = SDL_GetScancodeFromName(key.c_str());
    if (code == SDL_SCANCODE_UNKNOWN) { error = "unknown keyboard key '" + key + "'"; return false; }
    if (SDL_GetKeyboardFocus() != it->second->window) { down = false; return true; }
    int count = 0;
    const bool* state = SDL_GetKeyboardState(&count);
    const int index = static_cast<int>(code);
    down = state && index >= 0 && index < count && state[index];
    return true;
}

bool GraphicsRuntime::keyPressed(std::int64_t id, const std::string& key, bool& pressed, std::string& error) {
    auto it = windows_.find(id);
    if (it == windows_.end() || !it->second->open) { error = "invalid or closed graphics window"; return false; }
    const SDL_Scancode code = SDL_GetScancodeFromName(key.c_str());
    if (code == SDL_SCANCODE_UNKNOWN) { error = "unknown keyboard key '" + key + "'"; return false; }
    pressed = it->second->input.keyPressed(static_cast<int>(code));
    return true;
}

bool GraphicsRuntime::mousePosition(std::int64_t id, int& x, int& y, std::string& error) {
    auto it = windows_.find(id);
    if (it == windows_.end() || !it->second->open) { error = "invalid or closed graphics window"; return false; }
    if (SDL_GetMouseFocus() != it->second->window) { x = 0; y = 0; return true; }
    float mouseX = 0.0f, mouseY = 0.0f;
    SDL_GetMouseState(&mouseX, &mouseY);
    x = static_cast<int>(mouseX);
    y = static_cast<int>(mouseY);
    return true;
}

bool GraphicsRuntime::mouseDown(std::int64_t id, int button, bool& down, std::string& error) {
    auto it = windows_.find(id);
    if (it == windows_.end() || !it->second->open) { error = "invalid or closed graphics window"; return false; }
    if (button < 1 || button > 5) { error = "mouse button must be between 1 and 5"; return false; }
    if (SDL_GetMouseFocus() != it->second->window) { down = false; return true; }
    const SDL_MouseButtonFlags state = SDL_GetMouseState(nullptr, nullptr);
    down = (state & (1u << static_cast<unsigned>(button - 1))) != 0;
    return true;
}

bool GraphicsRuntime::mousePressed(std::int64_t id, int button, bool& pressed, std::string& error) {
    auto it = windows_.find(id);
    if (it == windows_.end() || !it->second->open) { error = "invalid or closed graphics window"; return false; }
    if (button < 1 || button > 5) { error = "mouse button must be between 1 and 5"; return false; }
    pressed = it->second->input.mousePressed(button);
    return true;
}

bool GraphicsRuntime::takeTextInput(std::int64_t id, std::string& text, std::string& error) {
    auto it = windows_.find(id);
    if (it == windows_.end() || !it->second->open) {
        error = "invalid or closed graphics window";
        return false;
    }
    text = it->second->input.takeTextInput();
    return true;
}

bool GraphicsRuntime::close(std::int64_t id, std::string& error) {
    auto it = windows_.find(id);
    if (it == windows_.end()) {
        error = "invalid graphics window";
        return false;
    }
    if (it->second->window) SDL_StopTextInput(it->second->window);
    if (it->second->frameTexture) SDL_DestroyTexture(it->second->frameTexture);
    if (it->second->renderer) SDL_DestroyRenderer(it->second->renderer);
    if (it->second->window) SDL_DestroyWindow(it->second->window);
    windows_.erase(it);
    return true;
}

void GraphicsRuntime::delay(int milliseconds) {
    SDL_Delay(static_cast<Uint32>(std::clamp(milliseconds, 0, 60000)));
}

void GraphicsRuntime::shutdown() {
    for (auto& entry : windows_) {
        if (entry.second->window) SDL_StopTextInput(entry.second->window);
        if (entry.second->frameTexture) SDL_DestroyTexture(entry.second->frameTexture);
        if (entry.second->renderer) SDL_DestroyRenderer(entry.second->renderer);
        if (entry.second->window) SDL_DestroyWindow(entry.second->window);
    }
    windows_.clear();
    if (initialized_) {
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        initialized_ = false;
    }
}


std::size_t GraphicsRuntime::estimatedMemoryBytes() const noexcept {
    std::size_t total = 0;
    for (const auto& [_, state] : windows_) {
        if (!state) continue;
        total += state->colorBuffer.capacity() * sizeof(Uint8);
        total += state->depthBuffer.capacity() * sizeof(double);
    }
    return total;
}


} // namespace orbit
