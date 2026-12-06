#pragma once
#include <string>
namespace burpos::rendering::opengl {
// Optional OpenGL capability descriptor. The production UI renderer currently uses SDL_Renderer.
struct Capabilities { bool available=false; int major=0,minor=0; std::string reason="OpenGL backend not selected"; };
class GLRenderer { public: bool initialize(){caps_={false,0,0,"OpenGL backend is an optional extension; SDL renderer is active"};return false;} void shutdown(){} const Capabilities& capabilities()const{return caps_;} private: Capabilities caps_; };
}
