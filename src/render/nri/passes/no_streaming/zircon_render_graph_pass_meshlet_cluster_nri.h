#pragma once

#include "../../../../core/zircon_meshlet_cluster_read.h"
#include "../../../../core/zircon_meshlet_cull.h"
#include "../../../bgfx/passes/no_streaming/zircon_render_light_buffer.h"
#include "../zircon_render_graph_pass_nri.h"

/// \file zircon_render_graph_pass_meshlet_cluster_nri.h
/// \~english the NRI meshlet cluster pass (task Z24 B3b: the first real
/// NRI draw — one baked cluster through the geometry seam; B3c: the
/// GPU-side finish of the nanite path — the WHOLE baked hierarchy, the
/// compute cull + the LOD cut, the compacted indirect draw and the A/B
/// readback). The pass reads the B3a pack format through the filesystem
/// dispatcher (packs-first, native fallback), expands EVERY cluster of
/// EVERY level into ONE pooled interleaved soup VB + ONE pooled identity
/// IB (the reader's per-cluster identity slices, concatenated — a
/// visible cluster's command draws its [start_index, start_index +
/// index_count) element range with base_vertex = its soup offset), builds the
/// 64-byte GPU cluster table (AABB + cone + the error slots + the draw
/// offsets, the parent->child links inverted into the per-record
/// parent error the LOD cut needs) and uploads it as a storage buffer.
/// Per frame the CULL COMPUTE (meshlet_cluster_cull.cs.slang, the C++
/// mirror zircon_meshlet_cull.h) classifies every cluster — the LOD cut
/// by the projected error vs ZIRCON_DEF_NRI_MESHLET_LOD_ERROR_THRESHOLD,
/// the frustum, the cone — and compacts 20-byte indirect commands
/// (the NRI DrawIndexedDesc layout) into the argument buffer. TWO indirect
/// submits consume the same list: an R32Uint+D32 visibility pass writes the
/// nearest nonzero cluster id, then the forward pass resolves the id and EQUAL
/// depth before evaluating the lights binned into the fragment's 32 px tile.
/// One shared VS, two FS, one cull CS and one light-binning CS — no shader
/// permutation family. Everything GPU-side is an OPAQUE HANDLE (the Z5
/// boundary rule: no NRI types in zircon); the pass holds non-owning service
/// pointers + handles only (the reload-safety laws).
///
/// THE PIPELINE CHOICE (the documented B3b decision): the vendored NRI
/// v180 implements mesh shaders internally but its PUBLIC CoreInterface
/// table exposes no mesh-dispatch entry point — and the vendored
/// third-party stays byte-pristine. So the draw is the CLASSIC indexed
/// draw of the culled clusters; the seam shape is identical for the
/// future mesh path (same binds, a Draw_Meshlets instead).
///
/// THE CAMERA: no scene camera contract on the NRI path yet, so the pass
/// frames the hierarchy with a FIXED debug orbit built from the whole
/// scene AABB (logged once) — the draw proves the cull/LOD path, not the
/// camera chain. THE LIGHT: real world light components feed the clustered
/// forward+ list; an empty world gets two deterministic fixture lights, and
/// zero lights after collection keeps the original directional fallback.
///
/// THE A/B EVIDENCE (the B1 readback discipline, NRI form): NRI/D3D12
/// HAS buffer readback — no texture hop. Frame 0 copies the 4-byte
/// counter into a HOST_READBACK buffer right after the draw (the barrier
/// dance documented in the .cpp); at frame
/// ZIRCON_DEF_NRI_MESHLET_PASS_READBACK_FRAME the CPU maps it (the
/// swapchain's frame pacing makes that copy long complete) and logs
/// "gpu-visible N vs cpu-mirror M — match" — the GPU/CPU cull
/// equivalence of the fixed camera.

/// the scene the pass loads under DATA_GAME ("models/meshlets/<scene>/...").
/// The pack entry namespace is repo-root-relative, so the writer emits
/// "data_game/models/meshlets/<scene>/..." and the dispatcher resolves the
/// same absolute native/packed path through either backend.
#define ZIRCON_DEF_RENDER_PASS_MESHLET_CLUSTER_NRI_SCENE "boot"

/// one compiled shader stage's blob bound (the Slang dxil route writes
/// small blobs — 64 KB of headroom)
#define ZIRCON_DEF_RENDER_PASS_MESHLET_CLUSTER_NRI_SHADER_MAX_SIZE \
	(64u * 1024u)
#define ZIRCON_DEF_NRI_MESHLET_PASS_MANIFEST_MAX_SIZE \
	(zircon_meshlet_manifest_header_size + \
		ZIRCON_DEF_MESHLET_MAX_LOD_LEVELS * zircon_meshlet_manifest_level_size + \
		ZIRCON_DEF_MESHLET_MAX_CLUSTERS_PER_SCENE * \
			zircon_meshlet_manifest_record_size + \
		ZIRCON_DEF_MESHLET_MAX_CLUSTERS_PER_SCENE * 4u)

/// the v1 whole-hierarchy residency per draw (task Z24 B3c): the pass
/// loads EVERY cluster of EVERY level into the pools up front — the boot
/// probe carries 1; a 6-level placeholder hierarchy of a 100k-triangle
/// mesh lands ~1.9k clusters, so 256 covers the v1 scenes with margin;
/// the per-scene streaming up-scale is the documented B-later work.
/// Over the cap the pass stays loud-inert (user content is not a
/// programmer error)
#define ZIRCON_DEF_NRI_MESHLET_PASS_MAX_CLUSTERS 256u

/// the pooled soup-vertex residency cap (the identity IB carries the same
/// count of u32 elements): 1M soup vertices = 28 MB of pooled VB — the
/// triangle-soup expansion of ~139k LOD0-budget triangles across all
/// levels at the 256-cluster cap; sized for the v1, raised by measurement
#define ZIRCON_DEF_NRI_MESHLET_PASS_MAX_SOUP_VERTICES (1u << 20)
#define ZIRCON_DEF_NRI_MESHLET_PASS_CLUSTER_BIN_MAX_SIZE \
	(zircon_meshlet_cluster_header_size + \
		(ZIRCON_DEF_MESHLET_MAX_VERTICES << \
			(ZIRCON_DEF_MESHLET_MAX_LOD_LEVELS - 1u)) * 3u * \
			sizeof(zircon_meshlet_position_quant_t) + \
		(ZIRCON_DEF_MESHLET_MAX_TRIANGLES << \
			(ZIRCON_DEF_MESHLET_MAX_LOD_LEVELS - 1u)) * 9u)

/// position + normal + one nonzero cluster id (four bytes per vertex, no
/// per-draw push constants and no second vertex stream)
#define ZIRCON_DEF_NRI_MESHLET_PASS_VERTEX_STRIDE_FLOATS \
	(ZIRCON_DEF_MESHLET_READ_VERTEX_STRIDE_FLOATS + 1u)
#define ZIRCON_DEF_NRI_MESHLET_PASS_VERTEX_STRIDE_BYTES \
	(ZIRCON_DEF_NRI_MESHLET_PASS_VERTEX_STRIDE_FLOATS * sizeof(float))

/// the push-constant block (the kernel's CullParams cbuffer): 6 planes +
/// the camera vec4 + the meta vec4 = 128 bytes
#define ZIRCON_DEF_NRI_MESHLET_PASS_CULL_PARAMS_BYTES 128u
/// the light-binning block: planes + view-projection + screen/bin metadata
#define ZIRCON_DEF_NRI_MESHLET_PASS_LIGHT_BIN_PARAMS_BYTES 192u
/// the draw block: view-projection + the cluster-info vec4
#define ZIRCON_DEF_NRI_MESHLET_PASS_GRAPHICS_PARAMS_BYTES 80u
/// the shipped empty-world boot gets two deterministic fixture lights;
/// real scene lights always take precedence (set to 0 to disable)
#define ZIRCON_DEF_NRI_MESHLET_PASS_ENABLE_LIGHT_FIXTURE 1u

/// the one-shot counter readback: frame 0 records the copy, this frame
/// maps it — the swapchain's frame pacing (1 queued frame: at frame N
/// everything through N-1 is complete) makes a copy from frame 0 long
/// done by frame 3, with margin
#define ZIRCON_DEF_NRI_MESHLET_PASS_READBACK_FRAME 3u

namespace no_streaming
{
	/// the registered pass name (single source: the NRI passlib registry
	/// and Get_Name both spell it through this constant)
	constexpr const char* kZircon_RenderGraphPassMeshletClusterNri_Name =
		"no_streaming::zircon_render_graph_pass_meshlet_cluster_nri";

	class zircon_render_graph_pass_meshlet_cluster_nri
		: public zircon_render_graph_pass_nri
	{
	public:
		zircon_render_graph_pass_meshlet_cluster_nri(void);
		~zircon_render_graph_pass_meshlet_cluster_nri(
			void) override;

		/// \~english loads the hierarchy + creates the buffers/pipelines
		/// BEFORE the first frame (the passlib calls this once right after
		/// creation); loud-but-graceful when the content or the seam is
		/// missing — the pass then records nothing (user data is not a
		/// programmer error)
		void Initialize_Nri(
			KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager) override;

		void Record(
			KUN_KOTEK KUN_CORE ktkIRenderFramePassContext* p_context) override;

		const char* Get_Name(void) const noexcept override;

		/// \~english the test accessors (read-only views of the load)
		bool is_ready(void) const noexcept;
		KUN_KOTEK uint32_t get_index_count(void) const noexcept;
		KUN_KOTEK uint32_t get_cluster_count(void) const noexcept;
		KUN_KOTEK uint32_t get_cpu_visible_count(void) const noexcept;
		KUN_KOTEK uint32_t get_gpu_visible_count(void) const noexcept;
		KUN_KOTEK KUN_CORE ktkRenderGeometryBufferHandle get_vertex_buffer(
			void) const noexcept;
		KUN_KOTEK KUN_CORE ktkRenderGeometryBufferHandle get_index_buffer(
			void) const noexcept;
		KUN_KOTEK KUN_CORE ktkRenderGeometryBufferHandle get_cluster_table(
			void) const noexcept;
		KUN_KOTEK KUN_CORE ktkRenderGeometryBufferHandle get_indirect_buffer(
			void) const noexcept;
		KUN_KOTEK KUN_CORE ktkRenderGeometryBufferHandle get_counter_buffer(
			void) const noexcept;
		KUN_KOTEK KUN_CORE ktkRenderGeometryPipelineHandle get_pipeline(
			void) const noexcept;
		KUN_KOTEK KUN_CORE ktkRenderGeometryPipelineHandle get_visibility_pipeline(
			void) const noexcept;
		KUN_KOTEK KUN_CORE ktkRenderGeometryPipelineHandle get_cull_pipeline(
			void) const noexcept;
		KUN_KOTEK KUN_CORE ktkRenderGeometryPipelineHandle get_light_bin_pipeline(
			void) const noexcept;

	private:
		/// creates/resizes the R32Uint visibility surface and its D32 depth;
		/// all three views are owned by this pass, never by the pipelines
		bool ensure_render_targets(KUN_KOTEK uint32_t width,
			KUN_KOTEK uint32_t height) noexcept;
		void release_render_targets(void) noexcept;
		/// \~english releases the created handles (dtor + re-init guard);
		/// safe when the manager never arrived (the seam-less construction)
		void release_resources(void) noexcept;
		/// world collection (or the deterministic empty-world fixture) then
		/// clear+bin dispatches and the direct counter readback hop
		void drive_light_binning(
			KUN_KOTEK KUN_CORE ktkIRenderFramePassContext* p_context,
			const zircon_meshlet_cull_view_t& cull_view,
			const KUN_KOTEK KUN_KTK KUN_MATH matrix4x4f& view_projection,
			KUN_KOTEK uint32_t width, KUN_KOTEK uint32_t height,
			float out_cluster_info[4]) noexcept;

		using shader_blob_t = KUN_KOTEK static_vector_t<KUN_KOTEK uint8_t,
			ZIRCON_DEF_RENDER_PASS_MESHLET_CLUSTER_NRI_SHADER_MAX_SIZE>;

		/// \~english reads one compiled shader blob from
		/// shader_cache/nri/dx12/ into caller-owned fixed storage
		bool load_shader_blob(const char* p_file_name,
			shader_blob_t& out_blob,
			KUN_KOTEK uint32_t& out_size) noexcept;

	private:
		KUN_KOTEK KUN_CORE ktkMainManager* m_p_main_manager{};
		KUN_KOTEK KUN_CORE ktkIFileSystem* m_p_filesystem{};
		KUN_KOTEK KUN_CORE ktkIRenderGeometryManager* m_p_geometry_manager{};
		KUN_KOTEK KUN_CORE ktkRenderGeometryBufferHandle m_vertex_buffer{
			KUN_KOTEK KUN_CORE kInvalidRenderGeometryBufferHandle};
		KUN_KOTEK KUN_CORE ktkRenderGeometryBufferHandle m_index_buffer{
			KUN_KOTEK KUN_CORE kInvalidRenderGeometryBufferHandle};
		KUN_KOTEK KUN_CORE ktkRenderGeometryBufferHandle m_cluster_table{
			KUN_KOTEK KUN_CORE kInvalidRenderGeometryBufferHandle};
		KUN_KOTEK KUN_CORE ktkRenderGeometryBufferHandle m_indirect_buffer{
			KUN_KOTEK KUN_CORE kInvalidRenderGeometryBufferHandle};
		KUN_KOTEK KUN_CORE ktkRenderGeometryBufferHandle m_counter_buffer{
			KUN_KOTEK KUN_CORE kInvalidRenderGeometryBufferHandle};
		KUN_KOTEK KUN_CORE ktkRenderGeometryBufferHandle m_readback_buffer{
			KUN_KOTEK KUN_CORE kInvalidRenderGeometryBufferHandle};
		KUN_KOTEK KUN_CORE ktkRenderGeometryTextureHandle m_visibility_texture{
			KUN_KOTEK KUN_CORE kInvalidRenderGeometryTextureHandle};
		KUN_KOTEK KUN_CORE ktkRenderGeometryTextureHandle m_depth_texture{
			KUN_KOTEK KUN_CORE kInvalidRenderGeometryTextureHandle};
		KUN_KOTEK KUN_CORE ktkRenderGeometryTextureViewHandle m_visibility_rt_view{
			KUN_KOTEK KUN_CORE kInvalidRenderGeometryTextureViewHandle};
		KUN_KOTEK KUN_CORE ktkRenderGeometryTextureViewHandle m_visibility_shader_view{
			KUN_KOTEK KUN_CORE kInvalidRenderGeometryTextureViewHandle};
		KUN_KOTEK KUN_CORE ktkRenderGeometryTextureViewHandle m_depth_view{
			KUN_KOTEK KUN_CORE kInvalidRenderGeometryTextureViewHandle};
		KUN_KOTEK KUN_CORE ktkRenderGeometryPipelineHandle m_pipeline{
			KUN_KOTEK KUN_CORE kInvalidRenderGeometryPipelineHandle};
		KUN_KOTEK KUN_CORE ktkRenderGeometryPipelineHandle m_visibility_pipeline{
			KUN_KOTEK KUN_CORE kInvalidRenderGeometryPipelineHandle};
		KUN_KOTEK KUN_CORE ktkRenderGeometryPipelineHandle m_cull_pipeline{
			KUN_KOTEK KUN_CORE kInvalidRenderGeometryPipelineHandle};
		KUN_KOTEK KUN_CORE ktkRenderGeometryBufferHandle m_light_streams[4]{
			KUN_KOTEK KUN_CORE kInvalidRenderGeometryBufferHandle,
			KUN_KOTEK KUN_CORE kInvalidRenderGeometryBufferHandle,
			KUN_KOTEK KUN_CORE kInvalidRenderGeometryBufferHandle,
			KUN_KOTEK KUN_CORE kInvalidRenderGeometryBufferHandle};
		KUN_KOTEK KUN_CORE ktkRenderGeometryBufferHandle m_light_tile_counts{
			KUN_KOTEK KUN_CORE kInvalidRenderGeometryBufferHandle};
		KUN_KOTEK KUN_CORE ktkRenderGeometryBufferHandle m_light_tile_indices{
			KUN_KOTEK KUN_CORE kInvalidRenderGeometryBufferHandle};
		KUN_KOTEK KUN_CORE ktkRenderGeometryBufferHandle m_light_bin_counters{
			KUN_KOTEK KUN_CORE kInvalidRenderGeometryBufferHandle};
		KUN_KOTEK KUN_CORE ktkRenderGeometryBufferHandle m_light_stats_readback{
			KUN_KOTEK KUN_CORE kInvalidRenderGeometryBufferHandle};
		KUN_KOTEK KUN_CORE ktkRenderGeometryPipelineHandle m_light_bin_pipeline{
			KUN_KOTEK KUN_CORE kInvalidRenderGeometryPipelineHandle};
		zircon_render_light_buffer m_light_buffer{};
		KUN_KOTEK static_vector_t<KUN_KOTEK uint32_t,
			ZIRCON_DEF_LIGHT_CLUSTER_MAX_TILES>
			m_mirror_tile_counts;
		KUN_KOTEK static_vector_t<KUN_KOTEK uint32_t,
			ZIRCON_DEF_LIGHT_CLUSTER_MAX_TILES *
				ZIRCON_DEF_LIGHT_CLUSTER_MAX_LIGHTS_PER_TILE>
			m_mirror_tile_indices;
		KUN_KOTEK uint32_t m_gpu_light_assignments{};
		KUN_KOTEK uint32_t m_gpu_light_dropped{};
		KUN_KOTEK uint32_t m_cpu_light_assignments{};
		KUN_KOTEK uint32_t m_cpu_light_dropped{};
		bool m_light_readback_copied{};
		bool m_light_ab_logged{};
		bool m_light_warned_tile_cap{};
		bool m_light_lists_are_srv{};
		/// the pooled identity IB element count (= the soup vertex count)
		KUN_KOTEK uint32_t m_index_count{};
		/// the loaded cluster count (the GPU table + the cull dispatch)
		KUN_KOTEK uint32_t m_cluster_count{};
		KUN_KOTEK uint32_t m_cpu_visible_count{};
		KUN_KOTEK uint32_t m_gpu_visible_count{};
		KUN_KOTEK uint32_t m_frame_counter{};
		KUN_KOTEK uint32_t m_target_width{};
		KUN_KOTEK uint32_t m_target_height{};
		/// the hierarchy AABB (floats — the debug-orbit camera's frame)
		float m_aabb_min[3]{};
		float m_aabb_max[3]{};
		/// the CPU mirror's fixed-capacity reference of the GPU cluster table
		KUN_KOTEK static_vector_t<zircon_meshlet_cull_layout::gpu_record_t,
			ZIRCON_DEF_NRI_MESHLET_PASS_MAX_CLUSTERS>
			m_records;
		bool m_is_ready{};
		bool m_readback_copied{};
		bool m_ab_logged{};
		bool m_targets_need_initial_transition{};
	};
} // namespace no_streaming
