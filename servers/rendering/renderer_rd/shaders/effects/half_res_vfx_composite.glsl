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

layout(set = 0, binding = 0) uniform sampler2D half_color;
layout(set = 0, binding = 1) uniform sampler2D half_depth;
layout(set = 0, binding = 2) uniform sampler2D full_depth;

layout(push_constant, std430) uniform Params {
	ivec2 half_size;
	ivec2 full_size;
	vec4 inv_proj_zw; // x=inv_proj[2][2], y=inv_proj[3][2], z=inv_proj[2][3], w=inv_proj[3][3]
}
params;

layout(location = 0) out vec4 frag_color;

float linearize_depth(float d) {
	if (d <= 1e-6) {
		return 1e6;
	}
	float view_z = params.inv_proj_zw.x * d + params.inv_proj_zw.y;
	float view_w = params.inv_proj_zw.z * d + params.inv_proj_zw.w;
	return clamp(-view_z / max(abs(view_w), 1e-6), 0.01, 1e6);
}

void main() {
	ivec2 fp = clamp(ivec2(gl_FragCoord.xy), ivec2(0), params.full_size - ivec2(1));
	vec2 hc = vec2(fp) * 0.5 - vec2(0.25);
	ivec2 h0 = ivec2(floor(hc));
	vec2 f = clamp(hc - vec2(h0), vec2(0.0), vec2(1.0));

	ivec2 max_h = params.half_size - ivec2(1);
	ivec2 p00 = clamp(h0 + ivec2(0, 0), ivec2(0), max_h);
	ivec2 p10 = clamp(h0 + ivec2(1, 0), ivec2(0), max_h);
	ivec2 p01 = clamp(h0 + ivec2(0, 1), ivec2(0), max_h);
	ivec2 p11 = clamp(h0 + ivec2(1, 1), ivec2(0), max_h);

	vec4 c00 = texelFetch(half_color, p00, 0);
	vec4 c10 = texelFetch(half_color, p10, 0);
	vec4 c01 = texelFetch(half_color, p01, 0);
	vec4 c11 = texelFetch(half_color, p11, 0);

	// Early discard on untouched pixels (rgb == 0, transmittance == 1) to skip MSAA blend writes.
	float min_t = min(min(c00.a, c10.a), min(c01.a, c11.a));
	vec3 max_rgb = max(max(c00.rgb, c10.rgb), max(c01.rgb, c11.rgb));
	if (min_t > 0.9999 && max(max_rgb.r, max(max_rgb.g, max_rgb.b)) < 1e-5) {
		discard;
	}

	float full_z = linearize_depth(texelFetch(full_depth, fp, 0).r);
	float z00 = linearize_depth(texelFetch(half_depth, p00, 0).r);
	float z10 = linearize_depth(texelFetch(half_depth, p10, 0).r);
	float z01 = linearize_depth(texelFetch(half_depth, p01, 0).r);
	float z11 = linearize_depth(texelFetch(half_depth, p11, 0).r);

	float inv_scale = 1.0 / max(full_z, 0.5);
	float dz00 = abs(full_z - z00) * inv_scale;
	float dz10 = abs(full_z - z10) * inv_scale;
	float dz01 = abs(full_z - z01) * inv_scale;
	float dz11 = abs(full_z - z11) * inv_scale;

	// Joint bilateral depth weights: smooth bilinear on continuous surfaces, crisp rejection across silhouettes.
	const float K = 400.0;
	float w00 = (1.0 - f.x) * (1.0 - f.y) / (1.0 + dz00 * dz00 * K);
	float w10 = f.x * (1.0 - f.y) / (1.0 + dz10 * dz10 * K);
	float w01 = (1.0 - f.x) * f.y / (1.0 + dz01 * dz01 * K);
	float w11 = f.x * f.y / (1.0 + dz11 * dz11 * K);

	float w_sum = w00 + w10 + w01 + w11;
	vec4 accum;
	if (w_sum > 1e-4) {
		accum = (c00 * w00 + c10 * w10 + c01 * w01 + c11 * w11) / w_sum;
	} else {
		// Fallback on ultra-thin 1px silhouettes: pick closest depth tap.
		float best_dz = dz00;
		accum = c00;
		if (dz10 < best_dz) {
			best_dz = dz10;
			accum = c10;
		}
		if (dz01 < best_dz) {
			best_dz = dz01;
			accum = c01;
		}
		if (dz11 < best_dz) {
			accum = c11;
		}
	}

	// Output premultiplied RGB + transmittance T; blended with ONE / SRC_ALPHA -> accum.rgb + dst.rgb * T.
	frag_color = vec4(accum.rgb, clamp(accum.a, 0.0, 1.0));
}
