#version 450
// PCSX2's "ROV" draws in short: overlapping pixels in order, the target read and written as an image would be.
#extension GL_ARB_fragment_shader_interlock : require
layout(pixel_interlock_ordered) in;
layout(location = 0) in vec2 in_uv;
layout(location = 0) out vec4 out_color;
layout(set = 0, binding = 0) uniform sampler2D tex;
layout(set = 0, binding = 1) uniform sampler2D target;
layout(set = 0, binding = 2) uniform Constants { vec4 tint; } constants;
void main()
{
    beginInvocationInterlockARB();
    out_color = texture(tex, in_uv) * constants.tint + texelFetch(target, ivec2(gl_FragCoord.xy), 0) * 0.5;
    endInvocationInterlockARB();
}
