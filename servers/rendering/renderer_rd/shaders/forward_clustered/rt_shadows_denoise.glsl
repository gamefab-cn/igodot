#[compute]

#version 450

#VERSION_DEFINES

layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;

layout(set = 0, binding = 0) uniform sampler2D source_shadow;
layout(set = 0, binding = 1) uniform sampler2D history_shadow; // Used in MODE_TEMPORAL; dummy in MODE_ATROUS.
layout(set = 0, binding = 2) uniform sampler2D source_depth;
layout(set = 0, binding = 3) uniform sampler2D source_normal_roughness;
#ifdef MODE_SINGLE_CHANNEL
layout(r8, set = 0, binding = 4) uniform restrict writeonly image2D dest_shadow;
#else
layout(rgba8, set = 0, binding = 4) uniform restrict writeonly image2D dest_shadow;
#endif

layout(set = 0, binding = 5, std140) uniform RTShadowDenoiseData {
	mat4 reprojection; // prev_view_proj * inv_curr_view_proj (clip -> prev clip).
	ivec2 screen_size;
	uint history_valid;
	uint has_normal_roughness;
	float temporal_blend;
	int step_size;
	float depth_sigma;
	float normal_power;
}
params;

#ifdef MODE_ATROUS
const float KERNEL_3X3[3] = float[3](0.25, 0.5, 0.25);
#endif

void main() {
	ivec2 pixel_pos = ivec2(gl_GlobalInvocationID.xy);
	if (any(greaterThanEqual(pixel_pos, params.screen_size))) {
		return;
	}

	float center_depth = texelFetch(source_depth, pixel_pos, 0).x;
#ifdef MODE_SINGLE_CHANNEL
	vec4 center_val = vec4(texelFetch(source_shadow, pixel_pos, 0).r);
#else
	vec4 center_val = texelFetch(source_shadow, pixel_pos, 0);
#endif

	if (center_depth <= 0.0) {
		imageStore(dest_shadow, pixel_pos, vec4(1.0));
		return;
	}

#ifdef MODE_TEMPORAL
	if (params.history_valid == 0u) {
		imageStore(dest_shadow, pixel_pos, center_val);
		return;
	}

	vec2 uv = (vec2(pixel_pos) + 0.5) / vec2(params.screen_size);
	vec4 reproj = params.reprojection * vec4(uv * 2.0 - 1.0, center_depth, 1.0);
	if (reproj.w <= 0.0001) {
		imageStore(dest_shadow, pixel_pos, center_val);
		return;
	}

	vec2 prev_uv = (reproj.xy / reproj.w) * 0.5 + 0.5;
	if (any(lessThan(prev_uv, vec2(0.0))) || any(greaterThan(prev_uv, vec2(1.0)))) {
		imageStore(dest_shadow, pixel_pos, center_val);
		return;
	}

	// 3x3 neighborhood variance clamping to eliminate temporal ghosting.
	vec4 m1 = vec4(0.0);
	vec4 m2 = vec4(0.0);
	for (int y = -1; y <= 1; y++) {
		for (int x = -1; x <= 1; x++) {
			ivec2 p = clamp(pixel_pos + ivec2(x, y), ivec2(0), params.screen_size - ivec2(1));
#ifdef MODE_SINGLE_CHANNEL
			vec4 s = vec4(texelFetch(source_shadow, p, 0).r);
#else
			vec4 s = texelFetch(source_shadow, p, 0);
#endif
			m1 += s;
			m2 += s * s;
		}
	}
	m1 /= 9.0;
	m2 /= 9.0;
	vec4 sigma = sqrt(max(m2 - m1 * m1, vec4(0.0)));
	vec4 clamp_min = clamp(m1 - 1.75 * sigma, vec4(0.0), vec4(1.0));
	vec4 clamp_max = clamp(m1 + 1.75 * sigma, vec4(0.0), vec4(1.0));

#ifdef MODE_SINGLE_CHANNEL
	vec4 hist = vec4(textureLod(history_shadow, prev_uv, 0.0).r);
#else
	vec4 hist = textureLod(history_shadow, prev_uv, 0.0);
#endif
	hist = clamp(hist, clamp_min, clamp_max);

	vec4 blended = mix(center_val, hist, clamp(params.temporal_blend, 0.0, 0.95));
	imageStore(dest_shadow, pixel_pos, blended);

#else // MODE_ATROUS
	vec3 center_normal = vec3(0.0, 0.0, 1.0);
	if (params.has_normal_roughness != 0u) {
		center_normal = normalize(texelFetch(source_normal_roughness, pixel_pos, 0).xyz * 2.0 - 1.0);
	}

	vec4 sum_val = center_val;
	float sum_weight = 1.0;

	for (int dy = -1; dy <= 1; dy++) {
		for (int dx = -1; dx <= 1; dx++) {
			if (dx == 0 && dy == 0) {
				continue;
			}
			ivec2 sample_pos = clamp(pixel_pos + ivec2(dx, dy) * params.step_size, ivec2(0), params.screen_size - ivec2(1));
			float sample_depth = texelFetch(source_depth, sample_pos, 0).x;
			if (sample_depth <= 0.0) {
				continue;
			}

			// Edge-stopping depth weight (Reverse-Z relative difference).
			float depth_diff = abs(center_depth - sample_depth) / max(center_depth, 0.0001);
			float w_depth = exp(-depth_diff / max(params.depth_sigma, 0.0001));

			float w_normal = 1.0;
			if (params.has_normal_roughness != 0u) {
				vec3 sample_normal = normalize(texelFetch(source_normal_roughness, sample_pos, 0).xyz * 2.0 - 1.0);
				w_normal = pow(max(dot(center_normal, sample_normal), 0.0), params.normal_power);
			}

			float w_kernel = KERNEL_3X3[dx + 1] * KERNEL_3X3[dy + 1];
			float w = w_kernel * w_depth * w_normal;
#ifdef MODE_SINGLE_CHANNEL
			sum_val += vec4(texelFetch(source_shadow, sample_pos, 0).r) * w;
#else
			sum_val += texelFetch(source_shadow, sample_pos, 0) * w;
#endif
			sum_weight += w;
		}
	}

	imageStore(dest_shadow, pixel_pos, sum_val / max(sum_weight, 0.0001));
#endif
}
