#[compute]

#version 450

#VERSION_DEFINES

layout(local_size_x = 64, local_size_y = 1, local_size_z = 1) in;

#define CULL_FLAG_FRUSTUM (1u << 0)
#define CULL_FLAG_HIZ (1u << 1)
#define CULL_FLAG_RECORD_PHASE2 (1u << 2)

// Per-instance flags packed into top 2 bits of aabb_max_instance.w (instance_index).
#define INST_FLAG_SKIP_HIZ (1u << 31)
#define INST_FLAG_SKIP_FRUSTUM (1u << 30)
#define INST_INDEX_MASK 0x3FFFFFFFu

struct CullInstanceData {
	vec4 aabb_min_batch; // .xyz = world AABB min, .w = uintBitsToFloat(batch_index)
	vec4 aabb_max_instance; // .xyz = world AABB max, .w = uintBitsToFloat(instance_index | per_instance_flags)
};

struct DrawIndexedIndirectCommand {
	uint index_count;
	uint instance_count;
	uint first_index;
	int vertex_offset;
	uint first_instance;
};

layout(set = 0, binding = 0, std140) uniform CullParams {
	mat4 hiz_view_proj; // Depth-corrected view-proj matching the bound hiz_pyramid (prev frame in Phase 1, curr frame in Phase 2).
	vec4 frustum_planes[6]; // Current-frame world-space inward-facing frustum planes.
	ivec2 hiz_size;
	uint hiz_mip_count;
	uint instance_count;
	uint cull_flags;
	uint pad0;
	uint pad1;
	uint pad2;
}
params;

layout(set = 0, binding = 1, std430) buffer restrict readonly CullInstanceBuffer {
	CullInstanceData data[];
}
cull_instances;

layout(set = 0, binding = 2, std430) buffer restrict IndirectCommandBuffer {
	DrawIndexedIndirectCommand cmds[];
}
indirect_cmds;

layout(set = 0, binding = 3, std430) buffer restrict writeonly VisibleInstanceIndexBuffer {
	uint indices[];
}
visible_indices;

layout(set = 0, binding = 4, std430) buffer restrict Phase2DispatchBuffer {
	uint group_count_x;
	uint group_count_y;
	uint group_count_z;
	uint candidate_count;
}
phase2_dispatch;

layout(set = 0, binding = 5, std430) buffer restrict Phase2CandidateBuffer {
	uint indices[];
}
phase2_candidates;

layout(set = 0, binding = 6) uniform sampler2D hiz_pyramid;

layout(set = 0, binding = 7, std430) buffer restrict readonly BatchOffsetBuffer {
	uint offsets[];
}
batch_offsets;

bool test_frustum(vec3 aabb_min, vec3 aabb_max) {
	for (int i = 0; i < 6; i++) {
		vec4 plane = params.frustum_planes[i];
		vec3 p_vertex = vec3(
				plane.x >= 0.0 ? aabb_max.x : aabb_min.x,
				plane.y >= 0.0 ? aabb_max.y : aabb_min.y,
				plane.z >= 0.0 ? aabb_max.z : aabb_min.z);
		if (dot(plane.xyz, p_vertex) + plane.w < 0.0) {
			return false;
		}
	}
	return true;
}

bool test_hiz_occlusion(vec3 aabb_min, vec3 aabb_max) {
	// Degenerate or empty AABB: conservatively mark visible.
	if (any(lessThanEqual(aabb_max, aabb_min))) {
		return true;
	}

	vec2 uv_min = vec2(1.0);
	vec2 uv_max = vec2(0.0);
	float max_z = 0.0; // Reverse-Z: larger Z is closer to camera.

	for (int i = 0; i < 8; i++) {
		vec3 corner = vec3(
				((i & 1) != 0) ? aabb_max.x : aabb_min.x,
				((i & 2) != 0) ? aabb_max.y : aabb_min.y,
				((i & 4) != 0) ? aabb_max.z : aabb_min.z);

		vec4 clip = params.hiz_view_proj * vec4(corner, 1.0);
		if (clip.w <= 0.0001) {
			// Straddles or behind near plane: conservatively mark visible.
			return true;
		}

		vec3 ndc = clip.xyz / clip.w;
		vec2 uv = ndc.xy * 0.5 + 0.5;
		uv_min = min(uv_min, uv);
		uv_max = max(uv_max, uv);
		max_z = max(max_z, ndc.z);
	}

	// If outside the Hi-Z viewport (e.g. newly entered frame during camera rotation), conservatively mark visible.
	if (uv_max.x <= 0.0 || uv_max.y <= 0.0 || uv_min.x >= 1.0 || uv_min.y >= 1.0) {
		return true;
	}

	// Clamp to viewport bounds.
	uv_min = clamp(uv_min, vec2(0.0), vec2(1.0));
	uv_max = clamp(uv_max, vec2(0.0), vec2(1.0));

	if (uv_min.x >= uv_max.x || uv_min.y >= uv_max.y) {
		return true;
	}

	int max_mip = max(0, int(params.hiz_mip_count) - 1);
	vec2 rect_pixels = (uv_max - uv_min) * vec2(params.hiz_size);
	float max_extent = max(rect_pixels.x, rect_pixels.y);
	int mip = clamp(int(ceil(log2(max(max_extent, 1.0)))), 0, max_mip);

	// Exact integer texel bounds at chosen mip; bump mip if span exceeds 2x2 texels on NPOT resolutions.
	ivec2 mip_size = textureSize(hiz_pyramid, mip);
	ivec2 p_min = clamp(ivec2(floor(uv_min * vec2(mip_size))), ivec2(0), mip_size - ivec2(1));
	ivec2 p_max = clamp(ivec2(floor(uv_max * vec2(mip_size))), ivec2(0), mip_size - ivec2(1));
	if ((p_max.x - p_min.x > 1 || p_max.y - p_min.y > 1) && mip < max_mip) {
		mip += 1;
		mip_size = textureSize(hiz_pyramid, mip);
		p_min = clamp(ivec2(floor(uv_min * vec2(mip_size))), ivec2(0), mip_size - ivec2(1));
		p_max = clamp(ivec2(floor(uv_max * vec2(mip_size))), ivec2(0), mip_size - ivec2(1));
	}

	float d0 = texelFetch(hiz_pyramid, ivec2(p_min.x, p_min.y), mip).x;
	float d1 = texelFetch(hiz_pyramid, ivec2(p_max.x, p_min.y), mip).x;
	float d2 = texelFetch(hiz_pyramid, ivec2(p_min.x, p_max.y), mip).x;
	float d3 = texelFetch(hiz_pyramid, ivec2(p_max.x, p_max.y), mip).x;
	float min_occluder_depth = min(min(d0, d1), min(d2, d3));

	// Reverse-Z: visible if closest AABB point >= farthest occluder depth in covered region.
	return max_z >= min_occluder_depth;
}

void main() {
	uint tid = gl_GlobalInvocationID.x;

#ifdef MODE_PHASE_2
	if (tid >= phase2_dispatch.candidate_count) {
		return;
	}
	uint cull_idx = phase2_candidates.indices[tid];
#else
	if (tid >= params.instance_count) {
		return;
	}
	uint cull_idx = tid;
#endif

	CullInstanceData inst = cull_instances.data[cull_idx];
	vec3 aabb_min = inst.aabb_min_batch.xyz;
	vec3 aabb_max = inst.aabb_max_instance.xyz;
	uint batch_idx = floatBitsToUint(inst.aabb_min_batch.w);
	uint raw_inst = floatBitsToUint(inst.aabb_max_instance.w);
	uint instance_idx = raw_inst & INST_INDEX_MASK;
	bool skip_frustum = (raw_inst & INST_FLAG_SKIP_FRUSTUM) != 0u;
	bool skip_hiz = (raw_inst & INST_FLAG_SKIP_HIZ) != 0u;

#ifndef MODE_PHASE_2
	if (!skip_frustum && (params.cull_flags & CULL_FLAG_FRUSTUM) != 0u) {
		if (!test_frustum(aabb_min, aabb_max)) {
			return;
		}
	}
#endif

	bool visible = true;
	if (!skip_hiz && (params.cull_flags & CULL_FLAG_HIZ) != 0u) {
		visible = test_hiz_occlusion(aabb_min, aabb_max);
	}

	if (!visible) {
#ifndef MODE_PHASE_2
		if ((params.cull_flags & CULL_FLAG_RECORD_PHASE2) != 0u) {
			uint cand_slot = atomicAdd(phase2_dispatch.candidate_count, 1u);
			phase2_candidates.indices[cand_slot] = cull_idx;
			atomicMax(phase2_dispatch.group_count_x, (cand_slot >> 6u) + 1u);
		}
#endif
		return;
	}

	uint dst_slot = atomicAdd(indirect_cmds.cmds[batch_idx].instance_count, 1u);
	uint base_offset = batch_offsets.offsets[batch_idx];
	visible_indices.indices[base_offset + dst_slot] = instance_idx;
}
