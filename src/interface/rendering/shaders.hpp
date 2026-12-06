#pragma once
#include <string_view>
namespace burpos::rendering::shaders {
// GLSL 330 core snippets for optional GL backends. SDL's renderer remains the default backend.
inline constexpr std::string_view kFullscreenVertex = R"(#version 330 core
layout(location=0) in vec2 position; out vec2 uv;
void main(){ uv=position*0.5+0.5; gl_Position=vec4(position,0.0,1.0); })";
inline constexpr std::string_view kTintFragment = R"(#version 330 core
in vec2 uv; out vec4 fragColor; uniform sampler2D source; uniform vec4 tint;
void main(){ vec4 c=texture(source,uv); fragColor=vec4(c.rgb*tint.rgb,c.a*tint.a); })";
}
