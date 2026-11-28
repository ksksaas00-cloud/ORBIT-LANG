#include "orbit/graphics.hpp"
namespace orbit {
struct GraphicsRuntime::WindowState {}; 
GraphicsRuntime::GraphicsRuntime() = default;
GraphicsRuntime::~GraphicsRuntime() = default;
std::int64_t GraphicsRuntime::createWindow(const std::string&, int, int, std::string& e){e="graphics disabled in language tests";return 0;}
bool GraphicsRuntime::clear(std::int64_t,int,int,int,std::string& e){e="graphics disabled in language tests";return false;}
bool GraphicsRuntime::rectangle(std::int64_t,int,int,int,int,int,int,int,std::string& e){e="graphics disabled in language tests";return false;}
bool GraphicsRuntime::text(std::int64_t,int,int,const std::string&,int,int,int,std::string& e){e="graphics disabled in language tests";return false;}
bool GraphicsRuntime::present(std::int64_t,std::string& e){e="graphics disabled in language tests";return false;}
bool GraphicsRuntime::setTitle(std::int64_t,const std::string&,std::string& e){e="graphics disabled in language tests";return false;}
bool GraphicsRuntime::setSize(std::int64_t,int,int,std::string& e){e="graphics disabled in language tests";return false;}
bool GraphicsRuntime::setCamera3D(std::int64_t,double,double,double,double,double,double,std::string& e){e="graphics disabled in language tests";return false;}
bool GraphicsRuntime::line3D(std::int64_t,double,double,double,double,double,double,int,int,int,std::string& e){e="graphics disabled in language tests";return false;}
bool GraphicsRuntime::cube3D(std::int64_t,double,double,double,double,int,int,int,std::string& e){e="graphics disabled in language tests";return false;}
bool GraphicsRuntime::triangle3D(std::int64_t,double,double,double,double,double,double,double,double,double,int,int,int,std::string& e){e="graphics disabled in language tests";return false;}
bool GraphicsRuntime::solidCube3D(std::int64_t,double,double,double,double,int,int,int,std::string& e){e="graphics disabled in language tests";return false;}
bool GraphicsRuntime::setRenderDistance3D(std::int64_t,double,std::string& e){e="graphics disabled in language tests";return false;}
bool GraphicsRuntime::setWireframe3D(std::int64_t,bool,std::string& e){e="graphics disabled in language tests";return false;}
bool GraphicsRuntime::setVsync3D(std::int64_t,bool,std::string& e){e="graphics disabled in language tests";return false;}
bool GraphicsRuntime::setFpsLimit3D(std::int64_t,int,std::string& e){e="graphics disabled in language tests";return false;}
bool GraphicsRuntime::poll(std::int64_t,bool&,std::string& e){e="graphics disabled in language tests";return false;}
bool GraphicsRuntime::keyDown(std::int64_t,const std::string&,bool&,std::string& e){e="graphics disabled in language tests";return false;}
bool GraphicsRuntime::keyPressed(std::int64_t,const std::string&,bool&,std::string& e){e="graphics disabled in language tests";return false;}
bool GraphicsRuntime::mousePosition(std::int64_t,int&,int&,std::string& e){e="graphics disabled in language tests";return false;}
bool GraphicsRuntime::mouseDown(std::int64_t,int,bool&,std::string& e){e="graphics disabled in language tests";return false;}
bool GraphicsRuntime::mousePressed(std::int64_t,int,bool&,std::string& e){e="graphics disabled in language tests";return false;}
bool GraphicsRuntime::takeTextInput(std::int64_t,std::string&,std::string& e){e="graphics disabled in language tests";return false;}
bool GraphicsRuntime::close(std::int64_t,std::string& e){e="graphics disabled in language tests";return false;}
void GraphicsRuntime::delay(int){}
void GraphicsRuntime::shutdown(){}
std::size_t GraphicsRuntime::estimatedMemoryBytes() const noexcept{return 0;}
bool GraphicsRuntime::prepare3DBuffer(WindowState&,int,int,std::string&){return false;}
}
