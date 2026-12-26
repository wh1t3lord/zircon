#include "../zircon_game_manager.h"

#ifdef KOTEK_USE_TESTS_RUNTIME
	#ifdef KOTEK_USE_TESTS_RUNTIME

		#include <kotek.core.testing/include/kotek_core_testing.h>

		#include <cmath>
		#include <cstring>

		#include "../../core/zircon_config.h"
		#include "../../ecs/zircon_factory.h"
		#include "../../ecs/zircon_component_csg_primitive.h"
		#include "../../ecs/zircon_component_csg.h"
		#include "../../ecs/zircon_csg_evaluate.h"
		#include "../../ecs/zircon_csg_brush_edit.h"
		#include "../../world/zircon_world.h"
		#include "../../editor/commands/zircon_command_history.h"
		#include "../../editor/commands/zircon_command_csg_create_primitive.h"
		#include "../../editor/commands/zircon_command_csg_delete_primitive.h"
		#include "../../editor/commands/zircon_command_csg_edit_primitive.h"
		#include "../../editor/session/zircon_session_editor.h"
		#include "../../editor/session/zircon_session_editor_manager.h"
		#include "../../render/bgfx/passes/no_streaming/zircon_render_csg_editor_pool.h"
		#include "../../render/bgfx/passes/no_streaming/zircon_render_csg_editor_overlay.h"
		#include "../../render/bgfx/passes/no_streaming/zircon_render_editor_viewport.h"
			#include "../../render/bgfx/passes/no_streaming/zircon_render_graph_pass_editor_grid.h"
			#include "../../render/bgfx/passes/no_streaming/zircon_render_pass_factory.h"

		#include <kotek.core.console/include/kotek_console.h>

		#ifndef ZIRCON_DEF_UNIT_TEST_CSG_EDITOR
			#define ZIRCON_DEF_UNIT_TEST_CSG_EDITOR 1
		#endif

		#if ZIRCON_DEF_UNIT_TEST_CSG_EDITOR == 1

// functional proofs for task Z25 A2 (the editor CSG integration):
// the three journaled primitive commands through the REAL command
// history (execute -> state + dirty flag; undo -> pre-state + dirty;
// redo -> post-state + dirty; the journal delta roundtrips), the
// dirty-watch + debounce scheduler on the INJECTED clock (input quiet
// fires one rebuild after 150 ms, a re-edit inside the window resets
// the timer, the journaled-batch boundary fires immediately, an edit
// during flight coalesces into one trailing rebuild), the real worker
// handoff, the one-draw-call dynamic pool (range bookkeeping, the
// byte-pin of untouched compounds, the degenerate-hole remove, the
// amortized defrag, the overflow guards) and the pass registration in
// the generated factory. Tier: lightweight (rule 8a — every fixture
// is a tiny compound; no sleeping anywhere — the clock is a counter,
// the worker handoff waits on the completion condvar with a bound).

namespace
{
	// the injected debounce clock (a counter the tests advance)
	struct zircon_test_csg_clock
	{
		KUN_KOTEK uint32_t m_now;
	};

	KUN_KOTEK uint32_t zircon_test_csg_clock_now(void* p_owner) noexcept
	{
		return static_cast<zircon_test_csg_clock*>(p_owner)->m_now;
	}

	KUN_KOTEK KUN_KTK KUN_JSON value zircon_test_csg_serialize_component_json(
		zircon_component_interface* p_component)
	{
		KUN_KOTEK array_t<char, zircon_DEF_COMMAND_SDK_ENTITY_SIZE_JSON>
			buffer{};
		const KUN_KOTEK size_t size = zircon_serialize_component_to_buffer(
			p_component, buffer.data(), buffer.size());
		KOTEK_ASSERT(size != 0, "component serialization failed");

		KUN_KOTEK KUN_KTK KUN_JSON error_code parse_error;
		KUN_KOTEK KUN_KTK KUN_JSON value result = KUN_KOTEK KUN_KTK KUN_JSON parse(
			KUN_KOTEK cstring_view_t(buffer.data(), size), parse_error);
		KOTEK_ASSERT(!parse_error, "component JSON roundtrip failed");
		return result;
	}

	/// @brief \~english the headless editor environment (the
	/// command-history suite's fixture shape): a real filesystem,
	/// factory, world, session editor manager with one session, its
	/// command history and its rebuild scheduler
	struct zircon_test_csg_editor_env
	{
		KUN_KOTEK KUN_CORE ktkFrameworkConfig framework_config;
		KUN_KOTEK KUN_CORE ktkFileSystem filesystem;
		KUN_KOTEK KUN_CORE ktkMainManager main_manager;
		KUN_KOTEK KUN_CORE ktkConsole console;
		KUN_KOTEK KUN_CORE ktkInput input;
		zircon_config engine_config;
		zircon_factory factory;
		zircon_world world;
		zircon_session_editor_manager session_manager;

		void initialize(const char* p_streaming_folder_name)
		{
			this->filesystem.Initialize(&this->framework_config);

			this->main_manager.Set_FileSystem(&this->filesystem);
			this->main_manager.Set_FrameworkConfig(
				&this->framework_config);

			this->factory.Initialize(
				&this->engine_config, &this->console, &this->input);

			this->world.initialize(
				"zircon_z25_a2_test_world",
				&this->engine_config,
				&this->console,
				&this->input,
				&this->factory,
				65536);

			this->session_manager.initialize(
				&this->engine_config, &this->main_manager);

			KUN_KOTEK uint8_t session_id =
				this->session_manager.create_session();

			this->session_manager.set_current_session_id(session_id);

			zircon_session_editor* p_session =
				this->session_manager.get_session(session_id);

			p_session->initialize(
				"zircon_z25_a2_test_session",
				session_id,
				&this->world,
				&this->session_manager,
				&this->main_manager,
				&this->console,
				&this->filesystem,
				&this->engine_config,
				p_streaming_folder_name);
		}

		void shutdown(void)
		{
			this->session_manager.shutdown();
			this->world.shutdown(&this->factory);
			this->factory.Shutdown();
			this->filesystem.Shutdown();
		}

		zircon_session_editor* session(void)
		{
			return this->session_manager.get_session(
				this->session_manager.get_current_session_id());
		}

		zircon_editor_command_history* history(void)
		{
			return this->session()->get_command_history();
		}

		zircon_ecs_context_t* ecs_context(void)
		{
			return this->world.get_ecs_context();
		}
	};

	void zircon_test_csg_remove_streaming_folder(
		KUN_KOTEK KUN_CORE ktkIFileSystem* p_filesystem,
		const char* p_folder_name)
	{
		ktk_filesystem_path path;

		p_filesystem->Make_Path(
			path,
			KUN_KOTEK KUN_CORE eFolderIndex::
				kFolderIndex_DataUser_SDK_Scenes);

		path /= p_folder_name;

		if (p_filesystem->Is_Exists(path))
		{
			KUN_KOTEK KUN_KTK KUN_FILESYSTEM remove_all(
				reinterpret_cast<const char*>(path.u8string().data()));
		}
	}

	// a fresh journal per test (the history suite's discipline)
	void zircon_test_csg_reset_journal(const char* p_folder_name)
	{
		auto* p_config = new KUN_KOTEK KUN_CORE ktkFrameworkConfig();
		auto* p_filesystem = new KUN_KOTEK KUN_CORE ktkFileSystem();

		p_filesystem->Initialize(p_config);

		zircon_test_csg_remove_streaming_folder(
			p_filesystem, p_folder_name);

		p_filesystem->Shutdown();

		delete p_filesystem;
		delete p_config;
	}

	/// @brief \~english creates a bare compound entity (fixture
	/// setup, NOT journaled — the tests journal only the primitive
	/// commands)
	KUN_KOTEK entity_t zircon_test_csg_make_compound(
		zircon_test_csg_editor_env& env)
	{
		KUN_KOTEK entity_t compound =
			env.factory.create_entity(env.ecs_context());

		EXPECT_TRUE(env.factory.create_component(env.ecs_context(),
			compound, eZirconComponentType::kzircon_component_csg));

		return compound;
	}

	zircon_component_csg* zircon_test_csg_compound(
		zircon_test_csg_editor_env& env, KUN_KOTEK entity_t compound)
	{
		return static_cast<zircon_component_csg*>(
			env.factory.get_component_by_enum(env.ecs_context(),
				compound,
				eZirconComponentType::kzircon_component_csg));
	}

	zircon_component_csg_primitive* zircon_test_csg_primitive(
		zircon_test_csg_editor_env& env, KUN_KOTEK entity_t primitive)
	{
		return static_cast<zircon_component_csg_primitive*>(
			env.factory.get_component_by_enum(env.ecs_context(),
				primitive,
				eZirconComponentType::kzircon_component_csg_primitive));
	}

	// the unit-box creation parameters
	const double _k_box_dimensions[3] = {1.0, 1.0, 1.0};
	const double _k_box_position[3] = {0.0, 0.0, 0.0};
	const double _k_identity_rotation[4] = {0.0, 0.0, 0.0, 1.0};

	/// @brief \~english creates a bare primitive entity and
	/// registers it in the compound (fixture setup, NOT journaled) —
	/// a compound with members evaluates to a real mesh
	KUN_KOTEK entity_t zircon_test_csg_add_box_primitive(
		zircon_test_csg_editor_env& env, KUN_KOTEK entity_t compound)
	{
		KUN_KOTEK entity_t primitive =
			env.factory.create_entity(env.ecs_context());

		EXPECT_TRUE(env.factory.create_component(env.ecs_context(),
			primitive,
			eZirconComponentType::kzircon_component_csg_primitive));

		zircon_component_csg_primitive* p_primitive =
			zircon_test_csg_primitive(env, primitive);

		using traits_t =
			zircon_csg_scalar_traits<zircon_csg_scalar_t>;

		p_primitive->set_primitive_type(
			eZirconCsgPrimitiveType::kBox);
		p_primitive->set_dimension(
			0, traits_t::from_double(_k_box_dimensions[0]));
		p_primitive->set_dimension(
			1, traits_t::from_double(_k_box_dimensions[1]));
		p_primitive->set_dimension(
			2, traits_t::from_double(_k_box_dimensions[2]));
		p_primitive->set_position(
			traits_t::from_double(_k_box_position[0]),
			traits_t::from_double(_k_box_position[1]),
			traits_t::from_double(_k_box_position[2]));
		p_primitive->set_rotation(
			traits_t::from_double(_k_identity_rotation[0]),
			traits_t::from_double(_k_identity_rotation[1]),
			traits_t::from_double(_k_identity_rotation[2]),
			traits_t::from_double(_k_identity_rotation[3]));

		zircon_component_csg* p_compound =
			zircon_test_csg_compound(env, compound);

		if (p_compound)
			p_compound->add_primitive_entity(primitive);

		return primitive;
	}

	/// @brief \~english places a create-primitive command into the
	/// history pool and executes it (the gizmo commit's pattern)
	KUN_KOTEK entity_t zircon_test_csg_execute_create(
		zircon_test_csg_editor_env& env, KUN_KOTEK entity_t compound)
	{
		zircon_editor_command_history* p_history = env.history();

		unsigned char* p_memory =
			p_history->allocate_memory_for_command(
				sizeof(zircon_command_csg_create_primitive),
				"zircon_command_csg_create_primitive");

		EXPECT_NE(p_memory, nullptr);

		auto* p_command =
			new (p_memory) zircon_command_csg_create_primitive(
				&env.session_manager, &env.factory, compound,
				eZirconCsgPrimitiveType::kBox, _k_box_dimensions,
				_k_box_position, _k_identity_rotation,
				0, // additive
				0);

		p_history->ExecuteCommand(p_command);

		return p_command->GetEntityID();
	}

	// a synthetic mesh for the pool proofs: up to four triangles,
	// four welded positions, distinct byte patterns pin the writes
	// (the triangle count is selectable per test — the arrays always
	// cover the maximum)
	struct zircon_test_pool_mesh
	{
		static constexpr KUN_KOTEK uint32_t kMaxTriangles = 4;

		float m_positions[4 * 3];
		float m_normals[kMaxTriangles * 3];
		KUN_KOTEK uint32_t m_indices[kMaxTriangles * 3];
		KUN_KOTEK uint32_t m_position_count = 4;
		KUN_KOTEK uint32_t m_triangle_count = 2;

		void fill(float base)
		{
			for (int i = 0; i < 12; ++i)
				this->m_positions[i] = base + 0.01f * i;
			for (KUN_KOTEK uint32_t i = 0;
				 i < kMaxTriangles * 3; ++i)
				this->m_normals[i] = base + 1.0f + 0.01f * i;
			for (KUN_KOTEK uint32_t i = 0;
				 i < kMaxTriangles * 3; ++i)
				this->m_indices[i] =
					static_cast<KUN_KOTEK uint32_t>(i % 4);
		}
	};
} // namespace

// ------------------------------------------------------------------
// the journaled primitive commands through the real history
// ------------------------------------------------------------------

TEST(Zircon_Editor, CsgEditorCommandCreatePrimitiveUndoRedo)
{
	constexpr const char* _k_folder = "z25_a2_create";

	zircon_test_csg_reset_journal(_k_folder);

	zircon_test_csg_editor_env& env =
		*new zircon_test_csg_editor_env();
	env.initialize(_k_folder);

	const KUN_KOTEK entity_t compound =
		zircon_test_csg_make_compound(env);

	zircon_component_csg* p_compound =
		zircon_test_csg_compound(env, compound);

	ASSERT_NE(p_compound, nullptr);
	EXPECT_EQ(p_compound->get_primitive_count(), 0);
	EXPECT_EQ(p_compound->is_dirty(), 0);

	// execute: the entity exists, carries the primitive, is
	// registered, the compound is dirty (the rebuild trigger)
	const KUN_KOTEK entity_t primitive =
		zircon_test_csg_execute_create(env, compound);

	ASSERT_TRUE(env.factory.is_valid_entity(
		env.ecs_context(), primitive));
	ASSERT_NE(zircon_test_csg_primitive(env, primitive), nullptr);
	EXPECT_EQ(p_compound->get_primitive_count(), 1);
	EXPECT_TRUE(p_compound->has_primitive_entity(primitive));
	EXPECT_NE(p_compound->is_dirty(), 0); // nonzero = dirty (a generation counter since A2)

	// undo: everything returns to the pre-state, the compound is
	// dirty again (the rebuild keys on dirtiness, not the kind)
	env.history()->Undo();

	EXPECT_FALSE(env.factory.is_valid_entity(
		env.ecs_context(), primitive));
	EXPECT_EQ(p_compound->get_primitive_count(), 0);
	EXPECT_NE(p_compound->is_dirty(), 0); // nonzero = dirty (a generation counter since A2)

	// redo
	env.history()->Redo();

	const KUN_KOTEK entity_t reincarnated =
		p_compound->get_primitive_entities()[0];

	EXPECT_TRUE(env.factory.is_valid_entity(
		env.ecs_context(), reincarnated));
	EXPECT_EQ(p_compound->get_primitive_count(), 1);
	EXPECT_NE(p_compound->is_dirty(), 0); // nonzero = dirty (a generation counter since A2)

	env.shutdown();

	delete &env;
}

TEST(Zircon_Editor, CsgEditorCommandDeletePrimitiveUndoRedo)
{
	constexpr const char* _k_folder = "z25_a2_delete";

	zircon_test_csg_reset_journal(_k_folder);

	zircon_test_csg_editor_env& env =
		*new zircon_test_csg_editor_env();
	env.initialize(_k_folder);

	const KUN_KOTEK entity_t compound =
		zircon_test_csg_make_compound(env);

	zircon_component_csg* p_compound =
		zircon_test_csg_compound(env, compound);

	const KUN_KOTEK entity_t primitive =
		zircon_test_csg_execute_create(env, compound);

	ASSERT_EQ(p_compound->get_primitive_count(), 1);

	// the delete command (capture -> unregister -> destroy)
	{
		zircon_editor_command_history* p_history = env.history();

		unsigned char* p_memory =
			p_history->allocate_memory_for_command(
				sizeof(zircon_command_csg_delete_primitive),
				"zircon_command_csg_delete_primitive");

		ASSERT_NE(p_memory, nullptr);

		auto* p_command =
			new (p_memory) zircon_command_csg_delete_primitive(
				&env.session_manager, &env.factory, compound,
				primitive);

		p_history->ExecuteCommand(p_command);
	}

	EXPECT_FALSE(env.factory.is_valid_entity(
		env.ecs_context(), primitive));
	EXPECT_EQ(p_compound->get_primitive_count(), 0);
	EXPECT_NE(p_compound->is_dirty(), 0); // nonzero = dirty (a generation counter since A2)

	// undo: the primitive comes back (a fresh incarnation), is
	// re-registered, the compound is dirty
	env.history()->Undo();

	EXPECT_EQ(p_compound->get_primitive_count(), 1);

	const KUN_KOTEK entity_t restored =
		p_compound->get_primitive_entities()[0];

	EXPECT_TRUE(env.factory.is_valid_entity(
		env.ecs_context(), restored));
	ASSERT_NE(zircon_test_csg_primitive(env, restored), nullptr);
	EXPECT_NE(p_compound->is_dirty(), 0); // nonzero = dirty (a generation counter since A2)

	// redo
	env.history()->Redo();

	EXPECT_EQ(p_compound->get_primitive_count(), 0);
	EXPECT_NE(p_compound->is_dirty(), 0); // nonzero = dirty (a generation counter since A2)

	env.shutdown();

	delete &env;
}

TEST(Zircon_Editor, CsgEditorCommandEditPrimitiveUndoRedo)
{
	constexpr const char* _k_folder = "z25_a2_edit";

	zircon_test_csg_reset_journal(_k_folder);

	zircon_test_csg_editor_env& env =
		*new zircon_test_csg_editor_env();
	env.initialize(_k_folder);

	const KUN_KOTEK entity_t compound =
		zircon_test_csg_make_compound(env);

	zircon_component_csg* p_compound =
		zircon_test_csg_compound(env, compound);

	const KUN_KOTEK entity_t primitive =
		zircon_test_csg_execute_create(env, compound);

	zircon_component_csg_primitive* p_primitive =
		zircon_test_csg_primitive(env, primitive);

	ASSERT_NE(p_primitive, nullptr);

	using traits_t = zircon_csg_scalar_traits<zircon_csg_scalar_t>;

	const double dimension_before =
		traits_t::to_double(p_primitive->get_dimension(0));

	// the after-state: the same component with a stretched X
	// (built through a temp component — the proven
	// serialize/deserialize seam, no in-place json mutation)
	KUN_KOTEK KUN_KTK KUN_JSON value state_after =
		zircon_test_csg_serialize_component_json(p_primitive);

	zircon_component_csg_primitive edited{};
	env.factory.DeserializeComponent(&edited, state_after);
	edited.set_dimension(0, traits_t::from_double(2.5));
	state_after = zircon_test_csg_serialize_component_json(&edited);

	{
		zircon_editor_command_history* p_history = env.history();

		unsigned char* p_memory =
			p_history->allocate_memory_for_command(
				sizeof(zircon_command_csg_edit_primitive),
				"zircon_command_csg_edit_primitive");

		ASSERT_NE(p_memory, nullptr);

		auto* p_command =
			new (p_memory) zircon_command_csg_edit_primitive(
				&env.session_manager, &env.factory, compound,
				primitive, state_after);

		p_history->ExecuteCommand(p_command);
	}

	EXPECT_NEAR(traits_t::to_double(p_primitive->get_dimension(0)),
		2.5, 1e-4);
	EXPECT_NE(p_compound->is_dirty(), 0); // nonzero = dirty (a generation counter since A2)

	// undo restores the exact prior value and marks the compound
	env.history()->Undo();

	EXPECT_NEAR(traits_t::to_double(p_primitive->get_dimension(0)),
		dimension_before, 1e-6);
	EXPECT_NE(p_compound->is_dirty(), 0); // nonzero = dirty (a generation counter since A2)

	// redo
	env.history()->Redo();

	EXPECT_NEAR(traits_t::to_double(p_primitive->get_dimension(0)),
		2.5, 1e-4);

	env.shutdown();

	delete &env;
}

TEST(Zircon_Editor, CsgEditorCustomBrushEditUndoRedo)
{
	constexpr const char* _k_folder = "z25_a2_custom_brush_edit";
	zircon_test_csg_reset_journal(_k_folder);
	zircon_test_csg_editor_env& env = *new zircon_test_csg_editor_env();
	env.initialize(_k_folder);

	const KUN_KOTEK entity_t compound = zircon_test_csg_make_compound(env);
	const KUN_KOTEK entity_t primitive = zircon_test_csg_execute_create(env, compound);
	zircon_component_csg_primitive* p_primitive =
		zircon_test_csg_primitive(env, primitive);
	ASSERT_NE(p_primitive, nullptr);

	zircon_csg_primitive_desc_t<zircon_csg_scalar_t> desc{};
	p_primitive->fill_desc(desc);
	zircon_csg_brush_t<zircon_csg_scalar_t> base;
	ASSERT_TRUE(zircon_csg_build_brush(desc, base));

	const double normal[3] = {1.0, 0.0, 0.0};
	const double point[3] = {0.0, 0.0, 0.0};
	zircon_csg_brush_t<zircon_csg_scalar_t> clipped;
	ASSERT_TRUE(zircon_csg_clip_brush(base, normal, point, true, clipped));

	zircon_component_csg_primitive edited = *p_primitive;
	edited.set_custom_brush(clipped);
	const auto expected_after = zircon_test_csg_serialize_component_json(&edited);
	zircon_command_text_state state_after;
	ASSERT_TRUE(state_after.capture(&edited));

	unsigned char* p_memory = env.history()->allocate_memory_for_command(
		sizeof(zircon_command_csg_edit_primitive),
		"zircon_command_csg_edit_primitive");
	ASSERT_NE(p_memory, nullptr);
	auto* p_command = new (p_memory) zircon_command_csg_edit_primitive(
		&env.session_manager, &env.factory, compound, primitive, state_after);
	env.history()->ExecuteCommand(p_command);

	ASSERT_TRUE(p_primitive->use_custom_brush());
	EXPECT_EQ(p_primitive->get_custom_brush().m_planes.size(),
		base.m_planes.size() + 1);
	EXPECT_NEAR(KUN_KOTEK KUN_KTK fabs(zircon_csg_brush_signed_volume(
		p_primitive->get_custom_brush())), 0.5, 1e-3);

	env.history()->Undo();
	EXPECT_FALSE(p_primitive->use_custom_brush());
	env.history()->Redo();
	ASSERT_TRUE(p_primitive->use_custom_brush());
	const auto actual_after = zircon_test_csg_serialize_component_json(p_primitive);
	EXPECT_STREQ(KUN_KOTEK KUN_KTK KUN_JSON serialize(actual_after).c_str(),
		KUN_KOTEK KUN_KTK KUN_JSON serialize(expected_after).c_str());

	env.shutdown();
	delete &env;

	zircon_test_csg_editor_env& reopened = *new zircon_test_csg_editor_env();
	reopened.initialize(_k_folder);
	EXPECT_EQ(reopened.history()->get_total_recorded_commands(), 2u);
	reopened.shutdown();
	delete &reopened;
}

TEST(Zircon_Editor, CsgEditorCreateSubtractiveInsetUndoRedoAndDelta)
{
	constexpr const char* _k_folder = "z25_a2_inset_create";
	zircon_test_csg_reset_journal(_k_folder);
	zircon_test_csg_editor_env& env = *new zircon_test_csg_editor_env();
	env.initialize(_k_folder);

	const KUN_KOTEK entity_t compound = zircon_test_csg_make_compound(env);
	zircon_test_csg_execute_create(env, compound);
	const KUN_KOTEK entity_t source_id =
		zircon_test_csg_compound(env, compound)->get_primitive_entities()[0];
	zircon_component_csg_primitive* p_source =
		zircon_test_csg_primitive(env, source_id);
	ASSERT_NE(p_source, nullptr);

	zircon_csg_primitive_desc_t<zircon_csg_scalar_t> desc{};
	p_source->fill_desc(desc);
	zircon_csg_brush_t<zircon_csg_scalar_t> base;
	ASSERT_TRUE(zircon_csg_build_brush(desc, base));
	zircon_csg_brush_t<zircon_csg_scalar_t> inset;
	ASSERT_TRUE(zircon_csg_make_inset_brush(base, 0.25, inset));

	unsigned char* p_memory = env.history()->allocate_memory_for_command(
		sizeof(zircon_command_csg_create_primitive),
		"zircon_command_csg_create_primitive");
	ASSERT_NE(p_memory, nullptr);
	auto* p_command = new (p_memory) zircon_command_csg_create_primitive(
		&env.session_manager, &env.factory, compound,
		eZirconCsgPrimitiveType::kBox, _k_box_dimensions, _k_box_position,
		_k_identity_rotation, zircon_DEF_CSG_OPERATION_SUBTRACTIVE, 0, &inset);
	env.history()->ExecuteCommand(p_command);

	zircon_component_csg* p_compound = zircon_test_csg_compound(env, compound);
	ASSERT_EQ(p_compound->get_primitive_count(), 2u);
	const KUN_KOTEK entity_t inset_id = p_command->GetEntityID();
	zircon_component_csg_primitive* p_inset =
		zircon_test_csg_primitive(env, inset_id);
	ASSERT_NE(p_inset, nullptr);
	EXPECT_TRUE(p_inset->is_subtractive());
	ASSERT_TRUE(p_inset->use_custom_brush());
	EXPECT_NEAR(KUN_KOTEK KUN_KTK fabs(zircon_csg_brush_signed_volume(
		p_inset->get_custom_brush())), 0.125, 1e-3);

	unsigned char delta_buffer[zircon_DEF_COMMAND_SDK_ENTITY_SIZE_JSON + 64]{};
	KUN_KOTEK size_t delta_size = 0;
	{
		zircon_command_delta_writer writer(delta_buffer, sizeof(delta_buffer));
		ASSERT_TRUE(p_command->Serialize_Delta(writer));
		delta_size = writer.get_offset();
	}

	env.history()->Undo();
	EXPECT_EQ(p_compound->get_primitive_count(), 1u);
	env.history()->Redo();
	ASSERT_EQ(p_compound->get_primitive_count(), 2u);
	const KUN_KOTEK entity_t redone_id = p_compound->get_primitive_entities()[1];
	p_inset = zircon_test_csg_primitive(env, redone_id);
	ASSERT_NE(p_inset, nullptr);
	EXPECT_TRUE(p_inset->is_subtractive());
	ASSERT_TRUE(p_inset->use_custom_brush());
	EXPECT_NEAR(KUN_KOTEK KUN_KTK fabs(zircon_csg_brush_signed_volume(
		p_inset->get_custom_brush())), 0.125, 1e-3);

	// The binary delta, not the live component pointer, carries every plane
	// and ring into a new command and into the persistent journal.
	{
		zircon_command_csg_create_primitive reconstructed(
			&env.session_manager, &env.factory);
		zircon_command_delta_reader reader(delta_buffer, delta_size);
		ASSERT_TRUE(reconstructed.Deserialize_Delta(reader));
		env.history()->ExecuteCommand(&reconstructed);
	}

	ASSERT_EQ(p_compound->get_primitive_count(), 3u);
	const KUN_KOTEK entity_t reconstructed_id = p_compound->get_primitive_entities()[2];
	p_inset = zircon_test_csg_primitive(env, reconstructed_id);
	ASSERT_NE(p_inset, nullptr);
	EXPECT_TRUE(p_inset->is_subtractive());
	ASSERT_TRUE(p_inset->use_custom_brush());
	EXPECT_NEAR(KUN_KOTEK KUN_KTK fabs(zircon_csg_brush_signed_volume(
		p_inset->get_custom_brush())), 0.125, 1e-3);

	env.shutdown();
	delete &env;

	zircon_test_csg_editor_env& reopened = *new zircon_test_csg_editor_env();
	reopened.initialize(_k_folder);
	EXPECT_EQ(reopened.history()->get_total_recorded_commands(), 3u);
	reopened.shutdown();
	delete &reopened;
}

TEST(Zircon_Editor, CsgEditorCommandJournalDeltaRoundTrips)
{
	// the journal reconstruction path: a delta serialized after a
	// real execute must deserialize into a blank command that
	// re-executes to the same observable state
	constexpr const char* _k_folder = "z25_a2_delta";

	zircon_test_csg_reset_journal(_k_folder);

	zircon_test_csg_editor_env& env =
		*new zircon_test_csg_editor_env();
	env.initialize(_k_folder);

	const KUN_KOTEK entity_t compound =
		zircon_test_csg_make_compound(env);

	zircon_component_csg* p_compound =
		zircon_test_csg_compound(env, compound);

	// --- create: execute, serialize, reconstruct, execute again
	zircon_editor_command_history* p_history = env.history();

	unsigned char* p_create_memory =
		p_history->allocate_memory_for_command(
			sizeof(zircon_command_csg_create_primitive),
			"zircon_command_csg_create_primitive");

	ASSERT_NE(p_create_memory, nullptr);

	auto* p_create_command =
		new (p_create_memory) zircon_command_csg_create_primitive(
			&env.session_manager, &env.factory, compound,
			eZirconCsgPrimitiveType::kBox, _k_box_dimensions,
			_k_box_position, _k_identity_rotation, 0, 0);

	p_history->ExecuteCommand(p_create_command);

	const KUN_KOTEK entity_t primitive = p_create_command->GetEntityID();

	unsigned char delta_buffer[4096]{};
	KUN_KOTEK size_t delta_size = 0;

	{
		zircon_command_delta_writer writer(
			delta_buffer, sizeof(delta_buffer));

		ASSERT_TRUE(p_create_command->Serialize_Delta(writer));

		delta_size = writer.get_offset();
	}

	const KUN_KOTEK uint32_t member_count_before =
		p_compound->get_primitive_count();

	{
		zircon_command_csg_create_primitive reconstructed(
			&env.session_manager, &env.factory);

		zircon_command_delta_reader reader(
			delta_buffer, delta_size);

		ASSERT_TRUE(reconstructed.Deserialize_Delta(reader));

		env.history()->ExecuteCommand(&reconstructed);

		// the reconstructed command created its own entity and
		// registered it: the member list grew by exactly one
		EXPECT_EQ(p_compound->get_primitive_count(),
			member_count_before + 1);
	}

	// --- edit: the same roundtrip on the second primitive
	const KUN_KOTEK entity_t second =
		p_compound->get_primitive_entities()[1];

	zircon_component_csg_primitive* p_second =
		zircon_test_csg_primitive(env, second);

	KUN_KOTEK KUN_KTK KUN_JSON value edit_after =
		zircon_test_csg_serialize_component_json(p_second);

	{
		using traits_t =
			zircon_csg_scalar_traits<zircon_csg_scalar_t>;

		zircon_component_csg_primitive edited{};
		env.factory.DeserializeComponent(&edited, edit_after);
		edited.set_dimension(1, traits_t::from_double(3.0));
		edit_after = zircon_test_csg_serialize_component_json(&edited);
	}

	{
		zircon_editor_command_history* p_history = env.history();

		unsigned char* p_memory =
			p_history->allocate_memory_for_command(
				sizeof(zircon_command_csg_edit_primitive),
				"zircon_command_csg_edit_primitive");

		ASSERT_NE(p_memory, nullptr);

		auto* p_command =
			new (p_memory) zircon_command_csg_edit_primitive(
				&env.session_manager, &env.factory, compound, second,
				edit_after);

		p_history->ExecuteCommand(p_command);

		zircon_command_delta_writer writer(
			delta_buffer, sizeof(delta_buffer));

		ASSERT_TRUE(p_command->Serialize_Delta(writer));

		delta_size = writer.get_offset();
	}

	{
		zircon_command_csg_edit_primitive reconstructed(
			&env.session_manager, &env.factory);

		zircon_command_delta_reader reader(
			delta_buffer, delta_size);

		ASSERT_TRUE(reconstructed.Deserialize_Delta(reader));

		// undo the original edit, then let the reconstructed
		// command re-apply it: the observable state must land on the
		// same value
		env.history()->Undo();

		env.history()->ExecuteCommand(&reconstructed);

		using traits_t =
			zircon_csg_scalar_traits<zircon_csg_scalar_t>;

		EXPECT_NEAR(
			traits_t::to_double(p_second->get_dimension(1)), 3.0,
			1e-4);
	}

	// --- delete: roundtrip removes the registered primitive
	{
		zircon_editor_command_history* p_history = env.history();

		unsigned char* p_memory =
			p_history->allocate_memory_for_command(
				sizeof(zircon_command_csg_delete_primitive),
				"zircon_command_csg_delete_primitive");

		ASSERT_NE(p_memory, nullptr);

		auto* p_command =
			new (p_memory) zircon_command_csg_delete_primitive(
				&env.session_manager, &env.factory, compound,
				primitive);

		p_history->ExecuteCommand(p_command);

		zircon_command_delta_writer writer(
			delta_buffer, sizeof(delta_buffer));

		ASSERT_TRUE(p_command->Serialize_Delta(writer));

		delta_size = writer.get_offset();
	}

	{
		zircon_command_csg_delete_primitive reconstructed(
			&env.session_manager, &env.factory);

		zircon_command_delta_reader reader(
			delta_buffer, delta_size);

		ASSERT_TRUE(reconstructed.Deserialize_Delta(reader));

		// undo the original delete (the primitive returns as a new
		// incarnation), then let the reconstructed delete remove it —
		// the history's replay path re-targets the recorded id
		// through the reincarnation chain (execute_node's
		// SetEntityID contract), mirrored here explicitly
		env.history()->Undo();

		reconstructed.SetEntityID(
			env.history()->get_live_entity_id(primitive));

		env.history()->ExecuteCommand(&reconstructed);

		EXPECT_EQ(p_compound->get_primitive_count(), 1);
	}

	env.shutdown();

	delete &env;
}

// ------------------------------------------------------------------
// the dirty-watch + debounce scheduler on the injected clock
// ------------------------------------------------------------------

namespace
{
	// a scheduler fixture: the injected clock + the synchronous
	// execution mode (no thread — the full schedule -> evaluate ->
	// complete path inline)
	struct zircon_test_scheduler_fixture
	{
		zircon_test_csg_clock clock;
		zircon_csg_editor_rebuild_scheduler scheduler;

		zircon_test_scheduler_fixture(void)
		{
			this->clock.m_now = 0;
			this->scheduler.set_synchronous_execution(true);
			this->scheduler.initialize(&zircon_test_csg_clock_now,
				&this->clock);
		}

		~zircon_test_scheduler_fixture(void)
		{
			this->scheduler.shutdown();
		}
	};

	constexpr KUN_KOTEK uint64_t _k_epoch_a = 1000;
	constexpr KUN_KOTEK uint64_t _k_epoch_b = 2000;
} // namespace

TEST(Zircon_Editor, CsgEditorSchedulerDebouncesOnInputQuiet)
{
	zircon_test_csg_editor_env& env =
		*new zircon_test_csg_editor_env();
	env.initialize("z25_a2_sched_quiet");

	const KUN_KOTEK entity_t compound =
		zircon_test_csg_make_compound(env);
	(void)zircon_test_csg_add_box_primitive(env, compound);

	zircon_component_csg* p_compound =
		zircon_test_csg_compound(env, compound);

	zircon_test_scheduler_fixture fixture;

	p_compound->mark_dirty();

	// the first update only baselines the history epoch — no
	// boundary, the compound enters the watch table
	fixture.scheduler.update(&env.factory, env.ecs_context(), 65536,
		_k_epoch_a);

	EXPECT_EQ(fixture.scheduler.get_pending_count(), 1);
	EXPECT_EQ(fixture.scheduler.get_scheduled_count(), 0);

	// 149 ms of quiet: still waiting
	fixture.clock.m_now = 149;

	fixture.scheduler.update(&env.factory, env.ecs_context(), 65536,
		_k_epoch_a);

	EXPECT_EQ(fixture.scheduler.get_pending_count(), 1);
	EXPECT_EQ(fixture.scheduler.get_scheduled_count(), 0);

	// 150 ms of quiet: exactly ONE rebuild
	fixture.clock.m_now = 150;

	fixture.scheduler.update(&env.factory, env.ecs_context(), 65536,
		_k_epoch_a);

	EXPECT_EQ(fixture.scheduler.get_scheduled_count(), 1);
	EXPECT_EQ(fixture.scheduler.get_completed_count(), 1);
	EXPECT_EQ(p_compound->is_dirty(), 0); // cleared at dispatch

	// the completed result names the compound and carries the unit
	// box (12 triangles)
	zircon_csg_rebuild_result_view_t view{};

	ASSERT_TRUE(fixture.scheduler.pop_completed(view));
	EXPECT_EQ(view.m_compound_id, compound.id);
	EXPECT_EQ(view.m_status,
		static_cast<KUN_KOTEK uint32_t>(
			eZirconCsgEvaluationStatus::kSuccess));
	EXPECT_EQ(view.m_triangle_count, 12);

	fixture.scheduler.return_completed(view.m_compound_id);

	// no further rebuilds without new edits
	fixture.clock.m_now = 5000;

	fixture.scheduler.update(&env.factory, env.ecs_context(), 65536,
		_k_epoch_a);

	EXPECT_EQ(fixture.scheduler.get_scheduled_count(), 1);

	env.shutdown();

	delete &env;
}

TEST(Zircon_Editor, CsgEditorSchedulerReeditResetsTheTimer)
{
	zircon_test_csg_editor_env& env =
		*new zircon_test_csg_editor_env();
	env.initialize("z25_a2_sched_reedit");

	const KUN_KOTEK entity_t compound =
		zircon_test_csg_make_compound(env);
	(void)zircon_test_csg_add_box_primitive(env, compound);

	zircon_component_csg* p_compound =
		zircon_test_csg_compound(env, compound);

	zircon_test_scheduler_fixture fixture;

	p_compound->mark_dirty();

	fixture.scheduler.update(&env.factory, env.ecs_context(), 65536,
		_k_epoch_a);

	// a second edit 100 ms into the window resets the timer
	fixture.clock.m_now = 100;
	p_compound->mark_dirty();

	fixture.scheduler.update(&env.factory, env.ecs_context(), 65536,
		_k_epoch_a);

	EXPECT_EQ(fixture.scheduler.get_scheduled_count(), 0);

	// 249 ms from the FIRST edit but 149 from the second: still
	// waiting
	fixture.clock.m_now = 249;

	fixture.scheduler.update(&env.factory, env.ecs_context(), 65536,
		_k_epoch_a);

	EXPECT_EQ(fixture.scheduler.get_scheduled_count(), 0);

	// 250 ms from the first, 150 from the second: fires once
	fixture.clock.m_now = 250;

	fixture.scheduler.update(&env.factory, env.ecs_context(), 65536,
		_k_epoch_a);

	EXPECT_EQ(fixture.scheduler.get_scheduled_count(), 1);
	EXPECT_EQ(fixture.scheduler.get_completed_count(), 1);

	env.shutdown();

	delete &env;
}

TEST(Zircon_Editor, CsgEditorSchedulerCommandBoundaryFiresImmediately)
{
	zircon_test_csg_editor_env& env =
		*new zircon_test_csg_editor_env();
	env.initialize("z25_a2_sched_boundary");

	const KUN_KOTEK entity_t compound =
		zircon_test_csg_make_compound(env);
	(void)zircon_test_csg_add_box_primitive(env, compound);

	zircon_component_csg* p_compound =
		zircon_test_csg_compound(env, compound);

	zircon_test_scheduler_fixture fixture;

	p_compound->mark_dirty();

	fixture.scheduler.update(&env.factory, env.ecs_context(), 65536,
		_k_epoch_a);

	EXPECT_EQ(fixture.scheduler.get_scheduled_count(), 0);

	// the journaled batch completed (the epoch moved) — the rebuild
	// fires WITHOUT waiting the debounce out
	fixture.clock.m_now = 5;

	fixture.scheduler.update(&env.factory, env.ecs_context(), 65536,
		_k_epoch_b);

	EXPECT_EQ(fixture.scheduler.get_scheduled_count(), 1);
	EXPECT_EQ(fixture.scheduler.get_completed_count(), 1);

	env.shutdown();

	delete &env;
}

TEST(Zircon_Editor, CsgEditorSchedulerRedirtyCoalescesOneTrailingRebuild)
{
	zircon_test_csg_editor_env& env =
		*new zircon_test_csg_editor_env();
	env.initialize("z25_a2_sched_redirty");

	const KUN_KOTEK entity_t compound =
		zircon_test_csg_make_compound(env);
	(void)zircon_test_csg_add_box_primitive(env, compound);

	zircon_component_csg* p_compound =
		zircon_test_csg_compound(env, compound);

	zircon_test_scheduler_fixture fixture;

	p_compound->mark_dirty();

	fixture.scheduler.update(&env.factory, env.ecs_context(), 65536,
		_k_epoch_a);

	// no boundary yet — the timer path
	fixture.clock.m_now = 200;

	fixture.scheduler.update(&env.factory, env.ecs_context(), 65536,
		_k_epoch_a);

	EXPECT_EQ(fixture.scheduler.get_scheduled_count(), 1);

	// an edit WHILE the result sits unconsumed in the slot: the
	// tracked slot is dispatched — the edit becomes the re-dirty
	// flag, NOT a second dispatch
	p_compound->mark_dirty();

	fixture.scheduler.update(&env.factory, env.ecs_context(), 65536,
		_k_epoch_a);

	EXPECT_EQ(fixture.scheduler.get_scheduled_count(), 1);

	// consuming the result re-arms the debounce on the injected
	// clock; one trailing rebuild follows the quiet window
	zircon_csg_rebuild_result_view_t view{};

	ASSERT_TRUE(fixture.scheduler.pop_completed(view));
	fixture.scheduler.return_completed(view.m_compound_id);

	fixture.clock.m_now = 200 + ZIRCON_DEF_CSG_EDITOR_REBUILD_DEBOUNCE_MS - 1;

	fixture.scheduler.update(&env.factory, env.ecs_context(), 65536,
		_k_epoch_a);

	EXPECT_EQ(fixture.scheduler.get_scheduled_count(), 1);

	fixture.clock.m_now = 200 + ZIRCON_DEF_CSG_EDITOR_REBUILD_DEBOUNCE_MS;

	fixture.scheduler.update(&env.factory, env.ecs_context(), 65536,
		_k_epoch_a);

	EXPECT_EQ(fixture.scheduler.get_scheduled_count(), 2);
	EXPECT_EQ(fixture.scheduler.get_completed_count(), 2);

	env.shutdown();

	delete &env;
}

TEST(Zircon_Editor, CsgEditorSchedulerWorkerHandoff)
{
	// the REAL thread: schedule -> worker evaluates -> the
	// completion condvar wakes the consumer (no sleeping — a bounded
	// wait on the slot)
	zircon_test_csg_editor_env& env =
		*new zircon_test_csg_editor_env();
	env.initialize("z25_a2_sched_worker");

	const KUN_KOTEK entity_t compound =
		zircon_test_csg_make_compound(env);
	(void)zircon_test_csg_add_box_primitive(env, compound);

	zircon_component_csg* p_compound =
		zircon_test_csg_compound(env, compound);

	zircon_csg_editor_rebuild_scheduler& scheduler =
		*new zircon_csg_editor_rebuild_scheduler();

	scheduler.initialize();

	EXPECT_TRUE(scheduler.is_worker_running());

	p_compound->mark_dirty();

	scheduler.update(&env.factory, env.ecs_context(), 65536,
		_k_epoch_a);
	scheduler.update(&env.factory, env.ecs_context(), 65536,
		_k_epoch_b);

	zircon_csg_rebuild_result_view_t view{};

	ASSERT_TRUE(scheduler.wait_pop_completed(view, 5000));
	EXPECT_EQ(view.m_compound_id, compound.id);
	EXPECT_EQ(view.m_status,
		static_cast<KUN_KOTEK uint32_t>(
			eZirconCsgEvaluationStatus::kSuccess));

	scheduler.return_completed(view.m_compound_id);

	scheduler.shutdown();

	delete &scheduler;

	env.shutdown();

	delete &env;
}

TEST(Zircon_Editor, CsgEditorSessionDrivesTheScheduler)
{
	// the end-to-end through the session: a journaled command marks
	// the compound dirty; the session's per-frame update observes
	// the history movement (the batch boundary) and dispatches; the
	// session's worker completes the rebuild
	constexpr const char* _k_folder = "z25_a2_session";

	zircon_test_csg_reset_journal(_k_folder);

	zircon_test_csg_editor_env& env =
		*new zircon_test_csg_editor_env();
	env.initialize(_k_folder);

	zircon_session_editor* p_session = env.session();

	ASSERT_NE(p_session, nullptr);
	ASSERT_NE(p_session->get_csg_scheduler(), nullptr);
	EXPECT_TRUE(p_session->get_csg_scheduler()->is_worker_running());

	const KUN_KOTEK entity_t compound =
		zircon_test_csg_make_compound(env);

	zircon_component_csg* p_compound =
		zircon_test_csg_compound(env, compound);

	p_compound->mark_dirty();

	// frame 1: the scheduler baselines the history epoch
	p_session->update();

	EXPECT_EQ(p_session->get_csg_scheduler()->get_scheduled_count(),
		0);

	// a journaled command completes (the epoch moves) and marks the
	// compound dirty
	zircon_test_csg_execute_create(env, compound);

	// frame 2: the batch boundary dispatches the rebuild
	p_session->update();

	zircon_csg_rebuild_result_view_t view{};

	ASSERT_TRUE(p_session->get_csg_scheduler()->wait_pop_completed(
		view, 5000));

	EXPECT_EQ(view.m_compound_id, compound.id);
	EXPECT_EQ(view.m_status,
		static_cast<KUN_KOTEK uint32_t>(
			eZirconCsgEvaluationStatus::kSuccess));

	// one additive unit box evaluates to exactly 12 triangles
	EXPECT_EQ(view.m_triangle_count, 12);

	p_session->get_csg_scheduler()->return_completed(
		view.m_compound_id);

	env.shutdown();

	// (the session manager owns the session — the pointer dangles
	// past shutdown; the worker's join is the scheduler's own
	// shutdown contract, covered by the fixture tests and the
	// dtor's not-initialized assert)

	delete &env;
}

// ------------------------------------------------------------------
// the one-draw-call dynamic pool (bgfx-free, headless)
// ------------------------------------------------------------------

TEST(Zircon_Editor, CsgEditorPoolRangesAndDirtySpans)
{
	zircon_render_csg_editor_pool& pool =
		*new zircon_render_csg_editor_pool();

	pool.initialize();

	zircon_test_pool_mesh mesh{};
	mesh.fill(0.0f);

	EXPECT_TRUE(pool.upsert_compound_mesh(42, mesh.m_positions,
		mesh.m_position_count, mesh.m_normals, mesh.m_indices,
		mesh.m_triangle_count));

	EXPECT_EQ(pool.get_live_compound_count(), 1);
	EXPECT_EQ(pool.get_vertex_high_water(), 6);
	EXPECT_EQ(pool.get_index_high_water(), 6);

	KUN_KOTEK uint32_t v_offset, v_count, i_offset, i_count;
	pool.get_record_ranges(0, v_offset, v_count, i_offset, i_count);

	EXPECT_EQ(v_offset, 0);
	EXPECT_EQ(v_count, 6);
	EXPECT_EQ(i_offset, 0);
	EXPECT_EQ(i_count, 6);

	// the pending spans cover both pools; the take clears them
	zircon_csg_editor_pool_dirty_span_t spans[4]{};

	EXPECT_EQ(pool.take_dirty_spans(spans, 4), 2);
	EXPECT_EQ(pool.take_dirty_spans(spans, 4), 0);

	delete &pool;
}

TEST(Zircon_Editor, CsgEditorPoolRangeUpdateBytePin)
{
	zircon_render_csg_editor_pool& pool =
		*new zircon_render_csg_editor_pool();

	pool.initialize();

	zircon_test_pool_mesh mesh_a{};
	mesh_a.fill(0.0f);

	zircon_test_pool_mesh mesh_b{};
	mesh_b.fill(7.0f);

	// B is a 3-triangle mesh — a different range size than A
	mesh_b.m_triangle_count = 3;

	EXPECT_TRUE(pool.upsert_compound_mesh(1, mesh_a.m_positions,
		mesh_a.m_position_count, mesh_a.m_normals, mesh_a.m_indices,
		mesh_a.m_triangle_count));

	// pin A's bytes (vertex + index spans)
	zircon_model_static_vertex_t pinned_vertices[6]{};
	KUN_KOTEK uint32_t pinned_indices[6]{};

	KUN_KOTEK uint32_t v_offset, v_count, i_offset, i_count;
	pool.get_record_ranges(0, v_offset, v_count, i_offset, i_count);

	KUN_KOTEK KUN_KTK memcpy(pinned_vertices,
		pool.get_vertex_shadow() + v_offset,
		v_count * sizeof(zircon_model_static_vertex_t));
	KUN_KOTEK KUN_KTK memcpy(pinned_indices, pool.get_index_shadow() + i_offset,
		i_count * sizeof(KUN_KOTEK uint32_t));

	// B's rebuild leaves A's range bytes untouched
	EXPECT_TRUE(pool.upsert_compound_mesh(2, mesh_b.m_positions,
		mesh_b.m_position_count, mesh_b.m_normals, mesh_b.m_indices,
		mesh_b.m_triangle_count));

	EXPECT_EQ(KUN_KOTEK KUN_KTK memcmp(pinned_vertices,
				  pool.get_vertex_shadow() + v_offset,
				  v_count * sizeof(zircon_model_static_vertex_t)),
		0);
	EXPECT_EQ(KUN_KOTEK KUN_KTK memcmp(pinned_indices,
				  pool.get_index_shadow() + i_offset,
				  i_count * sizeof(KUN_KOTEK uint32_t)),
		0);

	// B's spans do not overlap A's
	KUN_KOTEK uint32_t b_v_offset, b_v_count, b_i_offset, b_i_count;
	pool.get_record_ranges(1, b_v_offset, b_v_count, b_i_offset,
		b_i_count);

	EXPECT_GE(b_v_offset, v_offset + v_count);
	EXPECT_GE(b_i_offset, i_offset + i_count);

	delete &pool;
}

TEST(Zircon_Editor, CsgEditorPoolRemoveDegeneratesTheHole)
{
	zircon_render_csg_editor_pool& pool =
		*new zircon_render_csg_editor_pool();

	pool.initialize();

	zircon_test_pool_mesh mesh_a{};
	mesh_a.fill(0.0f);
	zircon_test_pool_mesh mesh_b{};
	mesh_b.fill(7.0f);

	EXPECT_TRUE(pool.upsert_compound_mesh(1, mesh_a.m_positions,
		mesh_a.m_position_count, mesh_a.m_normals, mesh_a.m_indices,
		mesh_a.m_triangle_count));
	EXPECT_TRUE(pool.upsert_compound_mesh(2, mesh_b.m_positions,
		mesh_b.m_position_count, mesh_b.m_normals, mesh_b.m_indices,
		mesh_b.m_triangle_count));

	const KUN_KOTEK uint32_t index_high_water =
		pool.get_index_high_water();

	EXPECT_TRUE(pool.remove_compound(1));

	EXPECT_EQ(pool.get_live_compound_count(), 1);

	// A's freed index span now reads as degenerate zeros (the single
	// draw skips nothing — the hole rasterizes nothing)
	KUN_KOTEK uint32_t b_v_offset, b_v_count, b_i_offset, b_i_count;
	pool.get_record_ranges(1, b_v_offset, b_v_count, b_i_offset,
		b_i_count);

	EXPECT_EQ(b_i_offset, 6);

	for (KUN_KOTEK uint32_t i = 0; i < 6; ++i)
		EXPECT_EQ(pool.get_index_shadow()[i], 0u);

	// B's range is intact
	EXPECT_EQ(pool.get_index_shadow()[6], 6u);

	// the high water survives the removal (B still occupies the
	// tail); removing the last compound resets it
	EXPECT_EQ(pool.get_index_high_water(), index_high_water);

	EXPECT_TRUE(pool.remove_compound(2));

	EXPECT_EQ(pool.get_live_compound_count(), 0);
	EXPECT_EQ(pool.get_index_high_water(), 0);
	EXPECT_EQ(pool.get_vertex_high_water(), 0);

	delete &pool;
}

TEST(Zircon_Editor, CsgEditorPoolDefragCompactsAndReuploads)
{
	zircon_render_csg_editor_pool& pool =
		*new zircon_render_csg_editor_pool();

	pool.initialize();

	// fill the pool to the cap so NO tail hole exists: 32 chunks of
	// 6144 vertices (2048 triangles each) tile the 196608-vertex
	// pool exactly. Removing two NON-ADJACENT chunks leaves two
	// 6144 holes separated by live data — a 9216-vertex request
	// fits the TOTAL free (12288) but no single hole: the failed-fit
	// trigger compacts once and the allocation retries
	constexpr KUN_KOTEK uint32_t kChunkTriangles = 2048;
	constexpr KUN_KOTEK uint32_t kChunkVertices = kChunkTriangles * 3;
	constexpr KUN_KOTEK uint32_t kFillCompounds =
		zircon_DEF_RENDER_CSG_EDITOR_POOL_MAX_VERTICES / kChunkVertices;
	static_assert(kFillCompounds * kChunkVertices ==
			zircon_DEF_RENDER_CSG_EDITOR_POOL_MAX_VERTICES,
		"the fixture chunks must tile the pool exactly");

	struct big_mesh_t
	{
		// sized for the largest fixture (the 9216-vertex E request)
		enum : KUN_KOTEK uint32_t
		{
			kMaxVertices = 9216
		};

		float m_positions[4 * 3];
		float m_normals[kMaxVertices * 3];
		KUN_KOTEK uint32_t m_indices[kMaxVertices];

		void fill(float base)
		{
			for (int i = 0; i < 12; ++i)
				this->m_positions[i] = base + 0.01f * i;
			for (KUN_KOTEK uint32_t i = 0; i < kMaxVertices * 3;
				 ++i)
				this->m_normals[i] = base + 1.0f + 0.01f * i;
			for (KUN_KOTEK uint32_t i = 0; i < kMaxVertices;
				 ++i)
				this->m_indices[i] =
					static_cast<KUN_KOTEK uint32_t>(i % 4);
		}
	};

	big_mesh_t& mesh = *new big_mesh_t();
	mesh.fill(0.0f);

	for (KUN_KOTEK uint32_t id = 1; id <= kFillCompounds; ++id)
	{
		EXPECT_TRUE(pool.upsert_compound_mesh(id, mesh.m_positions,
			4, mesh.m_normals, mesh.m_indices, kChunkTriangles));
	}

	EXPECT_EQ(pool.get_vertex_allocator().get_free_total(), 0);

	// remove two non-adjacent chunks (the first and the third)
	EXPECT_TRUE(pool.remove_compound(1));
	EXPECT_TRUE(pool.remove_compound(3));

	EXPECT_EQ(pool.get_vertex_allocator().get_free_range_count(), 2);
	EXPECT_EQ(pool.get_vertex_allocator().get_free_total(),
		kChunkVertices * 2);

	// E needs 9216 contiguous vertices — the defrag path
	big_mesh_t& mesh_e = *new big_mesh_t();
	mesh_e.fill(5.0f);

	constexpr KUN_KOTEK uint32_t kETriangles = 3072;
	constexpr KUN_KOTEK uint32_t kEVertices = kETriangles * 3;

	EXPECT_TRUE(pool.upsert_compound_mesh(kFillCompounds + 1,
		mesh_e.m_positions, 4, mesh_e.m_normals, mesh_e.m_indices,
		kETriangles));

	// after the compaction every live range tiles [0, used_end)
	// contiguously (no gaps) and the free list is one tail range
	EXPECT_EQ(pool.get_live_compound_count(), kFillCompounds - 1);
	EXPECT_EQ(pool.get_vertex_allocator().get_free_range_count(), 1);
	EXPECT_EQ(pool.get_index_allocator().get_free_range_count(), 1);

	KUN_KOTEK uint32_t coverage = 0;

	for (KUN_KOTEK uint32_t slot = 0; slot < pool.get_record_count();
		 ++slot)
	{
		if (pool.is_compound_live(slot) == false)
			continue;

		KUN_KOTEK uint32_t v_offset, v_count, i_offset, i_count;
		pool.get_record_ranges(slot, v_offset, v_count, i_offset,
			i_count);

		EXPECT_EQ(v_offset, coverage);

		coverage += v_count;
	}

	EXPECT_EQ(coverage,
		(kFillCompounds - 2) * kChunkVertices + kEVertices);

	// the defrag degraded the upload to the full-range spans
	zircon_csg_editor_pool_dirty_span_t spans[4]{};

	EXPECT_EQ(pool.take_dirty_spans(spans, 4), 2);
	EXPECT_EQ(spans[0].m_offset, 0);
	EXPECT_EQ(spans[0].m_count, pool.get_vertex_high_water());
	EXPECT_EQ(spans[1].m_offset, 0);
	EXPECT_EQ(spans[1].m_count, pool.get_index_high_water());

	delete &mesh_e;
	delete &mesh;
	delete &pool;
}

TEST(Zircon_Editor, CsgEditorPoolOverflowIsLoudAndGraceful)
{
	zircon_render_csg_editor_pool& pool =
		*new zircon_render_csg_editor_pool();

	pool.initialize();

	// one triangle beyond the triangle cap: 65537 triangles need
	// 196611 vertices — past the pool cap
	EXPECT_FALSE(pool.upsert_compound_mesh(1, nullptr, 0, nullptr,
		nullptr, ZIRCON_DEF_CSG_MAX_TRIANGLES_PER_EVALUATION + 1));

	EXPECT_EQ(pool.get_live_compound_count(), 0);
	EXPECT_EQ(pool.get_vertex_high_water(), 0);

	// unknown removals are loud no-ops
	EXPECT_FALSE(pool.remove_compound(777));

	delete &pool;
}

// ------------------------------------------------------------------
// exact convex-brush mesh editing + shared modelling state
// ------------------------------------------------------------------

namespace
{
	zircon_csg_brush_t<zircon_csg_scalar_t> zircon_test_make_box_brush(void)
	{
		zircon_csg_primitive_desc_t<zircon_csg_scalar_t> desc{};
		using traits_t = zircon_csg_scalar_traits<zircon_csg_scalar_t>;
		for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
			desc.m_dimensions[axis] = traits_t::from_int(2);
		desc.m_rotation[3] = traits_t::one();
		desc.m_type = static_cast<KUN_KOTEK uint8_t>(eZirconCsgPrimitiveType::kBox);

		zircon_csg_brush_t<zircon_csg_scalar_t> brush;
		EXPECT_TRUE(zircon_csg_build_brush(desc, brush));
		return brush;
	}
}

TEST(Zircon_Editor, CsgEditorOverlayBuildsSubobjectsAndSplitPreview)
{
	zircon_csg_editor_overlay_geometry_t& overlay =
		*new zircon_csg_editor_overlay_geometry_t();
	const float right[3] = {1.0f, 0.0f, 0.0f};
	const float up[3] = {0.0f, 1.0f, 0.0f};
	const float center[3] = {0.0f, 0.0f, 0.0f};
	EXPECT_TRUE(overlay.append_square(center, right, up, 0.5f));
	EXPECT_EQ(overlay.m_vertices.size(), 6u);
	EXPECT_EQ(overlay.m_indices.size(), 6u);

	overlay.clear();
	const float second[3] = {2.0f, 0.0f, 0.0f};
	const float forward[3] = {0.0f, 0.0f, 1.0f};
	EXPECT_TRUE(overlay.append_ribbon(center, second, forward, 0.1f));
	EXPECT_EQ(overlay.m_vertices.size(), 6u);

	zircon_editor_modelling_state_t state{};
	state.m_clip_normal[0] = 1.0f;
	state.m_clip_normal[1] = 0.0f;
	state.m_clip_normal[2] = 0.0f;
	const float a[3] = {1.0f, 0.0f, 0.0f};
	const float b[3] = {-1.0f, 0.0f, 0.0f};
	const float c[3] = {0.0f, 1.0f, 0.0f};
	overlay.clear();
	EXPECT_TRUE(overlay.append_triangle_side(a, b, c, state, true));
	EXPECT_EQ(overlay.m_vertices.size(), 6u);
	overlay.clear();
	EXPECT_TRUE(overlay.append_triangle_side(a, b, c, state, false));
	EXPECT_EQ(overlay.m_vertices.size(), 6u); // on-plane vertex is retained

	const float d[3] = {1.0f, 1.0f, 0.0f};
	const float e[3] = {1.0f, 2.0f, 0.0f};
	const float f[3] = {2.0f, 0.0f, 0.0f};
	overlay.clear();
	EXPECT_FALSE(overlay.append_triangle_side(d, e, f, state, false));
	EXPECT_TRUE(overlay.m_vertices.empty());

	overlay.clear();
	const float normal[3] = {1.0f, 0.0f, 0.0f};
	EXPECT_TRUE(overlay.append_plane(normal, center, 4.0f));
	EXPECT_EQ(overlay.m_vertices.size(), 6u);
	delete &overlay;
}

TEST(Zircon_Editor, CsgBrushClipBuildsCapAndConservesBothSides)
{
	auto source = zircon_test_make_box_brush();
	const double normal[3] = {1.0, 0.0, 0.0};
	const double point[3] = {0.0, 0.0, 0.0};
	zircon_csg_brush_t<zircon_csg_scalar_t> positive;
	zircon_csg_brush_t<zircon_csg_scalar_t> negative;

	ASSERT_TRUE(zircon_csg_clip_brush(source, normal, point, true, positive));
	ASSERT_TRUE(zircon_csg_clip_brush(source, normal, point, false, negative));

	EXPECT_EQ(positive.m_planes.size(), source.m_planes.size() + 1);
	EXPECT_EQ(negative.m_planes.size(), source.m_planes.size() + 1);
	EXPECT_GE(positive.m_faces.size(), source.m_faces.size());
	EXPECT_GE(negative.m_faces.size(), source.m_faces.size());
	EXPECT_NEAR(KUN_KOTEK KUN_KTK fabs(zircon_csg_brush_signed_volume(positive)), 4.0, 1e-3);
	EXPECT_NEAR(KUN_KOTEK KUN_KTK fabs(zircon_csg_brush_signed_volume(negative)), 4.0, 1e-3);
	EXPECT_NEAR(KUN_KOTEK KUN_KTK fabs(zircon_csg_brush_signed_volume(positive)) +
		KUN_KOTEK KUN_KTK fabs(zircon_csg_brush_signed_volume(negative)), 8.0, 1e-3);
}

TEST(Zircon_Editor, CsgBrushExtrudeAndBevelEditRealTopology)
{
	auto source = zircon_test_make_box_brush();
	KUN_KOTEK uint32_t positive_x_face = source.m_faces.size();

	for (KUN_KOTEK uint32_t index = 0; index < source.m_faces.size(); ++index)
	{
		const auto& normal = source.m_planes[
			source.m_faces[index].m_plane_index].m_normal;
		if (zircon_csg_scalar_traits<zircon_csg_scalar_t>::to_double(
				normal.m[0]) > 0.9)
		{
			positive_x_face = index;
			break;
		}
	}

	ASSERT_LT(positive_x_face, source.m_faces.size());
	zircon_csg_brush_t<zircon_csg_scalar_t> extruded;
	ASSERT_TRUE(zircon_csg_extrude_brush_face(
		source, positive_x_face, 0.5, extruded));
	EXPECT_NEAR(KUN_KOTEK KUN_KTK fabs(zircon_csg_brush_signed_volume(extruded)), 10.0, 1e-3);

	zircon_csg_brush_t<zircon_csg_scalar_t> beveled;
	ASSERT_TRUE(zircon_csg_bevel_brush_edge(source, 0, 0.25, beveled));
	EXPECT_EQ(beveled.m_planes.size(), source.m_planes.size() + 1);
	const double bevel_volume = KUN_KOTEK KUN_KTK fabs(zircon_csg_brush_signed_volume(beveled));
	EXPECT_LT(bevel_volume, 8.0);
	EXPECT_GT(bevel_volume, 0.0);
}

TEST(Zircon_Editor, CsgBrushBridgeAndInsetBuildClosedVolumes)
{
	auto source = zircon_test_make_box_brush();
	source.m_material_id = 7;
	KUN_KOTEK uint32_t positive_x_face = source.m_faces.size();
	KUN_KOTEK uint32_t negative_x_face = source.m_faces.size();

	for (KUN_KOTEK uint32_t index = 0; index < source.m_faces.size(); ++index)
	{
		const auto& normal = source.m_planes[
			source.m_faces[index].m_plane_index].m_normal;
		const double x = zircon_csg_scalar_traits<zircon_csg_scalar_t>::to_double(
			normal.m[0]);
		if (x > 0.9)
			positive_x_face = index;
		else if (x < -0.9)
			negative_x_face = index;
	}

	ASSERT_LT(positive_x_face, source.m_faces.size());
	ASSERT_LT(negative_x_face, source.m_faces.size());

	zircon_csg_brush_t<zircon_csg_scalar_t> bridged;
	ASSERT_TRUE(zircon_csg_bridge_faces(
		source, positive_x_face, negative_x_face, bridged));
	EXPECT_EQ(bridged.m_material_id, 7);
	EXPECT_EQ(bridged.m_planes.size(), source.m_planes.size());
	EXPECT_EQ(bridged.m_faces.size(), source.m_faces.size());
	EXPECT_NEAR(KUN_KOTEK KUN_KTK fabs(zircon_csg_brush_signed_volume(bridged)), 8.0, 1e-3);

	zircon_csg_brush_t<zircon_csg_scalar_t> inset;
	ASSERT_TRUE(zircon_csg_make_inset_brush(source, 0.25, inset));
	EXPECT_EQ(inset.m_material_id, 7);
	EXPECT_EQ(inset.m_planes.size(), source.m_planes.size());
	EXPECT_EQ(inset.m_faces.size(), source.m_faces.size());
	EXPECT_NEAR(KUN_KOTEK KUN_KTK fabs(zircon_csg_brush_signed_volume(inset)), 3.375, 1e-3);

	// The feature's actual promise is a cavity in the evaluated compound,
	// not merely a correctly shaped subtractive component.
	zircon_csg_primitive_desc_t<zircon_csg_scalar_t> outer{};
	using traits_t = zircon_csg_scalar_traits<zircon_csg_scalar_t>;
	for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
		outer.m_dimensions[axis] = traits_t::from_int(2);
	outer.m_rotation[3] = traits_t::one();
	outer.m_type = static_cast<KUN_KOTEK uint8_t>(eZirconCsgPrimitiveType::kBox);
	zircon_csg_primitive_desc_t<zircon_csg_scalar_t> subtractive = outer;
	subtractive.m_operation = zircon_DEF_CSG_OPERATION_SUBTRACTIVE;
	subtractive.m_use_custom_brush = true;
	subtractive.m_p_custom_brush = &inset;
	const zircon_csg_primitive_desc_t<zircon_csg_scalar_t> descs[] = {
		outer, subtractive};
	zircon_csg_evaluation_t<zircon_csg_scalar_t>& evaluation =
		*new zircon_csg_evaluation_t<zircon_csg_scalar_t>();
	ASSERT_EQ(zircon_csg_evaluate_compound(descs, 2, evaluation),
		eZirconCsgEvaluationStatus::kSuccess);

	double evaluated_volume = 0.0;
	for (KUN_KOTEK size_t index = 0; index < evaluation.m_mesh.m_indices.size();
		 index += 3)
	{
		const auto& a = evaluation.m_mesh.m_positions[
			evaluation.m_mesh.m_indices[index]];
		const auto& b = evaluation.m_mesh.m_positions[
			evaluation.m_mesh.m_indices[index + 1]];
		const auto& c = evaluation.m_mesh.m_positions[
			evaluation.m_mesh.m_indices[index + 2]];
		const double ax = traits_t::to_double(a.m[0]);
		const double ay = traits_t::to_double(a.m[1]);
		const double az = traits_t::to_double(a.m[2]);
		const double bx = traits_t::to_double(b.m[0]);
		const double by = traits_t::to_double(b.m[1]);
		const double bz = traits_t::to_double(b.m[2]);
		const double cx = traits_t::to_double(c.m[0]);
		const double cy = traits_t::to_double(c.m[1]);
		const double cz = traits_t::to_double(c.m[2]);
		evaluated_volume += (ax * (by * cz - bz * cy) -
			ay * (bx * cz - bz * cx) + az * (bx * cy - by * cx)) / 6.0;
	}
	EXPECT_NEAR(evaluated_volume, 4.625, 1e-3);
	delete &evaluation;
}

TEST(Zircon_Editor, CsgBrushEditingRejectsDegenerateInputs)
{
	auto source = zircon_test_make_box_brush();
	zircon_csg_brush_t<zircon_csg_scalar_t> output;
	const double zero_normal[3] = {0.0, 0.0, 0.0};
	const double point[3] = {0.0, 0.0, 0.0};
	EXPECT_FALSE(zircon_csg_clip_brush(source, zero_normal, point, true, output));
	EXPECT_FALSE(zircon_csg_extrude_brush_face(source, 999, 1.0, output));
	EXPECT_FALSE(zircon_csg_extrude_brush_face(source, 0, 0.0, output));
	EXPECT_FALSE(zircon_csg_bevel_brush_edge(source, 0, 0.0, output));
	EXPECT_FALSE(zircon_csg_bridge_faces(source, 0, 0, output));
	EXPECT_FALSE(zircon_csg_bridge_faces(source, 0, 999, output));
	EXPECT_FALSE(zircon_csg_make_inset_brush(source, 0.0, output));
	EXPECT_FALSE(zircon_csg_make_inset_brush(source, 1.0, output));
}

TEST(Zircon_Core, EditorViewportLayoutSnappingAndClipPlaneContracts)
{
	zircon_editor_modelling_state_t state{};
	EXPECT_EQ(zircon_editor_active_viewport_count(state), 1);
	state.m_viewport_layout = static_cast<KUN_KOTEK uint8_t>(
		eZirconEditorViewportLayout::kQuad);
	EXPECT_EQ(zircon_editor_active_viewport_count(state), 4);
	EXPECT_EQ(zircon_editor_viewport_kind(state, 1),
		eZirconEditorViewportKind::kTop);
	EXPECT_EQ(zircon_editor_viewport_kind(state, 2),
		eZirconEditorViewportKind::kFront);
	EXPECT_EQ(zircon_editor_viewport_kind(state, 3),
		eZirconEditorViewportKind::kRight);

	KUN_KOTEK uint16_t x = 0, y = 0, width = 0, height = 0;
	ASSERT_TRUE(zircon_editor_viewport_rect(
		state, 3, 801, 601, x, y, width, height));
	EXPECT_EQ(x, 400);
	EXPECT_EQ(y, 300);
	EXPECT_EQ(width, 401);
	EXPECT_EQ(height, 301);
	EXPECT_EQ(zircon_editor_view_id(7, 3), 31u);

	EXPECT_FLOAT_EQ(zircon_editor_snap_value(1.26f, 0.25f), 1.25f);
	EXPECT_FLOAT_EQ(zircon_editor_snap_value(-1.26f, 0.25f), -1.25f);
	EXPECT_FLOAT_EQ(zircon_editor_snap_value(1.26f, 0.0f), 1.26f);

	const float a[3] = {0.0f, 0.0f, 0.0f};
	const float b[3] = {1.0f, 0.0f, 0.0f};
	const float c[3] = {0.0f, 0.0f, 1.0f};
	float normal[3]{};
	float origin[3]{};
	ASSERT_TRUE(zircon_editor_plane_from_points(a, b, c, normal, origin));
	EXPECT_NEAR(normal[1], -1.0f, 1e-6f);
	state.m_clip_normal[0] = normal[0];
	state.m_clip_normal[1] = normal[1];
	state.m_clip_normal[2] = normal[2];
	const float above[3] = {0.0f, 2.0f, 0.0f};
	EXPECT_FLOAT_EQ(zircon_editor_clip_signed_distance(state, above), -2.0f);
}

TEST(Zircon_Core, EditorOrthographicBasisMatchesEveryView)
{
	const eZirconEditorViewportKind kinds[] = {
		eZirconEditorViewportKind::kTop, eZirconEditorViewportKind::kBottom,
		eZirconEditorViewportKind::kFront, eZirconEditorViewportKind::kBack,
		eZirconEditorViewportKind::kLeft, eZirconEditorViewportKind::kRight};
	const float expected_forward[6][3] = {{0.0f, -1.0f, 0.0f},
		{0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, -1.0f},
		{1.0f, 0.0f, 0.0f}, {-1.0f, 0.0f, 0.0f}};
	const KUN_KOTEK uint8_t plane_axes[] = {1, 1, 2, 2, 0, 0};

	for (KUN_KOTEK uint8_t view_index = 0; view_index < 6; ++view_index)
	{
		float view[16];
		float projection[16];
		zircon_render_editor_build_orthographic_view_projection(
			kinds[view_index], 16.0f, 1.5f, false, view, projection);

		float right[3];
		float up[3];
		float forward[3];
		zircon_render_editor_view_basis(view, right, up, forward);

		float camera[3];
		no_streaming::zircon_render_graph_pass_editor_grid_bgfx::
			compute_camera_position(view, camera);

		const KUN_KOTEK uint8_t plane_axis = plane_axes[view_index];
		ASSERT_LT(KUN_KOTEK KUN_KTK fabs(forward[plane_axis]), 1.01f);
		ASSERT_GT(KUN_KOTEK KUN_KTK fabs(forward[plane_axis]), 0.99f);
		const float ray_length = -camera[plane_axis] / forward[plane_axis];
		ASSERT_GT(ray_length, 0.0f);

		for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
		{
			EXPECT_NEAR(forward[axis], expected_forward[view_index][axis], 1e-5f);
			const float hit = camera[axis] + forward[axis] * ray_length;
			EXPECT_NEAR(hit, 0.0f, 1e-4f);
		}

		EXPECT_NEAR(right[0] * up[0] + right[1] * up[1] + right[2] * up[2],
			0.0f, 1e-5f);
		EXPECT_NEAR(right[0] * forward[0] + right[1] * forward[1] +
				right[2] * forward[2],
			0.0f, 1e-5f);
		EXPECT_NEAR(up[0] * forward[0] + up[1] * forward[1] +
				up[2] * forward[2],
			0.0f, 1e-5f);
	}
}

// ------------------------------------------------------------------
// the pass registration (the generated factory picks the class up)
// ------------------------------------------------------------------

TEST(Zircon_Game, CsgEditorPassRegisteredInTheFactory)
{
	const char* const kExpectedName =
		"no_streaming::zircon_render_graph_pass_editor_csg_bgfx";

	bool is_found = false;

	for (unsigned i = 0;
		 i < zircon_render_editor_passes_registry_count; ++i)
	{
		if (KUN_KOTEK KUN_KTK strcmp(zircon_render_editor_passes_registry[i],
				kExpectedName) == 0)
		{
			is_found = true;
			break;
		}
	}

	EXPECT_TRUE(is_found);

	// the factory creates the pass by name (the executor's path)
	KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass* p_pass =
		zircon_render_pass_factory::create(kExpectedName);

	EXPECT_NE(p_pass, nullptr);

	delete p_pass;

	// the registry grew by exactly this pass (7 = 6 + editor_csg)
	EXPECT_EQ(zircon_render_editor_passes_registry_count, 7u);
}

		#endif
	#endif
#endif
