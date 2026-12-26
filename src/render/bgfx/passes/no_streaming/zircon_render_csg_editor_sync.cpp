#include "zircon_render_csg_editor_sync.h"

#include "../../../../ecs/zircon_factory.h"
#include "../../../../editor/session/zircon_session_editor.h"
#include "../../../../world/zircon_world.h"

void zircon_csg_editor_merge_completed_rebuilds(
	zircon_session_editor* p_session, zircon_render_csg_editor_pool& pool,
	zircon_csg_editor_sync_scratch_t& scratch) noexcept
{
	if (!p_session)
		return;
	zircon_csg_editor_rebuild_scheduler* p_scheduler =
		p_session->get_csg_scheduler();
	if (!p_scheduler)
		return;

	zircon_csg_rebuild_result_view_t view{};
	while (p_scheduler->pop_completed(view))
	{
		using traits_t = zircon_csg_scalar_traits<zircon_csg_scalar_t>;
		if (view.m_status ==
				static_cast<KUN_KOTEK uint32_t>(eZirconCsgEvaluationStatus::kSuccess) ||
			view.m_triangle_count)
		{
			scratch.m_position_scratch.resize(view.m_position_count * 3);
			scratch.m_normal_scratch.resize(view.m_triangle_count * 3);

			for (KUN_KOTEK uint32_t position_index = 0;
				 position_index < view.m_position_count; ++position_index)
			{
				for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
				{
					scratch.m_position_scratch[position_index * 3 + axis] =
						static_cast<float>(traits_t::to_double(
							view.m_p_positions[position_index].m[axis]));
				}
			}

			for (KUN_KOTEK uint32_t triangle_index = 0;
				 triangle_index < view.m_triangle_count; ++triangle_index)
			{
				for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
				{
					scratch.m_normal_scratch[triangle_index * 3 + axis] =
						static_cast<float>(traits_t::to_double(
							view.m_p_normals[triangle_index].m[axis]));
				}
			}

			pool.upsert_compound_mesh(view.m_compound_id,
				scratch.m_position_scratch.data(), view.m_position_count,
				scratch.m_normal_scratch.data(), view.m_p_indices,
				view.m_triangle_count);
		}
		else
		{
			pool.upsert_compound_mesh(
				view.m_compound_id, nullptr, 0, nullptr, nullptr, 0);
		}

		if (view.m_sliver_drop_count || view.m_capacity_drop_count)
		{
			KOTEK_MESSAGE_WARNING(
				"[editor_csg] compound {} rebuilt with degradations: "
				"{} slivers, {} capacity drops",
				static_cast<KUN_KOTEK uint32_t>(view.m_compound_id),
				view.m_sliver_drop_count, view.m_capacity_drop_count);
		}
		p_scheduler->return_completed(view.m_compound_id);
	}
}

void zircon_csg_editor_reconcile_pool_with_world(zircon_world* p_world,
	zircon_render_csg_editor_pool& pool) noexcept
{
	if (!p_world || !p_world->get_factory() || !p_world->get_ecs_context())
		return;
	zircon_factory* p_factory = p_world->get_factory();
	zircon_ecs_context_t* p_context = p_world->get_ecs_context();

	for (KUN_KOTEK uint32_t slot = 0; slot < pool.get_record_count(); ++slot)
	{
		if (!pool.is_compound_live(slot))
			continue;
		const KUN_KOTEK entity_t compound_id{pool.get_compound_id(slot)};
		if (p_factory->is_valid_entity(p_context, compound_id) &&
			p_factory->has_component(p_context, compound_id,
				eZirconComponentType::kzircon_component_csg))
			continue;
		pool.remove_compound(compound_id.id);
	}
}
