#include "zircon_ui_test_catalog.h"

#include "../../core/zircon_config.h"
#include "../../core/zircon_console.h"
#include "../../core/zircon_editor_enums.h"
#include "../../ecs/zircon_factory.h"
#include "../../ecs/zircon_component_csg.h"
#include "../../ecs/zircon_component_csg_primitive.h"
#include "../../ecs/zircon_component_geometry.h"
#include "../../ecs/zircon_csg_brush_edit.h"
#include "../../core/zircon_editor_renderer_interface.h"
#include "../../world/zircon_world.h"
#include "../../core/zircon_editor_command_history_interface.h"
#include "../../core/zircon_session_editor_interface.h"
#include "../../core/zircon_editor_ui_state_interface.h"

#include <kotek.core.filesystem/include/kotek_filesystem_helpers.h>
#if defined(KOTEK_USE_RENDER_SOKOL)
	#include <kotek.render.sokol/include/kotek_render_device.h>
#endif

#include <cstring>

// the UI-test catalog (task Z17): one constexpr step table per UI test +
// the probe functions the tables assert through. Everything here is
// namespace-scope constexpr POD (the Z18 rule-1a exemption) or free
// functions — zero runtime allocation, zero statics.
//
// FRAME CADENCE (the offsets below assume it — see the harness header):
// a kClickWidget at offset F injects move+press into the io queue
// (processed at NewFrame F+1), the auto-release injects at F+2
// (processed at F+3) and the widget fires during frame F+3's window
// draw; a widget that Executes a console command mutates the world in
// that same draw, a widget that Pushes one (the menu items) is flushed
// at frame F+4's loop top. Assertions sit at F+6. A kKeyPress at F is
// seen by the cancel adapter at F+1; assertions at F+3. A
// pass-structure edit (add/remove/move) rebuilds the editor render
// graph at the top of the NEXT frame — the imgui context is recreated
// there, so the first widget after a structural click is reached
// through a kWaitWidget (the registry re-fills on the rebuild frame's
// draw).
//
// SCRATCH IS PER-TEST (zeroed at each test's start) — a test that needs
// the created entity's id re-captures it (probe_capture_max_entity_id).

namespace
{
	// the wrapper's backend-callback seam speaks the window backend's
	// key codes — GLFW on the default window library (GLFW_KEY_ESCAPE)
	const KUN_KOTEK int32_t _kKeyCode_Escape = 256;

	// the editor pass names the structural tests drive (the full
	// registered spellings from the generated zircon_render_pass_factory.h
	// — a rename breaks these waits loudly, by design)
	const char* const _kPassEditorGrid =
		"no_streaming::zircon_render_graph_pass_editor_grid_bgfx";
	const char* const _kPassEditorGizmoOwn =
		"no_streaming::zircon_render_graph_pass_editor_gizmo_own_bgfx";
	const char* const _kPassEditorGizmoImguizmo =
		"no_streaming::zircon_render_graph_pass_editor_gizmo_imguizmo_bgfx";
	const char* const _kPassEditorModelStatic =
		"no_streaming::zircon_render_graph_pass_editor_model_static_bgfx";
	const char* const _kLabelAddEditorModelStatic =
		"add:editor:no_streaming::zircon_render_graph_pass_editor_model_static_"
		"bgfx";
	const char* const _kLabelRemoveEditorModelStatic =
		"remove:editor:no_streaming::zircon_render_graph_pass_editor_model_static_"
		"bgfx";

	// the tracked widget labels the render-passes window reports (the
	// window sprintfs "<verb>:<session>:<full pass name>")
	const char* const _kLabelEnabledEditorGrid =
		"enabled:editor:no_streaming::zircon_render_graph_pass_editor_grid_"
		"bgfx";
	const char* const _kLabelEnabledEditorGizmoOwn =
		"enabled:editor:no_streaming::zircon_render_graph_pass_editor_gizmo_"
		"own_bgfx";
	const char* const _kLabelAddEditorGizmoImguizmo =
		"add:editor:no_streaming::zircon_render_graph_pass_editor_gizmo_"
		"imguizmo_bgfx";
	const char* const _kLabelRemoveEditorGizmoImguizmo =
		"remove:editor:no_streaming::zircon_render_graph_pass_editor_gizmo_"
		"imguizmo_bgfx";
	const char* const _kLabelMoveDownEditorGrid =
		"move_down:editor:no_streaming::zircon_render_graph_pass_editor_"
		"grid_bgfx";
	const char* const _kLabelMoveUpEditorGrid =
		"move_up:editor:no_streaming::zircon_render_graph_pass_editor_grid_"
		"bgfx";

	// the top bar's menu labels
	const char* const _kTopBarMenuView =
		"View##ZirconImGuiSDK_MainBar_View";
	const char* const _kTopBarMenuFile = "File";
	const char* const _kTopBarMenuEdit = "Edit";
	const char* const _kTopBarMenuShowWindowsAll = "Show windows All";

	// ---- constexpr step builders (keep the tables readable) ----

	constexpr zircon_ui_test_step_t st_click(KUN_KOTEK uint16_t frame_offset,
		const char* p_window, const char* p_label, const char* p_debug)
	{
		return {frame_offset, eZirconUiTestStepAction::kClickWidget,
			ZIRCON_DEF_UI_TEST_STEP_FLAG_NONE, p_window, p_label, nullptr,
			p_debug, {0, 0, 0}};
	}

	/// the label is a "%u" format over scratch[scratch_slot] (the entity
	/// row labels "row:<id>")
	constexpr zircon_ui_test_step_t st_click_fmt(
		KUN_KOTEK uint16_t frame_offset, const char* p_window,
		const char* p_label_format, KUN_KOTEK int32_t scratch_slot,
		const char* p_debug)
	{
		return {frame_offset, eZirconUiTestStepAction::kClickWidget,
			ZIRCON_DEF_UI_TEST_STEP_FLAG_LABEL_FORMAT_SCRATCH, p_window,
			p_label_format, nullptr, p_debug, {0, scratch_slot, 0}};
	}

	constexpr zircon_ui_test_step_t st_wait(KUN_KOTEK uint16_t frame_offset,
		const char* p_window, const char* p_label,
		KUN_KOTEK int32_t timeout_frames, const char* p_debug)
	{
		return {frame_offset, eZirconUiTestStepAction::kWaitWidget,
			ZIRCON_DEF_UI_TEST_STEP_FLAG_NONE, p_window, p_label, nullptr,
			p_debug, {timeout_frames, 0, 0}};
	}

	constexpr zircon_ui_test_step_t st_wait_fmt(
		KUN_KOTEK uint16_t frame_offset, const char* p_window,
		const char* p_label_format, KUN_KOTEK int32_t timeout_frames,
		KUN_KOTEK int32_t scratch_slot, const char* p_debug)
	{
		return {frame_offset, eZirconUiTestStepAction::kWaitWidget,
			ZIRCON_DEF_UI_TEST_STEP_FLAG_LABEL_FORMAT_SCRATCH, p_window,
			p_label_format, nullptr, p_debug,
			{timeout_frames, scratch_slot, 0}};
	}

	constexpr zircon_ui_test_step_t st_hover(KUN_KOTEK uint16_t frame_offset,
		const char* p_window, const char* p_label, const char* p_debug)
	{
		return {frame_offset, eZirconUiTestStepAction::kMouseMoveToWidget,
			ZIRCON_DEF_UI_TEST_STEP_FLAG_NONE, p_window, p_label, nullptr,
			p_debug, {0, 0, 0}};
	}

	constexpr zircon_ui_test_step_t st_focus(
		KUN_KOTEK uint16_t frame_offset, const char* p_window_title,
		const char* p_debug)
	{
		return {frame_offset, eZirconUiTestStepAction::kFocusWindow,
			ZIRCON_DEF_UI_TEST_STEP_FLAG_NONE, p_window_title, nullptr,
			nullptr, p_debug, {0, 0, 0}};
	}

	constexpr zircon_ui_test_step_t st_key(KUN_KOTEK uint16_t frame_offset,
		KUN_KOTEK int32_t key_code, const char* p_debug)
	{
		return {frame_offset, eZirconUiTestStepAction::kKeyPress,
			ZIRCON_DEF_UI_TEST_STEP_FLAG_NONE, nullptr, nullptr, nullptr,
			p_debug, {key_code, 0, 0}};
	}

	constexpr zircon_ui_test_step_t st_wheel(KUN_KOTEK uint16_t frame_offset,
		KUN_KOTEK int32_t wheel_y, const char* p_debug)
	{
		return {frame_offset, eZirconUiTestStepAction::kMouseWheel,
			ZIRCON_DEF_UI_TEST_STEP_FLAG_NONE, nullptr, nullptr, nullptr,
			p_debug, {0, wheel_y, 0}};
	}

	constexpr zircon_ui_test_step_t st_probe(KUN_KOTEK uint16_t frame_offset,
		zircon_ui_test_probe_pfn_t pfn, const char* p_debug,
		KUN_KOTEK int32_t p0 = 0, KUN_KOTEK int32_t p1 = 0, KUN_KOTEK int32_t p2 = 0)
	{
		return {frame_offset, eZirconUiTestStepAction::kProbe,
			ZIRCON_DEF_UI_TEST_STEP_FLAG_NONE, nullptr, nullptr, pfn,
			p_debug, {p0, p1, p2}};
	}

	/// a probe whose target label carries data (the pass name for the
	/// renderer probes, the substring for the config-file probe)
	constexpr zircon_ui_test_step_t st_probe_l(
		KUN_KOTEK uint16_t frame_offset, zircon_ui_test_probe_pfn_t pfn,
		const char* p_label, const char* p_debug, KUN_KOTEK int32_t p0 = 0,
		KUN_KOTEK int32_t p1 = 0, KUN_KOTEK int32_t p2 = 0)
	{
		return {frame_offset, eZirconUiTestStepAction::kProbe,
			ZIRCON_DEF_UI_TEST_STEP_FLAG_NONE, nullptr, p_label, pfn,
			p_debug, {p0, p1, p2}};
	}

	// ---- probe helpers ----

	KUN_KOTEK uint32_t probe_entity_count(const zircon_ui_test_context_t& ctx)
	{
		if (ctx.p_world == nullptr || ctx.p_factory == nullptr ||
			ctx.p_world->get_ecs_context() == nullptr)
		{
			return 0;
		}

		KUN_KOTEK entity_t ids[ZIRCON_DEF_WORLD_DEFAULT_ENTITY_COUNT]{};

		return ctx.p_factory->get_all_entities(
			ctx.p_world->get_ecs_context(),
			ctx.p_world->get_entity_count_max_limit(), ids,
			ZIRCON_DEF_WORLD_DEFAULT_ENTITY_COUNT);
	}

	KUN_KOTEK uint64_t probe_max_entity_id(const zircon_ui_test_context_t& ctx)
	{
		if (ctx.p_world == nullptr || ctx.p_factory == nullptr ||
			ctx.p_world->get_ecs_context() == nullptr)
		{
			return 0;
		}

		KUN_KOTEK entity_t ids[ZIRCON_DEF_WORLD_DEFAULT_ENTITY_COUNT]{};

		const KUN_KOTEK uint32_t count = ctx.p_factory->get_all_entities(
			ctx.p_world->get_ecs_context(),
			ctx.p_world->get_entity_count_max_limit(), ids,
			ZIRCON_DEF_WORLD_DEFAULT_ENTITY_COUNT);

		KUN_KOTEK uint64_t max_id = 0;

		for (KUN_KOTEK uint32_t i = 0; i < count; ++i)
		{
			if (ids[i].id > max_id)
			{
				max_id = ids[i].id;
			}
		}

		return max_id;
	}

	bool probe_entity_has_component(const zircon_ui_test_context_t& ctx,
		KUN_KOTEK uint64_t recorded_entity_id, eZirconComponentType component_type)
	{
		if (ctx.p_world == nullptr || ctx.p_factory == nullptr ||
			ctx.p_world->get_ecs_context() == nullptr)
		{
			return false;
		}

		// undo/redo reincarnate entities under fresh ids (task Z6) —
		// resolve the recorded id through the history's chain
		KUN_KOTEK entity_t live_id = ctx.p_history
			? ctx.p_history->get_live_entity_id(
				  KUN_KOTEK entity_t{recorded_entity_id})
			: KUN_KOTEK entity_t{recorded_entity_id};

		return ctx.p_factory->has_component(
			ctx.p_world->get_ecs_context(), live_id, component_type);
	}

	// ---- the probes ----

	bool probe_capture_entity_count(zircon_ui_test_context_t& ctx,
		const zircon_ui_test_step_t& step)
	{
		ctx.scratch[step.m_params[0]] = probe_entity_count(ctx);
		return true;
	}

	bool probe_assert_entity_count_delta(zircon_ui_test_context_t& ctx,
		const zircon_ui_test_step_t& step)
	{
		const KUN_KOTEK int64_t expected =
			static_cast<KUN_KOTEK int64_t>(ctx.scratch[step.m_params[0]]) +
			step.m_params[1];
		const KUN_KOTEK uint32_t actual = probe_entity_count(ctx);

		if (actual == static_cast<KUN_KOTEK uint32_t>(expected))
		{
			return true;
		}

		KOTEK_MESSAGE("[ui-test]:     observed entity count {}, expected "
					  "{} (captured {} + delta {})",
			actual, expected, ctx.scratch[step.m_params[0]],
			step.m_params[1]);
		return false;
	}

	bool probe_capture_journal_total(zircon_ui_test_context_t& ctx,
		const zircon_ui_test_step_t& step)
	{
		ctx.scratch[step.m_params[0]] = ctx.p_history
			? ctx.p_history->get_total_recorded_commands()
			: 0;
		return true;
	}

	bool probe_assert_journal_delta(zircon_ui_test_context_t& ctx,
		const zircon_ui_test_step_t& step)
	{
		if (ctx.p_history == nullptr)
		{
			return false;
		}

		const KUN_KOTEK int64_t expected =
			static_cast<KUN_KOTEK int64_t>(ctx.scratch[step.m_params[0]]) +
			step.m_params[1];
		const KUN_KOTEK uint64_t actual =
			ctx.p_history->get_total_recorded_commands();

		if (actual == static_cast<KUN_KOTEK uint64_t>(expected))
		{
			return true;
		}

		KOTEK_MESSAGE("[ui-test]:     observed journal nodes {}, expected "
					  "{} (captured {} + delta {})",
			actual, expected, ctx.scratch[step.m_params[0]],
			step.m_params[1]);
		return false;
	}

	bool probe_capture_max_entity_id(zircon_ui_test_context_t& ctx,
		const zircon_ui_test_step_t& step)
	{
		ctx.scratch[step.m_params[0]] = probe_max_entity_id(ctx);
		return true;
	}

	bool probe_assert_selection_invalid(zircon_ui_test_context_t& ctx,
		const zircon_ui_test_step_t& step)
	{
		(void)step;

		if (ctx.p_ui_state == nullptr)
		{
			return false;
		}

		const bool is_invalid =
			ctx.p_ui_state->get_selected_entity() ==
			KUN_KOTEK KUN_KTK kInvalidECSEntity;

		if (is_invalid == false)
		{
			KOTEK_MESSAGE("[ui-test]:     selection is entity {}, expected "
						  "no selection",
				static_cast<KUN_KOTEK uint32_t>(
					ctx.p_ui_state->get_selected_entity().id));
		}

		return is_invalid;
	}

	bool probe_assert_selection_equals_scratch(
		zircon_ui_test_context_t& ctx, const zircon_ui_test_step_t& step)
	{
		if (ctx.p_ui_state == nullptr)
		{
			return false;
		}

		const KUN_KOTEK uint64_t actual =
			ctx.p_ui_state->get_selected_entity().id;
		const KUN_KOTEK uint64_t expected = ctx.scratch[step.m_params[0]];

		if (actual == expected)
		{
			return true;
		}

		KOTEK_MESSAGE(
			"[ui-test]:     selection is entity {}, expected {}", actual,
			expected);
		return false;
	}

	bool probe_capture_simulation_start_count(
		zircon_ui_test_context_t& ctx, const zircon_ui_test_step_t& step)
	{
		if (!ctx.p_ui_state)
			return false;

		ctx.scratch[step.m_params[0]] =
			ctx.p_ui_state->get_simulation_start_count();
		return true;
	}

	bool probe_assert_play_cycle_completed(
		zircon_ui_test_context_t& ctx, const zircon_ui_test_step_t& step)
	{
		if (!ctx.p_ui_state)
			return false;

		const KUN_KOTEK uint64_t expected_starts =
			ctx.scratch[step.m_params[0]] + step.m_params[1];
		const KUN_KOTEK uint32_t actual_starts =
			ctx.p_ui_state->get_simulation_start_count();
		const bool is_inactive = !ctx.p_ui_state->is_simulation_active();

		if (actual_starts != expected_starts || !is_inactive)
		{
			KOTEK_MESSAGE(
				"[ui-test]:     Play starts {} (expected {}), inactive={}",
				actual_starts, expected_starts, is_inactive);
			return false;
		}

		return true;
	}

	zircon_component_csg* zircon_ui_test_selected_csg_compound(
		zircon_ui_test_context_t& ctx) noexcept
	{
		if (!ctx.p_factory || !ctx.p_world || !ctx.p_ui_state)
			return nullptr;

		return static_cast<zircon_component_csg*>(
			ctx.p_factory->get_component_by_enum(ctx.p_world->get_ecs_context(),
				ctx.p_ui_state->get_selected_entity(),
				eZirconComponentType::kzircon_component_csg));
	}

	zircon_component_csg_primitive* zircon_ui_test_csg_primitive_at(
		zircon_ui_test_context_t& ctx, KUN_KOTEK uint32_t index) noexcept
	{
		zircon_component_csg* p_compound =
			zircon_ui_test_selected_csg_compound(ctx);

		if (!p_compound || index >= p_compound->get_primitive_count())
			return nullptr;

		const KUN_KOTEK entity_t id = p_compound->get_primitive_entities()[index];
		return static_cast<zircon_component_csg_primitive*>(
			ctx.p_factory->get_component_by_enum(ctx.p_world->get_ecs_context(), id,
				eZirconComponentType::kzircon_component_csg_primitive));
	}

	bool probe_assert_csg_compound_count(
		zircon_ui_test_context_t& ctx, const zircon_ui_test_step_t& step)
	{
		if (!ctx.p_factory || !ctx.p_world)
			return false;

		KUN_KOTEK uint32_t count = 0;

		for (KUN_KOTEK uint32_t raw_id = 0;
			 raw_id < ctx.p_world->get_entity_count_max_limit(); ++raw_id)
		{
			if (ctx.p_factory->has_component(ctx.p_world->get_ecs_context(),
					KUN_KOTEK entity_t{raw_id},
					eZirconComponentType::kzircon_component_csg))
			{
				++count;
			}
		}

		if (count == static_cast<KUN_KOTEK uint32_t>(step.m_params[1]))
			return true;

		KOTEK_MESSAGE("[ui-test]:     CSG compounds {} (expected {})", count,
			step.m_params[1]);
		return false;
	}

	bool probe_capture_csg_compound_count(
		zircon_ui_test_context_t& ctx, const zircon_ui_test_step_t& step)
	{
		if (!ctx.p_factory || !ctx.p_world)
			return false;

		KUN_KOTEK uint32_t count = 0;
		for (KUN_KOTEK uint32_t raw_id = 0;
			 raw_id < ctx.p_world->get_entity_count_max_limit(); ++raw_id)
		{
			count += ctx.p_factory->has_component(ctx.p_world->get_ecs_context(),
				KUN_KOTEK entity_t{raw_id}, eZirconComponentType::kzircon_component_csg);
		}
		ctx.scratch[step.m_params[0]] = count;
		return true;
	}

	bool probe_assert_csg_compound_count_delta(
		zircon_ui_test_context_t& ctx, const zircon_ui_test_step_t& step)
	{
		if (!ctx.p_factory || !ctx.p_world)
			return false;

		KUN_KOTEK uint32_t count = 0;
		for (KUN_KOTEK uint32_t raw_id = 0;
			 raw_id < ctx.p_world->get_entity_count_max_limit(); ++raw_id)
		{
			count += ctx.p_factory->has_component(ctx.p_world->get_ecs_context(),
				KUN_KOTEK entity_t{raw_id}, eZirconComponentType::kzircon_component_csg);
		}

		const KUN_KOTEK uint64_t baseline = ctx.scratch[step.m_params[0]];
		if (count == baseline + step.m_params[1])
			return true;

		KOTEK_MESSAGE_WARNING(
			"[ui-test]: compound count {}, baseline {}, expected delta {}", count,
			baseline, step.m_params[1]);
		return false;
	}

	bool probe_assert_csg_primitive_count(
		zircon_ui_test_context_t& ctx, const zircon_ui_test_step_t& step)
	{
		zircon_component_csg* p_compound =
			zircon_ui_test_selected_csg_compound(ctx);
		const KUN_KOTEK uint32_t actual =
			p_compound ? p_compound->get_primitive_count() : 0;

		if (p_compound && actual == static_cast<KUN_KOTEK uint32_t>(step.m_params[1]))
			return true;

		KOTEK_MESSAGE("[ui-test]:     CSG primitives {} (expected {})", actual,
			step.m_params[1]);
		return false;
	}

	bool probe_assert_csg_primitive_type(
		zircon_ui_test_context_t& ctx, const zircon_ui_test_step_t& step)
	{
		auto* p_primitive = zircon_ui_test_csg_primitive_at(
			ctx, static_cast<KUN_KOTEK uint32_t>(step.m_params[0]));

		if (p_primitive && static_cast<KUN_KOTEK uint32_t>(
				p_primitive->get_primitive_type()) ==
			static_cast<KUN_KOTEK uint32_t>(step.m_params[1]))
		{
			return true;
		}

		KOTEK_MESSAGE("[ui-test]:     CSG primitive type mismatch at index {}",
			step.m_params[0]);
		return false;
	}

	bool probe_assert_csg_primitive_subtractive(
		zircon_ui_test_context_t& ctx, const zircon_ui_test_step_t& step)
	{
		auto* p_primitive = zircon_ui_test_csg_primitive_at(
			ctx, static_cast<KUN_KOTEK uint32_t>(step.m_params[0]));
		const bool expected = step.m_params[1] != 0;

		if (p_primitive && p_primitive->is_subtractive() == expected)
			return true;

		KOTEK_MESSAGE("[ui-test]:     CSG subtractive mismatch at index {}",
			step.m_params[0]);
		return false;
	}

	bool probe_capture_csg_primitive_id(
		zircon_ui_test_context_t& ctx, const zircon_ui_test_step_t& step)
	{
		zircon_component_csg* p_compound =
			zircon_ui_test_selected_csg_compound(ctx);
		const KUN_KOTEK uint32_t index =
			static_cast<KUN_KOTEK uint32_t>(step.m_params[0]);

		if (!p_compound || index >= p_compound->get_primitive_count())
			return false;

		ctx.scratch[step.m_params[1]] =
			p_compound->get_primitive_entities()[index].id;
		return true;
	}

	bool probe_assert_csg_custom_brush_volume(
		zircon_ui_test_context_t& ctx, const zircon_ui_test_step_t& step)
	{
		auto* p_primitive = zircon_ui_test_csg_primitive_at(
			ctx, static_cast<KUN_KOTEK uint32_t>(step.m_params[2]));
		const bool expect_custom = step.m_params[1] != 0;

		if (p_primitive && p_primitive->use_custom_brush() == expect_custom)
		{
			if (!expect_custom)
				return true;

			const double expected = static_cast<double>(step.m_params[0]) / 1000.0;
			const double actual = KUN_KOTEK KUN_KTK fabs(
				zircon_csg_brush_signed_volume(p_primitive->get_custom_brush()));

			if (KUN_KOTEK KUN_KTK fabs(actual - expected) <= 0.01)
				return true;

			KOTEK_MESSAGE_WARNING(
				"[ui-test]: custom brush volume {}, expected {}", actual, expected);
			return false;
		}

		KOTEK_MESSAGE_WARNING(
			"[ui-test]: custom brush enabled {}, expected {}",
			p_primitive ? p_primitive->use_custom_brush() : false, expect_custom);
		return false;
	}

	// Test-only operation setup; the following steps still exercise the real
	// Apply button, command, ECS result and editor undo/redo menus.
	bool probe_configure_hollow_wall(
		zircon_ui_test_context_t& ctx, const zircon_ui_test_step_t& step)
	{
		if (!ctx.p_ui_state || step.m_params[0] <= 0)
			return false;
		auto& state = ctx.p_ui_state->get_modelling_state();
		state.m_operation_distance =
			static_cast<float>(step.m_params[0]) / 1000.0f;
		state.m_is_snap_enabled = false;
		return true;
	}

	bool probe_assert_modelling_state(
		zircon_ui_test_context_t& ctx, const zircon_ui_test_step_t& step)
	{
		if (!ctx.p_ui_state)
			return false;

		const auto& state = ctx.p_ui_state->get_modelling_state();
		KUN_KOTEK int32_t actual = -1;

		switch (step.m_params[0])
		{
		case 0: actual = state.m_viewport_layout; break;
		case 1: actual = state.m_active_viewport; break;
		case 2: actual = state.m_is_snap_enabled; break;
		case 3: actual = state.m_is_grid_visible; break;
		case 4: actual = state.m_regime; break;
		case 5: actual = state.m_selection_mode; break;
		case 6: actual = state.m_active_operation; break;
		case 7: actual = state.m_is_clip_active; break;
		default: return false;
		}

		if (actual == step.m_params[1])
			return true;

		KOTEK_MESSAGE_WARNING("[ui-test]: modelling state {} = {}, expected {}",
			step.m_params[0], actual, step.m_params[1]);
		return false;
	}

	bool probe_assert_bgfx_gpu_stats_available(
		zircon_ui_test_context_t& ctx, const zircon_ui_test_step_t& step)
	{
		(void)step;

		zircon_editor_gpu_stats_t stats{};
		if (ctx.p_renderer_bgfx &&
			ctx.p_renderer_bgfx->get_editor_gpu_stats(stats) &&
			stats.m_program_count > 0 && stats.m_shader_count > 0 &&
			stats.m_vertex_buffer_count > 0 &&
			stats.m_dynamic_vertex_buffer_count > 0 &&
			stats.m_dynamic_index_buffer_count > 0)
		{
			return true;
		}

		KOTEK_MESSAGE_WARNING(
			"[ui-test]: bgfx GPU memory counters are unavailable or empty");
		return false;
	}

	bool probe_assert_window_shown(zircon_ui_test_context_t& ctx,
		const zircon_ui_test_step_t& step)
	{
		if (ctx.p_session == nullptr)
		{
			return false;
		}

		const bool expected = step.m_params[1] != 0;

		const KUN_KOTEK uint8_t element_count =
			ctx.p_session->get_imgui_ui_element_count();

		for (KUN_KOTEK uint8_t i = 0; i < element_count; ++i)
		{
			const KUN_KOTEK KUN_CORE ktkISDKUIElement* p_element =
				ctx.p_session->get_imgui_ui_element_at(i);

			if (p_element && p_element->Get_ID() == step.m_params[0])
			{
				const bool is_shown = p_element->Is_Shown();

				if (is_shown != expected)
				{
					KOTEK_MESSAGE(
						"[ui-test]:     window id {} shown={}, expected {}",
						step.m_params[0], is_shown, expected);
				}

				return is_shown == expected;
			}
		}

		KOTEK_MESSAGE("[ui-test]:     window id {} is not registered in "
					  "the session's ui elements",
			step.m_params[0]);
		return false;
	}

	bool probe_capture_sdk_feature(zircon_ui_test_context_t& ctx,
		const zircon_ui_test_step_t& step)
	{
		if (ctx.p_config == nullptr)
		{
			return false;
		}

		ctx.scratch[step.m_params[1]] =
			ctx.p_config->is_feature_enabled(
				static_cast<eZirconSDKFeatures>(step.m_params[0]))
			? 1
			: 0;
		return true;
	}

	bool probe_assert_sdk_feature_equals_scratch(
		zircon_ui_test_context_t& ctx, const zircon_ui_test_step_t& step)
	{
		if (ctx.p_config == nullptr)
		{
			return false;
		}

		const KUN_KOTEK uint64_t current =
			ctx.p_config->is_feature_enabled(
				static_cast<eZirconSDKFeatures>(step.m_params[0]))
				? 1
				: 0;
		const KUN_KOTEK uint64_t captured = ctx.scratch[step.m_params[1]];

		if (current != captured)
		{
			KOTEK_MESSAGE("[ui-test]:     sdk feature bit {} is {}, the "
						  "captured value was {}",
				step.m_params[0], current, captured);
		}

		return current == captured;
	}

	bool probe_assert_sdk_feature_flipped_scratch(
		zircon_ui_test_context_t& ctx, const zircon_ui_test_step_t& step)
	{
		if (ctx.p_config == nullptr)
		{
			return false;
		}

		const KUN_KOTEK uint64_t current =
			ctx.p_config->is_feature_enabled(
				static_cast<eZirconSDKFeatures>(step.m_params[0]))
				? 1
				: 0;
		const KUN_KOTEK uint64_t captured = ctx.scratch[step.m_params[1]];

		if (current == captured)
		{
			KOTEK_MESSAGE("[ui-test]:     sdk feature bit {} did not flip "
						  "(still {})",
				step.m_params[0], current);
		}

		return current != captured;
	}

	bool probe_assert_popup_open(zircon_ui_test_context_t& ctx,
		const zircon_ui_test_step_t& step)
	{
		if (ctx.p_imgui_wrapper == nullptr)
		{
			return false;
		}

		const bool expected = step.m_params[0] != 0;
		const bool is_open = ctx.p_imgui_wrapper->IsPopupOpen("",
			ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);

		if (is_open != expected)
		{
			KOTEK_MESSAGE(
				"[ui-test]:     popup open={}, expected {}", is_open,
				expected);
		}

		return is_open == expected;
	}

	/// shared renderer reach for the pass-set probes; uint8_t(-1) when the
	/// session's graph is absent (the probe fails loudly)
	KUN_KOTEK uint8_t probe_graph_id(
		const zircon_ui_test_context_t& ctx, bool is_game_session)
	{
		if (ctx.p_renderer_bgfx == nullptr)
			return KUN_KOTEK uint8_t(-1);

		const KUN_KOTEK uint8_t render_graph_id =
			ctx.p_renderer_bgfx->get_render_graph_id_for_session_kind(
				is_game_session);

		return render_graph_id < ctx.p_renderer_bgfx->get_render_graph_count()
			? render_graph_id
			: KUN_KOTEK uint8_t(-1);
	}

	bool probe_assert_pass_enabled(zircon_ui_test_context_t& ctx,
		const zircon_ui_test_step_t& step)
	{
		const KUN_KOTEK uint8_t graph_id =
			probe_graph_id(ctx, step.m_params[0] != 0);

		if (graph_id == KUN_KOTEK uint8_t(-1))
		{
			KOTEK_MESSAGE("[ui-test]:     no render graph for the pass "
						  "probe ('{}')",
				step.p_target_label);
			return false;
		}

		const bool expected = step.m_params[1] != 0;
		const KUN_KOTEK uint8_t pass_count =
			ctx.p_renderer_bgfx->get_render_graph_pass_count(graph_id);

		for (KUN_KOTEK uint8_t i = 0; i < pass_count; ++i)
		{
			const char* p_name =
				ctx.p_renderer_bgfx->get_render_graph_pass_name(graph_id, i);

			if (p_name && KUN_KOTEK KUN_KTK strcmp(p_name, step.p_target_label) == 0)
			{
				const bool is_enabled =
					ctx.p_renderer_bgfx->is_render_graph_pass_enabled(graph_id, i);

				if (is_enabled != expected)
				{
					KOTEK_MESSAGE("[ui-test]:     pass '{}' enabled={}, "
								  "expected {}",
						step.p_target_label, is_enabled, expected);
				}

				return is_enabled == expected;
			}
		}

		KOTEK_MESSAGE(
			"[ui-test]:     pass '{}' is not in the session's live set",
			step.p_target_label);
		return false;
	}

	bool probe_configure_sokol_box(zircon_ui_test_context_t& ctx,
		const zircon_ui_test_step_t& step)
	{
		(void)step;
		if (!ctx.p_factory || !ctx.p_world || !ctx.p_ui_state)
			return false;
		const KUN_KOTEK entity_t entity = ctx.p_ui_state->get_selected_entity();
		auto* p_geometry = static_cast<zircon_component_geometry*>(
			ctx.p_factory->get_component_by_enum(ctx.p_world->get_ecs_context(),
				entity, eZirconComponentType::kzircon_component_geometry));
		const bool has_transform = ctx.p_factory->has_component(
			ctx.p_world->get_ecs_context(), entity,
			eZirconComponentType::kzircon_component_transform);
		if (!p_geometry || !has_transform)
		{
			KOTEK_MESSAGE("[ui-test]:     box fixture lacks geometry ({}) or transform ({})",
				p_geometry != nullptr, has_transform);
			return false;
		}
		// Component-field editing is Z34; until that UI is restored, set the
		// procedural shape explicitly after exercising the component-add flow.
		p_geometry->set_geometry_type(KUN_KOTEK KUN_CORE eStaticGeometryType::kBox);
		return p_geometry->get_geometry_type() ==
			KUN_KOTEK KUN_CORE eStaticGeometryType::kBox;
	}

	bool probe_set_window_collapsed(zircon_ui_test_context_t& ctx,
		const zircon_ui_test_step_t& step)
	{
		if (!ctx.p_imgui_wrapper || !step.p_target_label)
			return false;
		ctx.p_imgui_wrapper->SetWindowCollapsed(
			step.p_target_label, step.m_params[1] != 0);
		return true;
	}

	KUN_KOTEK uint32_t probe_sokol_model_draw_count(
		const zircon_ui_test_context_t& ctx, bool this_frame)
	{
#if defined(KOTEK_USE_RENDER_SOKOL)
		auto* p_device = static_cast<KUN_KOTEK KUN_RENDER sokol::ktkRenderDevice*>(
			ctx.p_main_manager ? ctx.p_main_manager->getRenderDevice() : nullptr);
		if (!p_device)
			return 0;
		return this_frame ? p_device->Get_Model_DrawCountThisFrame()
			: p_device->Get_Model_DrawCount();
#else
		(void)ctx;
		(void)this_frame;
		return 0;
#endif
	}

	bool probe_capture_sokol_model_draw_count(zircon_ui_test_context_t& ctx,
		const zircon_ui_test_step_t& step)
	{
		ctx.scratch[step.m_params[0]] =
			probe_sokol_model_draw_count(ctx, step.m_params[1] != 0);
		return true;
	}

	bool probe_assert_sokol_model_drawn(zircon_ui_test_context_t& ctx,
		const zircon_ui_test_step_t& step)
	{
#if defined(KOTEK_USE_RENDER_SOKOL)
		const bool this_frame = step.m_params[0] != 0;
		const KUN_KOTEK uint32_t draw_count =
			probe_sokol_model_draw_count(ctx, this_frame);
		const bool matches = this_frame
			? draw_count == static_cast<KUN_KOTEK uint32_t>(step.m_params[1])
			: (draw_count > 0) == (step.m_params[1] != 0);
		if (!matches)
		{
			KOTEK_MESSAGE("[ui-test]:     Sokol model draw count {}{}, expected {}",
				draw_count, this_frame ? " this frame" : " total", step.m_params[1]);
			return false;
		}
		return true;
#else
		(void)ctx;
		(void)step;
		return true;
#endif
	}

	bool probe_assert_sokol_aux_drawn(zircon_ui_test_context_t& ctx,
		const zircon_ui_test_step_t& step)
	{
#if defined(KOTEK_USE_RENDER_SOKOL)
		auto* p_device = static_cast<KUN_KOTEK KUN_RENDER sokol::ktkRenderDevice*>(
			ctx.p_main_manager ? ctx.p_main_manager->getRenderDevice() : nullptr);
		if (!p_device)
			return false;
		const bool is_csg = step.m_params[0] == 1;
		const bool is_gizmo = step.m_params[0] == 2;
		if (!is_csg && !is_gizmo)
			return false;
		const KUN_KOTEK uint32_t actual = is_csg
			? p_device->Get_Csg_DrawCountThisFrame()
			: p_device->Get_Gizmo_DrawCountThisFrame();
		if (actual != static_cast<KUN_KOTEK uint32_t>(step.m_params[1]))
		{
			KOTEK_MESSAGE("[ui-test]:     Sokol {} draw count {}, expected {}",
				is_csg ? "CSG" : "gizmo", actual, step.m_params[1]);
			return false;
		}
		if (is_gizmo && step.m_params[1] == 7)
			KOTEK_MESSAGE("[ui-test]: Sokol editor box and gizmo verified");
		if (is_csg)
			KOTEK_MESSAGE("[ui-test]: Sokol CSG pool verified");
		return true;
#else
		(void)ctx;
		(void)step;
		return true;
#endif
	}

	bool probe_assert_sokol_model_draw_increased(zircon_ui_test_context_t& ctx,
		const zircon_ui_test_step_t& step)
	{
#if defined(KOTEK_USE_RENDER_SOKOL)
		const KUN_KOTEK uint32_t current = probe_sokol_model_draw_count(ctx, false);
		const KUN_KOTEK uint32_t captured =
			static_cast<KUN_KOTEK uint32_t>(ctx.scratch[step.m_params[0]]);
		if (current <= captured)
		{
			KOTEK_MESSAGE("[ui-test]:     game model draws did not increase ({} -> {})",
				captured, current);
			return false;
		}
		return true;
#else
		(void)ctx;
		(void)step;
		return true;
#endif
	}

	bool probe_stop_game_simulation(zircon_ui_test_context_t& ctx,
		const zircon_ui_test_step_t& step)
	{
		(void)step;
		auto* p_game_manager =
			ctx.p_main_manager ? ctx.p_main_manager->GetGameManager() : nullptr;
		auto* p_console = p_game_manager ? p_game_manager->GetConsole() : nullptr;
		if (!p_console || !ctx.p_ui_state)
			return false;

		p_console->Execute_Command(static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
			eZirconConsoleCommands::sdk_stopsimulate));
		return !ctx.p_ui_state->is_simulation_active();
	}

	bool probe_assert_pass_in_set(zircon_ui_test_context_t& ctx,
		const zircon_ui_test_step_t& step)
	{
		const KUN_KOTEK uint8_t graph_id =
			probe_graph_id(ctx, step.m_params[0] != 0);

		if (graph_id == KUN_KOTEK uint8_t(-1))
			return false;

		const bool expected = step.m_params[1] != 0;
		bool is_present = false;
		const KUN_KOTEK uint8_t pass_count =
			ctx.p_renderer_bgfx->get_render_graph_pass_count(graph_id);

		for (KUN_KOTEK uint8_t i = 0; i < pass_count; ++i)
		{
			const char* p_name =
				ctx.p_renderer_bgfx->get_render_graph_pass_name(graph_id, i);

			if (p_name && KUN_KOTEK KUN_KTK strcmp(p_name, step.p_target_label) == 0)
			{
				is_present = true;
				break;
			}
		}

		if (is_present != expected)
		{
			KOTEK_MESSAGE(
				"[ui-test]:     pass '{}' in-set={}, expected {}",
				step.p_target_label, is_present, expected);
		}

		return is_present == expected;
	}

	bool probe_assert_pass_index(zircon_ui_test_context_t& ctx,
		const zircon_ui_test_step_t& step)
	{
		const KUN_KOTEK uint8_t graph_id =
			probe_graph_id(ctx, step.m_params[0] != 0);

		if (graph_id == KUN_KOTEK uint8_t(-1))
			return false;

		const auto index = static_cast<KUN_KOTEK uint8_t>(step.m_params[1]);
		const KUN_KOTEK uint8_t pass_count =
			ctx.p_renderer_bgfx->get_render_graph_pass_count(graph_id);

		if (index >= pass_count)
		{
			KOTEK_MESSAGE("[ui-test]:     pass index {} out of the live "
						  "set ({} passes)",
				step.m_params[1], pass_count);
			return false;
		}

		const char* p_name =
			ctx.p_renderer_bgfx->get_render_graph_pass_name(graph_id, index);
		const bool matches =
			p_name && KUN_KOTEK KUN_KTK strcmp(p_name, step.p_target_label) == 0;

		if (matches == false)
		{
			KOTEK_MESSAGE("[ui-test]:     pass at index {} is '{}', "
						  "expected '{}'",
				step.m_params[1], p_name ? p_name : "<invalid>",
				step.p_target_label);
		}

		return matches;
	}

	bool probe_assert_component_on_scratch_entity(
		zircon_ui_test_context_t& ctx, const zircon_ui_test_step_t& step)
	{
		const bool expected = step.m_params[2] != 0;

		const bool has = probe_entity_has_component(ctx,
			ctx.scratch[step.m_params[0]],
			static_cast<eZirconComponentType>(step.m_params[1]));

		if (has != expected)
		{
			KOTEK_MESSAGE("[ui-test]:     entity {} has component {} = {}, "
						  "expected {}",
				ctx.scratch[step.m_params[0]], step.m_params[1], has,
				expected);
		}

		return has == expected;
	}

	bool probe_assert_config_file_contains(zircon_ui_test_context_t& ctx,
		const zircon_ui_test_step_t& step)
	{
		if (ctx.p_main_manager == nullptr ||
			ctx.p_main_manager->GetFileSystem() == nullptr)
		{
			return false;
		}

		ktk_filesystem_path path_to_file;
		KUN_KOTEK KUN_CORE path_for(ctx.p_main_manager->GetFileSystem(),
			KUN_KOTEK KUN_CORE eFolderIndex::kFolderIndex_DataUser,
			kZirconConfig_FileName, path_to_file);

		KUN_KOTEK array_t<KUN_KOTEK uint8_t,
			ZIRCON_DEF_UI_TEST_CONFIG_BACKUP_CAPACITY>
			content{};

		KUN_KOTEK size_t content_size = 0;

		if (KUN_KOTEK KUN_CORE read_file(ctx.p_main_manager->GetFileSystem(),
				path_to_file, content.data(), content.size(),
				content_size) == false)
		{
			KOTEK_MESSAGE(
				"[ui-test]:     could not read '{}' for the assertion",
				kZirconConfig_FileName);
			return false;
		}

		// read_file writes a terminator when the buffer has room (the B0
		// contract) — the file is ~600 B against a 4 KB buffer; clamp the
		// tail regardless so strstr never runs off
		content[content.size() - 1] = 0;

		const char* p_expected = step.p_target_label;
#if defined(KOTEK_USE_JSON_SHORT_KEYS)
		KUN_KOTEK static_cstring_t<96> encoded_expected{};
		const char long_key[] = "\"show_pass_manager_on_start\":";
		if (p_expected && KUN_KOTEK KUN_KTK strncmp(
				p_expected, long_key, sizeof(long_key) - 1) == 0)
		{
			const auto encoded = KUN_KOTEK KUN_CORE json_key_encode(
				"show_pass_manager_on_start");
			KUN_KOTEK KUN_KTK sprintf(encoded_expected.data(),
				encoded_expected.capacity(), "\"%s\":%s", encoded.c_str(),
				p_expected + sizeof(long_key) - 1);
			p_expected = encoded_expected.data();
		}
#endif

		const bool contains =
			KUN_KOTEK KUN_KTK strstr(reinterpret_cast<const char*>(content.data()),
				p_expected) != nullptr;

		if (contains == false)
		{
			KOTEK_MESSAGE("[ui-test]:     '{}' does not contain '{}'",
				kZirconConfig_FileName, p_expected);
		}

		return contains;
	}

	bool probe_assert_config_file_matches_backup(
		zircon_ui_test_context_t& ctx, const zircon_ui_test_step_t& step)
	{
		(void)step;

		if (ctx.p_main_manager == nullptr ||
			ctx.p_main_manager->GetFileSystem() == nullptr ||
			ctx.p_config_backup == nullptr || ctx.m_config_backup_size == 0)
		{
			return false;
		}

		ktk_filesystem_path path_to_file;
		KUN_KOTEK KUN_CORE path_for(ctx.p_main_manager->GetFileSystem(),
			KUN_KOTEK KUN_CORE eFolderIndex::kFolderIndex_DataUser,
			kZirconConfig_FileName, path_to_file);

		KUN_KOTEK array_t<KUN_KOTEK uint8_t,
			ZIRCON_DEF_UI_TEST_CONFIG_BACKUP_CAPACITY>
			current{};

		KUN_KOTEK size_t current_size = 0;

		if (KUN_KOTEK KUN_CORE read_file(ctx.p_main_manager->GetFileSystem(),
				path_to_file, current.data(), current.size(),
				current_size) == false)
		{
			return false;
		}

		const bool matches =
			current_size == ctx.m_config_backup_size &&
			KUN_KOTEK KUN_KTK memcmp(current.data(), ctx.p_config_backup,
				ctx.m_config_backup_size) == 0;

		if (matches == false)
		{
			KOTEK_MESSAGE("[ui-test]:     '{}' drifted from the "
						  "activation-time backup ({} vs {} bytes)",
				kZirconConfig_FileName, current_size,
				ctx.m_config_backup_size);
		}

		return matches;
	}

	bool probe_assert_history_rows_match_pool(
		zircon_ui_test_context_t& ctx, const zircon_ui_test_step_t& step)
	{
		(void)step;

		if (ctx.p_history == nullptr || ctx.p_widgets == nullptr)
		{
			return false;
		}

		KUN_KOTEK uint32_t pool_live = 0;

		for (KUN_KOTEK uint8_t i = 0;
		     i < zircon_DEF_STREAMING_COMMAND_STORAGE_SIZE; ++i)
		{
			if (ctx.p_history->get_command_at_slot(i) != nullptr)
			{
				++pool_live;
			}
		}

		const KUN_KOTEK uint32_t rows =
			ctx.p_widgets->count_fresh_with_prefix(
				zircon_ui_test_window_names::kHistoryCommandLog, "row:");

		if (rows != pool_live)
		{
			KOTEK_MESSAGE("[ui-test]:     the history window shows {} "
						  "rows, the live pool holds {} commands",
				rows, pool_live);
		}

		return rows == pool_live;
	}

	// ---- the step tables ----

	using zircon_ui_test_window_names::kComponentInspector;
	using zircon_ui_test_window_names::kEntityList;
	using zircon_ui_test_window_names::kHistoryCommandLog;
	using zircon_ui_test_window_names::kRenderPasses;
	using zircon_ui_test_window_names::kSettings;
	using zircon_ui_test_window_names::kTopBar;

	// opens the View menu through the real menu-bar click, proves the
	// popup reached imgui, then proves ESC dismisses exactly the popup
	// (the Z19 arbiter's popup consumer) and nothing else
	const zircon_ui_test_step_t _kSteps_menu_view[] = {
		st_click(0, kTopBar, _kTopBarMenuView,
			"click the View menu in the main menu bar"),
		st_wait(4, kTopBar, _kTopBarMenuShowWindowsAll, 0,
			"the View menu popup opened"),
		st_probe(5, &probe_assert_popup_open,
			"the View menu is an open imgui popup", 1),
		st_key(6, _kKeyCode_Escape, "press ESC over the open menu"),
		st_probe(9, &probe_assert_popup_open,
			"ESC closed the menu popup (the arbiter's popup consumer)", 0),
	};

	/// one View > Show windows All > <window> toggle trip: open the menu,
	/// hover the submenu (opens it), click the window's item, assert the
	/// engine-side visibility flag (the menu item Pushes the
	/// ShowWindow/HideWindow console command — flushed at the next loop
	/// top). The trailing ESC + popup probe make each trip self-contained:
	/// a failed trip can leave the menu open, and the next trip's click on
	/// an already-open View would CLOSE it instead (imgui toggles), so the
	/// cleanup is part of the contract
	#define ZIRCON_UI_TEST_STEPS_VIEW_TOGGLE(window_literal, window_id_enum, \
		expected_after)                                                      \
	st_click(0, kTopBar, _kTopBarMenuView, "open the View menu"),           \
		st_wait(4, kTopBar, _kTopBarMenuShowWindowsAll, 0,                  \
			"the View menu popup opened"),                                  \
		st_hover(5, kTopBar, _kTopBarMenuShowWindowsAll,                    \
			"hover 'Show windows All' — the submenu opens"),                \
		st_wait(6, kTopBar, window_literal "##ViewImGui", 120,              \
			"the submenu item for " window_literal " appeared"),            \
		st_click(7, kTopBar, window_literal "##ViewImGui",                  \
			"click the " window_literal " show-toggle"),                    \
		st_probe(13, &probe_assert_window_shown,                            \
			"the window's Is_Shown flipped to " #expected_after,            \
			static_cast<KUN_KOTEK int32_t>(window_id_enum), expected_after),   \
		st_key(14, _kKeyCode_Escape, "close any leftover popup"),           \
		st_probe(15, &probe_assert_popup_open,                              \
			"no popup is left open", 0)

	const zircon_ui_test_step_t _kSteps_view_show_object_list[] = {
		st_probe(0, &probe_assert_window_shown,
			"the Entity List starts hidden (the ctor default)",
			static_cast<KUN_KOTEK int32_t>(eZirconWindowIDs::kWindow_SDK_ObjectList),
			0),
		ZIRCON_UI_TEST_STEPS_VIEW_TOGGLE("kWindow_SDK_ObjectList",
			eZirconWindowIDs::kWindow_SDK_ObjectList, 1),
	};

	const zircon_ui_test_step_t _kSteps_view_show_inspector[] = {
		st_probe(0, &probe_assert_window_shown,
			"the Component Inspector starts hidden",
			static_cast<KUN_KOTEK int32_t>(
				eZirconWindowIDs::kWindow_SDK_ComponentInspector),
			0),
		ZIRCON_UI_TEST_STEPS_VIEW_TOGGLE("kWindow_SDK_ComponentInspector",
			eZirconWindowIDs::kWindow_SDK_ComponentInspector, 1),
	};

	const zircon_ui_test_step_t _kSteps_view_show_history[] = {
		st_probe(0, &probe_assert_window_shown,
			"the History Command Log starts hidden",
			static_cast<KUN_KOTEK int32_t>(
				eZirconWindowIDs::kWindow_SDK_HistoryCommandLog),
			0),
		ZIRCON_UI_TEST_STEPS_VIEW_TOGGLE("kWindow_SDK_HistoryCommandLog",
			eZirconWindowIDs::kWindow_SDK_HistoryCommandLog, 1),
	};

	const zircon_ui_test_step_t _kSteps_view_show_settings[] = {
		st_probe(0, &probe_assert_window_shown,
			"the Settings window starts hidden",
			static_cast<KUN_KOTEK int32_t>(eZirconWindowIDs::kWindow_SDK_Settings),
			0),
		ZIRCON_UI_TEST_STEPS_VIEW_TOGGLE(
			"kWindow_SDK_Settings", eZirconWindowIDs::kWindow_SDK_Settings, 1),
	};

	const zircon_ui_test_step_t _kSteps_view_show_log[] = {
		ZIRCON_UI_TEST_STEPS_VIEW_TOGGLE(
			"kWindow_SDK_Log", eZirconWindowIDs::kWindow_SDK_Log, 1),
	};

	const zircon_ui_test_step_t _kSteps_view_show_render_stats[] = {
		ZIRCON_UI_TEST_STEPS_VIEW_TOGGLE(
			"kWindow_SDK_RenderStats", eZirconWindowIDs::kWindow_SDK_RenderStats,
			1),
	};

	const zircon_ui_test_step_t _kSteps_view_show_debug_input[] = {
		ZIRCON_UI_TEST_STEPS_VIEW_TOGGLE(
			"kWindow_SDK_DebugInput", eZirconWindowIDs::kWindow_SDK_DebugInput,
			1),
	};

	const zircon_ui_test_step_t _kSteps_view_show_prefab[] = {
		ZIRCON_UI_TEST_STEPS_VIEW_TOGGLE(
			"kWindow_SDK_Prefab", eZirconWindowIDs::kWindow_SDK_Prefab, 1),
	};

	// the Render Passes window auto-opens on start (the
	// show_pass_manager_on_start wizard) — its toggle test drives the
	// full hide-then-show cycle through the same View menu and leaves it
	// shown for the structural tests
	const zircon_ui_test_step_t _kSteps_view_toggle_render_passes[] = {
		st_probe(0, &probe_assert_window_shown,
			"the Render Passes window auto-opened on start",
			static_cast<KUN_KOTEK int32_t>(
				eZirconWindowIDs::kWindow_SDK_RenderPasses),
			1),
		ZIRCON_UI_TEST_STEPS_VIEW_TOGGLE("kWindow_SDK_RenderPasses",
			eZirconWindowIDs::kWindow_SDK_RenderPasses, 0),
		ZIRCON_UI_TEST_STEPS_VIEW_TOGGLE("kWindow_SDK_RenderPasses",
			eZirconWindowIDs::kWindow_SDK_RenderPasses, 1),
	};

	const zircon_ui_test_step_t _kSteps_entity_create[] = {
		st_focus(0, kEntityList, "raise the Entity List"),
		st_probe(1, &probe_capture_entity_count,
			"capture the entity count before the click", 0),
		st_probe(1, &probe_capture_journal_total,
			"capture the journal node count before the click", 1),
		st_click(2, kEntityList, "Add", "click 'Add' (create entity)"),
		st_probe(8, &probe_assert_entity_count_delta,
			"the world gained exactly one entity", 0, 1),
		st_probe(8, &probe_assert_journal_delta,
			"the journal gained exactly one node (the create is journaled)",
			1, 1),
		st_probe(8, &probe_capture_max_entity_id,
			"capture the created entity's id", 2),
	};

	const zircon_ui_test_step_t _kSteps_entity_select[] = {
		st_focus(0, kEntityList, "raise the Entity List"),
		st_probe(1, &probe_capture_max_entity_id,
			"re-capture the created entity's id (scratch is per-test)", 2),
		st_wait_fmt(2, kEntityList, "row:%u", 0, 2,
			"the created entity's row is listed"),
		st_click_fmt(3, kEntityList, "row:%u", 2,
			"click the entity's row (select it)"),
		st_probe(9, &probe_assert_selection_equals_scratch,
			"the selection contract: ui_state holds the clicked entity", 2),
	};

	const zircon_ui_test_step_t _kSteps_inspector_add_component[] = {
		st_focus(0, kEntityList, "raise the Entity List"),
		st_probe(1, &probe_capture_max_entity_id,
			"re-capture the created entity's id (the modal test's ESC "
			"cleared the selection — re-select)",
			2),
		st_wait_fmt(2, kEntityList, "row:%u", 0, 2,
			"the entity's row is listed"),
		st_click_fmt(3, kEntityList, "row:%u", 2,
			"re-select the entity"),
		st_probe(9, &probe_assert_selection_equals_scratch,
			"the entity is selected", 2),
		st_focus(10, kComponentInspector, "raise the Component Inspector"),
		st_probe(11, &probe_capture_journal_total,
			"capture the journal node count", 1),
		st_click(12, kComponentInspector, "Add Component",
			"open the 'Add Component' combo"),
		st_wait(16, kComponentInspector,
			"comboitem:zircon_component_geometry", 120,
			"the combo opened with the component list"),
		st_click(17, kComponentInspector,
			"comboitem:zircon_component_geometry",
			"pick 'zircon_component_geometry' from the combo"),
		// the button press must land AFTER the item's Selectable fired
		// and the popup closed — a press while the popup is still open is
		// swallowed by the popup-close (the bring-up lesson)
		st_click(22, kComponentInspector, "Add component",
			"click 'Add component' (the journaled add through the console)"),
		st_probe(28, &probe_assert_component_on_scratch_entity,
			"the selected entity gained the geometry component", 2,
			static_cast<KUN_KOTEK int32_t>(
				eZirconComponentType::kzircon_component_geometry),
			1),
		st_probe(28, &probe_assert_journal_delta,
			"the journal gained exactly one node", 1, 1),
	};

	// the failed-add modal path: 'transform' is combo item 2 — always
	// visible without scrolling (the combo clips items beyond 8; the
	// clipped ones are tracked-but-unclickable, the deep-item lesson).
	// Its guard needs the entity to have NO geometry/camera/sdk_camera —
	// the entity is fresh at this point (the modal test runs BEFORE the
	// add test), so the modal opens. Then ESC dismisses it (the arbiter's
	// popup consumer, priority 20) while the SELECTION (50) survives, and
	// the second ESC clears the selection
	const zircon_ui_test_step_t _kSteps_inspector_modal_esc[] = {
		st_focus(0, kComponentInspector, "raise the Component Inspector"),
		st_probe(1, &probe_capture_max_entity_id,
			"re-capture the created entity's id", 2),
		st_click(2, kComponentInspector, "Add Component",
			"open the 'Add Component' combo"),
		st_wait(6, kComponentInspector,
			"comboitem:zircon_component_transform", 120,
			"the combo opened"),
		st_click(7, kComponentInspector,
			"comboitem:zircon_component_transform",
			"pick 'zircon_component_transform'"),
		st_click(12, kComponentInspector, "Add component",
			"click 'Add component' — the add is blocked, the modal opens"),
		st_probe(18, &probe_assert_popup_open,
			"the failed-add modal is open", 1),
		st_key(19, _kKeyCode_Escape, "ESC #1 — the modal"),
		st_probe(22, &probe_assert_popup_open, "ESC dismissed the modal", 0),
		st_probe(22, &probe_assert_selection_equals_scratch,
			"the selection survived (the popup beats the selection in the "
			"arbiter's priority order)",
			2),
		st_key(23, _kKeyCode_Escape, "ESC #2 — the selection"),
		st_probe(26, &probe_assert_selection_invalid,
			"the second ESC cleared the entity selection"),
	};

	const zircon_ui_test_step_t _kSteps_inspector_delete_component[] = {
		st_focus(0, kComponentInspector, "raise the Component Inspector"),
		st_probe(1, &probe_capture_max_entity_id,
			"re-capture the created entity's id", 2),
		st_probe(1, &probe_capture_journal_total,
			"capture the journal node count", 1),
		st_click(2, kComponentInspector, "Add Component",
			"open the combo to re-select 'geometry' as the list-box item"),
		st_wait(6, kComponentInspector,
			"comboitem:zircon_component_geometry", 120, "the combo opened"),
		st_click(7, kComponentInspector,
			"comboitem:zircon_component_geometry",
			"pick 'zircon_component_geometry'"),
		st_wait(12, kComponentInspector, "Delete component from list box", 60,
			"the delete button is drawn"),
		st_click(13, kComponentInspector, "Delete component from list box",
			"click 'Delete component from list box'"),
		st_probe(19, &probe_assert_component_on_scratch_entity,
			"the entity lost the geometry component", 2,
			static_cast<KUN_KOTEK int32_t>(
				eZirconComponentType::kzircon_component_geometry),
			0),
		st_probe(19, &probe_assert_journal_delta,
			"the journal gained exactly one node", 1, 1),
	};

	const zircon_ui_test_step_t _kSteps_entity_delete[] = {
		st_focus(0, kEntityList, "raise the Entity List"),
		st_probe(1, &probe_capture_entity_count, "capture the entity count",
			0),
		st_probe(1, &probe_capture_journal_total,
			"capture the journal node count", 1),
		st_probe(1, &probe_capture_max_entity_id,
			"re-capture the created entity's id", 2),
		st_wait_fmt(2, kEntityList, "row:%u", 0, 2,
			"the entity's row is listed"),
		st_click_fmt(3, kEntityList, "row:%u", 2,
			"re-select the entity (the modal test's ESC cleared the "
			"selection)"),
		st_probe(9, &probe_assert_selection_equals_scratch,
			"the entity is selected", 2),
		st_click(10, kEntityList, "Delete",
			"click 'Delete' (delete the selected entity)"),
		st_probe(16, &probe_assert_entity_count_delta,
			"the world lost exactly one entity", 0, -1),
		st_probe(16, &probe_assert_journal_delta,
			"the journal gained exactly one node", 1, 1),
		st_probe(16, &probe_assert_selection_invalid,
			"the selection was cleared with the entity (Z19's rule)"),
	};

	// Edit > Undo / Edit > Redo through the top bar (Push_Command +
	// flush): undo revives the deleted entity, redo deletes it again, and
	// neither appends to the journal (the cursor moves, the node count
	// stands)
	const zircon_ui_test_step_t _kSteps_edit_undo_redo[] = {
		st_probe(0, &probe_capture_entity_count, "capture the entity count",
			0),
		st_probe(0, &probe_capture_journal_total,
			"capture the journal node count", 1),
		st_click(1, kTopBar, _kTopBarMenuEdit, "open the Edit menu"),
		st_wait(5, kTopBar, "Undo", 0, "the Edit menu popup opened"),
		st_click(6, kTopBar, "Undo", "Edit > Undo"),
		st_probe(13, &probe_assert_entity_count_delta,
			"undo revived the deleted entity", 0, 1),
		st_probe(13, &probe_assert_journal_delta,
			"undo appended nothing (the cursor moved)", 1, 0),
		st_click(14, kTopBar, _kTopBarMenuEdit, "open the Edit menu"),
		st_wait(18, kTopBar, "Redo", 0, "the Edit menu popup opened"),
		st_click(19, kTopBar, "Redo", "Edit > Redo"),
		st_probe(26, &probe_assert_entity_count_delta,
			"redo deleted the entity again", 0, 0),
		st_probe(26, &probe_assert_journal_delta, "redo appended nothing", 1,
			0),
	};

	const zircon_ui_test_step_t _kSteps_model_static_box_render[] = {
		st_focus(0, kEntityList, "create a box entity"),
		st_click(2, kEntityList, "Add", "create the box entity"),
		st_probe(8, &probe_capture_max_entity_id,
			"capture the new box entity id", 2),
		st_wait_fmt(10, kEntityList, "row:%u", 0, 2,
			"the box entity is listed"),
		st_click_fmt(11, kEntityList, "row:%u", 2,
			"select the box entity"),
		st_focus(18, kComponentInspector, "add geometry"),
		st_click(20, kComponentInspector, "Add Component",
			"open the component combo for geometry"),
		st_wait(24, kComponentInspector,
			"comboitem:zircon_component_geometry", 120,
			"the geometry item is visible"),
		st_click(25, kComponentInspector,
			"comboitem:zircon_component_geometry", "pick geometry"),
		st_click(30, kComponentInspector, "Add component",
			"commit geometry"),
		st_click(32, kComponentInspector, "Add Component",
			"open the component combo for transform"),
		st_wait(36, kComponentInspector,
			"comboitem:zircon_component_transform", 120,
			"the transform item is visible"),
		st_click(37, kComponentInspector,
			"comboitem:zircon_component_transform", "pick transform"),
		st_click(42, kComponentInspector, "Add component",
			"commit transform"),
		// The release is injected at 44 and fires at 45. Focusing another
		// window at 44 cancels that release, silently dropping the add.
		st_focus(48, kRenderPasses, "enable the editor model pass"),
		st_wait(49, kRenderPasses, _kLabelAddEditorModelStatic, 0,
			"the model pass is available"),
		st_click(50, kRenderPasses, _kLabelAddEditorModelStatic,
			"add the model pass"),
		st_wait(56, kRenderPasses, _kLabelRemoveEditorModelStatic, 180,
			"the model pass is live"),
		st_probe(60, &probe_configure_sokol_box,
			"select the procedural box geometry fixture", 0, 0),
		st_probe_l(62, &probe_set_window_collapsed, kEntityList,
			"expose the rendered box without changing the scene", 0, 1),
		st_probe(66, &probe_assert_sokol_model_drawn,
			"one perspective viewport submits one box draw", 1, 1),
		st_probe(66, &probe_assert_sokol_aux_drawn,
			"the selected entity draws seven translate handles", 2, 7),
		st_click(70, kTopBar, "view:Quad", "split the rendered box into four views"),
		st_probe(76, &probe_assert_sokol_model_drawn,
			"each quad viewport submits its own box draw", 1, 4),
		st_probe(76, &probe_assert_sokol_aux_drawn,
			"all four viewports draw their gizmo handles", 2, 28),
		st_click(80, kTopBar, "view:Single", "restore one viewport"),
		st_probe(86, &probe_assert_sokol_model_drawn,
			"single-view rendering resumes with one box draw", 1, 1),
		st_probe(86, &probe_assert_sokol_aux_drawn,
			"single-view gizmo rendering resumes with seven handles", 2, 7),
		st_probe_l(90, &probe_set_window_collapsed, kEntityList,
			"restore the Entity List layout", 0, 0),
		st_click(96, kRenderPasses, _kLabelRemoveEditorModelStatic,
			"remove the model pass (restore the default set)"),
		st_wait(102, kRenderPasses, _kLabelAddEditorModelStatic, 180,
			"the model pass is available again"),
		st_probe(108, &probe_capture_sokol_model_draw_count,
			"capture draws before entering the game session", 4, 0),
		st_click(110, kTopBar, "Play", "compile and play the box scene"),
		st_probe(116, &probe_stop_game_simulation,
			"return to the editor after real game frames", 0, 0),
		st_probe(122, &probe_assert_sokol_model_draw_increased,
			"the compiled game scene submitted real box draws", 4, 0),
	};

	const zircon_ui_test_step_t _kSteps_render_passes_toggle_grid[] = {
		st_focus(0, kRenderPasses, "raise the Render Passes window"),
		st_probe_l(1, &probe_assert_pass_enabled, _kPassEditorGrid,
			"the grid pass starts enabled (the default editor set)", 0, 1),
		st_click(2, kRenderPasses, _kLabelEnabledEditorGrid,
			"uncheck the grid pass"),
		st_probe_l(8, &probe_assert_pass_enabled, _kPassEditorGrid,
			"the executor's skip flag flipped (instant, no rebuild)", 0, 0),
		st_click(9, kRenderPasses, _kLabelEnabledEditorGrid,
			"check the grid pass again"),
		st_probe_l(15, &probe_assert_pass_enabled, _kPassEditorGrid,
			"the grid pass is enabled again", 0, 1),
	};

	// add the imguizmo gizmo pass (registered, not in the default set) —
	// the frame-boundary rebuild puts it live + enabled, and the gizmo
	// mutual exclusion (P2f) disables the own gizmo; then remove it and
	// re-enable the own gizmo (net-zero for the Save test's byte-compare)
	const zircon_ui_test_step_t _kSteps_render_passes_add_remove[] = {
		st_focus(0, kRenderPasses, "raise the Render Passes window"),
		st_wait(1, kRenderPasses, _kLabelAddEditorGizmoImguizmo, 0,
			"the imguizmo gizmo is registered but not in the set"),
		st_click(2, kRenderPasses, _kLabelAddEditorGizmoImguizmo,
			"add the imguizmo gizmo pass (a rebuild runs at the next frame "
			"boundary)"),
		st_wait(10, kRenderPasses, _kLabelRemoveEditorGizmoImguizmo, 180,
			"the rebuilt live set shows the imguizmo pass"),
		st_probe_l(11, &probe_assert_pass_in_set, _kPassEditorGizmoImguizmo,
			"the imguizmo pass joined the live set", 0, 1),
		st_probe_l(11, &probe_assert_pass_enabled, _kPassEditorGizmoImguizmo,
			"a freshly added pass starts enabled", 0, 1),
		st_probe_l(11, &probe_assert_pass_enabled, _kPassEditorGizmoOwn,
			"the mutual exclusion disabled the own gizmo", 0, 0),
		st_click(12, kRenderPasses, _kLabelRemoveEditorGizmoImguizmo,
			"remove the imguizmo pass"),
		st_wait(20, kRenderPasses, _kLabelAddEditorGizmoImguizmo, 180,
			"the imguizmo pass is back in the available list"),
		st_probe_l(21, &probe_assert_pass_in_set, _kPassEditorGizmoImguizmo,
			"the imguizmo pass left the live set", 0, 0),
		st_wait(22, kRenderPasses, _kLabelEnabledEditorGizmoOwn, 60,
			"the own gizmo's checkbox is back"),
		st_click(23, kRenderPasses, _kLabelEnabledEditorGizmoOwn,
			"re-enable the own gizmo (restore the default set's state)"),
		st_probe_l(29, &probe_assert_pass_enabled, _kPassEditorGizmoOwn,
			"the own gizmo is enabled again", 0, 1),
	};

	const zircon_ui_test_step_t _kSteps_render_passes_move_grid[] = {
		st_focus(0, kRenderPasses, "raise the Render Passes window"),
		st_probe_l(1, &probe_assert_pass_index, _kPassEditorGrid,
			"the grid pass starts at index 1 (present, grid, csg, gizmo, "
			"imgui)",
			0, 1),
		st_click(2, kRenderPasses, _kLabelMoveDownEditorGrid,
			"move the grid pass down (a rebuild runs at the frame "
			"boundary)"),
		st_wait(10, kRenderPasses, _kLabelMoveDownEditorGrid, 180,
			"the rebuilt set redraws"),
		st_probe_l(11, &probe_assert_pass_index, _kPassEditorGrid,
			"the grid pass moved to index 2", 0, 2),
		st_click(12, kRenderPasses, _kLabelMoveUpEditorGrid,
			"move the grid pass back up"),
		st_wait(20, kRenderPasses, _kLabelMoveUpEditorGrid, 180,
			"the rebuilt set redraws"),
		st_probe_l(21, &probe_assert_pass_index, _kPassEditorGrid,
			"the grid pass is back at index 1", 0, 1),
	};

	// Save serializes the live pass sets + the "don't show" checkbox to
	// game_config.json — the file flips to false, then back to true, and
	// ends byte-identical to the activation-time backup (the toggles are
	// net-zero)
	const zircon_ui_test_step_t _kSteps_render_passes_save[] = {
		st_focus(0, kRenderPasses, "raise the Render Passes window"),
		st_click(1, kRenderPasses, "checkbox:dont_show_on_start",
			"toggle 'don't show on start again' (not persisted yet)"),
		st_click(6, kRenderPasses, "button:Save",
			"Save — serializes the config to game_config.json"),
		st_probe_l(12, &probe_assert_config_file_contains,
			"\"show_pass_manager_on_start\":false",
			"the file now carries \"show_pass_manager_on_start\":false"),
		st_click(13, kRenderPasses, "checkbox:dont_show_on_start",
			"toggle 'don't show on start again' back"),
		st_click(18, kRenderPasses, "button:Save", "Save again"),
		st_probe_l(24, &probe_assert_config_file_contains,
			"\"show_pass_manager_on_start\":true",
			"the file carries \"show_pass_manager_on_start\":true again"),
		st_probe(24, &probe_assert_config_file_matches_backup,
			"the config file is byte-identical to the activation-time "
			"backup"),
	};

	// every Settings checkbox toggled twice (flip + restore, each
	// asserted against the captured pre-value); the Features header is
	// collapsed by default (collapsing state is per-process, not
	// persisted), so the test expands it first
	const zircon_ui_test_step_t _kSteps_settings_toggle_features[] = {
		st_focus(0, kSettings, "raise the Settings window"),
		st_wait(1, kSettings, "settings.header.features", 0,
			"the Features header is drawn"),
		st_click(2, kSettings, "settings.header.features",
			"expand the Features header (collapsed by default)"),
		st_wait(8, kSettings,
			"settings.feature.sdk_camera_rotation_quaternion", 0,
			"the checkboxes are drawn"),
		st_probe(9, &probe_capture_sdk_feature,
			"capture the quaternion feature",
			static_cast<KUN_KOTEK int32_t>(
				eZirconSDKFeatures::kSDK_Feature_SDKCamera_Rotation_Quaternion),
			2),
		st_click(10, kSettings,
			"settings.feature.sdk_camera_rotation_quaternion",
			"toggle the quaternion feature checkbox"),
		st_probe(16, &probe_assert_sdk_feature_flipped_scratch,
			"the config feature flipped with the checkbox",
			static_cast<KUN_KOTEK int32_t>(
				eZirconSDKFeatures::kSDK_Feature_SDKCamera_Rotation_Quaternion),
			2),
		st_click(17, kSettings,
			"settings.feature.sdk_camera_rotation_quaternion",
			"toggle it back"),
		st_probe(23, &probe_assert_sdk_feature_equals_scratch,
			"the config feature is restored",
			static_cast<KUN_KOTEK int32_t>(
				eZirconSDKFeatures::kSDK_Feature_SDKCamera_Rotation_Quaternion),
			2),
		st_probe(24, &probe_capture_sdk_feature, "capture the bootstrap feature",
			static_cast<KUN_KOTEK int32_t>(eZirconSDKFeatures::
					kSDK_Feature_AddSdkCameraInputBootstrap_Automatically),
			2),
		st_click(25, kSettings, "settings.feature.sdk_camera_input_bootstrap",
			"toggle the bootstrap feature checkbox"),
		st_probe(31, &probe_assert_sdk_feature_flipped_scratch,
			"the bootstrap feature flipped",
			static_cast<KUN_KOTEK int32_t>(eZirconSDKFeatures::
					kSDK_Feature_AddSdkCameraInputBootstrap_Automatically),
			2),
		st_click(32, kSettings, "settings.feature.sdk_camera_input_bootstrap",
			"toggle it back"),
		st_probe(38, &probe_assert_sdk_feature_equals_scratch,
			"the bootstrap feature is restored",
			static_cast<KUN_KOTEK int32_t>(eZirconSDKFeatures::
					kSDK_Feature_AddSdkCameraInputBootstrap_Automatically),
			2),
		st_probe(39, &probe_capture_sdk_feature, "capture the sbb-quality feature",
			static_cast<KUN_KOTEK int32_t>(
				eZirconSDKFeatures::kSDK_Feature_SphereBoundingBox_Quality),
			2),
		st_click(40, kSettings,
			"settings.feature.sphere_bounding_box_quality",
			"toggle the sphere-bounding-box-quality checkbox"),
		st_probe(46, &probe_assert_sdk_feature_flipped_scratch,
			"the sbb-quality feature flipped",
			static_cast<KUN_KOTEK int32_t>(
				eZirconSDKFeatures::kSDK_Feature_SphereBoundingBox_Quality),
			2),
		st_wait(47, kSettings, "settings.feature.sbb_quality", 60,
			"the SBB-quality DragInt appeared with the feature on "
			"(conditional-widget proof; assumes the feature's default is "
			"off — the flip above turned it ON)"),
		st_click(48, kSettings,
			"settings.feature.sphere_bounding_box_quality", "toggle it back"),
		st_probe(54, &probe_assert_sdk_feature_equals_scratch,
			"the sbb-quality feature is restored",
			static_cast<KUN_KOTEK int32_t>(
				eZirconSDKFeatures::kSDK_Feature_SphereBoundingBox_Quality),
			2),
		st_probe(55, &probe_capture_sdk_feature,
			"capture the add-required-components feature",
			static_cast<KUN_KOTEK int32_t>(eZirconSDKFeatures::
					kSDK_Feature_AddRequiredComponents_Automatically),
			2),
		st_click(56, kSettings, "settings.feature.add_required_components",
			"toggle the add-required-components checkbox"),
		st_probe(62, &probe_assert_sdk_feature_flipped_scratch,
			"the add-required-components feature flipped",
			static_cast<KUN_KOTEK int32_t>(eZirconSDKFeatures::
					kSDK_Feature_AddRequiredComponents_Automatically),
			2),
		st_click(63, kSettings, "settings.feature.add_required_components",
			"toggle it back"),
		st_probe(69, &probe_assert_sdk_feature_equals_scratch,
			"the add-required-components feature is restored",
			static_cast<KUN_KOTEK int32_t>(eZirconSDKFeatures::
					kSDK_Feature_AddRequiredComponents_Automatically),
			2),
	};

	// the window is read-only (clicking a row only re-marks a local
	// selection variable) — the pin is the row COUNT against the live
	// command pool (a window↔engine consistency contract)
	const zircon_ui_test_step_t _kSteps_history_window_rows[] = {
		st_focus(0, kHistoryCommandLog, "raise the History Command Log"),
		st_wait(1, kHistoryCommandLog, "row:0", 0,
			"the window lists the journaled commands"),
		st_probe(2, &probe_assert_history_rows_match_pool,
			"the listed rows match the live command pool"),
	};

	// GPU counters: open the Render System window and prove the live bgfx
	// memory/buffer statistics feeding it are populated after graph creation
	const zircon_ui_test_step_t _kSteps_render_stats_gpu[] = {
		st_focus(0, "Render System", "raise the Render System window"),
		st_probe(16, &probe_assert_bgfx_gpu_stats_available,
			"bgfx programs, shaders and buffer counters are populated"),
	};

	// the File menu opens; the destructive items (Open = a blocking OS
	// dialog, Save = the Z8 session-serialize trap, Exit = the
	// save-scene modal) are deliberately not clicked — the test pins the
	// menu opening and the ESC dismiss
	// CSG: open the window, create a compound and every primitive type, flip
	// the first brush subtractive, then delete it — every mutation checked
	// through undo AND redo against the live ECS, never against UI text.
	const zircon_ui_test_step_t _kSteps_csg_lifecycle[] = {
		st_focus(0, zircon_ui_test_window_names::kCsg,
			"raise the CSG workspace (shown by default)"),
		st_click(16, zircon_ui_test_window_names::kCsg, "button:New compound",
			"create a compound entity"),
		st_probe(22, &probe_assert_csg_compound_count,
			"one compound exists", 0, 1),
		st_probe(22, &probe_assert_csg_primitive_count,
			"the new compound starts empty", 0, 0),
		st_focus(23, zircon_ui_test_window_names::kCsg,
			"raise CSG before adding brushes"),
		st_click(24, zircon_ui_test_window_names::kCsg, "button:Add box",
			"add a box brush"),
		st_probe(43, &probe_capture_csg_primitive_id,
			"capture the new box before checking it", 0, 2),
		st_wait_fmt(43, zircon_ui_test_window_names::kCsg, "row:%u", 0, 2,
			"wait for the box row before checking it"),
		st_probe(44, &probe_assert_csg_primitive_count,
			"the box joined the compound", 0, 1),
		st_probe(44, &probe_assert_csg_primitive_type,
			"member 0 is a box", 0,
			static_cast<KUN_KOTEK int32_t>(eZirconCsgPrimitiveType::kBox)),
		st_probe(44, &probe_assert_sokol_aux_drawn,
			"the evaluated CSG box submits one pooled draw", 1, 1),
		st_click(45, zircon_ui_test_window_names::kCsg, "button:Add wedge",
			"add a wedge brush"),
		st_probe(65, &probe_capture_csg_primitive_id,
			"capture the new wedge before checking it", 1, 2),
		st_wait_fmt(65, zircon_ui_test_window_names::kCsg, "row:%u", 0, 2,
			"wait for the wedge row before checking it"),
		st_probe(66, &probe_assert_csg_primitive_count,
			"the wedge joined", 0, 2),
		st_probe(66, &probe_assert_csg_primitive_type,
			"member 1 is a wedge", 1,
			static_cast<KUN_KOTEK int32_t>(eZirconCsgPrimitiveType::kWedge)),
		st_click(67, zircon_ui_test_window_names::kCsg, "button:Add cylinder",
			"add a cylinder brush"),
		st_probe(87, &probe_capture_csg_primitive_id,
			"capture the new cylinder before checking it", 2, 2),
		st_wait_fmt(87, zircon_ui_test_window_names::kCsg, "row:%u", 0, 2,
			"wait for the cylinder row before checking it"),
		st_probe(88, &probe_assert_csg_primitive_count,
			"the cylinder joined", 0, 3),
		st_probe(88, &probe_assert_csg_primitive_type,
			"member 2 is a cylinder", 2,
			static_cast<KUN_KOTEK int32_t>(eZirconCsgPrimitiveType::kCylinder)),
		st_probe(89, &probe_capture_csg_primitive_id,
			"capture the box's runtime entity id", 0, 2),
		st_wait_fmt(90, zircon_ui_test_window_names::kCsg, "row:%u", 0, 2,
			"the box row is listed"),
		st_focus(90, zircon_ui_test_window_names::kCsg,
			"raise CSG before selecting the box"),
		st_click_fmt(91, zircon_ui_test_window_names::kCsg, "row:%u", 2,
			"select the box"),
		st_click(97, zircon_ui_test_window_names::kCsg, "checkbox:Subtractive",
			"make the box subtractive"),
		st_probe(103, &probe_assert_csg_primitive_subtractive,
			"the box is subtractive", 0, 1),
		st_click(108, kTopBar, _kTopBarMenuEdit, "open Edit"),
		st_wait(112, kTopBar, "Undo", 0, "Undo is visible"),
		st_click(113, kTopBar, "Undo", "undo the subtractive edit"),
		st_probe(119, &probe_assert_csg_primitive_subtractive,
			"undo restored additive", 0, 0),
		st_click(120, kTopBar, _kTopBarMenuEdit, "open Edit again"),
		st_wait(124, kTopBar, "Redo", 0, "Redo is visible"),
		st_click(125, kTopBar, "Redo", "redo the subtractive edit"),
		st_probe(131, &probe_assert_csg_primitive_subtractive,
			"redo restored subtractive", 0, 1),
		st_click(132, zircon_ui_test_window_names::kCsg,
			"button:Delete selected brush", "delete the box"),
		st_probe(138, &probe_assert_csg_primitive_count,
			"the box was removed", 0, 2),
		st_click(139, kTopBar, _kTopBarMenuEdit, "open Edit for delete undo"),
		st_wait(143, kTopBar, "Undo", 0, "Undo is visible again"),
		st_click(144, kTopBar, "Undo", "undo the brush delete"),
		st_probe(150, &probe_assert_csg_primitive_count,
			"undo restored the box", 0, 3),
		st_click(151, kTopBar, _kTopBarMenuEdit, "open Edit for delete redo"),
		st_wait(155, kTopBar, "Redo", 0, "Redo is visible again"),
		st_click(156, kTopBar, "Redo", "redo the brush delete"),
		st_probe(162, &probe_assert_csg_primitive_count,
			"redo removed the box again", 0, 2),
	};

	// Exact mesh operations through the REAL toolbar/window: volume is the
	// assertion, with undo AND redo after each operation.
	const zircon_ui_test_step_t _kSteps_csg_mesh_operations[] = {
		st_probe(0, &probe_capture_csg_compound_count,
			"capture compounds before the operation test", 3, 0),
		st_focus(0, zircon_ui_test_window_names::kCsg, "raise CSG"),
		st_click(1, zircon_ui_test_window_names::kCsg, "button:New compound",
			"create a compound"),
		st_probe(7, &probe_assert_csg_compound_count_delta,
			"exactly one compound was added", 3, 1),
		st_click(8, zircon_ui_test_window_names::kCsg, "button:Add box",
			"add a 2 m box"),
		st_probe(26, &probe_capture_csg_primitive_id, "capture the box", 0, 2),
		st_wait_fmt(26, zircon_ui_test_window_names::kCsg, "row:%u", 0, 2,
			"wait for the box row"),
		st_focus(27, zircon_ui_test_window_names::kCsg, "raise CSG"),
		st_click_fmt(28, zircon_ui_test_window_names::kCsg, "row:%u", 2,
			"select the box"),
		st_click(34, kTopBar, "regime:CSG", "enter the CSG regime"),
		st_probe(40, &probe_assert_modelling_state, "the CSG regime is active", 4, 1),
		st_click(41, kTopBar, "op:Extrude", "choose face extrusion"),
		st_click(50, zircon_ui_test_window_names::kCsg,
			"button:ApplyMeshOperation", "extrude +X by one metre"),
		st_probe(57, &probe_assert_csg_custom_brush_volume,
			"extruded volume is 12 m3", 12000, 1),
		st_click(60, kTopBar, _kTopBarMenuEdit, "open Edit"),
		st_wait(64, kTopBar, "Undo", 0, "Undo is visible"),
		st_click(65, kTopBar, "Undo", "undo extrusion"),
		st_probe(75, &probe_assert_csg_custom_brush_volume,
			"undo returns to the parametric box", 0, 0),
		st_click(78, kTopBar, _kTopBarMenuEdit, "open Edit again"),
		st_wait(82, kTopBar, "Redo", 0, "Redo is visible"),
		st_click(83, kTopBar, "Redo", "redo extrusion"),
		st_probe(93, &probe_assert_csg_custom_brush_volume,
			"redo restores 12 m3", 12000, 1),
		st_click(96, kTopBar, "op:Clip", "choose clipping"),
		st_click(105, zircon_ui_test_window_names::kCsg,
			"button:ApplyMeshOperation", "clip below y=0"),
		st_probe(112, &probe_assert_csg_custom_brush_volume,
			"clipped volume is 6 m3", 6000, 1),
		st_click(115, kTopBar, _kTopBarMenuEdit, "open Edit for clip undo"),
		st_wait(119, kTopBar, "Undo", 0, "Undo is visible again"),
		st_click(120, kTopBar, "Undo", "undo clipping"),
		st_probe(130, &probe_assert_csg_custom_brush_volume,
			"clip undo restores 12 m3", 12000, 1),
		st_click(133, kTopBar, _kTopBarMenuEdit, "open Edit for clip redo"),
		st_wait(137, kTopBar, "Redo", 0, "Redo is visible again"),
		st_click(138, kTopBar, "Redo", "redo clipping"),
		st_probe(148, &probe_assert_csg_custom_brush_volume,
			"clip redo restores 6 m3", 6000, 1),
		st_click(153, zircon_ui_test_window_names::kCsg,
			"button:CancelOperation", "leave the clipping tool"),
		st_probe(160, &probe_assert_modelling_state, "no operation is active", 6, 0),
	};

	// Bridge edits the source through one component delta; hollow creates one
	// subtractive inset through one creation command. Both paths must survive
	// the real editor's undo and redo, not only direct kernel calls.
	const zircon_ui_test_step_t _kSteps_csg_bridge_hollow[] = {
		st_probe(0, &probe_capture_csg_compound_count,
			"capture compounds before bridge/hollow", 3, 0),
		st_focus(0, zircon_ui_test_window_names::kCsg, "raise CSG"),
		st_click(1, zircon_ui_test_window_names::kCsg, "button:New compound",
			"create a compound"),
		st_probe(7, &probe_assert_csg_compound_count_delta,
			"exactly one compound was added", 3, 1),
		st_click(8, zircon_ui_test_window_names::kCsg, "button:Add box",
			"add a 2 m box"),
		st_probe(26, &probe_capture_csg_primitive_id, "capture the box", 0, 2),
		st_wait_fmt(26, zircon_ui_test_window_names::kCsg, "row:%u", 0, 2,
			"wait for the box row"),
		st_focus(27, zircon_ui_test_window_names::kCsg, "raise CSG"),
		st_click_fmt(28, zircon_ui_test_window_names::kCsg, "row:%u", 2,
			"select the box"),
		st_click(34, kTopBar, "regime:CSG", "enter the CSG regime"),
		st_probe(40, &probe_assert_modelling_state, "the CSG regime is active", 4, 1),
		st_click(41, kTopBar, "op:Bridge", "choose face bridging"),
		st_click(50, zircon_ui_test_window_names::kCsg,
			"button:ApplyMeshOperation", "bridge the default face pair"),
		st_probe(57, &probe_assert_csg_custom_brush_volume,
			"the closed bridge hull retains 8 m3", 8000, 1, 0),
		st_click(60, kTopBar, _kTopBarMenuEdit, "open Edit for bridge undo"),
		st_wait(64, kTopBar, "Undo", 0, "Undo is visible"),
		st_click(65, kTopBar, "Undo", "undo bridging"),
		st_probe(75, &probe_assert_csg_custom_brush_volume,
			"bridge undo returns to the parametric box", 0, 0, 0),
		st_click(78, kTopBar, _kTopBarMenuEdit, "open Edit for bridge redo"),
		st_wait(82, kTopBar, "Redo", 0, "Redo is visible"),
		st_click(83, kTopBar, "Redo", "redo bridging"),
		st_probe(93, &probe_assert_csg_custom_brush_volume,
			"bridge redo restores the hull", 8000, 1, 0),
		st_click(96, kTopBar, "op:Hollow", "choose hollowing"),
		st_probe(97, &probe_configure_hollow_wall, "configure a 0.25 m wall", 250),
		st_click(105, zircon_ui_test_window_names::kCsg,
			"button:ApplyMeshOperation", "create the subtractive inset"),
		st_probe(112, &probe_assert_csg_primitive_count,
			"hollow adds exactly one brush", 0, 2),
		st_probe(112, &probe_assert_csg_primitive_subtractive,
			"the inset is subtractive", 1, 1),
		st_probe(112, &probe_assert_csg_custom_brush_volume,
			"the inset volume is 3.375 m3", 3375, 1, 1),
		st_click(115, kTopBar, _kTopBarMenuEdit, "open Edit for hollow undo"),
		st_wait(119, kTopBar, "Undo", 0, "Undo is visible again"),
		st_click(120, kTopBar, "Undo", "undo hollowing"),
		st_probe(130, &probe_assert_csg_primitive_count,
			"hollow undo removes only the inset", 0, 1),
		st_click(133, kTopBar, _kTopBarMenuEdit, "open Edit for hollow redo"),
		st_wait(137, kTopBar, "Redo", 0, "Redo is visible again"),
		st_click(138, kTopBar, "Redo", "redo hollowing"),
		st_probe(148, &probe_assert_csg_primitive_count,
			"hollow redo restores the inset", 0, 2),
		st_probe(148, &probe_assert_csg_primitive_subtractive,
			"the redone inset stays subtractive", 1, 1),
		st_probe(148, &probe_assert_csg_custom_brush_volume,
			"the redone inset retains 3.375 m3", 3375, 1, 1),
		st_click(153, zircon_ui_test_window_names::kCsg,
			"button:CancelOperation", "leave the hollow tool"),
		st_probe(160, &probe_assert_modelling_state, "no operation is active", 6, 0),
	};

	const zircon_ui_test_step_t _kSteps_csg_workspace[] = {
		st_click(0, kTopBar, "view:Quad", "split into four views"),
		st_probe(6, &probe_assert_modelling_state, "quad layout is active", 0, 1),
		st_click(10, kTopBar, "view:Top", "switch to top orthographic"),
		st_probe(16, &probe_assert_modelling_state, "top view is active", 1, 1),
		st_probe(16, &probe_assert_modelling_state, "single layout is active", 0, 0),
		st_click(20, kTopBar, "view:Quad", "restore the quad workspace"),
		st_probe(26, &probe_assert_modelling_state, "quad layout is restored", 0, 1),
		st_click(30, kTopBar, "view:Single", "restore one viewport"),
		st_probe(36, &probe_assert_modelling_state, "single layout is active", 0, 0),
		st_click(40, kTopBar, "view:Perspective", "restore perspective"),
		st_probe(46, &probe_assert_modelling_state, "perspective is active", 1, 0),
		st_click(50, kTopBar, "grid:Snap", "enable grid snapping"),
		st_probe(56, &probe_assert_modelling_state, "snapping is enabled", 2, 1),
		st_click(60, kTopBar, "grid:Snap", "disable grid snapping"),
		st_probe(66, &probe_assert_modelling_state, "snapping is disabled", 2, 0),
		st_click(70, kTopBar, "grid:Visible", "hide the grid"),
		st_probe(76, &probe_assert_modelling_state, "grid is hidden", 3, 0),
		st_click(80, kTopBar, "grid:Visible", "show the grid"),
		st_probe(86, &probe_assert_modelling_state, "grid is visible", 3, 1),
		st_click(90, kTopBar, "mode:Vertex", "vertex selection"),
		st_probe(96, &probe_assert_modelling_state, "vertex mode is active", 5, 1),
		st_click(100, kTopBar, "mode:Edge", "edge selection"),
		st_probe(106, &probe_assert_modelling_state, "edge mode is active", 5, 2),
		st_click(110, kTopBar, "mode:Face", "face selection"),
		st_probe(116, &probe_assert_modelling_state, "face mode is active", 5, 3),
		st_click(120, kTopBar, "mode:Object", "object selection"),
		st_probe(126, &probe_assert_modelling_state, "object mode is active", 5, 0),
		st_click(130, kTopBar, "regime:CSG", "enter the CSG regime"),
		st_probe(136, &probe_assert_modelling_state, "CSG regime is active", 4, 1),
		st_click(140, kTopBar, "op:Clip", "enable the live clip preview"),
		st_probe(146, &probe_assert_modelling_state, "clip preview is active", 7, 1),
		// the persistent render-pass window can overlap CSG's lower controls;
		// raise the real window before waiting for a stable cancel-button rect
		st_focus(150, zircon_ui_test_window_names::kCsg, "raise CSG for cancellation"),
		st_wait(151, zircon_ui_test_window_names::kCsg,
			"button:CancelOperation", 30, "cancel clipping is visible and stable"),
		st_click(153, zircon_ui_test_window_names::kCsg,
			"button:CancelOperation", "cancel clipping"),
		st_probe(160, &probe_assert_modelling_state, "clip preview is cancelled", 7, 0),
	};

	// Play uses the shared editor/game world, then ESC returns to the editor.
	// The click at F+1 fires at F+4 and flushes at F+5; the ESC injected at
	// F+4 is therefore already visible to the game manager at F+5, where the
	// transition and the stop are both exercised before the next draw.
	const zircon_ui_test_step_t _kSteps_play_click[] = {
		st_probe(0, &probe_capture_simulation_start_count,
			"capture the successful Play count", 3, 0),
		st_click(1, kTopBar, "Play", "click Play in the main menu bar"),
		st_key(4, _kKeyCode_Escape, "ESC stops the simulation"),
		st_probe(10, &probe_assert_play_cycle_completed,
			"one successful Play started and ESC returned to the editor", 3, 1),
	};

	const zircon_ui_test_step_t _kSteps_file_menu[] = {
		st_click(0, kTopBar, _kTopBarMenuFile, "open the File menu"),
		st_wait(4, kTopBar, "Save", 0, "the File menu popup opened"),
		st_probe(5, &probe_assert_popup_open, "the File menu is open", 1),
		st_key(6, _kKeyCode_Escape, "ESC closes the menu"),
		st_probe(9, &probe_assert_popup_open, "the File menu is closed", 0),
	};

	#include "zircon_ui_component_field_tests.inc"

	const zircon_ui_test_case_t _kCatalog[] = {
		{"menu_view_opens_esc_closes", _kSteps_menu_view,
			static_cast<KUN_KOTEK uint16_t>(
				sizeof(_kSteps_menu_view) / sizeof(zircon_ui_test_step_t)),
			24},
		{"view_show_object_list", _kSteps_view_show_object_list,
			static_cast<KUN_KOTEK uint16_t>(sizeof(_kSteps_view_show_object_list) /
				sizeof(zircon_ui_test_step_t)),
			20},
		{"view_show_component_inspector", _kSteps_view_show_inspector,
			static_cast<KUN_KOTEK uint16_t>(sizeof(_kSteps_view_show_inspector) /
				sizeof(zircon_ui_test_step_t)),
			20},
		{"view_show_history_command_log", _kSteps_view_show_history,
			static_cast<KUN_KOTEK uint16_t>(sizeof(_kSteps_view_show_history) /
				sizeof(zircon_ui_test_step_t)),
			20},
		{"view_show_settings", _kSteps_view_show_settings,
			static_cast<KUN_KOTEK uint16_t>(sizeof(_kSteps_view_show_settings) /
				sizeof(zircon_ui_test_step_t)),
			20},
		{"view_show_log", _kSteps_view_show_log,
			static_cast<KUN_KOTEK uint16_t>(sizeof(_kSteps_view_show_log) /
				sizeof(zircon_ui_test_step_t)),
			20},
		{"view_show_render_stats", _kSteps_view_show_render_stats,
			static_cast<KUN_KOTEK uint16_t>(sizeof(_kSteps_view_show_render_stats) /
				sizeof(zircon_ui_test_step_t)),
			20},
		{"view_show_debug_input", _kSteps_view_show_debug_input,
			static_cast<KUN_KOTEK uint16_t>(sizeof(_kSteps_view_show_debug_input) /
				sizeof(zircon_ui_test_step_t)),
			20},
		{"view_show_prefab", _kSteps_view_show_prefab,
			static_cast<KUN_KOTEK uint16_t>(sizeof(_kSteps_view_show_prefab) /
				sizeof(zircon_ui_test_step_t)),
			20},
		{"view_toggle_render_passes", _kSteps_view_toggle_render_passes,
			static_cast<KUN_KOTEK uint16_t>(
				sizeof(_kSteps_view_toggle_render_passes) /
				sizeof(zircon_ui_test_step_t)),
			34},
		{"entity_create", _kSteps_entity_create,
			static_cast<KUN_KOTEK uint16_t>(sizeof(_kSteps_entity_create) /
				sizeof(zircon_ui_test_step_t)),
			14},
		{"entity_select_row", _kSteps_entity_select,
			static_cast<KUN_KOTEK uint16_t>(sizeof(_kSteps_entity_select) /
				sizeof(zircon_ui_test_step_t)),
			15},
		{"inspector_blocked_add_modal_esc", _kSteps_inspector_modal_esc,
			static_cast<KUN_KOTEK uint16_t>(sizeof(_kSteps_inspector_modal_esc) /
				sizeof(zircon_ui_test_step_t)),
			32},
		{"inspector_add_component", _kSteps_inspector_add_component,
			static_cast<KUN_KOTEK uint16_t>(sizeof(_kSteps_inspector_add_component) /
				sizeof(zircon_ui_test_step_t)),
			34},
		{"inspector_delete_component", _kSteps_inspector_delete_component,
			static_cast<KUN_KOTEK uint16_t>(
				sizeof(_kSteps_inspector_delete_component) /
				sizeof(zircon_ui_test_step_t)),
			25},
		{"entity_delete", _kSteps_entity_delete,
			static_cast<KUN_KOTEK uint16_t>(sizeof(_kSteps_entity_delete) /
				sizeof(zircon_ui_test_step_t)),
			22},
		{"edit_undo_redo", _kSteps_edit_undo_redo,
			static_cast<KUN_KOTEK uint16_t>(sizeof(_kSteps_edit_undo_redo) /
				sizeof(zircon_ui_test_step_t)),
			32},
		ZIRCON_Z34_TEST_CASES,
		{"model_static_box_render", _kSteps_model_static_box_render,
			static_cast<KUN_KOTEK uint16_t>(sizeof(_kSteps_model_static_box_render) /
				sizeof(zircon_ui_test_step_t)),
			160},
		{"render_passes_toggle_grid", _kSteps_render_passes_toggle_grid,
			static_cast<KUN_KOTEK uint16_t>(
				sizeof(_kSteps_render_passes_toggle_grid) /
				sizeof(zircon_ui_test_step_t)),
			21},
		{"render_passes_add_remove_imguizmo_gizmo_exclusion",
			_kSteps_render_passes_add_remove,
			static_cast<KUN_KOTEK uint16_t>(sizeof(_kSteps_render_passes_add_remove) /
				sizeof(zircon_ui_test_step_t)),
			35},
		{"render_passes_move_grid", _kSteps_render_passes_move_grid,
			static_cast<KUN_KOTEK uint16_t>(sizeof(_kSteps_render_passes_move_grid) /
				sizeof(zircon_ui_test_step_t)),
			27},
		{"render_passes_save", _kSteps_render_passes_save,
			static_cast<KUN_KOTEK uint16_t>(sizeof(_kSteps_render_passes_save) /
				sizeof(zircon_ui_test_step_t)),
			30},
		{"settings_toggle_features", _kSteps_settings_toggle_features,
			static_cast<KUN_KOTEK uint16_t>(
				sizeof(_kSteps_settings_toggle_features) /
				sizeof(zircon_ui_test_step_t)),
			76},
		{"history_window_rows", _kSteps_history_window_rows,
			static_cast<KUN_KOTEK uint16_t>(sizeof(_kSteps_history_window_rows) /
				sizeof(zircon_ui_test_step_t)),
			8},
		{"render_stats_gpu_counters", _kSteps_render_stats_gpu,
			static_cast<KUN_KOTEK uint16_t>(sizeof(_kSteps_render_stats_gpu) /
				sizeof(zircon_ui_test_step_t)),
			24},
		{"csg_compound_primitive_lifecycle", _kSteps_csg_lifecycle,
			static_cast<KUN_KOTEK uint16_t>(sizeof(_kSteps_csg_lifecycle) /
				sizeof(zircon_ui_test_step_t)),
			200},
		{"csg_mesh_operations_undo_redo", _kSteps_csg_mesh_operations,
			static_cast<KUN_KOTEK uint16_t>(sizeof(_kSteps_csg_mesh_operations) /
				sizeof(zircon_ui_test_step_t)),
			180},
		{"csg_bridge_hollow_undo_redo", _kSteps_csg_bridge_hollow,
		static_cast<KUN_KOTEK uint16_t>(sizeof(_kSteps_csg_bridge_hollow) /
			sizeof(zircon_ui_test_step_t)),
		180},
	{"csg_workspace_view_and_selection_controls", _kSteps_csg_workspace,
			static_cast<KUN_KOTEK uint16_t>(sizeof(_kSteps_csg_workspace) /
				sizeof(zircon_ui_test_step_t)),
			180},
		{"play_esc_returns_to_editor", _kSteps_play_click,
			static_cast<KUN_KOTEK uint16_t>(sizeof(_kSteps_play_click) /
				sizeof(zircon_ui_test_step_t)),
			16},
		{"file_menu_opens_esc_closes", _kSteps_file_menu,
			static_cast<KUN_KOTEK uint16_t>(sizeof(_kSteps_file_menu) /
				sizeof(zircon_ui_test_step_t)),
			15},
	};
} // namespace

const zircon_ui_test_case_t* zircon_ui_test_catalog_get_cases(
	KUN_KOTEK uint8_t& out_count) noexcept
{
	out_count = static_cast<KUN_KOTEK uint8_t>(
		sizeof(_kCatalog) / sizeof(zircon_ui_test_case_t));
	return _kCatalog;
}

const zircon_ui_test_case_t* zircon_ui_test_catalog_find(
	const char* p_name) noexcept
{
	if (p_name == nullptr)
		return nullptr;

	for (const auto& test_case : _kCatalog)
	{
		if (KUN_KOTEK KUN_KTK strcmp(test_case.p_name, p_name) == 0)
		{
			return &test_case;
		}
	}

	return nullptr;
}
