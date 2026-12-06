#[compute]

#version 460

#extension GL_EXT_ray_query : require
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_buffer_reference_uvec2 : require

#VERSION_DEFINES

layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;

layout(buffer_reference, std430, buffer_reference_align = 4) readonly buffer UintBuffer {
	uint data[];
};

struct RTInstanceDesc {
	uvec2 vb_addr;
	uvec2 ib_addr;
	uint geo_flags; // bit 0: compressed positions, bit 1: 16-bit indices, bit 2: has index buffer
	float roughness;
	float metallic;
	uint pad0;
	vec4 albedo; // rgb = linear albedo
	vec4 emission; // rgb = linear emission * energy
};

layout(set = 0, binding = 0) uniform accelerationStructureEXT top_level_as;
layout(set = 0, binding = 1) uniform sampler2D source_depth;
layout(set = 0, binding = 2) uniform sampler2D source_normal_roughness;
layout(set = 0, binding = 3) uniform sampler2D source_last_frame;
layout(rgba16f, set = 0, binding = 4) uniform restrict image2D ssr_image;
layout(r8, set = 0, binding = 5) uniform restrict image2D mip_level_image;

layout(set = 0, binding = 6, std430) readonly buffer InstanceDescBuffer {
	RTInstanceDesc instances[];
}
instance_descs;

layout(set = 0, binding = 7, std140) uniform RTReflectionParams {
	mat4 inv_view_proj;
	mat4 view_proj;
	mat4 prev_view_proj;
	mat4 cam_transform;
	vec4 dir_light_dir_bias; // xyz = normalized world dir toward primary sun, w = normal_bias
	vec4 dir_light_color_energy; // rgb = linear color, w = energy (0 if none)
	vec4 sky_color_roughness; // rgb = linear sky ambient, w = max_roughness
	vec4 ground_color_maxdist; // rgb = linear ground ambient, w = max_distance
	ivec2 screen_size;
	uint frame_index;
	uint flags; // bit 0: hybrid_with_ssr, bit 1: has_last_frame, bit 2: orthogonal
	uint mipmaps;
	uint instance_count;
	uint pad0;
	uint pad1;
}
params;

#define M_PI 3.14159265359

float interleaved_gradient_noise(vec2 pos) {
	vec3 magic = vec3(0.06711056, 0.00583715, 52.9829189);
	return fract(magic.z * fract(dot(pos, magic.xy)));
}

void build_orthonormal_basis(vec3 n, out vec3 t, out vec3 b) {
	vec3 up = abs(n.y) < 0.999 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
	t = normalize(cross(up, n));
	b = cross(n, t);
}

// Heitz (2018) GGX Visible Normal Distribution Function (VNDF) importance sampling.
vec3 sample_ggx_vndf(vec3 ve, float alpha, vec2 u) {
	vec3 vh = normalize(vec3(alpha * ve.x, alpha * ve.y, ve.z));
	float lensq = vh.x * vh.x + vh.y * vh.y;
	vec3 t1 = lensq > 1e-7 ? vec3(-vh.y, vh.x, 0.0) * inversesqrt(lensq) : vec3(1.0, 0.0, 0.0);
	vec3 t2 = cross(vh, t1);

	float r = sqrt(clamp(u.x, 0.0, 0.9999));
	float phi = 2.0 * M_PI * u.y;
	float p1 = r * cos(phi);
	float p2 = r * sin(phi);
	float s = 0.5 * (1.0 + vh.z);
	p2 = (1.0 - s) * sqrt(max(0.0, 1.0 - p1 * p1)) + s * p2;

	vec3 nh = p1 * t1 + p2 * t2 + sqrt(max(0.0, 1.0 - p1 * p1 - p2 * p2)) * vh;
	return normalize(vec3(alpha * nh.x, alpha * nh.y, max(0.0, nh.z)));
}

uint read_index(UintBuffer ib, uint idx, bool is_16bit) {
	if (is_16bit) {
		uint word = ib.data[idx >> 1u];
		return ((idx & 1u) != 0u) ? (word >> 16u) : (word & 0xFFFFu);
	}
	return ib.data[idx];
}

vec3 read_vertex_pos(UintBuffer vb, uint idx, bool compressed) {
	if (compressed) {
		uint u0 = vb.data[idx * 2u + 0u];
		uint u1 = vb.data[idx * 2u + 1u];
		return vec3(
				float(u0 & 0xFFFFu),
				float(u0 >> 16u),
				float(u1 & 0xFFFFu)) *
				(1.0 / 65535.0);
	}
	return vec3(
			uintBitsToFloat(vb.data[idx * 3u + 0u]),
			uintBitsToFloat(vb.data[idx * 3u + 1u]),
			uintBitsToFloat(vb.data[idx * 3u + 2u]));
}

vec3 compute_hit_world_normal(RTInstanceDesc desc, uint prim_id, mat4x3 obj_to_world, vec3 incoming_ray_dir) {
	if (desc.vb_addr.x == 0u && desc.vb_addr.y == 0u) {
		return -incoming_ray_dir;
	}

	bool compressed = (desc.geo_flags & 1u) != 0u;
	bool is_16bit = (desc.geo_flags & 2u) != 0u;
	bool has_ib = (desc.geo_flags & 4u) != 0u && (desc.ib_addr.x != 0u || desc.ib_addr.y != 0u);

	uint i0 = prim_id * 3u;
	uint i1 = i0 + 1u;
	uint i2 = i0 + 2u;
	if (has_ib) {
		UintBuffer ib = UintBuffer(desc.ib_addr);
		i0 = read_index(ib, i0, is_16bit);
		i1 = read_index(ib, i1, is_16bit);
		i2 = read_index(ib, i2, is_16bit);
	}

	UintBuffer vb = UintBuffer(desc.vb_addr);
	vec3 p0 = read_vertex_pos(vb, i0, compressed);
	vec3 p1 = read_vertex_pos(vb, i1, compressed);
	vec3 p2 = read_vertex_pos(vb, i2, compressed);

	vec3 wp0 = obj_to_world * vec4(p0, 1.0);
	vec3 wp1 = obj_to_world * vec4(p1, 1.0);
	vec3 wp2 = obj_to_world * vec4(p2, 1.0);

	vec3 n = cross(wp2 - wp0, wp1 - wp0);
	float n_len_sq = dot(n, n);
	if (n_len_sq < 1e-12) {
		return -incoming_ray_dir;
	}
	n *= inversesqrt(n_len_sq);
	if (dot(n, incoming_ray_dir) > 0.0) {
		n = -n;
	}
	return n;
}

float unpack_roughness(float encoded) {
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

	const bool hybrid_mode = (params.flags & 1u) != 0u;
	const bool has_last_frame = (params.flags & 2u) != 0u;
	const bool is_orthogonal = (params.flags & 4u) != 0u;

	vec4 existing_ssr = hybrid_mode ? imageLoad(ssr_image, pixel_pos) : vec4(0.0);
	if (hybrid_mode && existing_ssr.a >= 0.99) {
		// SSR already achieved a confident hit; skip ray tracing.
		return;
	}

	float depth = texelFetch(source_depth, pixel_pos, 0).x;
	if (depth <= 0.0) {
		if (!hybrid_mode) {
			imageStore(ssr_image, pixel_pos, vec4(0.0));
			imageStore(mip_level_image, pixel_pos, vec4(0.0));
		}
		return;
	}

	vec4 nr = texelFetch(source_normal_roughness, pixel_pos, 0);
	vec3 normal_view_raw = nr.xyz * 2.0 - 1.0;
	float n_len_sq = dot(normal_view_raw, normal_view_raw);
	float roughness = unpack_roughness(nr.w);
	float max_roughness = max(params.sky_color_roughness.w, 0.05);

	if (n_len_sq < 0.05 || roughness >= max_roughness) {
		if (!hybrid_mode) {
			imageStore(ssr_image, pixel_pos, vec4(0.0));
			imageStore(mip_level_image, pixel_pos, vec4(0.0));
		}
		return;
	}

	vec3 normal_view = normal_view_raw * inversesqrt(n_len_sq);
	vec3 normal_world = normalize(mat3(params.cam_transform) * normal_view);

	vec2 uv = (vec2(pixel_pos) + 0.5) / vec2(params.screen_size);
	vec4 clip = vec4(uv * 2.0 - 1.0, depth, 1.0);
	vec4 world_h = params.inv_view_proj * clip;
	vec3 world_pos = world_h.xyz / max(abs(world_h.w), 1e-6) * sign(world_h.w);

	vec3 cam_pos = params.cam_transform[3].xyz;
	vec3 view_dir_world = is_orthogonal ? normalize(-params.cam_transform[2].xyz) : normalize(cam_pos - world_pos);

	// Sample GGX microfacet reflection direction.
	vec3 ray_dir;
	if (roughness <= 0.03) {
		ray_dir = reflect(-view_dir_world, normal_world);
	} else {
		vec3 t, b;
		build_orthonormal_basis(normal_world, t, b);
		vec3 ve = vec3(dot(view_dir_world, t), dot(view_dir_world, b), max(dot(view_dir_world, normal_world), 0.001));
		vec2 jitter_seed = vec2(pixel_pos) + float(params.frame_index & 63u) * vec2(5.588238, 3.141592);
		vec2 xi = vec2(
				interleaved_gradient_noise(jitter_seed),
				interleaved_gradient_noise(jitter_seed + vec2(19.37, 37.91)));
		// Bias slightly toward peak lobe for low-spp stability.
		xi.x *= 0.85;
		float alpha = max(roughness * roughness, 0.002);
		vec3 h_local = sample_ggx_vndf(ve, alpha, xi);
		vec3 h_world = normalize(t * h_local.x + b * h_local.y + normal_world * h_local.z);
		ray_dir = normalize(reflect(-view_dir_world, h_world));
		if (dot(ray_dir, normal_world) <= 0.001) {
			ray_dir = normalize(reflect(-view_dir_world, normal_world));
		}
	}

	float normal_bias = max(params.dir_light_dir_bias.w, 0.001);
	float max_dist = max(params.ground_color_maxdist.w, 1.0);
	vec3 ray_origin = world_pos + normal_world * normal_bias;

	rayQueryEXT rq;
	rayQueryInitializeEXT(
			rq,
			top_level_as,
			gl_RayFlagsOpaqueEXT,
			0xFF,
			ray_origin,
			0.005,
			ray_dir,
			max_dist);

	while (rayQueryProceedEXT(rq)) {
	}

	vec4 rtr_color = vec4(0.0);
	float rtr_mip_level = 0.0;

	if (rayQueryGetIntersectionTypeEXT(rq, true) == gl_RayQueryCommittedIntersectionTriangleEXT) {
		float t_hit = rayQueryGetIntersectionTEXT(rq, true);
		vec3 hit_world_pos = ray_origin + ray_dir * t_hit;

		uint inst_idx = rayQueryGetIntersectionInstanceCustomIndexEXT(rq, true);
		uint prim_id = uint(rayQueryGetIntersectionPrimitiveIndexEXT(rq, true));
		mat4x3 obj_to_world = rayQueryGetIntersectionObjectToWorldEXT(rq, true);

		RTInstanceDesc desc;
		if (inst_idx < params.instance_count) {
			desc = instance_descs.instances[inst_idx];
		} else {
			desc.vb_addr = uvec2(0u);
			desc.ib_addr = uvec2(0u);
			desc.geo_flags = 0u;
			desc.roughness = 0.5;
			desc.metallic = 0.0;
			desc.pad0 = 0u;
			desc.albedo = vec4(0.8, 0.8, 0.8, 1.0);
			desc.emission = vec4(0.0);
		}

		vec3 hit_normal = compute_hit_world_normal(desc, prim_id, obj_to_world, ray_dir);

		// Tier A: Screen-space radiance reprojection when the hit point is visible on screen.
		bool used_screen_radiance = false;
		vec3 hit_radiance = vec3(0.0);

		if (has_last_frame) {
			vec4 curr_clip = params.view_proj * vec4(hit_world_pos, 1.0);
			if (curr_clip.w > 1e-5) {
				vec3 curr_ndc = curr_clip.xyz / curr_clip.w;
				vec2 curr_uv = curr_ndc.xy * 0.5 + 0.5;
				if (all(greaterThan(curr_uv, vec2(0.01))) && all(lessThan(curr_uv, vec2(0.99))) && curr_ndc.z > 0.0 && curr_ndc.z < 1.0) {
					float scene_depth = textureLod(source_depth, curr_uv, 0.0).x;
					if (scene_depth > 0.0) {
						vec4 scene_w = params.inv_view_proj * vec4(curr_ndc.xy, scene_depth, 1.0);
						vec3 scene_world_pos = scene_w.xyz / max(abs(scene_w.w), 1e-6) * sign(scene_w.w);
						float dist_err = length(scene_world_pos - hit_world_pos);
						float cam_dist = length(hit_world_pos - cam_pos);
						if (dist_err < max(0.15, cam_dist * 0.03)) {
							vec4 prev_clip = params.prev_view_proj * vec4(hit_world_pos, 1.0);
							if (prev_clip.w > 1e-5) {
								vec2 prev_uv = (prev_clip.xy / prev_clip.w) * 0.5 + 0.5;
								if (all(greaterThan(prev_uv, vec2(0.005))) && all(lessThan(prev_uv, vec2(0.995)))) {
									hit_radiance = textureLod(source_last_frame, prev_uv, 0.0).rgb;
									used_screen_radiance = true;
								}
							}
						}
					}
				}
			}
		}

		// Tier B: Off-screen / occluded hit shading using material albedo + secondary RT shadow ray + sky/ground ambient.
		if (!used_screen_radiance) {
			vec3 base_albedo = desc.albedo.rgb * (1.0 - desc.metallic * 0.5);
			vec3 amb = mix(params.ground_color_maxdist.rgb, params.sky_color_roughness.rgb, hit_normal.y * 0.5 + 0.5);
			hit_radiance = desc.emission.rgb + base_albedo * amb;

			float sun_energy = params.dir_light_color_energy.w;
			if (sun_energy > 0.0001) {
				vec3 light_dir = normalize(params.dir_light_dir_bias.xyz);
				float ndl = max(dot(hit_normal, light_dir), 0.0);
				if (ndl > 0.001) {
					rayQueryEXT shadow_rq;
					rayQueryInitializeEXT(
							shadow_rq,
							top_level_as,
							gl_RayFlagsTerminateOnFirstHitEXT | gl_RayFlagsOpaqueEXT,
							0xFF,
							hit_world_pos + hit_normal * normal_bias,
							0.005,
							light_dir,
							1000.0);
					while (rayQueryProceedEXT(shadow_rq)) {
					}
					float shadow = (rayQueryGetIntersectionTypeEXT(shadow_rq, true) == gl_RayQueryCommittedIntersectionNoneEXT) ? 1.0 : 0.0;
					hit_radiance += (base_albedo * (1.0 / M_PI)) * params.dir_light_color_energy.rgb * (sun_energy * ndl * shadow);
				}
			}
		}

		// Smoothly fade reflection confidence near max_roughness and max_distance so ReflectionProbe/Sky blends seamlessly.
		float rough_fade = 1.0 - smoothstep(max_roughness * 0.85, max_roughness, roughness);
		float dist_fade = 1.0 - smoothstep(max_dist * 0.8, max_dist, t_hit);
		float confidence = clamp(rough_fade * dist_fade, 0.0, 1.0);

		// Reversible Reinhard luminance tonemap matching SSR Roughness Filter / Resolve.
		const vec3 rec709_luma = vec3(0.2126, 0.7152, 0.0722);
		vec3 tm_radiance = hit_radiance / (1.0 + dot(hit_radiance, rec709_luma));
		rtr_color = vec4(tm_radiance * confidence, confidence);

		// Approximate roughness blur mip level from hit distance & surface roughness.
		float cone_factor = clamp(roughness * roughness * log2(1.0 + t_hit), 0.0, 1.0);
		rtr_mip_level = clamp(cone_factor * float(max(params.mipmaps, 1u) - 1u), 0.0, float(max(params.mipmaps, 1u) - 1u));
	}

	if (hybrid_mode) {
		float remain = clamp(1.0 - existing_ssr.a, 0.0, 1.0);
		vec4 combined = vec4(existing_ssr.rgb + rtr_color.rgb * remain, existing_ssr.a + rtr_color.a * remain);
		imageStore(ssr_image, pixel_pos, combined);
		if (rtr_color.a > 0.01) {
			float prev_mip = imageLoad(mip_level_image, pixel_pos).x * 14.0;
			float blended_mip = mix(prev_mip, rtr_mip_level, remain * rtr_color.a);
			imageStore(mip_level_image, pixel_pos, vec4(blended_mip / 14.0, 0.0, 0.0, 0.0));
		}
	} else {
		imageStore(ssr_image, pixel_pos, rtr_color);
		imageStore(mip_level_image, pixel_pos, vec4(rtr_mip_level / 14.0, 0.0, 0.0, 0.0));
	}
}
