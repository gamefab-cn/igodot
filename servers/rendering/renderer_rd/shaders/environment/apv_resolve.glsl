#[compute]

#version 450

#VERSION_DEFINES

layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;

layout(set = 0, binding = 0) uniform sampler linear_sampler;
layout(set = 0, binding = 1) uniform texture2D depth_buffer;
layout(set = 0, binding = 2) uniform texture2D normal_roughness_buffer;
layout(set = 0, binding = 3) uniform utexture3D apv_indirection;
layout(set = 0, binding = 4) uniform texture3D apv_pool_sh_r;
layout(set = 0, binding = 5) uniform texture3D apv_pool_sh_g;
layout(set = 0, binding = 6) uniform texture3D apv_pool_sh_b;
layout(set = 0, binding = 7) uniform texture3D apv_pool_validity;

layout(rgba16f, set = 0, binding = 8) uniform restrict image2D ambient_buffer;
layout(rgba16f, set = 0, binding = 9) uniform restrict image2D reflection_buffer;

layout(set = 0, binding = 10, std140) uniform APVUniforms {
	mat4 inv_projection[2];
	mat4 cam_transform;

	vec4 volume_min_brick_size; // xyz = volume_min, w = min_brick_size
	ivec4 indirection_size_flags; // xyz = indirection_size, w = flags (bit0: blend_existing, bit1: half_res)
	ivec4 pool_dims_bricks_per_axis; // xyz = pool texel dims, w = bricks per axis
	vec4 params; // x = energy, y = normal_bias, z = view_bias, w = anti_leak_strength
	vec4 screen_size_pad; // xy = internal screen size, zw = volume_inv_fade_margin / pad
}
apv;

layout(push_constant, std430) uniform Params {
	uint view_index;
	uint pad0;
	uint pad1;
	uint pad2;
}
params;

vec4 blend_color(vec4 src, vec4 dst) {
	vec4 res;
	float sa = 1.0 - src.a;
	res.a = dst.a * sa + src.a;
	if (res.a <= 1e-5) {
		res.rgb = vec3(0.0);
	} else {
		res.rgb = (dst.rgb * dst.a * sa + src.rgb * src.a) / res.a;
	}
	return res;
}

vec3 reconstruct_view_position(ivec2 screen_pos) {
	vec4 clip_pos;
	clip_pos.xy = (2.0 * (vec2(screen_pos) + 0.5) / max(apv.screen_size_pad.xy, vec2(1.0))) - 1.0;
	clip_pos.z = texelFetch(sampler2D(depth_buffer, linear_sampler), screen_pos, 0).r;
	clip_pos.w = 1.0;

	vec4 view_pos = apv.inv_projection[params.view_index] * clip_pos;
	return view_pos.xyz / max(abs(view_pos.w), 1e-6) * sign(view_pos.w);
}

void main() {
	ivec2 out_pos = ivec2(gl_GlobalInvocationID.xy);
	bool blend_existing = (apv.indirection_size_flags.w & 1) != 0;
	bool half_res = (apv.indirection_size_flags.w & 2) != 0;

	ivec2 screen_pos = half_res ? (out_pos << 1) : out_pos;
	ivec2 screen_size = ivec2(apv.screen_size_pad.xy);
	if (any(greaterThanEqual(screen_pos, screen_size))) {
		return;
	}

	vec4 nr = texelFetch(sampler2D(normal_roughness_buffer, linear_sampler), screen_pos, 0);
	vec3 raw_normal = nr.xyz * 2.0 - 1.0;
	float raw_n_len_sq = dot(raw_normal, raw_normal);
	if (raw_n_len_sq < 0.05) {
		if (!blend_existing) {
			imageStore(ambient_buffer, out_pos, vec4(0.0));
			imageStore(reflection_buffer, out_pos, vec4(0.0));
		}
		return;
	}

	vec3 view_pos = reconstruct_view_position(screen_pos);
	vec3 view_normal = raw_normal * inversesqrt(raw_n_len_sq);

	vec3 world_pos = (apv.cam_transform * vec4(view_pos, 1.0)).xyz;
	vec3 world_normal = normalize(mat3(apv.cam_transform) * view_normal);
	vec3 cam_origin = apv.cam_transform[3].xyz;
	vec3 to_cam = cam_origin - world_pos;
	float to_cam_len_sq = dot(to_cam, to_cam);
	vec3 world_view_dir = to_cam_len_sq > 1e-6 ? (to_cam * inversesqrt(to_cam_len_sq)) : world_normal;

	// APV normal + view virtual offset to suppress thin-wall light leaking.
	float min_brick = max(apv.volume_min_brick_size.w, 1e-4);
	vec3 sample_pos = world_pos + world_normal * apv.params.y + world_view_dir * apv.params.z;

	vec3 grid_pos = (sample_pos - apv.volume_min_brick_size.xyz) / min_brick;
	vec3 grid_dims = vec3(apv.indirection_size_flags.xyz);

	vec4 apv_ambient = vec4(0.0);
	vec4 apv_reflection = vec4(0.0);

	if (all(greaterThanEqual(grid_pos, vec3(0.0))) && all(lessThan(grid_pos, grid_dims))) {
		ivec3 cell_coord = clamp(ivec3(floor(grid_pos)), ivec3(0), apv.indirection_size_flags.xyz - ivec3(1));
		uint entry = texelFetch(usampler3D(apv_indirection, linear_sampler), cell_coord, 0).r;

		if ((entry & 0x01000000u) != 0u) {
			uint pool_idx = entry & 0xFFFFu;
			uint level = (entry >> 16) & 0xFFu;
			float brick_scale = float(1u << min(level, 6u));
			vec3 local_uvw = clamp(fract(grid_pos / brick_scale), vec3(0.0), vec3(1.0));

			uint bpa = uint(max(apv.pool_dims_bricks_per_axis.w, 1));
			uvec3 slot = uvec3(pool_idx % bpa, (pool_idx / bpa) % bpa, pool_idx / (bpa * bpa));
			// Map [0, 1] across the 4x4x4 brick's texel centers [0.5, 3.5] to prevent pool-slot bleed.
			vec3 texel_coord = vec3(slot) * 4.0 + vec3(0.5) + local_uvw * 3.0;
			vec3 pool_uvw = texel_coord / max(vec3(apv.pool_dims_bricks_per_axis.xyz), vec3(1.0));

			vec4 sh_r = textureLod(sampler3D(apv_pool_sh_r, linear_sampler), pool_uvw, 0.0);
			vec4 sh_g = textureLod(sampler3D(apv_pool_sh_g, linear_sampler), pool_uvw, 0.0);
			vec4 sh_b = textureLod(sampler3D(apv_pool_sh_b, linear_sampler), pool_uvw, 0.0);
			vec2 val_sky = textureLod(sampler3D(apv_pool_validity, linear_sampler), pool_uvw, 0.0).rg;
			float validity = val_sky.r;
			float sky_visibility = val_sky.g;

			// L1 Spherical Harmonics irradiance evaluation (zonal harmonics baked into SH coeffs).
			vec4 sh_basis = vec4(1.0, world_normal.x, world_normal.y, world_normal.z);
			vec3 irradiance = max(vec3(0.0), vec3(dot(sh_r, sh_basis), dot(sh_g, sh_basis), dot(sh_b, sh_basis)));

			// Anti-leak validity modulation + smooth edge fade at outer volume boundary.
			float validity_weight = mix(1.0, clamp(validity, 0.05, 1.0), apv.params.w);
			vec3 edge_dist = min(grid_pos, grid_dims - grid_pos);
			float border_fade = clamp(min(edge_dist.x, min(edge_dist.y, edge_dist.z)), 0.0, 1.0);
			float alpha = clamp(border_fade * validity_weight, 0.0, 1.0);

			vec3 scaled_irr = irradiance * apv.params.x;
			apv_ambient = vec4(scaled_irr, alpha);

			// APV Sky Visibility Specular Occlusion: suppress outdoor sky reflection leaking inside enclosed interiors.
			float spec_occlusion = clamp((1.0 - sky_visibility) * border_fade * validity_weight * apv.params.w, 0.0, 0.92);
			apv_reflection = vec4(scaled_irr * 0.25, spec_occlusion);
		}
	}

	if (blend_existing) {
		if (apv_ambient.a > 1e-4) {
			vec4 existing = imageLoad(ambient_buffer, out_pos);
			imageStore(ambient_buffer, out_pos, blend_color(apv_ambient, existing));
		}
		if (apv_reflection.a > 1e-4) {
			vec4 existing_refl = imageLoad(reflection_buffer, out_pos);
			imageStore(reflection_buffer, out_pos, blend_color(apv_reflection, existing_refl));
		}
	} else {
		imageStore(ambient_buffer, out_pos, apv_ambient);
		imageStore(reflection_buffer, out_pos, apv_reflection);
	}
}
