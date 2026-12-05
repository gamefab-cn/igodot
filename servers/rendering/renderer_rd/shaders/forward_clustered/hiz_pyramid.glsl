#[compute]

#version 450

#VERSION_DEFINES

layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;

layout(set = 0, binding = 0) uniform sampler2D source_depth;
layout(r32f, set = 0, binding = 1) uniform restrict writeonly image2D dest_hiz;

layout(push_constant, std430) uniform Params {
	ivec2 dest_size;
	ivec2 src_size;
}
params;

void main() {
	ivec2 pixel_pos = ivec2(gl_GlobalInvocationID.xy);

	if (any(greaterThanEqual(pixel_pos, params.dest_size))) {
		return;
	}

#ifdef MODE_COPY_DEPTH
	ivec2 sample_pos = min(pixel_pos, params.src_size - ivec2(1));
	float depth = texelFetch(source_depth, sample_pos, 0).x;
	imageStore(dest_hiz, pixel_pos, vec4(depth, 0.0, 0.0, 0.0));
#else
	// Godot Forward+ uses Reverse-Z (near = 1.0, far = 0.0).
	// Conservative occlusion culling requires the FARTHEST depth in the tile, i.e., min().
	ivec2 base_pos = pixel_pos * 2;
	float depth = texelFetch(source_depth, base_pos + ivec2(0, 0), 0).x;
	depth = min(depth, texelFetch(source_depth, base_pos + ivec2(1, 0), 0).x);
	depth = min(depth, texelFetch(source_depth, base_pos + ivec2(0, 1), 0).x);
	depth = min(depth, texelFetch(source_depth, base_pos + ivec2(1, 1), 0).x);

#ifdef MODE_ODD_WIDTH
	depth = min(depth, texelFetch(source_depth, base_pos + ivec2(2, 0), 0).x);
	depth = min(depth, texelFetch(source_depth, base_pos + ivec2(2, 1), 0).x);
#endif

#ifdef MODE_ODD_HEIGHT
	depth = min(depth, texelFetch(source_depth, base_pos + ivec2(0, 2), 0).x);
	depth = min(depth, texelFetch(source_depth, base_pos + ivec2(1, 2), 0).x);
#endif

#if defined(MODE_ODD_WIDTH) && defined(MODE_ODD_HEIGHT)
	depth = min(depth, texelFetch(source_depth, base_pos + ivec2(2, 2), 0).x);
#endif

	imageStore(dest_hiz, pixel_pos, vec4(depth, 0.0, 0.0, 0.0));
#endif
}
