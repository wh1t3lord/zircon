#pragma once

#include "zircon_render_csg_editor_pool.h"
#include "../../../../ecs/zircon_csg_evaluate.h"

class zircon_session_editor;
class zircon_world;

// Scalar-conversion scratch shared by the bgfx and Sokol executors. The
// scheduler's completed view aliases its own slot, so the pool upsert must
// consume this stable float copy rather than the scheduler storage.
struct zircon_csg_editor_sync_scratch_t
{
	KUN_KOTEK static_vector_t<float,
		ZIRCON_DEF_CSG_MAX_VERTICES_PER_EVALUATION * 3>
		m_position_scratch;
	KUN_KOTEK static_vector_t<float,
		ZIRCON_DEF_CSG_MAX_TRIANGLES_PER_EVALUATION * 3>
		m_normal_scratch;
};

void zircon_csg_editor_merge_completed_rebuilds(
	zircon_session_editor* p_session, zircon_render_csg_editor_pool& pool,
	zircon_csg_editor_sync_scratch_t& scratch) noexcept;
void zircon_csg_editor_reconcile_pool_with_world(zircon_world* p_world,
	zircon_render_csg_editor_pool& pool) noexcept;
