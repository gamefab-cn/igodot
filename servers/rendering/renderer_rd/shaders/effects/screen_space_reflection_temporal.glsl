#[compute]

#version 450

#VERSION_DEFINES

layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;

layout(set = 0, binding = 0) uniform sampler2D source_ssr;
layout(set = 0, binding = 1) uniform sampler2D history_ssr;
layout(set = 0, binding = 2) uniform sampler2D source_depth;
layout(set = 0, binding = 3) uniform sampler2D source_normal_roughness;
layout(rgba16f, set = 0, binding = 4) uniform restrict writeonly image2D dest_ssr;
layout(set = 0, binding = 5, std140) uniform SceneData {
	mat4 projection[2];
	mat4 inv_projection[2];
	mat4 reprojection[2];
	vec4 eye_offset[2];
}
scene_data;
layout(rgba16f, set = 0, binding = 6) uniform restrict writeonly image2D dest_history;

layout(push_constant, std430) uniform Params {
	ivec2 screen_size;
	uint view_index;
	uint history_valid;
	float blend_weight;
	float variance_gamma_min;
	float variance_gamma_max;
	float pad;
}
params;

float decode_roughness(float encoded) {
	float r = encoded;
	if (r > 0.5) {
		r = 1.0 - r;
	}
	return clamp(r / (127.0 / 255.0), 0.0, 1.0);
}

void main() {
	ivec2 pixel_pos = ivec2(gl_GlobalInvocationID.xy);
	if (any(greaterThanEqual(pixel_pos, params.screen_size))) {
		return;
	}

	vec4 curr = texelFetch(source_ssr, pixel_pos, 0);

	if (params.history_valid == 0u) {
		imageStore(dest_ssr, pixel_pos, curr);
		imageStore(dest_history, pixel_pos, curr);
		return;
	}

	float depth = texelFetch(source_depth, pixel_pos, 0).x;
	if (depth <= 0.0) {
		imageStore(dest_ssr, pixel_pos, curr);
		imageStore(dest_history, pixel_pos, curr);
		return;
	}

	vec2 uv = (vec2(pixel_pos) + 0.5) / vec2(params.screen_size);
	vec4 reprojected = vec4(uv * 2.0 - 1.0, depth, 1.0);
	reprojected = scene_data.reprojection[params.view_index] * reprojected;

	if (reprojected.w <= 0.0001) {
		imageStore(dest_ssr, pixel_pos, curr);
		imageStore(dest_history, pixel_pos, curr);
		return;
	}

	vec2 prev_uv = (reprojected.xy / reprojected.w) * 0.5 + 0.5;
	if (any(lessThan(prev_uv, vec2(0.0))) || any(greaterThan(prev_uv, vec2(1.0)))) {
		imageStore(dest_ssr, pixel_pos, curr);
		imageStore(dest_history, pixel_pos, curr);
		return;
	}

	// 3x3 neighborhood mean and standard deviation for variance clipping.
	vec4 m1 = vec4(0.0);
	vec4 m2 = vec4(0.0);
	for (int y = -1; y <= 1; y++) {
		for (int x = -1; x <= 1; x++) {
			ivec2 p = clamp(pixel_pos + ivec2(x, y), ivec2(0), params.screen_size - ivec2(1));
			vec4 s = texelFetch(source_ssr, p, 0);
			m1 += s;
			m2 += s * s;
		}
	}
	m1 /= 9.0;
	m2 /= 9.0;
	vec4 sigma = sqrt(max(m2 - m1 * m1, vec4(0.0)));

	float roughness = decode_roughness(texelFetch(source_normal_roughness, pixel_pos, 0).w);
	float gamma = mix(params.variance_gamma_min, params.variance_gamma_max, roughness);
	vec4 box_min = max(m1 - gamma * sigma, vec4(0.0));
	vec4 box_max = m1 + gamma * sigma;

	vec4 hist = textureLod(history_ssr, prev_uv, 0.0);
	vec4 clamped_hist = clamp(hist, box_min, box_max);

	// Roughness-aware temporal weight; reduce weight on sharp confidence disocclusions.
	float alpha_diff = abs(curr.a - hist.a);
	float disocclusion_factor = clamp(1.0 - alpha_diff * 1.5, 0.2, 1.0);
	float weight = clamp(params.blend_weight * mix(0.65, 1.0, roughness) * disocclusion_factor, 0.0, 0.98);

	vec4 result = mix(curr, clamped_hist, weight);
	imageStore(dest_ssr, pixel_pos, result);
	imageStore(dest_history, pixel_pos, result);
}
