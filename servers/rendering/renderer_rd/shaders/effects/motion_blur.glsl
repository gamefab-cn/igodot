#[compute]

#version 450

#VERSION_DEFINES

#define TILE_SIZE 16

#ifdef MODE_TILE_MAX
layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;
layout(set = 0, binding = 0) uniform sampler2D source_velocity;
layout(rg16f, set = 0, binding = 1) uniform restrict writeonly image2D dest_tile_max;
#endif

#ifdef MODE_NEIGHBOR_MAX
layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;
layout(set = 0, binding = 0) uniform sampler2D source_tile_max;
layout(rg16f, set = 0, binding = 1) uniform restrict writeonly image2D dest_neighbor_max;
#endif

#ifdef MODE_RECONSTRUCT
layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;
layout(set = 0, binding = 0) uniform sampler2D source_color;
layout(set = 0, binding = 1) uniform sampler2D source_velocity;
layout(set = 0, binding = 2) uniform sampler2D source_depth;
layout(set = 0, binding = 3) uniform sampler2D source_neighbor_max;
layout(rgba16f, set = 0, binding = 4) uniform restrict writeonly image2D dest_color;
#endif

#ifdef MODE_COPY_BACK
layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;
layout(set = 0, binding = 0) uniform sampler2D source_blurred;
layout(rgba16f, set = 0, binding = 1) uniform restrict writeonly image2D dest_color;
#endif

layout(push_constant, std430) uniform Params {
	ivec2 resolution;
	ivec2 tile_resolution;
	float intensity;
	float max_velocity;
	int sample_count;
	uint flags; // bit 0: orthogonal
	float z_near;
	float z_far;
	float frame_jitter;
	float pad;
}
params;

vec2 clamp_velocity(vec2 v, float max_v) {
	float len = length(v);
	if (len > max_v && len > 1e-6) {
		return v * (max_v / len);
	}
	return v;
}

#ifdef MODE_RECONSTRUCT

float linearize_depth(float raw_depth) {
	float d = raw_depth * 2.0 - 1.0;
	if ((params.flags & 1u) != 0u) {
		return -(d * (params.z_far - params.z_near) - (params.z_far + params.z_near)) * 0.5;
	}
	return (2.0 * params.z_near * params.z_far) / max(params.z_far + params.z_near + d * (params.z_far - params.z_near), 1e-5);
}

// Interleaved gradient noise (Jimenez 2014) for band-free temporal/spatial jittering.
float interleaved_gradient_noise(vec2 pixel_pos, float jitter) {
	vec3 magic = vec3(0.06711056, 0.00583715, 52.9829189);
	return fract(magic.z * fract(dot(pixel_pos + vec2(jitter * 5.588238, jitter * 3.173159), magic.xy)));
}

// McGuire et al. 2012 soft depth comparison: returns 1 when z_a is in front of z_b.
float soft_depth_compare(float z_a, float z_b) {
	const float SOFT_Z_EXTENT = 0.1; // meters
	return clamp(1.0 - (z_a - z_b) / SOFT_Z_EXTENT, 0.0, 1.0);
}

float cone(float dist_px, float speed_px) {
	return clamp(1.0 - dist_px / max(speed_px, 1e-4), 0.0, 1.0);
}

float cylinder(float dist_px, float speed_px) {
	return 1.0 - smoothstep(0.95 * speed_px, 1.05 * speed_px, dist_px);
}

#endif // MODE_RECONSTRUCT

void main() {
	ivec2 pos = ivec2(gl_GlobalInvocationID.xy);

#ifdef MODE_TILE_MAX
	if (pos.x >= params.tile_resolution.x || pos.y >= params.tile_resolution.y) {
		return;
	}
	ivec2 base_px = pos * TILE_SIZE;
	ivec2 end_px = min(base_px + ivec2(TILE_SIZE), params.resolution);
	vec2 max_vel = vec2(0.0);
	float max_len_sq = 0.0;
	for (int y = base_px.y; y < end_px.y; y++) {
		for (int x = base_px.x; x < end_px.x; x++) {
			vec2 v = texelFetch(source_velocity, ivec2(x, y), 0).xy;
			float lsq = dot(v, v);
			if (lsq > max_len_sq) {
				max_len_sq = lsq;
				max_vel = v;
			}
		}
	}
	max_vel = clamp_velocity(max_vel * params.intensity, params.max_velocity);
	imageStore(dest_tile_max, pos, vec4(max_vel, 0.0, 0.0));
#endif

#ifdef MODE_NEIGHBOR_MAX
	if (pos.x >= params.tile_resolution.x || pos.y >= params.tile_resolution.y) {
		return;
	}
	vec2 max_vel = vec2(0.0);
	float max_len_sq = 0.0;
	for (int dy = -1; dy <= 1; dy++) {
		for (int dx = -1; dx <= 1; dx++) {
			ivec2 p = clamp(pos + ivec2(dx, dy), ivec2(0), params.tile_resolution - ivec2(1));
			vec2 v = texelFetch(source_tile_max, p, 0).xy;
			float lsq = dot(v, v);
			if (lsq > max_len_sq) {
				max_len_sq = lsq;
				max_vel = v;
			}
		}
	}
	imageStore(dest_neighbor_max, pos, vec4(max_vel, 0.0, 0.0));
#endif

#ifdef MODE_RECONSTRUCT
	if (pos.x >= params.resolution.x || pos.y >= params.resolution.y) {
		return;
	}
	vec2 res_f = vec2(params.resolution);
	vec2 uv = (vec2(pos) + 0.5) / res_f;
	vec4 center_color = textureLod(source_color, uv, 0.0);

	ivec2 tile_pos = clamp(pos / TILE_SIZE, ivec2(0), params.tile_resolution - ivec2(1));
	vec2 v_max = texelFetch(source_neighbor_max, tile_pos, 0).xy;
	float v_max_px = length(v_max * res_f);
	if (v_max_px < 0.5) {
		imageStore(dest_color, pos, center_color);
		return;
	}

	vec2 v_x = clamp_velocity(textureLod(source_velocity, uv, 0.0).xy * params.intensity, params.max_velocity);
	float speed_x_px = max(length(v_x * res_f), 0.5);
	float z_x = linearize_depth(textureLod(source_depth, uv, 0.0).x);

	float jitter = interleaved_gradient_noise(vec2(pos), params.frame_jitter) - 0.5;
	int N = max(params.sample_count, 2);

	float weight_sum = 1.0 / speed_x_px;
	vec3 color_sum = center_color.rgb * weight_sum;

	for (int i = 0; i < N; i++) {
		float t = mix(-0.5, 0.5, (float(i) + 0.5 + jitter) / float(N));
		vec2 sample_uv = clamp(uv + v_max * t, vec2(0.001), vec2(0.999));

		vec3 c_y = textureLod(source_color, sample_uv, 0.0).rgb;
		vec2 v_y = clamp_velocity(textureLod(source_velocity, sample_uv, 0.0).xy * params.intensity, params.max_velocity);
		float speed_y_px = max(length(v_y * res_f), 0.5);
		float z_y = linearize_depth(textureLod(source_depth, sample_uv, 0.0).x);

		float dist_px = length((sample_uv - uv) * res_f);
		float f = soft_depth_compare(z_y, z_x); // 1 when sample Y is in front of center X
		float b = soft_depth_compare(z_x, z_y); // 1 when center X is in front of sample Y

		float alpha = f * cone(dist_px, speed_y_px) +
				b * cone(dist_px, speed_x_px) +
				cylinder(dist_px, speed_y_px) * cylinder(dist_px, speed_x_px) * 2.0;

		// Normalize contribution inversely by sample speed to preserve energy across overlapping blurs.
		float w = alpha / speed_y_px;
		color_sum += c_y * w;
		weight_sum += w;
	}

	vec3 final_rgb = color_sum / max(weight_sum, 1e-5);
	imageStore(dest_color, pos, vec4(final_rgb, center_color.a));
#endif

#ifdef MODE_COPY_BACK
	if (pos.x >= params.resolution.x || pos.y >= params.resolution.y) {
		return;
	}
	vec4 c = texelFetch(source_blurred, pos, 0);
	imageStore(dest_color, pos, c);
#endif
}
