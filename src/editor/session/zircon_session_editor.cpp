#include "zircon_session_editor.h"
#include "zircon_session_editor_manager.h"
#include "zircon_editor_sdk_camera.h"
#include "../../world/zircon_world.h"
#include "../../ecs/zircon_factory.h"
#include "../../core/zircon_console.h"
#include "../../core/zircon_config.h"
#include "../commands/zircon_command_history.h"

#include <kotek.core.main_manager/include/kotek_core_main_manager.h>

namespace
{
	// --- the session's default cancel consumers (task Z19): plain free
	// functions on the arbiter's fnptr+void* seam (no statics, §2.1a) —
	// the owner pointer is the session's ui_state for the zircon-state
	// consumers and the main manager for the imgui-state ones; every
	// probe guards its chain so a headless session (no imgui wrapper)
	// simply never reports active

	bool zircon_session_cancel_gizmo_drag_is_active(void* p_owner)
	{
		zircon_editor_ui_state* p_ui_state =
			static_cast<zircon_editor_ui_state*>(p_owner);

		return p_ui_state &&
			p_ui_state->get_gizmo_overlay_state().m_is_drag_active;
	}

	bool zircon_session_cancel_gizmo_drag_dismiss(void* p_owner)
	{
		zircon_editor_ui_state* p_ui_state =
			static_cast<zircon_editor_ui_state*>(p_owner);

		if (p_ui_state == nullptr)
		{
			return false;
		}

		// the gizmo pass honors the request at the top of its next
		// drag update: it restores the pre-drag component state it
		// already snapshots for the drag-end commit, journals NOTHING
		// and clears both flags
		p_ui_state->get_gizmo_overlay_state().m_cancel_drag_requested =
			true;
		return true;
	}

	KUN_KOTEK KUN_CORE ktkIImguiWrapper* zircon_session_cancel_imgui_wrapper(
		void* p_owner)
	{
		KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager =
			static_cast<KUN_KOTEK KUN_CORE ktkMainManager*>(p_owner);

		return p_main_manager ? p_main_manager->Get_ImguiWrapper()
							  : nullptr;
	}

	bool zircon_session_cancel_popup_is_active(void* p_owner)
	{
		KUN_KOTEK KUN_CORE ktkIImguiWrapper* p_wrapper =
			zircon_session_cancel_imgui_wrapper(p_owner);

		// AnyPopupId + AnyPopupLevel = "any popup/modal open anywhere"
		// (the id argument is ignored, so the probe does not depend on
		// a current window); covers the inspector's failed-add modal,
		// the top-bar Save Scene modal and any future popup for free —
		// imgui state is the source of truth
		return p_wrapper &&
			p_wrapper->IsPopupOpen("",
				ImGuiPopupFlags_AnyPopupId |
					ImGuiPopupFlags_AnyPopupLevel);
	}

	bool zircon_session_cancel_popup_dismiss(void* p_owner)
	{
		KUN_KOTEK KUN_CORE ktkIImguiWrapper* p_wrapper =
			zircon_session_cancel_imgui_wrapper(p_owner);

		if (p_wrapper == nullptr)
		{
			return false;
		}

		// the scope-free close (task Z17's UI-press proof): the consumer
		// runs OUTSIDE any BeginPopup scope (the pass's OnUpdate), where
		// CloseCurrentPopup silently no-ops (it indexes the empty
		// g.BeginPopupStack) — CloseTopmostPopup closes the open stack's
		// top instead
		p_wrapper->CloseTopmostPopup();
		return true;
	}

	// priority-30 slot (drag-drop payload) intentionally NOT registered:
	// ktkIImguiWrapper exposes GetDragDropPayload but no
	// ClearDragDrop-style entry, so the dismiss half cannot be written
	// without a wrapper addition — TODO(zircon): register the consumer
	// here when the wrapper gains it (the arbiter and the reserved
	// ZIRCON_DEF_CANCEL_ARBITER_PRIORITY_DRAG_DROP_PAYLOAD slot do not
	// change)

	bool zircon_session_cancel_text_input_is_active(void* p_owner)
	{
		KUN_KOTEK KUN_CORE ktkIImguiWrapper* p_wrapper =
			zircon_session_cancel_imgui_wrapper(p_owner);

		// imgui refreshes WantTextInput in NewFrame from the previous
		// frame's widgets, so after the adapter's NewFrame the flag
		// still says "an input field was active as of the last drawn
		// frame" — exactly the state ESC should release first
		return p_wrapper && p_wrapper->GetIO().WantTextInput;
	}

	bool zircon_session_cancel_text_input_dismiss(void* p_owner)
	{
		KUN_KOTEK KUN_CORE ktkIImguiWrapper* p_wrapper =
			zircon_session_cancel_imgui_wrapper(p_owner);

		if (p_wrapper == nullptr)
		{
			return false;
		}

		// drops the keyboard focus without touching the field's
		// content — the first ESC while typing releases the keyboard
		// instead of nuking the selection (the expected editor feel)
		p_wrapper->SetKeyboardFocusHere(-1);
		return true;
	}

	bool zircon_session_cancel_selection_is_active(void* p_owner)
	{
		zircon_editor_ui_state* p_ui_state =
			static_cast<zircon_editor_ui_state*>(p_owner);

		return p_ui_state &&
			p_ui_state->get_selected_entity() !=
				KUN_KOTEK KUN_KTK kInvalidECSEntity;
	}

	bool zircon_session_cancel_selection_dismiss(void* p_owner)
	{
		zircon_editor_ui_state* p_ui_state =
			static_cast<zircon_editor_ui_state*>(p_owner);

		if (p_ui_state == nullptr)
		{
			return false;
		}

		p_ui_state->set_selected_entity(KUN_KOTEK KUN_KTK kInvalidECSEntity);
		return true;
	}
} // namespace

enum : KUN_KOTEK uint8_t
{
	_kInvalidSessionID = 0xFF
};

zircon_session_editor::zircon_session_editor(KUN_KOTEK uint8_t id) :
#ifdef KOTEK_DEBUG
	m_was_allocated_by_manager{}, m_was_destroyed_by_manager{},
#endif
	m_was_render_graph_initialized{}, m_was_initialized{},
	m_is_change_title_once_for_editing_status{}, m_id{id},
	m_render_graph_id{static_cast<KUN_KOTEK uint8_t>(-1)}, m_p_world{},
	m_p_main_manager{}, m_p_config{}, m_name{"not_inited"}
{
}

zircon_session_editor::zircon_session_editor(void) :
#ifdef KOTEK_DEBUG
	m_was_allocated_by_manager{}, m_was_destroyed_by_manager{},
#endif
	m_was_render_graph_initialized{}, m_was_initialized{},
	m_is_change_title_once_for_editing_status{}, m_id{_kInvalidSessionID},
	m_render_graph_id{static_cast<KUN_KOTEK uint8_t>(-1)}, m_p_world{},
	m_p_main_manager{}, m_p_config{}, m_name{"not_inited"}
{
}

zircon_session_editor::~zircon_session_editor(void)
{
	KOTEK_ASSERT(
		!this->m_was_initialized, "you forgot to call ::shutdown method!");
	KOTEK_ASSERT(
		this->m_imgui_ui_elements.empty(), "you forgot to destroy elements!");

#ifdef KOTEK_DEBUG
	KOTEK_ASSERT(this->m_was_allocated_by_manager
			? this->m_was_destroyed_by_manager
			: !this->m_was_destroyed_by_manager,
		"if inited_by_manager was true it means this instance must be "
		"destroyed through calling from manager but you can't by yourself call "
		"a delete operator for destroying this instance.");
#endif
}

void zircon_session_editor::initialize(
	const KUN_KOTEK static_cstring_t<ZIRCON_DEF_MAX_SESSION_NAME_LENGTH>&
		session_name,
	KUN_KOTEK uint8_t id, zircon_world* p_current_world,
	zircon_session_editor_manager* p_manager_session_editor,
	KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager,
	KUN_KOTEK KUN_CORE ktkConsole* p_console,
	KUN_KOTEK KUN_CORE ktkIFileSystem* p_filesystem,
	zircon_config* p_config,
	const char* p_history_streaming_folder_name)
{
	KOTEK_ASSERT(
		session_name.empty() == false, "pass a reasonable name please!");
	KOTEK_ASSERT(p_current_world, "you can't pass an invalid scene");
	KOTEK_ASSERT(p_current_world->get_factory(),
		"you must initialize factory inside of world!");
	KOTEK_ASSERT(p_main_manager, "must be valid!");
	KOTEK_ASSERT(p_console, "must be valid!");
	KOTEK_ASSERT(this->m_id != _kInvalidSessionID ? this->m_id == id : true,
		"you must pass a same id as you passed in ctor. Otherwise it means "
		"that you won't obtain a right session by id. Default ctor was created "
		"for handling rare case where a user needs pure deferred "
		"initialization, but when it comes is unknown... So generally for "
		"validation of your ::initialize calling you have to construct this "
		"instance with ctor that accepts id in order to prevent some "
		"misclicking behaviour");
	KOTEK_ASSERT(this->m_was_initialized == false,
		"you should call shutdown and then initialize or reinitialize method "
		"for calling twice. "
		"Otherwise why do you need to call this method again?");
	KOTEK_ASSERT(p_manager_session_editor,
		"you must pass a valid pointer of session editor manager!");

	if (!this->m_was_initialized)
	{
		this->m_name = session_name;
		this->m_id = id;

		this->m_p_world = p_current_world;
		this->m_p_main_manager = p_main_manager;
		this->m_p_console = p_console;
		this->m_p_config = p_config;
		this->m_command_history_manager.initialize(
			p_manager_session_editor, p_filesystem,
			p_history_streaming_folder_name);
		this->m_state.initialize(p_current_world->get_factory());

		// task Z25 A2: the session's CSG rebuild scheduler — the
		// worker thread starts here and joins in shutdown
		this->m_csg_scheduler.initialize();

		// task Z19: the session's cancel arbiter — consumers registered
		// ONCE here (poll-on-event: nothing re-registers per frame and
		// no push/pop stack drifts); the owners are the session's own
		// ui_state and the main manager, both alive for the session's
		// whole lifetime
		this->register_cancel_arbiter_consumers();

		this->m_was_initialized = true;
	}
}

void zircon_session_editor::shutdown(void)
{
	if (this->m_was_initialized)
	{
		this->m_csg_scheduler.shutdown();
		this->m_command_history_manager.shutdown();
		// the consumer owners die with the session — drop the
		// registrations so a shutdown->initialize cycle can not stack
		// duplicates onto stale owners (task Z19)
		this->m_cancel_arbiter.clear();
		for (KUN_KOTEK KUN_CORE ktkISDKUIElement* p_element :
			this->m_imgui_ui_elements)
		{
			delete p_element;
		}

		this->m_imgui_ui_elements.clear();
		this->m_p_world = nullptr;
		this->m_p_config = nullptr;
		this->m_was_initialized = false;
	}
}

void zircon_session_editor::update(void)
{
	this->try_to_initialize_render_graph();

	if (this->m_p_main_manager)
	{
		auto* p_input = this->m_p_main_manager->Get_Input();

		if (p_input)
		{
			p_input->Update();
		}
	}

	this->update_editing_status();

	this->update_component_input_sdk();
	this->update_component_camera_sdk();
	this->update_csg_rebuilds();
}

KUN_KOTEK uint8_t zircon_session_editor::get_id(void) const noexcept
{
	return this->m_id;
}

eZirconSessionType zircon_session_editor::get_type(void) const noexcept
{
	return eZirconSessionType::kEditor;
}

const char* zircon_session_editor::get_session_name(void) const noexcept
{
	return this->m_name.c_str();
}

void zircon_session_editor::Serialize(
	const ktk_filesystem_path& full_path_to_file) noexcept
{
	KOTEK_ASSERT(full_path_to_file.empty() == false,
		"you can't send an empty path here");

	auto copied = full_path_to_file;

	if (copied.has_extension() == false)
	{
		copied.replace_extension("json");
	}
	KOTEK_ASSERT(false, "todo: re-write");
	/*
	KUN_KOTEK KUN_CORE ktkFileText output(reinterpret_cast<const char*>(
		full_path_to_file.filename().u8string().c_str()));*/

/*
	this->Serialize_Settings(output,
		reinterpret_cast<const char*>(
			full_path_to_file.stem().u8string().c_str()));
	this->Serialize_Entities(output);*/

/*
	this->m_p_main_manager->GetResourceManager()->Get_ResourceSaver()->Save(
		copied, KUN_KOTEK KUN_CORE ktkResourceHandle(&output, true));*/
}

void zircon_session_editor::Serialize_Settings(
	text_t& output,
	const KUN_KOTEK KUN_KTK cstring& scenename) noexcept
{
	KOTEK_ASSERT(
		scenename.empty() == false, "you can't pass an empty scene name!");

	KUN_KOTEK KUN_KTK KUN_JSON object settings;

	settings["scene_name"] = scenename.c_str();

	output.Write("Settings", settings);
}

void zircon_session_editor::Deserialize_Settings(text_t& input
) noexcept
{
	if (input.Is_KeyExist("Settings"))
	{
		auto settings = input.Get<KUN_KOTEK KUN_KTK KUN_JSON object>("Settings");

		if (settings.find("scene_name") != settings.end())
		{
			KUN_KOTEK static_cstring_t<1024> formatted = "[";
			formatted += settings.at("scene_name").as_string().c_str();
			formatted += "]";

			this->m_p_console->Execute_Command(
				static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
					KUN_KOTEK KUN_CORE eConsoleCommandIndex::
						kConsoleCommand_App_AddTextToExistedWindowTitle),
				{static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
					 KUN_KOTEK KUN_CORE eWindowTitleType::kTitle_CurrentSceneName),
					formatted});
		}
	}
}

void zircon_session_editor::Serialize_Entities(text_t& output
) noexcept
{
	KOTEK_ASSERT(this->m_p_world->get_factory(), "early calling?");

	auto p_factory = this->m_p_world->get_factory();
	if (p_factory)
	{
		KUN_KOTEK KUN_KTK KUN_JSON array all_entities;

		zircon_ecs_context_t* p_context =
			this->m_p_world->get_ecs_context();

		KUN_KOTEK entity_t entities
			[ZIRCON_DEF_WORLD_DEFAULT_ENTITY_COUNT]{};
		KUN_KOTEK uint32_t entities_count =
			p_factory->get_all_entities(
				p_context,
				this->m_p_world->get_entity_count_max_limit(),
				entities, ZIRCON_DEF_WORLD_DEFAULT_ENTITY_COUNT
			);

		for (KUN_KOTEK uint32_t entity_index = 0;
		     entity_index < entities_count; ++entity_index)
		{
			KUN_KOTEK entity_t id = entities[entity_index];

			KUN_KOTEK KUN_KTK KUN_JSON object entity;

			KUN_KOTEK static_vector_t<
				eZirconComponentType,
				zircon_DEF_MAXIMUM_ENTITY_COMPONENTS_COUNT>
				all_components;

			p_factory->get_all_components_of_entity(
				p_context, id, all_components
			);

			for (eZirconComponentType component_type :
			     all_components)
			{
				const char* component_name =
					p_factory->get_component_name_by_enum(
						component_type
					);

				zircon_component_interface* p_component =
					p_factory->get_component_by_enum(
						p_context, id, component_type
					);

				KUN_KOTEK array_t<char, zircon_DEF_COMMAND_SDK_ENTITY_SIZE_JSON>
					state_buffer{};
				const KUN_KOTEK size_t state_size =
					zircon_serialize_component_to_buffer(
						p_component, state_buffer.data(), state_buffer.size());
				KUN_KOTEK KUN_KTK KUN_JSON error_code parse_error;
				entity[component_name] = KUN_KOTEK KUN_KTK KUN_JSON parse(
					KUN_KOTEK cstring_view_t(state_buffer.data(), state_size),
					parse_error);
				KOTEK_ASSERT(state_size != 0 && !parse_error,
					"failed to serialize a component to bounded JSON text");
			}

			all_entities.push_back(entity);
		}

		output.Write("Entities", all_entities);
	}
}

void zircon_session_editor::Deserialize_Entities(text_t& input
) noexcept
{
	if (input.Is_KeyExist("Entities"))
	{
		auto entities = input.Get<KUN_KOTEK KUN_KTK KUN_JSON array>("Entities");

		if (entities.empty() == false)
		{
			for (auto raw_data : entities)
			{
				auto entity = raw_data.as_object();

				zircon_factory* p_factory =
					this->m_p_world->get_factory();

				KOTEK_ASSERT(
					p_factory, "world must contain factory!"
				);

				zircon_ecs_context_t* p_context =
					this->m_p_world->get_ecs_context();

				auto id = p_factory->create_entity(p_context);

				for (auto pair : entity)
				{
					p_factory->create_component(
						p_context,
						id,
						p_factory->get_component_enum_by_name(pair.key_c_str()),
						pair.value()
					);
				}
			}
		}
	}
}

KUN_KOTEK uint8_t zircon_session_editor::get_render_graph_id(void) const noexcept
{
	return this->m_render_graph_id;
}

void zircon_session_editor::set_render_graph_id(KUN_KOTEK uint8_t id) noexcept
{
	if (this->m_render_graph_id != id)
	{
		this->m_render_graph_id = id;
		this->m_was_render_graph_initialized = false;
	}
}

zircon_editor_ui_state* zircon_session_editor::get_ui_state(void) noexcept
{
	return &this->m_state;
}

zircon_editor_command_history* zircon_session_editor::get_command_history(
	void) noexcept
{
	return &this->m_command_history_manager;
}

const zircon_editor_ui_state* zircon_session_editor::get_ui_state(
	void) const noexcept
{
	return &this->m_state;
}

zircon_cancel_arbiter* zircon_session_editor::get_cancel_arbiter(
	void) noexcept
{
	return &this->m_cancel_arbiter;
}

const zircon_cancel_arbiter* zircon_session_editor::get_cancel_arbiter(
	void) const noexcept
{
	return &this->m_cancel_arbiter;
}

zircon_csg_editor_rebuild_scheduler*
zircon_session_editor::get_csg_scheduler(void) noexcept
{
	return &this->m_csg_scheduler;
}

const zircon_csg_editor_rebuild_scheduler*
zircon_session_editor::get_csg_scheduler(void) const noexcept
{
	return &this->m_csg_scheduler;
}

zircon_ui_test_harness* zircon_session_editor::get_ui_test_harness(
	void) noexcept
{
	return &this->m_ui_test_harness;
}

const zircon_ui_test_harness* zircon_session_editor::get_ui_test_harness(
	void) const noexcept
{
	return &this->m_ui_test_harness;
}

zircon_config* zircon_session_editor::get_config(void) noexcept
{
	return this->m_p_config;
}

const zircon_config* zircon_session_editor::get_config(
	void) const noexcept
{
	return this->m_p_config;
}

void zircon_session_editor::register_cancel_arbiter_consumers(
	void) noexcept
{
	// the editor's default set (task Z19, priority order): in-progress
	// gizmo drag -> open popup/modal -> active text input -> entity
	// selection; windows are NEVER consumers (owner decision 2026-09-03:
	// ESC does not close windows)
	zircon_cancel_consumer_t consumer{};

	consumer.pfn_is_active = &zircon_session_cancel_gizmo_drag_is_active;
	consumer.pfn_dismiss = &zircon_session_cancel_gizmo_drag_dismiss;
	consumer.p_owner = &this->m_state;
	consumer.priority = ZIRCON_DEF_CANCEL_ARBITER_PRIORITY_GIZMO_DRAG;
	consumer.p_debug_name = "gizmo_drag";
	this->m_cancel_arbiter.register_consumer(consumer);

	consumer = zircon_cancel_consumer_t{};
	consumer.pfn_is_active = &zircon_session_cancel_popup_is_active;
	consumer.pfn_dismiss = &zircon_session_cancel_popup_dismiss;
	consumer.p_owner = this->m_p_main_manager;
	consumer.priority = ZIRCON_DEF_CANCEL_ARBITER_PRIORITY_POPUP_MODAL;
	consumer.p_debug_name = "popup_modal";
	this->m_cancel_arbiter.register_consumer(consumer);

	consumer = zircon_cancel_consumer_t{};
	consumer.pfn_is_active = &zircon_session_cancel_text_input_is_active;
	consumer.pfn_dismiss = &zircon_session_cancel_text_input_dismiss;
	consumer.p_owner = this->m_p_main_manager;
	consumer.priority = ZIRCON_DEF_CANCEL_ARBITER_PRIORITY_TEXT_INPUT;
	consumer.p_debug_name = "text_input";
	this->m_cancel_arbiter.register_consumer(consumer);

	consumer = zircon_cancel_consumer_t{};
	consumer.pfn_is_active = &zircon_session_cancel_selection_is_active;
	consumer.pfn_dismiss = &zircon_session_cancel_selection_dismiss;
	consumer.p_owner = &this->m_state;
	consumer.priority = ZIRCON_DEF_CANCEL_ARBITER_PRIORITY_SELECTION;
	consumer.p_debug_name = "entity_selection";
	this->m_cancel_arbiter.register_consumer(consumer);
}

const zircon_editor_command_history* zircon_session_editor::get_command_history(
	void) const noexcept
{
	return &this->m_command_history_manager;
}

zircon_world* zircon_session_editor::get_world(void) const noexcept
{
	return this->m_p_world;
}

void zircon_session_editor::register_imgui_ui_element(
	KUN_KOTEK KUN_CORE ktkISDKUIElement* p_element) noexcept
{
	KOTEK_ASSERT(p_element, "must be valid");
	KOTEK_ASSERT(
		this->m_imgui_ui_elements.size() <
			this->m_imgui_ui_elements.capacity(),
		"too many imgui elements, raise ZIRCON_DEF_EDITOR_IMGUI_ELEMENTS_MAX");

	if (p_element == nullptr ||
		this->m_imgui_ui_elements.size() >=
			this->m_imgui_ui_elements.capacity())
	{
		return;
	}

	this->m_imgui_ui_elements.push_back(p_element);
}

KUN_KOTEK uint8_t zircon_session_editor::get_imgui_ui_element_count(
	void) const noexcept
{
	return static_cast<KUN_KOTEK uint8_t>(this->m_imgui_ui_elements.size());
}

KUN_KOTEK KUN_CORE ktkISDKUIElement*
zircon_session_editor::get_imgui_ui_element_at(
	KUN_KOTEK uint8_t index) const noexcept
{
	return index < this->m_imgui_ui_elements.size()
		? this->m_imgui_ui_elements[index]
		: nullptr;
}

void zircon_session_editor::Deserialize(
	const KUN_KOTEK static_path_t& full_path_to_file) noexcept
{
	KOTEK_ASSERT(full_path_to_file.empty() == false,
		"you can't send an empty path here");

	text_t input;
	KOTEK_ASSERT(false, "todo: re-write please");

	/*
	this->m_p_main_manager->GetResourceManager()->Get_ResourceLoader()->Load(
		full_path_to_file, KUN_KOTEK KUN_CORE ktkResourceHandle(&input, true));*/

	this->Deserialize_Entities(input);
	this->Deserialize_Settings(input);
}

void zircon_session_editor::update_component_input_sdk(void) noexcept
{
	auto* p_game_factory = this->m_p_world->get_factory();

	if (p_game_factory)
	{
		zircon_ecs_context_t* p_context =
			this->m_p_world->get_ecs_context();

		// pico has no view<>, so scan entities for the (single)
		// sdk_input component owner
		KUN_KOTEK entity_t entities
			[ZIRCON_DEF_WORLD_DEFAULT_ENTITY_COUNT]{};
		KUN_KOTEK uint32_t entities_count =
			p_game_factory->get_all_entities(
				p_context,
				this->m_p_world->get_entity_count_max_limit(),
				entities, ZIRCON_DEF_WORLD_DEFAULT_ENTITY_COUNT
			);

		KUN_KOTEK entity_t id = KUN_KOTEK KUN_KTK kInvalidECSEntity;

		for (KUN_KOTEK uint32_t entity_index = 0;
		     entity_index < entities_count; ++entity_index)
		{
			if (p_game_factory->has_component(
					p_context, entities[entity_index],
					eZirconComponentType::kzircon_component_sdk_input
				))
			{
				id = entities[entity_index];
				break;
			}
		}

		if (ecs_is_invalid_entity(id) == false)
		{
			auto* p_component_input = static_cast<
				zircon_component_sdk_input*>(
				p_game_factory->get_component_by_enum(
					p_context, id,
					eZirconComponentType::kzircon_component_sdk_input
				)
			);

			if (p_component_input)
			{
				auto& input = p_component_input->get_input();

				auto status = input.is_key_holding(
					KUN_KOTEK KUN_CORE eInputAllKeys::kCM_KEY_RIGHT);

				if (status)
				{
					if (input.get_input_type() !=
						static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
							KUN_KOTEK KUN_CORE eInputType::kInputType_DisabledCursor))
					{
						input.set_input_type(static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
							KUN_KOTEK KUN_CORE eInputType::kInputType_DisabledCursor));

						auto* p_console = this->m_p_console;

						if (p_console)
						{
							KUN_KOTEK KUN_KTK console_command_base_t input_args;
							input_args.emplace_back(input.get_input_type());
							p_console->Push_Command(
								static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
									KUN_KOTEK KUN_CORE eConsoleCommandIndex::
										kConsoleCommand_Input_Type),
								input_args);
						}
					}
				}
				else
				{
					if (input.get_input_type() !=
						static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
							KUN_KOTEK KUN_CORE eInputType::kInputType_Cursor))
					{
						input.set_input_type(static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
							KUN_KOTEK KUN_CORE eInputType::kInputType_Cursor));

						auto* p_console = this->m_p_console;

						if (p_console)
						{
							KUN_KOTEK KUN_KTK console_command_base_t input_args;
							input_args.emplace_back(input.get_input_type());
							p_console->Push_Command(
								static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
									KUN_KOTEK KUN_CORE eConsoleCommandIndex::
										kConsoleCommand_Input_Type),
								input_args);
						}
					}
				}
			}
		}
	}
}

void zircon_session_editor::update_editing_status(void) noexcept
{
	auto* p_command_history = &this->m_command_history_manager;

	if (p_command_history->is_changed() &&
		!this->m_is_change_title_once_for_editing_status)
	{
		this->m_p_console->Push_Command(
			static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
				KUN_KOTEK KUN_CORE eConsoleCommandIndex::
					kConsoleCommand_App_AddTextToExistedWindowTitle),
			KUN_KOTEK KUN_KTK make_console_command_args(
				static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
					KUN_KOTEK KUN_CORE eWindowTitleType::kTitle_CurrentSceneEditStatus),
				KUN_KOTEK static_cstring_t<16>{"-- editing"}));

		this->m_is_change_title_once_for_editing_status = true;
	}

	if (p_command_history->is_changed() == false &&
		this->m_is_change_title_once_for_editing_status)
	{
		this->m_is_change_title_once_for_editing_status = false;
	}
}

void zircon_session_editor::update_component_camera(void) noexcept {}

void zircon_session_editor::update_csg_rebuilds(void) noexcept
{
	if (this->m_p_world == nullptr)
		return;

	zircon_factory* p_factory = this->m_p_world->get_factory();

	if (p_factory == nullptr)
		return;

	// the history epoch: any movement (an executed command — the
	// batch boundary — or an undo/redo cursor move) is observable as
	// a change of the recorded-command count / cursor node pair; the
	// scheduler treats a change as "a journaled batch completed"
	zircon_editor_command_history* p_history =
		&this->m_command_history_manager;

	const KUN_KOTEK uint64_t history_epoch =
		(p_history->get_total_recorded_commands() << 32) |
		p_history->get_cursor_node_id();

	this->m_csg_scheduler.update(p_factory,
		this->m_p_world->get_ecs_context(),
		this->m_p_world->get_entity_count_max_limit(), history_epoch);
}

void zircon_session_editor::update_component_camera_sdk(void) noexcept
{
	auto* p_game_factory = this->m_p_world->get_factory();

	if (p_game_factory)
	{
		zircon_ecs_context_t* p_context =
			this->m_p_world->get_ecs_context();

		// pico has no view<>, so scan entities for sdk_camera
		// owners (must be at most one editor camera)
		KUN_KOTEK entity_t entities
			[ZIRCON_DEF_WORLD_DEFAULT_ENTITY_COUNT]{};
		KUN_KOTEK uint32_t entities_count =
			p_game_factory->get_all_entities(
				p_context,
				this->m_p_world->get_entity_count_max_limit(),
				entities, ZIRCON_DEF_WORLD_DEFAULT_ENTITY_COUNT
			);

		KUN_KOTEK entity_t id = KUN_KOTEK KUN_KTK kInvalidECSEntity;
		KUN_KOTEK uint32_t sdk_camera_count{};

		for (KUN_KOTEK uint32_t entity_index = 0;
		     entity_index < entities_count; ++entity_index)
		{
			if (p_game_factory->has_component(
					p_context, entities[entity_index],
					eZirconComponentType::kzircon_component_sdk_camera
				))
			{
				id = entities[entity_index];
				++sdk_camera_count;
			}
		}

		KOTEK_ASSERT(
			sdk_camera_count <= 1,
			"you must have only one editor camera"
		);

		if (ecs_is_invalid_entity(id) == false)
		{
			if (p_game_factory->has_component(
					p_context, id,
					eZirconComponentType::kzircon_component_sdk_input
				) &&
				p_game_factory->has_component(
					p_context, id,
					eZirconComponentType::kzircon_component_transform
				))
			{
				auto* p_component_input = static_cast<
					zircon_component_sdk_input*>(
					p_game_factory->get_component_by_enum(
						p_context, id,
						eZirconComponentType::
							kzircon_component_sdk_input
					)
				);

				KOTEK_ASSERT(
					p_component_input, "must be valid component"
				);

				const auto& input = p_component_input->get_input();

				auto* p_component_transform = static_cast<
					zircon_component_transform*>(
					p_game_factory->get_component_by_enum(
						p_context, id,
						eZirconComponentType::
							kzircon_component_transform
					)
				);

				KOTEK_ASSERT(
					p_component_transform, "must be valid component"
				);

				auto& component_transform = *p_component_transform;

				auto* p_component_camera = static_cast<
					zircon_component_sdk_camera*>(
					p_game_factory->get_component_by_enum(
						p_context, id,
						eZirconComponentType::
							kzircon_component_sdk_camera
					)
				);

				KOTEK_ASSERT(
					p_component_camera, "must be valid component"
				);

				auto& camera = p_component_camera->get_camera();

				float delta_yaw{};
				float delta_pitch{};

				if (input.is_key_holding(
						KUN_KOTEK KUN_CORE eInputAllKeys::kCM_KEY_RIGHT))
				{
					delta_yaw = input.get_delta_x(KUN_KOTEK KUN_CORE eInputControllerType::
								   kControllerMouse) *
						input.get_sensetivity();
					delta_pitch = input.get_delta_y(KUN_KOTEK KUN_CORE 
									 eInputControllerType::kControllerMouse) *
						input.get_sensetivity();
				}

				// the rotation representation switch (task Z20) — read
				// every frame so the Settings checkbox applies live;
				// euler is the pre-Z20 driver math (through
				// zircon_sdk_camera_drive_euler), the quaternion path
				// accumulates the deltas into the component's quat —
				// both feed the SAME projection + look_at build below
				const bool is_rotation_quaternion =
					this->m_p_config &&
					this->m_p_config->is_feature_enabled(
						eZirconSDKFeatures::
							kSDK_Feature_SDKCamera_Rotation_Quaternion
					);

				KUN_KOTEK KUN_KTK KUN_MATH vec3f_t front;

				if (is_rotation_quaternion)
				{
					KUN_KOTEK KUN_KTK KUN_MATH quatf_t rotation =
						camera.get_rotation_quaternion();

					zircon_sdk_camera_drive_quaternion(
						rotation, delta_yaw, delta_pitch, front
					);

					camera.set_rotation_quaternion(rotation);
				}
				else
				{
					auto pitch = camera.get_pitch();
					auto yaw = camera.get_yaw();

					zircon_sdk_camera_drive_euler(
						yaw, pitch, delta_yaw, delta_pitch, front
					);

					camera.set_pitch(pitch);
					camera.set_yaw(yaw);
				}

				auto height = this->m_p_main_manager->Get_WindowManager()
								  ->ActiveWindow_GetHeight();
				auto width = this->m_p_main_manager->Get_WindowManager()
								 ->ActiveWindow_GetWidth();

				// TODO: projection update only when we zoom
				camera.set_projection(KUN_KOTEK KUN_KTK KUN_MATH perspective(
					KUN_KOTEK KUN_KTK KUN_MATH convert_to_radians(
						camera.get_field_of_view()),
					width / height, camera.get_plane_near(),
					camera.get_plane_far()));
				camera.set_view(KUN_KOTEK KUN_KTK KUN_MATH look_at(
					component_transform.get_position(),
					component_transform.get_position() + front,
					{0.0f, 1.0f, 0.0f}));

				if (input.is_key_holding(
						KUN_KOTEK KUN_CORE eInputAllKeys::kCM_KEY_RIGHT))
				{
					float movement_speed = 0.1f;
					const KUN_KOTEK KUN_KTK KUN_MATH vector3f& right =
						KUN_KOTEK KUN_KTK KUN_MATH get_math_cross(front,
							KUN_KOTEK KUN_KTK KUN_MATH vector3f(0.0f, 1.0f, 0.0f));

					if (input.is_key_holding(
							KUN_KOTEK KUN_CORE eInputAllKeys::kCK_KEY_A,
							ZIRCON_DEF_INPUT_KEYBOARD_HOLDING_FRAMES))
					{
						component_transform.get_position() -=
							right * movement_speed;
					}

					if (input.is_key_holding(
							KUN_KOTEK KUN_CORE eInputAllKeys::kCK_KEY_D,
							ZIRCON_DEF_INPUT_KEYBOARD_HOLDING_FRAMES))
					{
						component_transform.get_position() +=
							right * movement_speed;
					}

					if (input.is_key_holding(
							KUN_KOTEK KUN_CORE eInputAllKeys::kCK_KEY_W,
							ZIRCON_DEF_INPUT_KEYBOARD_HOLDING_FRAMES))
					{
						component_transform.get_position() +=
							front * movement_speed;
					}

					if (input.is_key_holding(
							KUN_KOTEK KUN_CORE eInputAllKeys::kCK_KEY_S,
							ZIRCON_DEF_INPUT_KEYBOARD_HOLDING_FRAMES))
					{
						component_transform.get_position() -=
							front * movement_speed;
					}
				}
			}
			else
			{
				auto* p_component_camera = static_cast<
					zircon_component_sdk_camera*>(
					p_game_factory->get_component_by_enum(
						p_context, id,
						eZirconComponentType::
							kzircon_component_sdk_camera
					)
				);

				KOTEK_ASSERT(
					p_component_camera, "must be valid component"
				);

				if (!p_component_camera->is_initialized())
				{
					zircon_component_camera& camera =
						p_component_camera->get_camera();

					camera.set_pitch(0.0f);
					camera.set_yaw(-90.0f);

					p_component_camera->set_initialized(true);
				}

				zircon_component_camera& camera =
					p_component_camera->get_camera();

				auto width = this->m_p_main_manager->Get_WindowManager()
								 ->ActiveWindow_GetWidth();
				auto height = this->m_p_main_manager->Get_WindowManager()
								  ->ActiveWindow_GetHeight();

				camera.set_projection(KUN_KOTEK KUN_MATH perspective(
					KUN_KOTEK KUN_MATH convert_to_radians(camera.get_field_of_view()),
					width / height, camera.get_plane_near(),
					camera.get_plane_far()));

				camera.set_view(KUN_KOTEK KUN_KTK KUN_MATH look_at(
					KUN_KOTEK KUN_MATH vector3f(0.0f, 0.0f, 3.0f),
					KUN_KOTEK KUN_MATH vector3f(0.0f, 0.0f, -3.0f),
					KUN_KOTEK KUN_MATH vector3f(0.0f, 1.0f, 0.0f)));
			}
		}
	}
}

void zircon_session_editor::try_to_initialize_render_graph(void) noexcept
{
	if (!this->m_was_render_graph_initialized)
	{
		KOTEK_ASSERT(this->m_p_console,
			"console must be initialized for initializing render graph from "
			"session!");

		// backends without render graphs (NRI phase 1, task K11/Z5) keep
		// the invalid id — there is nothing to initialize
		const KUN_KOTEK uint8_t k_invalid_render_graph_id =
			static_cast<KUN_KOTEK uint8_t>(-1);

		if (this->m_p_console &&
			this->m_render_graph_id != k_invalid_render_graph_id)
		{
			this->m_p_console->Push_Command(
				static_cast<KUN_KOTEK enum_base_t>(
					eZirconConsoleCommands::initialize_render_graph),
				KUN_KOTEK KUN_KTK make_console_command_args(this->m_render_graph_id));
		}

		this->m_was_render_graph_initialized = true;
	}
}
