#include "../zircon_game_manager.h"

#ifdef KOTEK_USE_TESTS_RUNTIME
	#ifdef KOTEK_DEBUG

		#include <gtest/gtest.h>

		#include <algorithm>
		#include <random>

		#include "../../editor/commands/zircon_command_history.h"
		#include "../../editor/commands/zircon_command_create_entity.h"
		#include "../../editor/commands/zircon_command_delete_entity.h"
		#include "../../editor/commands/zircon_command_add_component_to_entity.h"
		#include "../../editor/commands/zircon_command_delete_component_from_entity.h"
		#include "../../editor/commands/zircon_command_edit_component_state.h"
		#include "../../editor/commands/zircon_gizmo_edit_commit.h"
		#include "../../editor/session/zircon_session_editor.h"
		#include "../../editor/session/zircon_session_editor_manager.h"
		#include "../../editor/session/zircon_scene_metadata.h"
		#include "../../ecs/zircon_factory.h"
		#include "../../ecs/zircon_component_transform.h"
			#include "../../ecs/zircon_component_sdk_input.h"
			#include "../../ecs/zircon_component_sdk_camera.h"
			#include "../../editor/session/zircon_editor_sdk_camera.h"
		#include "../../render/bgfx/passes/no_streaming/zircon_render_graph_pass_editor_gizmo_own.h"
		#include "../../world/zircon_world.h"
		#include "../../core/zircon_config.h"

		#ifndef ZIRCON_DEF_UNIT_TEST_COMMAND_HISTORY
			#define ZIRCON_DEF_UNIT_TEST_COMMAND_HISTORY 1
		#endif

		#if ZIRCON_DEF_UNIT_TEST_COMMAND_HISTORY == 1

// functional proof for task Z6 (full-retention undo/redo): the suite
// drives ~100k randomized commands across all built-in command types
// through zircon_editor_command_history and verifies the manager's
// promises: (a) every command is recorded, (b) undoing everything
// restores the initial world state, (c) redoing everything replays
// to the exact same final state, (d) journal + snapshots stay within
// a stated compression budget

namespace
{
	// test tiers (rule §2.8a): the default boot runs the lightweight tier —
	// debug runtime is a budget; the heavy tier needs
	// -DZIRCON_TESTS_HEAVY=ON at configure time
	#ifdef ZIRCON_USE_TESTS_HEAVY
	constexpr KUN_KOTEK uint32_t _k_test_command_count = 100000;
	#else
	constexpr KUN_KOTEK uint32_t _k_test_command_count = 100;
	#endif
	constexpr KUN_KOTEK uint32_t _k_test_max_alive_entities = 200;
	// canonical serialization covers both the 200-entity stress model and the
	// 700-command linear restore proof; keep its stack storage explicitly bounded
	constexpr KUN_KOTEK uint32_t _k_test_max_serialized_entities = 1024;

	// every registered component participates in randomized combinations;
	// transform stays first because the edit generator specializes pool slot 0
	constexpr eZirconComponentType _k_component_pool[] = {
		eZirconComponentType::kzircon_component_transform,
		eZirconComponentType::kzircon_component_camera,
		eZirconComponentType::kzircon_component_input,
		eZirconComponentType::kzircon_component_geometry,
		eZirconComponentType::kzircon_component_actor,
		eZirconComponentType::kzircon_component_terrain_cbt,
		eZirconComponentType::kzircon_component_terrain_static,
		eZirconComponentType::kzircon_component_terrain_gcm,
		eZirconComponentType::kzircon_component_frustum,
		eZirconComponentType::kzircon_component_bounding_sphere,
		eZirconComponentType::kzircon_component_ui_surface,
		eZirconComponentType::kzircon_component_ui_camera,
		eZirconComponentType::kzircon_component_animation,
		eZirconComponentType::kzircon_component_csg_primitive,
		eZirconComponentType::kzircon_component_csg,
		eZirconComponentType::kzircon_component_light,
		eZirconComponentType::kzircon_component_sdk_scene_name,
		eZirconComponentType::kzircon_component_sdk_camera,
		eZirconComponentType::kzircon_component_sdk_input};

	constexpr KUN_KOTEK uint32_t _k_component_pool_size =
		sizeof(_k_component_pool) / sizeof(_k_component_pool[0]);

	struct zircon_test_entity_model
	{
		KUN_KOTEK uint32_t m_recorded_id;
		KUN_KOTEK uint32_t m_live_id;
		KUN_KOTEK uint32_t m_components_mask;
		bool m_alive;
	};

	/// @brief \~english one executed operation in the test's own
	/// log; the log mirrors the history's preferred path (its redo
	/// tail is truncated on branch, exactly what the history's
	/// preferred child does)
	struct zircon_test_op_record
	{
		// 1 = create entity, 2 = delete entity, 3 = add component,
		// 4 = delete component, 5 = edit component state
		KUN_KOTEK uint32_t m_type;
		/// @brief \~english index into the entity model vector
		KUN_KOTEK uint32_t m_model_index;
		KUN_KOTEK uint32_t m_component_index;
	};

	using zircon_test_byte_buffer_t = KUN_KOTEK static_vector_t<char,
		zircon_DEF_COMMAND_HISTORY_SNAPSHOT_MAX_RAW_SIZE>;
	using zircon_test_entity_buffer_t = KUN_KOTEK static_vector_t<
		KUN_KOTEK entity_t, zircon_DEF_COMMAND_HISTORY_MAX_ENTITY_ID_COUNT>;

	KUN_KOTEK uint64_t zircon_test_fnv1a(
		const void* p_data, KUN_KOTEK size_t size,
		KUN_KOTEK uint64_t hash = 14695981039346656037ULL
	) noexcept
	{
		const unsigned char* p_bytes =
			reinterpret_cast<const unsigned char*>(p_data);

		for (KUN_KOTEK size_t i = 0; i < size; ++i)
		{
			hash ^= p_bytes[i];
			hash *= 1099511628211ULL;
		}

		return hash;
	}

	KUN_KOTEK KUN_KTK KUN_JSON value zircon_test_serialize_component_json(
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

	/// @brief \~english canonical (entity-id agnostic) world
	/// serialization: per entity an ordered list of
	/// "type:json_state" entries without the entity id, entities
	/// sorted by content; two worlds with the same logical state
	/// produce the same string even when their entity ids differ
	void zircon_test_serialize_world(
		zircon_factory* p_factory,
		zircon_ecs_context_t* p_context,
		KUN_KOTEK uint32_t entity_watermark,
		zircon_test_byte_buffer_t& output
	)
	{
		output.clear();

		KUN_KOTEK unique_ptr_t<zircon_test_entity_buffer_t> p_entities(
			new zircon_test_entity_buffer_t());
		auto& entities = *p_entities;
		entities.resize(entity_watermark + 16);

		const KUN_KOTEK uint32_t entity_count =
			p_factory->get_all_entities(
				p_context,
				entity_watermark + 16,
				entities.data(),
				static_cast<KUN_KOTEK uint32_t>(entities.size())
			);

		entities.resize(entity_count);

		KUN_KOTEK unique_ptr_t<zircon_test_byte_buffer_t> p_flat(
			new zircon_test_byte_buffer_t());
		auto& flat = *p_flat;
		KUN_KOTEK static_vector_t<
			KUN_KOTEK pair_t<KUN_KOTEK uint32_t, KUN_KOTEK uint32_t>,
			_k_test_max_serialized_entities>
			spans;
		if (entity_count > spans.capacity())
		{
			output.clear();
			KOTEK_ASSERT(false, "world serialization entity capacity exceeded");
			return;
		}

		for (const KUN_KOTEK entity_t& entity : entities)
		{
			const KUN_KOTEK uint32_t span_offset =
				static_cast<KUN_KOTEK uint32_t>(flat.size());

			for (KUN_KOTEK uint32_t comp_index = 0;
			     comp_index < _k_component_pool_size;
			     ++comp_index)
			{
				const eZirconComponentType component_type =
					_k_component_pool[comp_index];

				if (p_factory->has_component(
						p_context, entity, component_type
					) == false)
				{
					continue;
				}

				zircon_component_interface* p_component =
					p_factory->get_component_by_enum(
						p_context, entity, component_type
					);

				if (p_component == nullptr)
					continue;

				KUN_KOTEK KUN_KTK KUN_JSON value serialized_state =
					zircon_test_serialize_component_json(p_component);

				auto state_string =
					KUN_KOTEK KUN_KTK KUN_JSON serialize(
						serialized_state
					);

				const KUN_KOTEK uint32_t type_as_int =
					static_cast<KUN_KOTEK uint32_t>(
						component_type
					);

				flat.push_back('C');
				flat.push_back(
					static_cast<char>('0' + (type_as_int % 10))
				);
				flat.push_back(
					static_cast<char>(
						'0' + ((type_as_int / 10) % 10)
					)
				);
				flat.push_back(':');
				flat.insert(
					flat.end(),
					state_string.data(),
					state_string.data() +
						state_string.size()
				);
				flat.push_back(';');
			}

			const KUN_KOTEK uint32_t span_size =
				static_cast<KUN_KOTEK uint32_t>(flat.size()) -
				span_offset;

			spans.push_back({span_offset, span_size});
		}

		KUN_KOTEK KUN_KTK sort(
			spans.begin(),
			spans.end(),
			[&flat](
				const KUN_KOTEK pair_t<
					KUN_KOTEK uint32_t,
					KUN_KOTEK uint32_t>& left,
				const KUN_KOTEK pair_t<
					KUN_KOTEK uint32_t,
					KUN_KOTEK uint32_t>& right
			)
			{
				const KUN_KOTEK uint32_t compare_size =
					left.second < right.second
					? left.second
					: right.second;

				const int comparison = memcmp(
					flat.data() + left.first,
					flat.data() + right.first,
					compare_size
				);

				if (comparison != 0)
					return comparison < 0;

				return left.second < right.second;
			}
		);

		output.push_back('W');
		output.push_back('1');

		for (const auto& span : spans)
		{
			output.insert(
				output.end(),
				flat.data() + span.first,
				flat.data() + span.first + span.second
			);
		}
	}

	KUN_KOTEK uint64_t zircon_test_world_hash(
		zircon_factory* p_factory,
		zircon_ecs_context_t* p_context,
		KUN_KOTEK uint32_t entity_watermark,
		zircon_test_byte_buffer_t& scratch
	)
	{
		zircon_test_serialize_world(
			p_factory, p_context, entity_watermark, scratch
		);

		return zircon_test_fnv1a(scratch.data(), scratch.size());
	}

	/// @brief \~english byte comparison for fixed byte vectors
	bool zircon_test_byte_vectors_equal(
		const zircon_test_byte_buffer_t& left,
		const zircon_test_byte_buffer_t& right
	)
	{
		if (left.size() != right.size())
			return false;

		if (left.empty())
			return true;

		return memcmp(left.data(), right.data(), left.size()) == 0;
	}

	/// @brief \~english headless editor environment: real
	/// filesystem, factory, world, session editor manager with one
	/// session and its command history
	struct zircon_test_history_env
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

		void initialize(
			const char* p_streaming_folder_name,
			KUN_KOTEK uint32_t entity_count_max_limit = 65536
		)
		{
			this->filesystem.Initialize(&this->framework_config);

			this->main_manager.Set_FileSystem(&this->filesystem);
			this->main_manager.Set_FrameworkConfig(
				&this->framework_config
			);

			this->factory.Initialize(
				&this->engine_config, &this->console, &this->input
			);

			this->world.initialize(
				"zircon_z6_test_world",
				&this->engine_config,
				&this->console,
				&this->input,
				&this->factory,
				entity_count_max_limit
			);

			this->session_manager.initialize(
				&this->engine_config, &this->main_manager
			);

			KUN_KOTEK uint8_t session_id =
				this->session_manager.create_session();

			this->session_manager.set_current_session_id(
				session_id
			);

			zircon_session_editor* p_session =
				this->session_manager.get_session(session_id);

			p_session->initialize(
				"zircon_z6_test_session",
				session_id,
				&this->world,
				&this->session_manager,
				&this->main_manager,
				&this->console,
				&this->filesystem,
				&this->engine_config,
				p_streaming_folder_name
			);
		}

		void shutdown(void)
		{
			this->session_manager.shutdown();
			this->world.shutdown(&this->factory);
			this->factory.Shutdown();
			this->filesystem.Shutdown();
		}

		zircon_editor_command_history* history(void)
		{
			return this->session_manager
				.get_session(
					this->session_manager
						.get_current_session_id()
				)
				->get_command_history();
		}

		zircon_ecs_context_t* ecs_context(void)
		{
			return this->world.get_ecs_context();
		}
	};

	void zircon_test_remove_streaming_folder(
		KUN_KOTEK KUN_CORE ktkIFileSystem* p_filesystem,
		const char* p_folder_name
	)
	{
		ktk_filesystem_path path;

		p_filesystem->Make_Path(
			path,
			KUN_KOTEK KUN_CORE eFolderIndex::
				kFolderIndex_DataUser_SDK_Scenes
		);

		path /= p_folder_name;

		if (p_filesystem->Is_Exists(path))
		{
			KUN_KOTEK KUN_KTK KUN_FILESYSTEM remove_all(
				reinterpret_cast<const char*>(path.u8string().data()));
		}
	}
} // namespace

TEST(Zircon_Editor, CommandHistory_Stress_100k_Commands)
{
	constexpr const char* _k_test_folder = "z6_stress_test";

	// fresh journal per run
	{
		auto* p_config = new KUN_KOTEK KUN_CORE ktkFrameworkConfig();
		auto* p_filesystem = new KUN_KOTEK KUN_CORE ktkFileSystem();

		p_filesystem->Initialize(p_config);

		zircon_test_remove_streaming_folder(
			p_filesystem, _k_test_folder
		);

		p_filesystem->Shutdown();

		delete p_filesystem;
		delete p_config;
	}

	// NOTE: the fixture is heap allocated on purpose: ktkConsole is
	// about a megabyte by itself (see the note in
	// zircon_unit_tests_game.cpp) and a stack allocated fixture
	// overflows the 1 Mb default thread stack
	zircon_test_history_env& env = *new zircon_test_history_env();
	env.initialize(_k_test_folder);

	zircon_editor_command_history* p_history = env.history();

	ASSERT_NE(p_history, nullptr);
	ASSERT_TRUE(p_history->get_total_recorded_commands() == 0);

	KUN_KOTEK unique_ptr_t<zircon_test_byte_buffer_t> p_world_state_origin(
		new zircon_test_byte_buffer_t());
	KUN_KOTEK unique_ptr_t<zircon_test_byte_buffer_t> p_world_state_final(
		new zircon_test_byte_buffer_t());
	KUN_KOTEK unique_ptr_t<zircon_test_byte_buffer_t> p_world_state_restored(
		new zircon_test_byte_buffer_t());
	auto& world_state_origin = *p_world_state_origin;
	auto& world_state_final = *p_world_state_final;
	auto& world_state_restored = *p_world_state_restored;

	KUN_KOTEK uint32_t entity_watermark = 16;

	zircon_test_serialize_world(
		&env.factory,
		env.ecs_context(),
		entity_watermark,
		world_state_origin
	);

	const KUN_KOTEK uint64_t origin_hash = zircon_test_fnv1a(
		world_state_origin.data(), world_state_origin.size()
	);

	using model_t = KUN_KOTEK static_vector_t<zircon_test_entity_model,
		zircon_DEF_COMMAND_HISTORY_MAX_NODE_COUNT>;
	using model_log_t = KUN_KOTEK static_vector_t<zircon_test_op_record,
		zircon_DEF_COMMAND_HISTORY_MAX_NODE_COUNT>;
	KUN_KOTEK unique_ptr_t<model_t> p_model(new model_t());
	KUN_KOTEK unique_ptr_t<model_log_t> p_model_log(new model_log_t());
	auto& model = *p_model;
	auto& model_log = *p_model_log;
	KUN_KOTEK uint32_t model_cursor = 0;

	/// @brief \~english indices of alive entities inside model,
	/// kept small by _k_test_max_alive_entities so picks are O(n)
	/// over a tiny vector
	KUN_KOTEK static_vector_t<KUN_KOTEK uint32_t,
		_k_test_max_alive_entities>
		alive_indices;

	auto model_remove_from_alive =
		[&alive_indices](KUN_KOTEK uint32_t model_index)
	{
		for (KUN_KOTEK uint32_t i = 0; i < alive_indices.size(); ++i)
		{
			if (alive_indices[i] == model_index)
			{
				alive_indices[i] = alive_indices.back();
				alive_indices.pop_back();
				return;
			}
		}
	};

	KUN_KOTEK uint64_t executed_count = 0;

	KUN_KOTEK KUN_KTK mt19937_64 rng(0x26'07'23);

	auto pick_alive_entity =
		[&alive_indices, &rng]() -> KUN_KOTEK uint32_t
	{
		if (alive_indices.empty())
			return zircon_DEF_COMMAND_HISTORY_INVALID_ENTITY_ID;

		return alive_indices[rng() % alive_indices.size()];
	};

	auto count_alive = [&alive_indices]() -> KUN_KOTEK uint32_t
	{
		return static_cast<KUN_KOTEK uint32_t>(alive_indices.size());
	};

	auto issue_create = [&]()
	{
		unsigned char* p_memory =
			p_history->allocate_memory_for_command(
				sizeof(zircon_command_create_entity),
				"zircon_command_create_entity"
			);

		zircon_command_create_entity* p_command =
			new (p_memory) zircon_command_create_entity(
				&env.session_manager, &env.factory
			);

		p_history->ExecuteCommand(p_command);

		const KUN_KOTEK uint32_t new_id =
			static_cast<KUN_KOTEK uint32_t>(
				p_command->GetEntityID().id
			);

		if (new_id > entity_watermark)
			entity_watermark = new_id;

		const KUN_KOTEK uint32_t model_index =
			static_cast<KUN_KOTEK uint32_t>(model.size());

		model.push_back({new_id, new_id, 0, true});
		alive_indices.push_back(model_index);

		if (model_cursor < model_log.size())
		{
			model_log.resize(model_cursor);
		}

		model_log.push_back({1, model_index, 0});
		++model_cursor;
		++executed_count;
	};

	auto issue_delete = [&](KUN_KOTEK uint32_t model_index)
	{
		zircon_test_entity_model& entry = model[model_index];

		fprintf(
			stderr,
			"[z6 op]: delete entity recorded %u live %u\n",
			entry.m_recorded_id, entry.m_live_id
		);

		unsigned char* p_memory =
			p_history->allocate_memory_for_command(
				sizeof(zircon_command_delete_entity),
				"zircon_command_delete_entity"
			);

		zircon_command_delete_entity* p_command =
			new (p_memory) zircon_command_delete_entity(
				&env.session_manager,
				&env.factory,
				KUN_KOTEK entity_t{entry.m_live_id}
			);

		p_history->ExecuteCommand(p_command);

		entry.m_alive = false;
		model_remove_from_alive(model_index);

		if (model_cursor < model_log.size())
		{
			model_log.resize(model_cursor);
		}

		model_log.push_back({2, model_index, 0});
		++model_cursor;
		++executed_count;
	};

	auto issue_add_component = [&](KUN_KOTEK uint32_t model_index)
	{
		zircon_test_entity_model& entry = model[model_index];

		KUN_KOTEK uint32_t component_index =
			zircon_DEF_COMMAND_HISTORY_INVALID_ENTITY_ID;

		{
			KUN_KOTEK static_vector_t<KUN_KOTEK uint32_t, _k_component_pool_size> missing;

			for (KUN_KOTEK uint32_t i = 0;
			     i < _k_component_pool_size;
			     ++i)
			{
				if ((entry.m_components_mask & (1u << i)) == 0)
				{
					missing.push_back(i);
				}
			}

			if (missing.empty())
				return;

			component_index = missing[rng() % missing.size()];
		}

		const char* p_component_name =
			zircon_translate_component_type_enum_to_string(
				_k_component_pool[component_index]
			);

		fprintf(
			stderr,
			"[z6 op]: add component %u to recorded %u live %u\n",
			component_index, entry.m_recorded_id, entry.m_live_id
		);

		unsigned char* p_memory =
			p_history->allocate_memory_for_command(
				sizeof(zircon_command_add_component_to_entity),
				"zircon_command_add_component_to_entity"
			);

		zircon_command_add_component_to_entity* p_command =
			new (p_memory)
				zircon_command_add_component_to_entity(
					&env.session_manager,
					KUN_KOTEK entity_t{entry.m_live_id},
					p_component_name
				);

		p_history->ExecuteCommand(p_command);

		entry.m_components_mask |= (1u << component_index);

		if (model_cursor < model_log.size())
		{
			model_log.resize(model_cursor);
		}

		model_log.push_back({3, model_index, component_index});
		++model_cursor;
		++executed_count;
	};

	auto issue_delete_component = [&](KUN_KOTEK uint32_t model_index)
	{
		zircon_test_entity_model& entry = model[model_index];

		KUN_KOTEK uint32_t component_index =
			zircon_DEF_COMMAND_HISTORY_INVALID_ENTITY_ID;

		{
			KUN_KOTEK static_vector_t<KUN_KOTEK uint32_t, _k_component_pool_size> present;

			for (KUN_KOTEK uint32_t i = 0;
			     i < _k_component_pool_size;
			     ++i)
			{
				if (entry.m_components_mask & (1u << i))
				{
					present.push_back(i);
				}
			}

			if (present.empty())
				return;

			component_index = present[rng() % present.size()];
		}

		fprintf(
			stderr,
			"[z6 op]: delete component %u from recorded %u live "
			"%u\n",
			component_index, entry.m_recorded_id, entry.m_live_id
		);

		const char* p_component_name =
			zircon_translate_component_type_enum_to_string(
				_k_component_pool[component_index]
			);

		unsigned char* p_memory =
			p_history->allocate_memory_for_command(
				sizeof(
					zircon_command_delete_component_from_entity
				),
				"zircon_command_delete_component_from_entity"
			);

		zircon_command_delete_component_from_entity* p_command =
			new (p_memory)
				zircon_command_delete_component_from_entity(
					&env.session_manager,
					&env.factory,
					KUN_KOTEK entity_t{entry.m_live_id},
					p_component_name
				);

		p_history->ExecuteCommand(p_command);

		entry.m_components_mask &= ~(1u << component_index);

		if (model_cursor < model_log.size())
		{
			model_log.resize(model_cursor);
		}

		model_log.push_back({4, model_index, component_index});
		++model_cursor;
		++executed_count;
	};

		// a component mutation must go through the journal like any
		// other command: the redo/restore replay reproduces the
		// world from the journal only, a direct in-place edit
		// would diverge (the "same final state" promise, task Z6)
	auto issue_edit_component = [&](KUN_KOTEK uint32_t model_index)
	{
		zircon_test_entity_model& entry = model[model_index];

		// the transform is component pool index 0
		if ((entry.m_components_mask & 1u) == 0)
			return;

		zircon_component_transform* p_transform =
			static_cast<zircon_component_transform*>(
				env.factory.get_component_by_enum(
					env.ecs_context(),
					KUN_KOTEK entity_t{entry.m_live_id},
					eZirconComponentType::
						kzircon_component_transform
				)
			);

		if (p_transform == nullptr)
			return;

		const KUN_KOTEK uint32_t salt =
			static_cast<KUN_KOTEK uint32_t>(rng());

		// integer valued floats keep the json text
		// deterministic across serialize/deserialize
		const KUN_KOTEK KUN_MATH vec3f_t previous_position =
			p_transform->get_position();

		p_transform->set_position(
			KUN_KOTEK KUN_MATH vec3f_t{
				static_cast<float>(salt % 97),
				static_cast<float>((salt / 7) % 89),
				static_cast<float>((salt / 13) % 83)}
		);

		KUN_KOTEK KUN_KTK KUN_JSON value state_after =
			zircon_test_serialize_component_json(p_transform);

		p_transform->set_position(previous_position);

		fprintf(
			stderr,
			"[z6 op]: edit transform of recorded %u live %u\n",
			entry.m_recorded_id, entry.m_live_id
		);

		unsigned char* p_memory =
			p_history->allocate_memory_for_command(
				sizeof(zircon_command_edit_component_state),
				"zircon_command_edit_component_state"
			);

		zircon_command_edit_component_state* p_command =
			new (p_memory) zircon_command_edit_component_state(
				&env.session_manager,
				&env.factory,
				KUN_KOTEK entity_t{entry.m_live_id},
				zircon_translate_component_type_enum_to_string(
					eZirconComponentType::
						kzircon_component_transform
				),
				state_after
			);

		p_history->ExecuteCommand(p_command);

		if (model_cursor < model_log.size())
		{
			model_log.resize(model_cursor);
		}

		model_log.push_back({5, model_index, 0});
		++model_cursor;
		++executed_count;
	};

	auto issue_undo = [&]()
	{
		const KUN_KOTEK uint32_t cursor_before =
			p_history->get_cursor_node_id();
		p_history->Undo();

		const KUN_KOTEK uint32_t cursor_after =
			p_history->get_cursor_node_id();

		if (cursor_after == cursor_before)
			return;

		if (model_cursor == 0)
		{
			FAIL() << "model log is empty but undo moved the "
			        << "cursor";
			return;
		}

		const zircon_test_op_record& op =
			model_log[model_cursor - 1];

		zircon_test_entity_model* p_entry =
			&model[op.m_model_index];

		switch (op.m_type)
		{
		case 1:
		{
			p_entry->m_alive = false;
			model_remove_from_alive(op.m_model_index);
			break;
		}
		case 2:
		{
			p_entry->m_alive = true;
			p_entry->m_live_id = static_cast<KUN_KOTEK uint32_t>(
				p_history
					->get_live_entity_id(
						KUN_KOTEK entity_t{p_entry->m_recorded_id}
					)
					.id
			);
			if (p_entry->m_live_id > entity_watermark)
				entity_watermark = p_entry->m_live_id;
			alive_indices.push_back(op.m_model_index);
			break;
		}
		case 3:
		{
			p_entry->m_components_mask &=
				~(1u << op.m_component_index);
			break;
		}
		case 4:
		{
			p_entry->m_components_mask |=
				(1u << op.m_component_index);
			break;
		}
		case 5:
		{
			// an edit changes no structure the model tracks
			break;
		}
		default:
		{
			FAIL() << "unknown op in the model log";
			break;
		}
		}

		--model_cursor;
	};

	auto issue_redo = [&]()
	{
		const KUN_KOTEK uint32_t cursor_before =
			p_history->get_cursor_node_id();

		p_history->Redo();

		const KUN_KOTEK uint32_t cursor_after =
			p_history->get_cursor_node_id();

		if (cursor_after == cursor_before)
			return;

		if (model_cursor >= model_log.size())
		{
			FAIL() << "model log is exhausted but redo moved the "
			       << "cursor";
			return;
		}

		const zircon_test_op_record& op =
			model_log[model_cursor];

		zircon_test_entity_model* p_entry =
			&model[op.m_model_index];

		switch (op.m_type)
		{
		case 1:
		{
			p_entry->m_alive = true;
			p_entry->m_live_id = static_cast<KUN_KOTEK uint32_t>(
				p_history
					->get_live_entity_id(
						KUN_KOTEK entity_t{p_entry->m_recorded_id}
					)
					.id
			);
			if (p_entry->m_live_id > entity_watermark)
				entity_watermark = p_entry->m_live_id;
			alive_indices.push_back(op.m_model_index);
			break;
		}
		case 2:
		{
			p_entry->m_alive = false;
			model_remove_from_alive(op.m_model_index);
			break;
		}
		case 3:
		{
			p_entry->m_components_mask |=
				(1u << op.m_component_index);
			break;
		}
		case 4:
		{
			p_entry->m_components_mask &=
				~(1u << op.m_component_index);
			break;
		}
		case 5:
		{
			// an edit changes no structure the model tracks
			break;
		}
		default:
		{
			FAIL() << "unknown op in the model log";
			break;
		}
		}

		++model_cursor;
	};

	for (KUN_KOTEK uint32_t iteration = 0;
	     iteration < _k_test_command_count;
	     ++iteration)
	{
		const KUN_KOTEK uint32_t roll =
			static_cast<KUN_KOTEK uint32_t>(rng() % 100);

		fprintf(
			stderr, "[z6 op]: %u roll %u cursor %u\n", iteration,
			roll, p_history->get_cursor_node_id()
		);

		if (roll < 20)
		{
			if (count_alive() < _k_test_max_alive_entities)
			{
				issue_create();
			}
			else
			{
				const KUN_KOTEK uint32_t target =
					pick_alive_entity();

				if (target !=
				    zircon_DEF_COMMAND_HISTORY_INVALID_ENTITY_ID)
				{
					issue_delete(target);
				}
				else
				{
					issue_undo();
				}
			}
		}
		else if (roll < 30)
		{
			const KUN_KOTEK uint32_t target = pick_alive_entity();

			if (target !=
			    zircon_DEF_COMMAND_HISTORY_INVALID_ENTITY_ID)
			{
				issue_delete(target);
			}
			else
			{
				issue_create();
			}
		}
		else if (roll < 50)
		{
			const KUN_KOTEK uint32_t target = pick_alive_entity();

			if (target !=
			    zircon_DEF_COMMAND_HISTORY_INVALID_ENTITY_ID)
			{
				issue_add_component(target);
			}
			else
			{
				issue_create();
			}
		}
		else if (roll < 65)
		{
			const KUN_KOTEK uint32_t target = pick_alive_entity();

			if (target !=
			    zircon_DEF_COMMAND_HISTORY_INVALID_ENTITY_ID)
			{
				issue_edit_component(target);
			}
			else
			{
				issue_create();
			}
		}
		else if (roll < 75)
		{
			const KUN_KOTEK uint32_t target = pick_alive_entity();

			if (target !=
			    zircon_DEF_COMMAND_HISTORY_INVALID_ENTITY_ID)
			{
				issue_delete_component(target);
			}
			else
			{
				issue_create();
			}
		}
		else if (roll < 90)
		{
			issue_undo();
		}
		else
		{
			issue_redo();
		}
	}

	// (a) every executed command must be recorded
	EXPECT_EQ(
		executed_count,
		p_history->get_total_recorded_commands()
	);

	const KUN_KOTEK uint32_t final_node_id =
		p_history->get_cursor_node_id();

	// the history's watermark tracks every entity id it has ever
	// observed (pico_ecs never recycles ids, re-executions mint
	// fresh ones), resync the scan range from it
	if (p_history->get_entity_watermark() > entity_watermark)
	{
		entity_watermark = p_history->get_entity_watermark();
	}

	zircon_test_serialize_world(
		&env.factory,
		env.ecs_context(),
		entity_watermark,
		world_state_final
	);

	const KUN_KOTEK uint64_t final_hash = zircon_test_fnv1a(
		world_state_final.data(), world_state_final.size()
	);

	// (b) full undo to the origin restores the initial state
	KUN_KOTEK uint64_t undone_steps = 0;

	while (p_history->get_cursor_node_id() != 0)
	{
		p_history->Undo();
		++undone_steps;
	}

	KOTEK_MESSAGE(
		"[z6 stress]: {} commands executed, {} undo steps to "
		"the origin",
		executed_count,
		undone_steps
	);

	// undoing delete-commands minted fresh entity ids too, resync
	// the scan range so nothing alive can be missed
	if (p_history->get_entity_watermark() > entity_watermark)
	{
		entity_watermark = p_history->get_entity_watermark();
	}

	zircon_test_serialize_world(
		&env.factory,
		env.ecs_context(),
		entity_watermark,
		world_state_restored
	);

	const KUN_KOTEK uint64_t undone_hash = zircon_test_fnv1a(
		world_state_restored.data(),
		world_state_restored.size()
	);

	EXPECT_EQ(origin_hash, undone_hash);
	EXPECT_TRUE(zircon_test_byte_vectors_equal(
		world_state_origin, world_state_restored
	));

	// (c) full redo replays to the exact same final state
	while (p_history->get_cursor_node_id() != final_node_id)
	{
		p_history->Redo();
	}

	// redo minted fresh entity ids again, resync the scan range
	if (p_history->get_entity_watermark() > entity_watermark)
	{
		entity_watermark = p_history->get_entity_watermark();
	}

	zircon_test_serialize_world(
		&env.factory,
		env.ecs_context(),
		entity_watermark,
		world_state_restored
	);

	const KUN_KOTEK uint64_t redone_hash = zircon_test_fnv1a(
		world_state_restored.data(),
		world_state_restored.size()
	);

	// divergence diagnostics: dump both canonical world states so
	// the differing component json can be inspected offline (must
	// run BEFORE the EXPECTs: run_unit_tests sets gtest
	// break_on_failure, the first failed EXPECT aborts the
	// process)
	const bool is_redone_equal = zircon_test_byte_vectors_equal(
		world_state_final, world_state_restored
	);

	if (is_redone_equal == false)
	{
		const KUN_KOTEK size_t min_size =
			world_state_final.size() < world_state_restored.size()
			? world_state_final.size()
			: world_state_restored.size();

		KUN_KOTEK size_t first_diff = min_size;

		for (KUN_KOTEK size_t k = 0; k < min_size; ++k)
		{
			if (world_state_final[k] != world_state_restored[k])
			{
				first_diff = k;
				break;
			}
		}

		fprintf(
			stderr,
			"[z6 stress]: redo divergence, final size %zu, "
			"redone size %zu, first diff at byte %zu\n",
			world_state_final.size(),
			world_state_restored.size(), first_diff
		);

		const KUN_KOTEK size_t dump_from =
			first_diff > 200 ? first_diff - 200 : 0;

		int final_left = static_cast<int>(
			world_state_final.size() - dump_from
		);
		int redone_left = static_cast<int>(
			world_state_restored.size() - dump_from
		);

		if (final_left > 400)
			final_left = 400;
		if (redone_left > 400)
			redone_left = 400;

		fprintf(
			stderr, "[z6 stress]: final:  %.*s\n", final_left,
			world_state_final.data() + dump_from
		);
		fprintf(
			stderr, "[z6 stress]: redone: %.*s\n", redone_left,
			world_state_restored.data() + dump_from
		);
	}

	EXPECT_EQ(final_hash, redone_hash);
	EXPECT_TRUE(is_redone_equal);

	// (d) disk budget: the journal must compress to at least half
	// of its raw size (zstd on repetitive command payloads), and
	// the total disk usage must stay under an absolute cap
	const KUN_KOTEK uint64_t journal_disk_size =
		p_history->get_journal_file_size();
	const KUN_KOTEK uint64_t snapshot_disk_size =
		p_history->get_snapshot_file_size();
	const KUN_KOTEK uint64_t journal_raw_size =
		p_history->get_journal_raw_entry_bytes();

	KOTEK_MESSAGE(
		"[z6 stress]: journal raw {} bytes, journal disk {} "
		"bytes, snapshots disk {} bytes, snapshots count {}",
		journal_raw_size,
		journal_disk_size,
		snapshot_disk_size,
		p_history->get_total_snapshot_count()
	);

	EXPECT_LE(journal_disk_size * 2, journal_raw_size + 4096)
		<< "journal compression must be at least 2x";

	constexpr KUN_KOTEK uint64_t _k_disk_budget_bytes =
		64ULL * 1024ULL * 1024ULL;

	EXPECT_LE(
		journal_disk_size + snapshot_disk_size,
		_k_disk_budget_bytes
	);

	env.shutdown();
	delete &env;

	// retention across sessions: reopening the same journal must
	// restore the whole recorded history
	{
		zircon_test_history_env& env_reopen =
			*new zircon_test_history_env();
		env_reopen.initialize(_k_test_folder);

		zircon_editor_command_history* p_reopened_history =
			env_reopen.history();

		ASSERT_NE(p_reopened_history, nullptr);

		EXPECT_EQ(
			executed_count,
			p_reopened_history->get_total_recorded_commands()
		);

		env_reopen.shutdown();
		delete &env_reopen;
	}
}

TEST(Zircon_Editor, CommandHistory_Restore_Node_From_Snapshots)
{
	constexpr const char* _k_test_folder = "z6_restore_test";

	fprintf(stderr, "[z6]: restore test phase 1 (wipe)\n");

	{
		auto* p_config = new KUN_KOTEK KUN_CORE ktkFrameworkConfig();
		auto* p_filesystem = new KUN_KOTEK KUN_CORE ktkFileSystem();

		p_filesystem->Initialize(p_config);

		zircon_test_remove_streaming_folder(
			p_filesystem, _k_test_folder
		);

		p_filesystem->Shutdown();

		delete p_filesystem;
		delete p_config;
	}

	fprintf(stderr, "[z6]: restore test phase 2 (env init)\n");

	zircon_test_history_env& env = *new zircon_test_history_env();
	env.initialize(_k_test_folder);

	fprintf(stderr, "[z6]: restore test phase 3 (commands)\n");

	zircon_editor_command_history* p_history = env.history();

	ASSERT_NE(p_history, nullptr);

	// dense snapshots for the spot checks
	p_history->set_snapshot_interval(64);

	KUN_KOTEK unique_ptr_t<zircon_test_byte_buffer_t> p_world_state_scratch(
		new zircon_test_byte_buffer_t());
	auto& world_state_scratch = *p_world_state_scratch;

	KUN_KOTEK uint32_t entity_watermark = 16;

	KUN_KOTEK static_vector_t<
		KUN_KOTEK pair_t<KUN_KOTEK uint32_t, KUN_KOTEK uint64_t>,
		1024>
		node_hashes;

	// the world state text at node 64 (the first snapshot node)
	// for diffing against the restored state
	KUN_KOTEK unique_ptr_t<zircon_test_byte_buffer_t> p_world_state_at_64(
		new zircon_test_byte_buffer_t());
	auto& world_state_at_64 = *p_world_state_at_64;

	auto record_current_hash = [&]()
	{
		const KUN_KOTEK uint64_t hash = zircon_test_world_hash(
			&env.factory,
			env.ecs_context(),
			entity_watermark,
			world_state_scratch
		);

		node_hashes.push_back(
			{p_history->get_cursor_node_id(), hash}
		);

		if (p_history->get_cursor_node_id() == 64)
		{
			world_state_at_64.assign(
				world_state_scratch.begin(),
				world_state_scratch.end()
			);
		}
	};

	record_current_hash();

	// linear history: creates + component edits, no undo
	// interleaving
	constexpr KUN_KOTEK uint32_t _k_linear_command_count = 700;

	KUN_KOTEK static_vector_t<KUN_KOTEK uint32_t,
		_k_linear_command_count>
		alive_entities;

	KUN_KOTEK KUN_KTK mt19937_64 rng(0xC0FFEE);

	for (KUN_KOTEK uint32_t i = 0; i < _k_linear_command_count; ++i)
	{
		const KUN_KOTEK uint32_t roll =
			static_cast<KUN_KOTEK uint32_t>(rng() % 100);

		if (roll < 40 || alive_entities.empty())
		{
			unsigned char* p_memory =
				p_history->allocate_memory_for_command(
					sizeof(zircon_command_create_entity),
					"zircon_command_create_entity"
				);

			zircon_command_create_entity* p_command =
				new (p_memory) zircon_command_create_entity(
					&env.session_manager, &env.factory
				);

			p_history->ExecuteCommand(p_command);

			const KUN_KOTEK uint32_t new_id =
				static_cast<KUN_KOTEK uint32_t>(
					p_command->GetEntityID().id
				);

			if (new_id > entity_watermark)
				entity_watermark = new_id;

			alive_entities.push_back(new_id);
		}
		else
		{
			const KUN_KOTEK uint32_t live_id =
				alive_entities[rng() % alive_entities.size()];

			const KUN_KOTEK uint32_t component_index =
				static_cast<KUN_KOTEK uint32_t>(
					rng() % _k_component_pool_size
				);

			const eZirconComponentType component_type =
				_k_component_pool[component_index];

			if (env.factory.has_component(
					env.ecs_context(),
					KUN_KOTEK entity_t{live_id},
					component_type
				))
			{
				// mutate then delete the component so the
				// delta carries content
				if (component_type ==
				    eZirconComponentType::
					    kzircon_component_transform)
				{
					zircon_component_transform* p_transform =
						static_cast<
							zircon_component_transform*>(
							env.factory
								.get_component_by_enum(
									env.ecs_context(),
									KUN_KOTEK entity_t{live_id},
									component_type
								)
						);

					if (p_transform)
					{
						p_transform->set_position(
							KUN_KOTEK KUN_MATH vec3f_t{
								static_cast<float>(i % 50),
								static_cast<float>(
									(i / 3) % 40
								),
								static_cast<float>(
									(i / 7) % 30
								)}
						);
					}
				}

				unsigned char* p_memory =
					p_history->allocate_memory_for_command(
						sizeof(
							zircon_command_delete_component_from_entity
						),
						"zircon_command_delete_component_from_"
						"entity"
					);

				zircon_command_delete_component_from_entity*
					p_command = new (p_memory)
						zircon_command_delete_component_from_entity(
							&env.session_manager,
							&env.factory,
							KUN_KOTEK entity_t{live_id},
							zircon_translate_component_type_enum_to_string(
								component_type
							)
						);

				p_history->ExecuteCommand(p_command);
			}
			else
			{
				unsigned char* p_memory =
					p_history->allocate_memory_for_command(
						sizeof(
							zircon_command_add_component_to_entity
						),
						"zircon_command_add_component_to_entity"
					);

				zircon_command_add_component_to_entity*
					p_command = new (p_memory)
						zircon_command_add_component_to_entity(
							&env.session_manager,
							KUN_KOTEK entity_t{live_id},
							zircon_translate_component_type_enum_to_string(
								component_type
							)
						);

				p_history->ExecuteCommand(p_command);
			}
		}

		record_current_hash();
	}

	ASSERT_EQ(
		node_hashes.size(),
		static_cast<KUN_KOTEK size_t>(_k_linear_command_count) + 1
	);

	fprintf(stderr, "[z6]: restore test phase 4 (restore probes)\n");

	// deterministic bisect: restoring the snapshot node itself must
	// be exact, then step forward to find the first divergence
	for (KUN_KOTEK uint32_t node_id = 64; node_id <= 256; ++node_id)
	{
		if (p_history->restore_node(node_id) == false)
		{
			fprintf(
				stderr, "[z6]: restore_node(%u) failed\n", node_id
			);
			break;
		}

		if (p_history->get_entity_watermark() >
		    entity_watermark)
		{
			entity_watermark =
				p_history->get_entity_watermark();
		}

		const KUN_KOTEK uint64_t restored_hash =
			zircon_test_world_hash(
				&env.factory,
				env.ecs_context(),
				entity_watermark,
				world_state_scratch
			);

		if (restored_hash != node_hashes[node_id].second)
		{
			fprintf(
				stderr,
				"[z6]: FIRST DIVERGENCE at node %u (recorded "
				"%llu vs restored %llu)\n",
				node_id, node_hashes[node_id].second,
				restored_hash
			);

			if (node_id == 64)
			{
				const KUN_KOTEK size_t min_size =
					world_state_at_64.size() <
							world_state_scratch.size()
					? world_state_at_64.size()
					: world_state_scratch.size();

				KUN_KOTEK size_t first_diff = min_size;

				for (KUN_KOTEK size_t k = 0; k < min_size; ++k)
				{
					if (world_state_at_64[k] !=
					    world_state_scratch[k])
					{
						first_diff = k;
						break;
					}
				}

				fprintf(
					stderr,
					"[z6]: recorded size %zu, restored size "
					"%zu, first diff at byte %zu\n",
					world_state_at_64.size(),
					world_state_scratch.size(), first_diff
				);

				const KUN_KOTEK size_t dump_from =
					first_diff > 40 ? first_diff - 40 : 0;

				fprintf(
					stderr, "[z6]: recorded: %.*s\n",
					120,
					world_state_at_64.data() + dump_from
				);
				fprintf(
					stderr, "[z6]: restored: %.*s\n",
					120,
					world_state_scratch.data() + dump_from
				);
			}

			break;
		}
	}

	// snapshots must exist for a 700 command history with
	// interval 64
	EXPECT_GE(p_history->get_total_snapshot_count(), 5);

	// spot check: restoring arbitrary nodes must reproduce the
	// world state captured at that node (snapshot + journal
	// replay path)
	for (KUN_KOTEK uint32_t probe = 0; probe < 64; ++probe)
	{
		const KUN_KOTEK uint32_t node_id = static_cast<
			KUN_KOTEK uint32_t>(rng() % node_hashes.size());

		fprintf(
			stderr, "[z6]: probe %u restore_node(%u)\n", probe,
			node_id
		);

		{
			ASSERT_TRUE(p_history->restore_node(node_id));

			// restore creates entities with fresh ids, resync the
			// scan watermark
			if (p_history->get_entity_watermark() >
			    entity_watermark)
			{
				entity_watermark =
					p_history->get_entity_watermark();
			}

			const KUN_KOTEK uint64_t restored_hash =
				zircon_test_world_hash(
					&env.factory,
					env.ecs_context(),
					entity_watermark,
					world_state_scratch
				);

			EXPECT_EQ(node_hashes[node_id].second, restored_hash)
				<< "restore_node(" << node_id
				<< ") produced a different world state";
		}
	}

	// restoring the last node must equal the final state
	ASSERT_TRUE(p_history->restore_node(
		static_cast<KUN_KOTEK uint32_t>(
			p_history->get_total_recorded_commands()
		)
	));

	if (p_history->get_entity_watermark() > entity_watermark)
	{
		entity_watermark = p_history->get_entity_watermark();
	}

	const KUN_KOTEK uint64_t restored_final_hash =
		zircon_test_world_hash(
			&env.factory,
			env.ecs_context(),
			entity_watermark,
			world_state_scratch
		);

	EXPECT_EQ(
		node_hashes.back().second, restored_final_hash
	);

	fprintf(stderr, "[z6]: restore test phase 5 (shutdown)\n");

	env.shutdown();
	delete &env;
}

using zircon_pass_editor_gizmo_own =
	no_streaming::zircon_render_graph_pass_editor_gizmo_own_bgfx;

// functional proof for task Z3 P2e's drag-END contract: the gizmo's
// per-frame live preview mutates the transform component directly, and
// the mouse-release commit issues exactly ONE
// zircon_command_edit_component_state through the real history whose
// before-state is the drag-START state (not the preview) — so undo
// restores the pre-drag transform and redo replays the drag's result
TEST(Zircon_Editor, CommandHistory_GizmoDragEndEditCommand)
{
	constexpr const char* _k_test_folder = "z6_gizmo_drag_end_test";

	// fresh journal per run
	{
		auto* p_config = new KUN_KOTEK KUN_CORE ktkFrameworkConfig();
		auto* p_filesystem = new KUN_KOTEK KUN_CORE ktkFileSystem();

		p_filesystem->Initialize(p_config);

		zircon_test_remove_streaming_folder(
			p_filesystem, _k_test_folder
		);

		p_filesystem->Shutdown();

		delete p_filesystem;
		delete p_config;
	}

	// heap allocated like every history fixture (the console alone is
	// ~1 MB of stack)
	zircon_test_history_env& env = *new zircon_test_history_env();
	env.initialize(_k_test_folder);

	zircon_editor_command_history* p_history = env.history();

	ASSERT_NE(p_history, nullptr);
	ASSERT_EQ(p_history->get_total_recorded_commands(), 0);

	// unjournaled scene setup: one entity with a transform (the test
	// tracks the gizmo's edit command only)
	KUN_KOTEK entity_t entity =
		env.factory.create_entity(env.ecs_context());

	env.factory.create_component(env.ecs_context(), entity,
		eZirconComponentType::kzircon_component_transform);

	zircon_component_transform* p_transform =
		static_cast<zircon_component_transform*>(
			env.factory.get_component_by_enum(env.ecs_context(), entity,
				eZirconComponentType::kzircon_component_transform));

	ASSERT_NE(p_transform, nullptr);

	p_transform->set_position(KUN_KOTEK KUN_MATH vec3f_t(1.0f, 2.0f, 3.0f));
	p_transform->set_scale(KUN_KOTEK KUN_MATH vec3f_t(1.0f, 1.0f, 1.0f));
	p_transform->set_rotation(
		KUN_KOTEK KUN_MATH quatf_t(0.0f, 0.0f, 0.0f, 1.0f));

	// the pass's drag flow: the start state is captured at mouse-down
	// (these PODs are the drag context's start capture)...
	const float start_position[3] = {1.0f, 2.0f, 3.0f};
	const float start_scale[3] = {1.0f, 1.0f, 1.0f};
	const float start_rotation[4] = {0.0f, 0.0f, 0.0f, 1.0f};

	// ...the live preview writes the dragged state straight into the
	// component (an X-axis drag of +3)...
	p_transform->set_position(KUN_KOTEK KUN_MATH vec3f_t(4.0f, 2.0f, 3.0f));

	// ...and mouse release commits through the pass's static — the
	// exact call the pass makes from OnUpdate
	ASSERT_TRUE(zircon_pass_editor_gizmo_own::commit_drag_edit(
		&env.session_manager, &env.factory, p_history,
		env.ecs_context(), entity, start_position, start_scale,
		start_rotation));

	// one journaled command; the world holds the dragged state
	EXPECT_EQ(p_history->get_total_recorded_commands(), 1);

	p_transform = static_cast<zircon_component_transform*>(
		env.factory.get_component_by_enum(env.ecs_context(), entity,
			eZirconComponentType::kzircon_component_transform));

	ASSERT_NE(p_transform, nullptr);

	EXPECT_FLOAT_EQ(p_transform->get_position().x(), 4.0f);
	EXPECT_FLOAT_EQ(p_transform->get_position().y(), 2.0f);
	EXPECT_FLOAT_EQ(p_transform->get_position().z(), 3.0f);

	// undo restores the drag-START state (the command's before is not
	// the preview that sat in the component at commit time)
	p_history->Undo();

	p_transform = static_cast<zircon_component_transform*>(
		env.factory.get_component_by_enum(env.ecs_context(), entity,
			eZirconComponentType::kzircon_component_transform));

	ASSERT_NE(p_transform, nullptr);

	EXPECT_FLOAT_EQ(p_transform->get_position().x(), 1.0f);
	EXPECT_FLOAT_EQ(p_transform->get_position().y(), 2.0f);
	EXPECT_FLOAT_EQ(p_transform->get_position().z(), 3.0f);

	// redo replays the drag's result
	p_history->Redo();

	p_transform = static_cast<zircon_component_transform*>(
		env.factory.get_component_by_enum(env.ecs_context(), entity,
			eZirconComponentType::kzircon_component_transform));

	ASSERT_NE(p_transform, nullptr);

	EXPECT_FLOAT_EQ(p_transform->get_position().x(), 4.0f);
	EXPECT_FLOAT_EQ(p_transform->get_position().y(), 2.0f);
	EXPECT_FLOAT_EQ(p_transform->get_position().z(), 3.0f);

	env.shutdown();
	delete &env;
}

// functional proof for task Z3 P2f's drag-END contract on the ImGuizmo
// path: the variant's hosting window writes Manipulate's matrix into the
// component as the live preview and on the mouse-release edge commits
// through the SHARED zircon_gizmo_commit_transform_drag_edit (the own
// gizmo pass's commit_drag_edit forwards to the same helper — the P2e
// test above pins that side). This test drives the helper exactly the
// way the window does: preview first, then one journaled command whose
// before-state is the drag-START state — undo restores the pre-drag
// transform, redo replays the drag's result
TEST(Zircon_Editor, CommandHistory_GizmoImguizmoDragEndEditCommand)
{
	constexpr const char* _k_test_folder = "z6_gizmo_imguizmo_drag_end_test";

	// fresh journal per run
	{
		auto* p_config = new KUN_KOTEK KUN_CORE ktkFrameworkConfig();
		auto* p_filesystem = new KUN_KOTEK KUN_CORE ktkFileSystem();

		p_filesystem->Initialize(p_config);

		zircon_test_remove_streaming_folder(
			p_filesystem, _k_test_folder
		);

		p_filesystem->Shutdown();

		delete p_filesystem;
		delete p_config;
	}

	// heap allocated like every history fixture (the console alone is
	// ~1 MB of stack)
	zircon_test_history_env& env = *new zircon_test_history_env();
	env.initialize(_k_test_folder);

	zircon_editor_command_history* p_history = env.history();

	ASSERT_NE(p_history, nullptr);
	ASSERT_EQ(p_history->get_total_recorded_commands(), 0);

	// unjournaled scene setup: one entity with a transform
	KUN_KOTEK entity_t entity =
		env.factory.create_entity(env.ecs_context());

	env.factory.create_component(env.ecs_context(), entity,
		eZirconComponentType::kzircon_component_transform);

	zircon_component_transform* p_transform =
		static_cast<zircon_component_transform*>(
			env.factory.get_component_by_enum(env.ecs_context(), entity,
				eZirconComponentType::kzircon_component_transform));

	ASSERT_NE(p_transform, nullptr);

	const float half_sqrt2 = 0.70710678118654752f;

	p_transform->set_position(KUN_KOTEK KUN_MATH vec3f_t(1.0f, 2.0f, 3.0f));
	p_transform->set_scale(KUN_KOTEK KUN_MATH vec3f_t(1.0f, 1.0f, 1.0f));
	p_transform->set_rotation(
		KUN_KOTEK KUN_MATH quatf_t(0.0f, 0.0f, 0.0f, 1.0f));

	// the window's drag flow: the start state is the pre-Manipulate
	// capture of the drag's first frame (position xyz, scale xyz, the
	// rotation quaternion x,y,z,w)...
	const float start_position[3] = {1.0f, 2.0f, 3.0f};
	const float start_scale[3] = {1.0f, 1.0f, 1.0f};
	const float start_rotation[4] = {0.0f, 0.0f, 0.0f, 1.0f};

	// ...the live preview decomposes Manipulate's matrix straight into
	// the component (here: a translate AND a 90-degree-Y rotate, the
	// mixed edit a universal drag produces)...
	p_transform->set_position(KUN_KOTEK KUN_MATH vec3f_t(4.0f, 2.0f, 3.0f));
	p_transform->set_rotation(
		KUN_KOTEK KUN_MATH quatf_t(0.0f, half_sqrt2, 0.0f, half_sqrt2));

	// ...and the release edge commits through the shared helper — the
	// exact call the imguizmo window makes from its Draw
	ASSERT_TRUE(zircon_gizmo_commit_transform_drag_edit(
		&env.session_manager, &env.factory, p_history,
		env.ecs_context(), entity, start_position, start_scale,
		start_rotation));

	// one journaled command; the world holds the dragged state
	EXPECT_EQ(p_history->get_total_recorded_commands(), 1);

	p_transform = static_cast<zircon_component_transform*>(
		env.factory.get_component_by_enum(env.ecs_context(), entity,
			eZirconComponentType::kzircon_component_transform));

	ASSERT_NE(p_transform, nullptr);

	EXPECT_FLOAT_EQ(p_transform->get_position().x(), 4.0f);
	EXPECT_FLOAT_EQ(p_transform->get_position().y(), 2.0f);
	EXPECT_FLOAT_EQ(p_transform->get_position().z(), 3.0f);
	EXPECT_FLOAT_EQ(p_transform->get_rotation().y(), half_sqrt2);
	EXPECT_FLOAT_EQ(p_transform->get_rotation().w(), half_sqrt2);

	// undo restores the drag-START state (position AND rotation — the
	// command's before is not the preview that sat in the component at
	// commit time)
	p_history->Undo();

	p_transform = static_cast<zircon_component_transform*>(
		env.factory.get_component_by_enum(env.ecs_context(), entity,
			eZirconComponentType::kzircon_component_transform));

	ASSERT_NE(p_transform, nullptr);

	EXPECT_FLOAT_EQ(p_transform->get_position().x(), 1.0f);
	EXPECT_FLOAT_EQ(p_transform->get_position().y(), 2.0f);
	EXPECT_FLOAT_EQ(p_transform->get_position().z(), 3.0f);
	EXPECT_FLOAT_EQ(p_transform->get_rotation().y(), 0.0f);
	EXPECT_FLOAT_EQ(p_transform->get_rotation().w(), 1.0f);

	// redo replays the drag's result
	p_history->Redo();

	p_transform = static_cast<zircon_component_transform*>(
		env.factory.get_component_by_enum(env.ecs_context(), entity,
			eZirconComponentType::kzircon_component_transform));

	ASSERT_NE(p_transform, nullptr);

	EXPECT_FLOAT_EQ(p_transform->get_position().x(), 4.0f);
	EXPECT_FLOAT_EQ(p_transform->get_rotation().y(), half_sqrt2);
	EXPECT_FLOAT_EQ(p_transform->get_rotation().w(), half_sqrt2);

	env.shutdown();
	delete &env;
}

// functional proof for task Z3 P2h's exclusion rule: persisting the
// active game render pass set writes the scene.json metadata SIBLING
// only — the undo/redo journal gains no entries and its file does not
// grow (pass-set changes are config/editor state, not world state);
// the metadata itself survives a journal reopen alongside the history
TEST(Zircon_Editor, CommandHistory_PassSetExcludedFromJournal)
{
	constexpr const char* _k_test_folder =
		"z3_p2h_journal_exclusion_test";

	// a custom set (the default game's reversed order) so the
	// roundtrip can not pass on a stale/default value
	constexpr const char* _k_pass_set =
		"no_streaming::zircon_render_graph_pass_model_static_bgfx,"
		"no_streaming::zircon_render_graph_pass_present_bgfx";

	// fresh journal per run
	{
		auto* p_config = new KUN_KOTEK KUN_CORE ktkFrameworkConfig();
		auto* p_filesystem = new KUN_KOTEK KUN_CORE ktkFileSystem();

		p_filesystem->Initialize(p_config);

		zircon_test_remove_streaming_folder(
			p_filesystem, _k_test_folder
		);

		p_filesystem->Shutdown();

		delete p_filesystem;
		delete p_config;
	}

	// heap allocated like every history fixture (the console alone is
	// ~1 MB of stack)
	zircon_test_history_env& env = *new zircon_test_history_env();
	env.initialize(_k_test_folder);

	zircon_editor_command_history* p_history = env.history();

	ASSERT_NE(p_history, nullptr);
	ASSERT_EQ(p_history->get_total_recorded_commands(), 0);

	// one real journaled command, so the journal holds content the
	// metadata write could pollute (the gizmo drag-end commit — the
	// simplest single-command flow this suite already drives)
	KUN_KOTEK entity_t entity =
		env.factory.create_entity(env.ecs_context());

	env.factory.create_component(env.ecs_context(), entity,
		eZirconComponentType::kzircon_component_transform);

	zircon_component_transform* p_transform =
		static_cast<zircon_component_transform*>(
			env.factory.get_component_by_enum(env.ecs_context(), entity,
				eZirconComponentType::kzircon_component_transform));

	ASSERT_NE(p_transform, nullptr);

	p_transform->set_position(KUN_KOTEK KUN_MATH vec3f_t(1.0f, 2.0f, 3.0f));
	p_transform->set_scale(KUN_KOTEK KUN_MATH vec3f_t(1.0f, 1.0f, 1.0f));
	p_transform->set_rotation(
		KUN_KOTEK KUN_MATH quatf_t(0.0f, 0.0f, 0.0f, 1.0f));

	const float start_position[3] = {1.0f, 2.0f, 3.0f};
	const float start_scale[3] = {1.0f, 1.0f, 1.0f};
	const float start_rotation[4] = {0.0f, 0.0f, 0.0f, 1.0f};

	p_transform->set_position(KUN_KOTEK KUN_MATH vec3f_t(4.0f, 2.0f, 3.0f));

	ASSERT_TRUE(zircon_gizmo_commit_transform_drag_edit(
		&env.session_manager, &env.factory, p_history,
		env.ecs_context(), entity, start_position, start_scale,
		start_rotation));

	ASSERT_EQ(p_history->get_total_recorded_commands(), 1);

	const KUN_KOTEK uint64_t journal_size_before =
		p_history->get_journal_file_size();

	// the P2h persistence moment: the active game pass set lands in
	// the scene folder as scene.json
	ASSERT_TRUE(zircon_scene_metadata::save_render_passes(
		&env.filesystem, p_history->get_streaming_folder_path(),
		_k_pass_set));

	// the exclusion rule: nothing entered the journal — not an entry,
	// not a byte
	EXPECT_EQ(p_history->get_total_recorded_commands(), 1);
	EXPECT_EQ(
		p_history->get_journal_file_size(), journal_size_before);

	// scene.json exists as a SIBLING of the journal pair
	ktk_filesystem_path scene_metadata_path(
		p_history->get_streaming_folder_path());
	scene_metadata_path /= kZirconSceneMetadata_FileName;

	EXPECT_TRUE(env.filesystem.Is_Exists(scene_metadata_path));

	// roundtrip through the real scene folder
	KUN_KOTEK static_cstring_t<
		ZIRCON_DEF_CONFIG_RENDER_PASS_LIST_MAX_LENGTH>
		loaded;

	ASSERT_TRUE(zircon_scene_metadata::load_render_passes(
		&env.filesystem, p_history->get_streaming_folder_path(),
		loaded));
	EXPECT_STREQ(loaded.c_str(), _k_pass_set);

	env.shutdown();
	delete &env;

	// a journal reopen (the scene "load" path) sees exactly the one
	// journaled command — the metadata write added nothing — and the
	// pass set is still there
	zircon_test_history_env& env_reopened =
		*new zircon_test_history_env();
	env_reopened.initialize(_k_test_folder);

	p_history = env_reopened.history();

	ASSERT_NE(p_history, nullptr);
	EXPECT_EQ(p_history->get_total_recorded_commands(), 1);

	loaded.clear();

	ASSERT_TRUE(zircon_scene_metadata::load_render_passes(
		&env_reopened.filesystem,
		p_history->get_streaming_folder_path(), loaded));
	EXPECT_STREQ(loaded.c_str(), _k_pass_set);

	env_reopened.shutdown();
	delete &env_reopened;
}

// 2026-09-04 regression (owner repro): create an entity (the object
// list's "Add" path), then add zircon_component_sdk_camera to it (the
// inspector's "Add component" path) aborted the run. Neither sdk_camera
// nor sdk_input sat in the stress component pool, so the journaled
// component commands were never exercised against the sdk_* types —
// this test pins the full add -> undo -> redo -> delete -> undo cycle
// for sdk_camera through the exact command classes the console commands
// (C1) instantiate
TEST(Zircon_Editor, CommandHistory_SdkCameraComponentAddDeleteUndoRedo)
{
	constexpr const char* _k_test_folder = "z6_sdk_camera_component_test";

	{
		auto* p_config = new KUN_KOTEK KUN_CORE ktkFrameworkConfig();
		auto* p_filesystem = new KUN_KOTEK KUN_CORE ktkFileSystem();

		p_filesystem->Initialize(p_config);

		zircon_test_remove_streaming_folder(p_filesystem, _k_test_folder);

		p_filesystem->Shutdown();

		delete p_filesystem;
		delete p_config;
	}

	zircon_test_history_env& env = *new zircon_test_history_env();
	env.initialize(_k_test_folder);

	zircon_editor_command_history* p_history = env.history();

	ASSERT_NE(p_history, nullptr);
	ASSERT_EQ(p_history->get_total_recorded_commands(), 0);

	// unjournaled scene setup: the fresh entity the repro starts from
	KUN_KOTEK entity_t entity =
		env.factory.create_entity(env.ecs_context());

	EXPECT_TRUE(env.factory.is_valid_entity(env.ecs_context(), entity));

	// the inspector's "Add component": the journaled add for sdk_camera
	{
		unsigned char* p_memory =
			p_history->allocate_memory_for_command(
				sizeof(zircon_command_add_component_to_entity),
				"zircon_command_add_component_to_entity"
			);

		zircon_command_add_component_to_entity* p_command =
			new (p_memory) zircon_command_add_component_to_entity(
				&env.session_manager, entity, "zircon_component_sdk_camera"
			);

		p_history->ExecuteCommand(p_command);
	}

	EXPECT_EQ(p_history->get_total_recorded_commands(), 1);

	EXPECT_TRUE(env.factory.has_component(env.ecs_context(), entity,
		eZirconComponentType::kzircon_component_sdk_camera));

	// undo removes it...
	p_history->Undo();

	EXPECT_FALSE(env.factory.has_component(env.ecs_context(), entity,
		eZirconComponentType::kzircon_component_sdk_camera));

	// ...redo restores it
	p_history->Redo();

	EXPECT_TRUE(env.factory.has_component(env.ecs_context(), entity,
		eZirconComponentType::kzircon_component_sdk_camera));

	// the inspector's "Delete component from list box": the journaled
	// delete with its state capture
	{
		unsigned char* p_memory =
			p_history->allocate_memory_for_command(
				sizeof(zircon_command_delete_component_from_entity),
				"zircon_command_delete_component_from_entity"
			);

		zircon_command_delete_component_from_entity* p_command =
			new (p_memory)
				zircon_command_delete_component_from_entity(
					&env.session_manager, &env.factory, entity,
					"zircon_component_sdk_camera"
				);

		p_history->ExecuteCommand(p_command);
	}

	EXPECT_EQ(p_history->get_total_recorded_commands(), 2);

	EXPECT_FALSE(env.factory.has_component(env.ecs_context(), entity,
		eZirconComponentType::kzircon_component_sdk_camera));

	// undo restores the component with its captured state
	p_history->Undo();

	EXPECT_TRUE(env.factory.has_component(env.ecs_context(), entity,
		eZirconComponentType::kzircon_component_sdk_camera));

	env.shutdown();
	delete &env;
}

// 2026-11-02 regression (owner repro): on the bootstrap entity (sdk_camera
// + sdk_input + transform), deleting sdk_input through the journaled
// delete-component command and then undo/redo-ing it crashed the game.
// The re-created component must have the engine input manager wired
// again — calling the driver path here would crash on a null inner
// input if the recreation skipped it
TEST(Zircon_Editor, SdkInputComponentDeleteUndoRedoRecreationIsWired)
{
	constexpr const char* _k_test_folder = "z6_sdk_input_repro_test";

	{
		auto* p_config = new KUN_KOTEK KUN_CORE ktkFrameworkConfig();
		auto* p_filesystem = new KUN_KOTEK KUN_CORE ktkFileSystem();

		p_filesystem->Initialize(p_config);

		zircon_test_remove_streaming_folder(p_filesystem, _k_test_folder);

		p_filesystem->Shutdown();

		delete p_filesystem;
		delete p_config;
	}

	zircon_test_history_env& env = *new zircon_test_history_env();
	env.initialize(_k_test_folder);

	// mirror the app's boot: initialize the engine input manager
	// (zircon_game_manager::initialize_input does exactly this)
	env.input.Initialize(
		KUN_KOTEK KUN_CORE eInputPlatformBackend::kPlatformBackend_GLFW3);

	zircon_editor_command_history* p_history = env.history();

	ASSERT_NE(p_history, nullptr);
	ASSERT_EQ(p_history->get_total_recorded_commands(), 0);

	KUN_KOTEK entity_t id = zircon_editor_ensure_sdk_bootstrap_entity(
		&env.factory, env.ecs_context(),
		env.world.get_entity_count_max_limit());

	ASSERT_FALSE(ecs_is_invalid_entity(id));

	// sanity: the freshly created sdk_input has a LIVE inner input (the
	// driver path the session calls per frame)
	auto* p_sdk_input = static_cast<zircon_component_sdk_input*>(
		env.factory.get_component_by_enum(env.ecs_context(), id,
			eZirconComponentType::kzircon_component_sdk_input));

	ASSERT_NE(p_sdk_input, nullptr);
	EXPECT_FALSE(p_sdk_input->get_input().is_key_holding(
		KUN_KOTEK KUN_CORE eInputAllKeys::kCM_KEY_RIGHT));

	// delete sdk_input through the journaled command, then undo it back
	{
		unsigned char* p_memory =
			p_history->allocate_memory_for_command(
				sizeof(zircon_command_delete_component_from_entity),
				"zircon_command_delete_component_from_entity");

		zircon_command_delete_component_from_entity* p_command =
			new (p_memory) zircon_command_delete_component_from_entity(
				&env.session_manager, &env.factory, id,
				"zircon_component_sdk_input");

		p_history->ExecuteCommand(p_command);
	}

	EXPECT_FALSE(env.factory.has_component(env.ecs_context(), id,
		eZirconComponentType::kzircon_component_sdk_input));

	p_history->Undo();

	ASSERT_TRUE(env.factory.has_component(env.ecs_context(), id,
		eZirconComponentType::kzircon_component_sdk_input));

	// the re-created component must have the engine input manager wired
	// again — calling the driver path here would crash on a null inner
	// input if the recreation skipped it
	p_sdk_input = static_cast<zircon_component_sdk_input*>(
		env.factory.get_component_by_enum(env.ecs_context(), id,
			eZirconComponentType::kzircon_component_sdk_input));

	ASSERT_NE(p_sdk_input, nullptr);
	EXPECT_FALSE(p_sdk_input->get_input().is_key_holding(
		KUN_KOTEK KUN_CORE eInputAllKeys::kCM_KEY_RIGHT));

	// redo deletes it again, undo recreates it once more — the contract
	// must hold on EVERY recreation, not only the first
	p_history->Redo();

	EXPECT_FALSE(env.factory.has_component(env.ecs_context(), id,
		eZirconComponentType::kzircon_component_sdk_input));

	p_history->Undo();

	p_sdk_input = static_cast<zircon_component_sdk_input*>(
		env.factory.get_component_by_enum(env.ecs_context(), id,
			eZirconComponentType::kzircon_component_sdk_input));

	ASSERT_NE(p_sdk_input, nullptr);
	EXPECT_FALSE(p_sdk_input->get_input().is_key_holding(
		KUN_KOTEK KUN_CORE eInputAllKeys::kCM_KEY_RIGHT));

	env.shutdown();
	delete &env;
}

		#endif

#if ZIRCON_DEF_UNIT_TEST_COMMAND_HISTORY == 1

namespace
{
	KUN_KOTEK uint16_t zircon_test_json_leaf_count(
		const KUN_KOTEK KUN_KTK KUN_JSON value& value)
	{
		if (value.is_object())
		{
			KUN_KOTEK uint16_t count = 0;
			for (const auto& entry : value.as_object())
				count += zircon_test_json_leaf_count(entry.value());
			return count;
		}

		if (value.is_array())
		{
			const auto& array = value.as_array();
			if (array.empty())
				return 1;

			KUN_KOTEK uint16_t count = 0;
			for (const auto& child : array)
				count += zircon_test_json_leaf_count(child);
			return count;
		}

		return value.is_null() ? 0 : 1;
	}

	// Changes exactly one serialized scalar (or an empty array) selected by
	// ordinal. Floats become small integers so json -> float -> json is exact;
	// enum defaults + 1 select another valid enumerator for the current types.
	bool zircon_test_mutate_json_leaf(KUN_KOTEK KUN_KTK KUN_JSON value& value,
		KUN_KOTEK uint16_t target, KUN_KOTEK uint16_t& cursor)
	{
		if (value.is_object())
		{
			for (auto& entry : value.as_object())
			{
				if (zircon_test_mutate_json_leaf(
						entry.value(), target, cursor))
					return true;
			}
			return false;
		}

		if (value.is_array())
		{
			auto& array = value.as_array();
			if (array.empty() == false)
			{
				for (auto& child : array)
				{
					if (zircon_test_mutate_json_leaf(child, target, cursor))
						return true;
				}
				return false;
			}

			if (cursor++ != target)
				return false;
			array.push_back(KUN_KOTEK uint64_t{1});
			return true;
		}

		if (value.is_null())
			return false;

		if (cursor++ != target)
			return false;

		if (value.is_bool())
		{
			value = !value.as_bool();
			return true;
		}
		if (value.is_int64())
		{
			value = value.as_int64() + 1;
			return true;
		}
		if (value.is_uint64())
		{
			value = value.as_uint64() + 1;
			return true;
		}
		if (value.is_double())
		{
			value = value.as_double() == 2.0 ? 3.0 : 2.0;
			return true;
		}
		if (value.is_string())
		{
			value = "ut";
			return true;
		}
		return false;
	}

	void zircon_test_reset_history_folder(const char* p_folder_name)
	{
		auto* p_config = new KUN_KOTEK KUN_CORE ktkFrameworkConfig();
		auto* p_filesystem = new KUN_KOTEK KUN_CORE ktkFileSystem();
		p_filesystem->Initialize(p_config);
		zircon_test_remove_streaming_folder(p_filesystem, p_folder_name);
		p_filesystem->Shutdown();
		delete p_filesystem;
		delete p_config;
	}

	void zircon_test_history_add_component(zircon_test_history_env& env,
		zircon_editor_command_history* p_history, KUN_KOTEK entity_t entity,
		eZirconComponentType component_type)
	{
		unsigned char* p_memory = p_history->allocate_memory_for_command(
			sizeof(zircon_command_add_component_to_entity),
			"zircon_command_add_component_to_entity");
		auto* p_command = new (p_memory) zircon_command_add_component_to_entity(
			&env.session_manager, entity,
			zircon_translate_component_type_enum_to_string(component_type));
		p_history->ExecuteCommand(p_command);
	}

	void zircon_test_history_delete_component(zircon_test_history_env& env,
		zircon_editor_command_history* p_history, KUN_KOTEK entity_t entity,
		eZirconComponentType component_type)
	{
		unsigned char* p_memory = p_history->allocate_memory_for_command(
			sizeof(zircon_command_delete_component_from_entity),
			"zircon_command_delete_component_from_entity");
		auto* p_command = new (p_memory)
			zircon_command_delete_component_from_entity(&env.session_manager,
				&env.factory, entity,
				zircon_translate_component_type_enum_to_string(component_type));
		p_history->ExecuteCommand(p_command);
	}

	void zircon_test_history_edit_component(zircon_test_history_env& env,
		zircon_editor_command_history* p_history, KUN_KOTEK entity_t entity,
		eZirconComponentType component_type,
		const KUN_KOTEK KUN_KTK KUN_JSON value& state_after)
	{
		unsigned char* p_memory = p_history->allocate_memory_for_command(
			sizeof(zircon_command_edit_component_state),
			"zircon_command_edit_component_state");
		auto* p_command = new (p_memory) zircon_command_edit_component_state(
			&env.session_manager, &env.factory, entity,
			zircon_translate_component_type_enum_to_string(component_type),
			state_after);
		p_history->ExecuteCommand(p_command);
	}

	void zircon_test_expect_component_state(zircon_test_history_env& env,
		KUN_KOTEK entity_t entity, eZirconComponentType component_type,
		const KUN_KOTEK KUN_KTK KUN_JSON value& expected, const char* p_stage)
	{
		const char* p_component_name =
			zircon_translate_component_type_enum_to_string(component_type);
		auto* p_component = env.factory.get_component_by_enum(
			env.ecs_context(), entity, component_type);
		ASSERT_NE(p_component, nullptr) << p_component_name << ": " << p_stage;

		const auto actual_text = KUN_KOTEK KUN_KTK KUN_JSON serialize(
			zircon_test_serialize_component_json(p_component));
		const auto expected_text = KUN_KOTEK KUN_KTK KUN_JSON serialize(expected);
		EXPECT_STREQ(actual_text.c_str(), expected_text.c_str())
			<< p_component_name << ": " << p_stage;
	}
}

// Functional proof for the Z14 matrix: every registered component executes
// add/delete, and every serialized scalar (including nested array/object
// leaves) executes an independent edit -> undo -> redo -> undo. Assertions
// compare the real component's complete serialized state, not just presence.
TEST(Zircon_Editor, CommandHistory_AllComponentsEverySerializedFieldUndoRedo)
{
	constexpr const char* _k_test_folder = "z6_all_component_fields_test";
	zircon_test_reset_history_folder(_k_test_folder);

	zircon_test_history_env& env = *new zircon_test_history_env();
	env.initialize(_k_test_folder);
	zircon_editor_command_history* p_history = env.history();
	ASSERT_NE(p_history, nullptr);

	KUN_KOTEK entity_t entity = env.factory.create_entity(env.ecs_context());
	ASSERT_TRUE(env.factory.is_valid_entity(env.ecs_context(), entity));

	KUN_KOTEK uint64_t field_case_count = 0;
	constexpr int component_count =
		static_cast<int>(eZirconComponentType::kunknown);

	for (int component_index = 0; component_index < component_count;
	     ++component_index)
	{
		const eZirconComponentType component_type =
			static_cast<eZirconComponentType>(component_index);
		const char* p_component_name =
			zircon_translate_component_type_enum_to_string(component_type);
		SCOPED_TRACE(p_component_name);

		ASSERT_FALSE(env.factory.has_component(
			env.ecs_context(), entity, component_type));
		zircon_test_history_add_component(
			env, p_history, entity, component_type);
		ASSERT_TRUE(env.factory.has_component(
			env.ecs_context(), entity, component_type));

		auto* p_component = env.factory.get_component_by_enum(
			env.ecs_context(), entity, component_type);
		ASSERT_NE(p_component, nullptr);
		const auto default_state = zircon_test_serialize_component_json(p_component);
		const KUN_KOTEK uint16_t leaf_count =
			zircon_test_json_leaf_count(default_state);
		ASSERT_GT(leaf_count, 0)
			<< "a component without serialized state can not be journaled";

		for (KUN_KOTEK uint16_t field_index = 0; field_index < leaf_count;
		     ++field_index)
		{
			SCOPED_TRACE(field_index);
			const auto state_before = zircon_test_serialize_component_json(p_component);
			auto state_after = state_before;
			KUN_KOTEK uint16_t mutation_cursor = 0;
			ASSERT_TRUE(zircon_test_mutate_json_leaf(
				state_after, field_index, mutation_cursor));

			const auto before_text =
				KUN_KOTEK KUN_KTK KUN_JSON serialize(state_before);
			const auto after_text = KUN_KOTEK KUN_KTK KUN_JSON serialize(state_after);
			ASSERT_STRNE(before_text.c_str(), after_text.c_str())
				<< "the field variation must be meaningful";

			zircon_test_history_edit_component(
				env, p_history, entity, component_type, state_after);
			zircon_test_expect_component_state(
				env, entity, component_type, state_after, "execute edit");

			p_history->Undo();
			zircon_test_expect_component_state(
				env, entity, component_type, state_before, "undo edit");
			p_history->Redo();
			zircon_test_expect_component_state(
				env, entity, component_type, state_after, "redo edit");
			p_history->Undo();
			zircon_test_expect_component_state(
				env, entity, component_type, state_before, "restore baseline");
			++field_case_count;
		}

		zircon_test_history_delete_component(
			env, p_history, entity, component_type);
		EXPECT_FALSE(env.factory.has_component(
			env.ecs_context(), entity, component_type));
		p_history->Undo();
		ASSERT_TRUE(env.factory.has_component(
			env.ecs_context(), entity, component_type));
		zircon_test_expect_component_state(
			env, entity, component_type, default_state, "undo delete");
		p_history->Redo();
		EXPECT_FALSE(env.factory.has_component(
			env.ecs_context(), entity, component_type));
		p_history->Undo();
		ASSERT_TRUE(env.factory.has_component(
			env.ecs_context(), entity, component_type));
		zircon_test_expect_component_state(
			env, entity, component_type, default_state, "restore deleted state");

		// Undo/redo the add as well, then leave the cursor at the root so the
		// next component starts an independent retained history branch.
		p_history->Undo();
		EXPECT_FALSE(env.factory.has_component(
			env.ecs_context(), entity, component_type));
		p_history->Redo();
		ASSERT_TRUE(env.factory.has_component(
			env.ecs_context(), entity, component_type));
		zircon_test_expect_component_state(
			env, entity, component_type, default_state, "redo add");
		p_history->Undo();
		EXPECT_FALSE(env.factory.has_component(
			env.ecs_context(), entity, component_type));
		EXPECT_EQ(p_history->get_cursor_node_id(),
			zircon_DEF_COMMAND_HISTORY_ROOT_NODE_ID);
	}

	const KUN_KOTEK uint64_t expected_command_count =
		field_case_count + static_cast<KUN_KOTEK uint64_t>(component_count) * 2;
	EXPECT_EQ(p_history->get_total_recorded_commands(), expected_command_count);
	EXPECT_GT(field_case_count, 0);

	env.shutdown();
	delete &env;

	// The matrix also proves every component's delta survives the binary
	// journal, not only the live command-pool path.
	zircon_test_history_env& env_reopened = *new zircon_test_history_env();
	env_reopened.initialize(_k_test_folder);
	ASSERT_NE(env_reopened.history(), nullptr);
	EXPECT_EQ(env_reopened.history()->get_total_recorded_commands(),
		expected_command_count);
	env_reopened.shutdown();
	delete &env_reopened;
}

// The mixed-world contract: all 19 component types coexist, reverse-order
// deletion is undone/redone to exact per-component states, then the complete
// add/delete path is undone to origin and replayed to the same final world.
TEST(Zircon_Editor, CommandHistory_AllComponentsCombinationUndoRedo)
{
	constexpr const char* _k_test_folder = "z6_all_component_combo_test";
	zircon_test_reset_history_folder(_k_test_folder);

	zircon_test_history_env& env = *new zircon_test_history_env();
	env.initialize(_k_test_folder);
	zircon_editor_command_history* p_history = env.history();
	ASSERT_NE(p_history, nullptr);
	KUN_KOTEK entity_t entity = env.factory.create_entity(env.ecs_context());
	ASSERT_TRUE(env.factory.is_valid_entity(env.ecs_context(), entity));

	constexpr int component_count =
		static_cast<int>(eZirconComponentType::kunknown);
	KUN_KOTEK array_t<KUN_KOTEK KUN_KTK KUN_JSON value,
		zircon_DEF_MAXIMUM_ENTITY_COMPONENTS_COUNT>
		expected_states{};

	for (int component_index = 0; component_index < component_count;
	     ++component_index)
	{
		const eZirconComponentType component_type =
			static_cast<eZirconComponentType>(component_index);
		SCOPED_TRACE(component_index);
		zircon_test_history_add_component(
			env, p_history, entity, component_type);
		ASSERT_TRUE(env.factory.has_component(
			env.ecs_context(), entity, component_type));
		auto* p_component = env.factory.get_component_by_enum(
			env.ecs_context(), entity, component_type);
		ASSERT_NE(p_component, nullptr);
		expected_states[component_index] = zircon_test_serialize_component_json(p_component);
	}

	for (int component_index = component_count; component_index-- > 0;)
	{
		const eZirconComponentType component_type =
			static_cast<eZirconComponentType>(component_index);
		SCOPED_TRACE(component_index);
		zircon_test_history_delete_component(
			env, p_history, entity, component_type);
		EXPECT_FALSE(env.factory.has_component(
			env.ecs_context(), entity, component_type));
	}

	for (int component_index = 0; component_index < component_count;
	     ++component_index)
	{
		const eZirconComponentType component_type =
			static_cast<eZirconComponentType>(component_index);
		SCOPED_TRACE(component_index);
		p_history->Undo();
		ASSERT_TRUE(env.factory.has_component(
			env.ecs_context(), entity, component_type));
		zircon_test_expect_component_state(env, entity, component_type,
			expected_states[component_index], "mixed undo delete");
	}

	for (int component_index = component_count; component_index-- > 0;)
	{
		const eZirconComponentType component_type =
			static_cast<eZirconComponentType>(component_index);
		SCOPED_TRACE(component_index);
		p_history->Redo();
		EXPECT_FALSE(env.factory.has_component(
			env.ecs_context(), entity, component_type));
	}

	for (int component_index = 0; component_index < component_count;
	     ++component_index)
	{
		const eZirconComponentType component_type =
			static_cast<eZirconComponentType>(component_index);
		SCOPED_TRACE(component_index);
		p_history->Undo();
		ASSERT_TRUE(env.factory.has_component(
			env.ecs_context(), entity, component_type));
		zircon_test_expect_component_state(env, entity, component_type,
			expected_states[component_index], "mixed second undo delete");
	}

	for (int component_index = component_count; component_index-- > 0;)
	{
		const eZirconComponentType component_type =
			static_cast<eZirconComponentType>(component_index);
		SCOPED_TRACE(component_index);
		p_history->Undo();
		EXPECT_FALSE(env.factory.has_component(
			env.ecs_context(), entity, component_type));
	}
	EXPECT_EQ(p_history->get_cursor_node_id(),
		zircon_DEF_COMMAND_HISTORY_ROOT_NODE_ID);

	for (int component_index = 0; component_index < component_count;
	     ++component_index)
	{
		const eZirconComponentType component_type =
			static_cast<eZirconComponentType>(component_index);
		SCOPED_TRACE(component_index);
		p_history->Redo();
		ASSERT_TRUE(env.factory.has_component(
			env.ecs_context(), entity, component_type));
		zircon_test_expect_component_state(env, entity, component_type,
			expected_states[component_index], "mixed redo add");
	}

	for (int component_index = component_count; component_index-- > 0;)
	{
		const eZirconComponentType component_type =
			static_cast<eZirconComponentType>(component_index);
		SCOPED_TRACE(component_index);
		p_history->Redo();
		EXPECT_FALSE(env.factory.has_component(
			env.ecs_context(), entity, component_type));
	}

	EXPECT_EQ(p_history->get_total_recorded_commands(),
		static_cast<KUN_KOTEK uint64_t>(component_count) * 2);
	EXPECT_EQ(p_history->get_cursor_node_id(),
		p_history->get_total_recorded_commands());

	env.shutdown();
	delete &env;
}

#endif

void zircon_register_unit_tests_command_history() {}

	#endif
#endif
