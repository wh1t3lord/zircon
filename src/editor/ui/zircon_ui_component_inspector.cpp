#include "zircon_ui_component_inspector.h"
#include "../../ecs/zircon_factory.h"
#include "../../world/zircon_world.h"
#include "../../world/zircon_world_manager.h"
#include "../../core/zircon_session_editor_interface.h"
#include "../../core/zircon_editor_ui_state_interface.h"
#include "zircon_ui_test_harness.h"

const char* const _kSDKModalWindowFailedToAddComponent =
	"Warning##ComponentInspectorFailedToAddComponent";

zircon_editor_ui_window_component_inspector::
	zircon_editor_ui_window_component_inspector(
		zircon_session_editor_manager_interface* p_manager_session_editor,
		zircon_editor_ui_state_interface* p_sdk_ui, zircon_factory* p_factory,
		zircon_ui_test_widget_registry* p_widget_registry) :
	m_is_show_window{}, m_current_item_name{},
	m_p_manager_sdk_ui{p_sdk_ui}, m_p_factory{p_factory},
	m_p_manager_session_editor{p_manager_session_editor},
	m_p_list_selected_item_allocator{},
	m_p_widget_registry{p_widget_registry},
	m_field_editor{p_manager_session_editor, p_factory, p_widget_registry},
	m_layout_backup_x{}, m_layout_backup_y{}, m_layout_backup_width{},
	m_layout_backup_height{}, m_has_layout_backup{}, m_was_field_test_layout{}
{
	KOTEK_ASSERT(
		p_factory, "you can't pass an invalid pointer to zircon_GameFactory");
	KOTEK_ASSERT(p_sdk_ui, "must be initialized!");
	KOTEK_ASSERT(p_manager_session_editor,
		"you must pass a valid pointer of session editor manager!");

	this->m_p_list_selected_item_allocator =
		p_factory->get_component_name_by_enum(
			static_cast<eZirconComponentType>(0));
}

zircon_editor_ui_window_component_inspector::
	~zircon_editor_ui_window_component_inspector()
{
}

void zircon_editor_ui_window_component_inspector::Initialize(void) {}

void zircon_editor_ui_window_component_inspector::Shutdown(void) {}

void zircon_editor_ui_window_component_inspector::Draw(
	KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager)
{
	if (!this->m_is_show_window)
		return;

	auto* p_game_manager = p_main_manager->GetGameManager();

	KOTEK_ASSERT(p_game_manager, "game manager must be initialized!");

	if (!p_game_manager)
	{
		KOTEK_MESSAGE_WARNING("set game manager pointer to main manager!");
		return;
	}

	zircon_session_editor_interface* p_session =
		this->m_p_manager_session_editor->get_session(
			this->m_p_manager_session_editor->get_current_session_id());

	KOTEK_ASSERT(p_session, "failed to obtain session editor by id: {}",
		this->m_p_manager_session_editor->get_current_session_id());

	if (!p_session)
	{
		KOTEK_MESSAGE_WARNING("initialize session editor !");
		return;
	}

	zircon_world* p_world = p_session->get_world();

	KOTEK_ASSERT(p_world, "failed to get world!");

	if (!p_world)
	{
		KOTEK_MESSAGE_WARNING(
			"session editor_{}#{} must contain a valid pointer to zircon_world",
			p_session->get_session_name(), p_session->get_id());
		return;
	}

	auto selected_entity = p_session->get_ui_state()->get_selected_entity();

	KUN_KOTEK KUN_CORE ktkIImguiWrapper* p_wrapper_imgui =
		p_main_manager->Get_ImguiWrapper();

	if (p_wrapper_imgui)
	{
		const bool is_field_layout = this->m_p_widget_registry &&
			this->m_p_widget_registry->is_component_field_layout_enabled();
		if (is_field_layout)
		{
			// Deep property lists must be clickable in every persisted user
			// layout; only the automated run forces this deterministic rectangle.
			p_wrapper_imgui->SetNextWindowPos(ImVec2(640.0f, 32.0f), ImGuiCond_Always);
			p_wrapper_imgui->SetNextWindowSize(ImVec2(1000.0f, 1120.0f), ImGuiCond_Always);
		}
		else if (this->m_was_field_test_layout && this->m_has_layout_backup)
		{
			p_wrapper_imgui->SetNextWindowPos(
				ImVec2(this->m_layout_backup_x, this->m_layout_backup_y), ImGuiCond_Always);
			p_wrapper_imgui->SetNextWindowSize(
				ImVec2(this->m_layout_backup_width, this->m_layout_backup_height),
				ImGuiCond_Always);
		}
		this->m_was_field_test_layout = is_field_layout;
		if (p_wrapper_imgui->Begin("Component Inspector", nullptr,
				is_field_layout ? ImGuiWindowFlags_NoSavedSettings : 0))
		{
			if (!is_field_layout)
			{
				const ImVec2 position = p_wrapper_imgui->GetWindowPos();
				const ImVec2 size = p_wrapper_imgui->GetWindowSize();
				this->m_layout_backup_x = position.x;
				this->m_layout_backup_y = position.y;
				this->m_layout_backup_width = size.x;
				this->m_layout_backup_height = size.y;
				this->m_has_layout_backup = true;
			}
			bool is_add_combo_open = p_wrapper_imgui->BeginCombo(
				"Add Component", this->m_p_list_selected_item_allocator);

			// task Z17: after BeginCombo g.LastItemData is still the
			// preview button's rect (Begin doesn't reset it), so the
			// track records the clickable preview in both states
			zircon_ui_test_track_widget(p_wrapper_imgui,
				this->m_p_widget_registry,
				zircon_ui_test_window_names::kComponentInspector,
				"Add Component");

			if (is_add_combo_open)
			{
				for (int component_index = 0;
					 component_index <
					 static_cast<int>(eZirconComponentType::kunknown);
					 ++component_index)
				{
					eZirconComponentType component_type =
						static_cast<eZirconComponentType>(component_index);
					const char* component_name =
						this->m_p_factory->get_component_name_by_enum(
							component_type);

					bool is_need_to_show =
						this->m_p_manager_sdk_ui
							->is_need_to_show_component_in_widget(
								component_name);

					if (is_need_to_show)
					{
						if (p_wrapper_imgui->Selectable(component_name,
								this->m_p_list_selected_item_allocator ==
									component_name))
						{
							this->m_p_list_selected_item_allocator =
								component_name;
							this->m_current_item_name =
								static_cast<KUN_KOTEK uint32_t>(component_type);
						}

						// task Z17: the combo rows are tracked as
						// "comboitem:<component name>" (the entity's
						// present-components list box below reuses the
						// same display names — the prefix disambiguates)
						if (this->m_p_widget_registry &&
							this->m_p_widget_registry->is_active())
						{
							KUN_KOTEK array_t<char,
								ZIRCON_DEF_UI_TEST_WIDGET_LABEL_MAX_LENGTH>
								combo_item_label{};
							KUN_KOTEK KUN_KTK sprintf(combo_item_label.data(),
								combo_item_label.size(), "comboitem:%s",
								component_name);

							zircon_ui_test_track_widget(p_wrapper_imgui,
								this->m_p_widget_registry,
								zircon_ui_test_window_names::
									kComponentInspector,
								combo_item_label.data());
						}
					}
				}

				p_wrapper_imgui->EndCombo();
			}

			if (!ecs_is_invalid_entity(selected_entity))
			{
				if (p_wrapper_imgui->Button("Add component"))
				{
					bool is_valid_for_adding = true;

					if (this->m_current_item_name ==
						static_cast<KUN_KOTEK uint32_t>(
							eZirconComponentType::
								kzircon_component_transform))
					{
						bool required_components =
							!this->m_p_factory->has_component(
								p_world->get_ecs_context(), selected_entity,
								eZirconComponentType::
									kzircon_component_geometry) &&
							!this->m_p_factory->has_component(
								p_world->get_ecs_context(), selected_entity,
								eZirconComponentType::
									kzircon_component_camera) &&
							!this->m_p_factory->has_component(
								p_world->get_ecs_context(), selected_entity,
								eZirconComponentType::
									kzircon_component_sdk_camera);

						if (required_components)
						{
							p_wrapper_imgui->OpenPopup(
								_kSDKModalWindowFailedToAddComponent);

							is_valid_for_adding = false;
						}
					}

					if (this->m_current_item_name ==
						static_cast<KUN_KOTEK uint32_t>(
							eZirconComponentType::
								kzircon_component_sdk_camera))
					{
						// TODO(zircon): pico has no view<>, scanning all
						// entities; owner may want a cheaper check
						bool is_already_presented = false;
						KUN_KOTEK entity_t
							ids[ZIRCON_DEF_WORLD_DEFAULT_ENTITY_COUNT]{};
						KUN_KOTEK uint32_t ids_count =
							this->m_p_factory->get_all_entities(
								p_world->get_ecs_context(),
								p_world->get_entity_count_max_limit(), ids,
								ZIRCON_DEF_WORLD_DEFAULT_ENTITY_COUNT);
						for (KUN_KOTEK uint32_t entity_index = 0;
							 entity_index < ids_count; ++entity_index)
						{
							if (this->m_p_factory->has_component(
									p_world->get_ecs_context(),
									ids[entity_index],
									eZirconComponentType::
										kzircon_component_sdk_camera))
							{
								is_already_presented = true;
								break;
							}
						}

						if (is_already_presented)
						{
							p_wrapper_imgui->OpenPopup(
								_kSDKModalWindowFailedToAddComponent);

							is_valid_for_adding = false;
						}
					}

					if (this->m_current_item_name ==
						static_cast<KUN_KOTEK uint32_t>(
							eZirconComponentType::
								kzircon_component_sdk_input))
					{
						// TODO(zircon): pico has no view<>, scanning all
						// entities; owner may want a cheaper check
						bool is_already_presented = false;
						KUN_KOTEK entity_t
							ids[ZIRCON_DEF_WORLD_DEFAULT_ENTITY_COUNT]{};
						KUN_KOTEK uint32_t ids_count =
							this->m_p_factory->get_all_entities(
								p_world->get_ecs_context(),
								p_world->get_entity_count_max_limit(), ids,
								ZIRCON_DEF_WORLD_DEFAULT_ENTITY_COUNT);
						for (KUN_KOTEK uint32_t entity_index = 0;
							 entity_index < ids_count; ++entity_index)
						{
							if (this->m_p_factory->has_component(
									p_world->get_ecs_context(),
									ids[entity_index],
									eZirconComponentType::
										kzircon_component_sdk_input))
							{
								is_already_presented = true;
								break;
							}
						}

						if (is_already_presented)
						{
							p_wrapper_imgui->OpenPopup(
								_kSDKModalWindowFailedToAddComponent);
							is_valid_for_adding = false;
						}
					}

					if (this->m_current_item_name ==
						static_cast<KUN_KOTEK uint32_t>(
							eZirconComponentType::
								kzircon_component_animation))
					{
						bool required_components =
							!this->m_p_factory->has_component(
								p_world->get_ecs_context(), selected_entity,
								eZirconComponentType::
									kzircon_component_geometry);

						if (required_components)
						{
							p_wrapper_imgui->OpenPopup(
								_kSDKModalWindowFailedToAddComponent);
							is_valid_for_adding = false;
						}
					}

					if (is_valid_for_adding)
					{
						p_game_manager->GetConsole()->Execute_Command(
							static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
								KUN_KOTEK KUN_CORE eConsoleCommandIndex::
									kConsoleCommand_SDK_CreateComponentForEntityByName),
							KUN_KOTEK KUN_KTK make_console_command_args(
								this->m_p_list_selected_item_allocator,
								static_cast<KUN_KOTEK uint32_t>(selected_entity.id)));
					}
				}

				zircon_ui_test_track_widget(p_wrapper_imgui,
					this->m_p_widget_registry,
					zircon_ui_test_window_names::kComponentInspector,
					"Add component");

				if (p_wrapper_imgui->Button("Delete component from list box"))
				{
					if (this->m_p_list_selected_item_allocator)
					{
						p_game_manager->GetConsole()->Execute_Command(
							static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
								KUN_KOTEK KUN_CORE eConsoleCommandIndex::
									kConsoleCommand_SDK_DeleteComponentFromEntityByName),
							KUN_KOTEK KUN_KTK make_console_command_args(
								this->m_p_list_selected_item_allocator,
								static_cast<KUN_KOTEK uint32_t>(selected_entity.id)));
					}
				}

				zircon_ui_test_track_widget(p_wrapper_imgui,
					this->m_p_widget_registry,
					zircon_ui_test_window_names::kComponentInspector,
					"Delete component from list box");

				p_wrapper_imgui->Text(KUN_KOTEK KUN_KTK format("Selected entity: {}",
					static_cast<KUN_KOTEK uint32_t>(selected_entity.id))
						.c_str());

				const bool is_field_test_layout = this->m_p_widget_registry &&
					this->m_p_widget_registry->is_component_field_layout_enabled();
				if (p_wrapper_imgui->BeginListBox("list",
						is_field_test_layout ? ImVec2(0.0f, 480.0f) : ImVec2(0.0f, 0.0f)))
				{
					bool is_presented{};
					for (int component_index = 0;
						 component_index <
						 static_cast<int>(eZirconComponentType::kunknown);
						 ++component_index)
					{
						eZirconComponentType component_type =
							static_cast<eZirconComponentType>(component_index);
						const char* component_name =
							this->m_p_factory->get_component_name_by_enum(
								component_type);

						bool is_selected =
							(this->m_p_list_selected_item_allocator ==
								component_name);

						is_presented = this->HasComponent(
							component_type, selected_entity);

						if (is_presented)
						{
							if (p_wrapper_imgui->Selectable(
									component_name, &is_selected))
							{
								this->m_p_list_selected_item_allocator =
									component_name;
							}

							if (is_presented && this->m_p_widget_registry &&
								this->m_p_widget_registry->is_active())
							{
								KUN_KOTEK array_t<char,
									ZIRCON_DEF_UI_TEST_WIDGET_LABEL_MAX_LENGTH>
									component_label{};
								KUN_KOTEK KUN_KTK sprintf(component_label.data(),
									component_label.size(), "component:%s", component_name);
								zircon_ui_test_track_widget(p_wrapper_imgui,
									this->m_p_widget_registry,
									zircon_ui_test_window_names::kComponentInspector,
									component_label.data());
							}
						}

						if (is_selected)
						{
							p_wrapper_imgui->SetItemDefaultFocus();
						}
					}

					p_wrapper_imgui->EndListBox();
				}

				if (this->m_p_list_selected_item_allocator)
				{
					zircon_component_interface* p_interface =
						p_world->get_factory()->get_component_by_name(
							p_world->get_ecs_context(), selected_entity,
							this->m_p_list_selected_item_allocator);

					if (p_interface)
					{
						this->m_field_editor.draw(
							p_wrapper_imgui, selected_entity, p_interface);
					}
					else
					{
						this->m_field_editor.reset();
					}
				}
			}
			else
			{
				// this hint belongs to the no-selection branch — in the
				// Begin()-false else below it was never visible
				p_wrapper_imgui->Text(
					"you didn't select any element on scene or from "
					"object list");
			}
		}

		this->update_modal_windows(p_wrapper_imgui);

		if (p_wrapper_imgui)
		{
			p_wrapper_imgui->End();
		}
	}
}

int zircon_editor_ui_window_component_inspector::Get_ID(void) const
{
	return static_cast<int>(eZirconWindowIDs::kWindow_SDK_ComponentInspector);
}

void zircon_editor_ui_window_component_inspector::Show(void)
{
	this->m_is_show_window = true;
}

void zircon_editor_ui_window_component_inspector::Hide(void)
{
	this->m_is_show_window = false;
}

bool zircon_editor_ui_window_component_inspector::Is_Shown(void) const
{
	return this->m_is_show_window;
}

bool zircon_editor_ui_window_component_inspector::HasComponent(
	eZirconComponentType component_type, KUN_KOTEK entity_t id) noexcept
{
	bool result{};

	zircon_session_editor_interface* p_session =
		this->m_p_manager_session_editor->get_session(
			this->m_p_manager_session_editor->get_current_session_id());

	if (p_session)
	{
		zircon_world* p_world = p_session->get_world();

		if (p_world)
		{
			result = this->m_p_factory->has_component(
				p_world->get_ecs_context(), id, component_type);
		}
	}

	return result;
}

void zircon_editor_ui_window_component_inspector::update_modal_windows(
	KUN_KOTEK KUN_CORE ktkIImguiWrapper* p_wrapper_imgui)
{
	if (p_wrapper_imgui)
	{
		bool enable_cross = true;
		if (p_wrapper_imgui->BeginPopupModal(
				_kSDKModalWindowFailedToAddComponent, &enable_cross,
				ImGuiWindowFlags_AlwaysAutoResize))
		{
			if (this->m_current_item_name ==
				static_cast<KUN_KOTEK uint32_t>(
					eZirconComponentType::kzircon_component_transform))
			{
				p_wrapper_imgui->Text("Failed to add component [transform] "
									  "because you need to add some of these components:");
				p_wrapper_imgui->Text("- [geometry]");
				p_wrapper_imgui->Text("- [sdk camera]");
				p_wrapper_imgui->Text("- [camera]");
			}
			else if (this->m_current_item_name ==
				static_cast<KUN_KOTEK uint32_t>(
					eZirconComponentType::kzircon_component_animation))
			{
				p_wrapper_imgui->Text("Failed to add component [animation] "
									  "because you need to add some of these components:");
				p_wrapper_imgui->Text("- [geometry]");
			}

			if (this->m_current_item_name ==
					static_cast<KUN_KOTEK uint32_t>(
						eZirconComponentType::kzircon_component_sdk_camera) ||
				this->m_current_item_name ==
					static_cast<KUN_KOTEK uint32_t>(
						eZirconComponentType::kzircon_component_sdk_input))
			{
				p_wrapper_imgui->Text(
					"You can't add more than one of this SDK component on scene!");
			}

			p_wrapper_imgui->EndPopup();
		}
	}
}
