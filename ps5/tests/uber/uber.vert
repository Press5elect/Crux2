#version 460 core
layout(std140, set = 0, binding = 0) uniform V { vec4 t[3]; vec4 ti[3]; vec4 c[3]; vec4 rest[3]; };
layout(location = 0) out VSOutput
{
	vec4 t;
	vec4 ti;
#if IIP
	vec4 c;
#else
	flat vec4 c;
#endif
	float inv_cov;
	flat uint interior;
} o;
void main()
{
	const vec2 uv = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
	o.t = t[gl_VertexIndex];
	o.ti = ti[gl_VertexIndex];
	o.c = c[gl_VertexIndex];
	o.inv_cov = rest[gl_VertexIndex].x;
	o.interior = uint(rest[0].y);
	gl_Position = vec4(uv * 2.0 - 1.0, rest[gl_VertexIndex].z, 1.0);
}
