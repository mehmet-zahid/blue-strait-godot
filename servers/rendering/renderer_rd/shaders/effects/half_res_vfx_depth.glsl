#[vertex]

#version 450

#VERSION_DEFINES

void main() {
	vec2 base_arr[3] = vec2[](vec2(-1.0, -1.0), vec2(-1.0, 3.0), vec2(3.0, -1.0));
	gl_Position = vec4(base_arr[gl_VertexIndex], 0.0, 1.0);
}

#[fragment]

#version 450

#VERSION_DEFINES

layout(set = 0, binding = 0) uniform sampler2D source_depth;

layout(push_constant, std430) uniform Params {
	ivec2 full_size;
	ivec2 pad;
}
params;

void main() {
	ivec2 base = ivec2(gl_FragCoord.xy) * 2;
	ivec2 max_p = params.full_size - ivec2(1);

	float d00 = texelFetch(source_depth, clamp(base + ivec2(0, 0), ivec2(0), max_p), 0).r;
	float d10 = texelFetch(source_depth, clamp(base + ivec2(1, 0), ivec2(0), max_p), 0).r;
	float d01 = texelFetch(source_depth, clamp(base + ivec2(0, 1), ivec2(0), max_p), 0).r;
	float d11 = texelFetch(source_depth, clamp(base + ivec2(1, 1), ivec2(0), max_p), 0).r;

	// Reverse-Z conservative farthest depth: particles behind a foreground silhouette
	// still pass depth test in half-res and get cleanly rejected per full-res pixel
	// by the bilateral upsample pass, avoiding bright halos on edges.
	gl_FragDepth = min(min(d00, d10), min(d01, d11));
}
