#include "zircon_ui_top_bar.h"
#include "../../core/zircon_session_editor_interface.h"
#include "../../core/zircon_editor_ui_state_interface.h"
#include "zircon_ui_window_debug_input.h"
#include "zircon_ui_test_harness.h"
#include "zircon_ui_icons.h"
#include "../../core/zircon_console.h"

namespace
{
	// Selectable's zero width means "fill the available row", which makes
	// SameLine toolbar items overlap. A compact text-sized rectangle keeps
	// the flat selected style without changing the click target's semantics.
	bool zircon_editor_toolbar_button(KUN_KOTEK KUN_CORE ktkIImguiWrapper* p_wrapper,
		const char* p_label, bool is_selected) noexcept
	{
		const ImVec2 text_size = p_wrapper->CalcTextSize(p_label);
		return p_wrapper->Selectable(p_label, is_selected,
			ImGuiSelectableFlags_None, ImVec2(text_size.x + 16.0f, text_size.y + 6.0f));
	}
}

zircon_editor_ui_window_top_bar::zircon_editor_ui_window_top_bar(
	zircon_session_editor_manager_interface* p_manager_session_editor,
	zircon_ui_test_widget_registry* p_widget_registry) :
	m_is_show_window(true), m_p_manager_session_editor{p_manager_session_editor},
	m_p_widget_registry{p_widget_registry}
{
	KOTEK_ASSERT(p_manager_session_editor,
		"must be valid session editor manager pointer");
}

zircon_editor_ui_window_top_bar::~zircon_editor_ui_window_top_bar(void) {}

void zircon_editor_ui_window_top_bar::Initialize(void) {}

void zircon_editor_ui_window_top_bar::Shutdown(void) {}

void zircon_editor_ui_window_top_bar::Draw(
	KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager)
{
	KUN_KOTEK KUN_CORE ktkIImguiWrapper* p_wrapper_imgui =
		p_main_manager->Get_ImguiWrapper();

	this->update_modals(p_main_manager);

	if (p_wrapper_imgui)
	{
		if (this->m_is_show_window)
		{
			if (p_wrapper_imgui->BeginMainMenuBar())
			{
				this->m_main_menu_bottom = p_wrapper_imgui->GetWindowPos().y +
					p_wrapper_imgui->GetWindowSize().y;
				// task Z17: BeginMenu leaves g.LastItemData on the menu
				// TITLE in both states (imgui restores it around the
				// popup Begin — the documented IsItemHovered-after-
				// BeginMenu pattern), so the track below always records
				// the clickable title rect
				bool is_file_menu_open = p_wrapper_imgui->BeginMenu("File");
				zircon_ui_test_track_widget(p_wrapper_imgui,
					this->m_p_widget_registry,
					zircon_ui_test_window_names::kTopBar, "File");

				if (is_file_menu_open)
				{
					if (p_wrapper_imgui->MenuItem("Open"))
					{
#ifdef KOTEK_PLATFORM_WINDOWS
						OPENFILENAME ofn;
						TCHAR szFile[MAX_PATH] = {0};

						ZeroMemory(&ofn, sizeof(ofn));

						ofn.lStructSize = sizeof(ofn);
						ofn.hwndOwner = nullptr;
						ofn.lpstrFile = szFile;
						ofn.nMaxFile = sizeof(szFile);
						ofn.lpstrFilter = TEXT("JSON files (*.json)\0*.json\0");
						ofn.nFilterIndex = 1;
						ofn.lpstrFileTitle = NULL;
						ofn.nMaxFileTitle = 0;
						ofn.lpstrInitialDir = NULL;
						ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST;

						if (GetOpenFileName(&ofn) == TRUE)
						{
							const auto& utf8_path =
								KUN_KOTEK static_path_t(ofn.lpstrFile);

							const char* p_utf8_path =
								reinterpret_cast<const char*>(
									utf8_path.u8string().c_str());

							KOTEK_MESSAGE("opening scene: {}", p_utf8_path);

							p_main_manager->GetGameManager()
								->GetConsole()
								->Execute_Command(
									static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
										KUN_KOTEK KUN_CORE eConsoleCommandIndex::
											kConsoleCommand_SDK_LoadScene),
									KUN_KOTEK KUN_KTK make_console_command_args(utf8_path));
						}
#endif
					}

					zircon_ui_test_track_widget(p_wrapper_imgui,
						this->m_p_widget_registry,
						zircon_ui_test_window_names::kTopBar, "Open");

					if (p_wrapper_imgui->MenuItem("Save"))
					{
						p_main_manager->GetGameManager()
							->GetConsole()
							->Execute_Command(
								static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
									KUN_KOTEK KUN_CORE eConsoleCommandIndex::
										kConsoleCommand_SDK_SaveScene));
					}

					zircon_ui_test_track_widget(p_wrapper_imgui,
						this->m_p_widget_registry,
						zircon_ui_test_window_names::kTopBar, "Save");

					if (p_wrapper_imgui->MenuItem("Close Current Project"))
					{
						p_main_manager->GetGameManager()
							->GetConsole()
							->Push_Command(static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
								KUN_KOTEK KUN_CORE eConsoleCommandIndex::
									kConsoleCommand_SDK_CloseCurrentScene));
					}

					if (p_wrapper_imgui->MenuItem("Exit"))
					{
						p_main_manager->GetGameManager()
							->GetConsole()
							->Push_Command(static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
								KUN_KOTEK KUN_CORE eConsoleCommandIndex::
									kConsoleCommand_SDK_ShowModalWindow_SaveAndCloseOrCloseScene));
					}

					p_wrapper_imgui->EndMenu();
				}

				bool is_edit_menu_open = p_wrapper_imgui->BeginMenu("Edit");
				zircon_ui_test_track_widget(p_wrapper_imgui,
					this->m_p_widget_registry,
					zircon_ui_test_window_names::kTopBar, "Edit");

				if (is_edit_menu_open)
				{
					if (p_wrapper_imgui->MenuItem("Undo"))
					{
						p_main_manager->GetGameManager()
							->GetConsole()
							->Push_Command(static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
								KUN_KOTEK KUN_CORE eConsoleCommandIndex::
									kConsoleCommand_SDK_Undo));
					}

					zircon_ui_test_track_widget(p_wrapper_imgui,
						this->m_p_widget_registry,
						zircon_ui_test_window_names::kTopBar, "Undo");

					if (p_wrapper_imgui->MenuItem("Redo"))
					{
						p_main_manager->GetGameManager()
							->GetConsole()
							->Push_Command(static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
								KUN_KOTEK KUN_CORE eConsoleCommandIndex::
									kConsoleCommand_SDK_Redo));
					}

					zircon_ui_test_track_widget(p_wrapper_imgui,
						this->m_p_widget_registry,
						zircon_ui_test_window_names::kTopBar, "Redo");

					p_wrapper_imgui->EndMenu();
				}

				bool is_simulation_active = false;

				if (this->m_p_manager_session_editor)
				{
					zircon_session_editor_interface* p_session =
						this->m_p_manager_session_editor->get_session(
							this->m_p_manager_session_editor
								->get_current_session_id());
					is_simulation_active = p_session && p_session->get_ui_state() &&
						p_session->get_ui_state()->is_simulation_active();
				}

				const ImVec4 play_color = is_simulation_active
					? ImVec4(0.95f, 0.30f, 0.25f, 1.0f)
					: ImVec4(0.25f, 0.90f, 0.35f, 1.0f);
				p_wrapper_imgui->PushStyleColor(ImGuiCol_Text, play_color);

				if (p_wrapper_imgui->Button(is_simulation_active
						? ZIRCON_UI_ICON_STOP " Stop"
						: ZIRCON_UI_ICON_PLAY " Play"))
				{
					p_main_manager->GetGameManager()
						->GetConsole()
						->Push_Command(static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
							is_simulation_active
								? eZirconConsoleCommands::sdk_stopsimulate
								: eZirconConsoleCommands::sdk_startsimulate));
				}

				p_wrapper_imgui->PopStyleColor();

				zircon_ui_test_track_widget(p_wrapper_imgui,
					this->m_p_widget_registry,
					zircon_ui_test_window_names::kTopBar, "Play");

				bool is_tools_menu_open = p_wrapper_imgui->BeginMenu(
					"Tools##ZirconImGuiSDK_MainBar_Tools");
				zircon_ui_test_track_widget(p_wrapper_imgui,
					this->m_p_widget_registry,
					zircon_ui_test_window_names::kTopBar,
					"Tools##ZirconImGuiSDK_MainBar_Tools");

				if (is_tools_menu_open)
				{
					if (p_wrapper_imgui->BeginMenu(
							"Debug##ZirconImGuiSDK_MainBar_Tools_Debug"))
					{
						if (p_wrapper_imgui->MenuItem("Input"))
						{
						}

						p_wrapper_imgui->EndMenu();
					}

					p_wrapper_imgui->EndMenu();
				}

				bool is_view_menu_open = p_wrapper_imgui->BeginMenu(
					"View##ZirconImGuiSDK_MainBar_View");
				zircon_ui_test_track_widget(p_wrapper_imgui,
					this->m_p_widget_registry,
					zircon_ui_test_window_names::kTopBar,
					"View##ZirconImGuiSDK_MainBar_View");

				if (is_view_menu_open)
				{
					bool is_show_windows_menu_open =
						p_wrapper_imgui->BeginMenu("Show windows All");
					zircon_ui_test_track_widget(p_wrapper_imgui,
						this->m_p_widget_registry,
						zircon_ui_test_window_names::kTopBar,
						"Show windows All");

					if (is_show_windows_menu_open)
					{
						auto* p_renderer =
							p_main_manager->GetGameManager()->GetRenderer();

						if (p_renderer)
						{
							auto* p_game_manager =
								p_main_manager->GetGameManager();

							if (p_game_manager &&
								this->m_p_manager_session_editor)
							{
								zircon_session_editor_interface* p_session =
									this->m_p_manager_session_editor
										->get_session(
											this->m_p_manager_session_editor
												->get_current_session_id());

								KOTEK_ASSERT(p_session,
									"failed to obtain session editor by id: {}",
									this->m_p_manager_session_editor
										->get_current_session_id());

								const KUN_KOTEK uint8_t element_count =
									p_session->get_imgui_ui_element_count();

								for (KUN_KOTEK uint8_t element_index = 0;
									element_index < element_count; ++element_index)
								{
									KUN_KOTEK KUN_CORE ktkISDKUIElement* p_element =
										p_session->get_imgui_ui_element_at(element_index);
									if (p_element == nullptr)
										continue;

									const char* p_window_name =
										Translate_ZirconWindowIDs(
											static_cast<eZirconWindowIDs>(
												p_element->Get_ID()));

									KUN_KOTEK array_t<char, 64> build_window_name{};

									KUN_KOTEK KUN_KTK sprintf(build_window_name.data(),
										build_window_name.size(),
										"%s##ViewImGui", p_window_name);

									bool is_shown = p_element->Is_Shown();
									if (p_wrapper_imgui->MenuItem(
											build_window_name.data(), nullptr,
											is_shown))
									{
										if (p_element->Is_Shown() == false)
										{
											p_main_manager->GetGameManager()
												->GetConsole()
												->Push_Command(
													static_cast<KUN_KOTEK KUN_KTK 
															enum_base_t>(
														KUN_KOTEK KUN_CORE 
															eConsoleCommandIndex::
																kConsoleCommand_SDK_ShowWindow),
													KUN_KOTEK KUN_KTK make_console_command_args(p_element->Get_ID()));
										}
										else
										{
											p_main_manager->GetGameManager()
												->GetConsole()
												->Push_Command(
													static_cast<KUN_KOTEK KUN_KTK 
															enum_base_t>(
														KUN_KOTEK KUN_CORE 
															eConsoleCommandIndex::
																kConsoleCommand_SDK_HideWindow),
													KUN_KOTEK KUN_KTK make_console_command_args(p_element->Get_ID()));
										}
									}

									// task Z17: the window's show-toggle
									// ("<window-name>##ViewImGui")
									zircon_ui_test_track_widget(
										p_wrapper_imgui,
										this->m_p_widget_registry,
										zircon_ui_test_window_names::kTopBar,
										build_window_name.data());
								}
							}
						}

						p_wrapper_imgui->EndMenu();
					}

					if (p_wrapper_imgui->BeginMenu("Debug"))
					{
						if (p_wrapper_imgui->BeginMenu("Input"))
						{
							auto* p_renderer =
								p_main_manager->GetGameManager()->GetRenderer();

							if (p_renderer)
							{
								auto* p_game_manager =
									p_main_manager->GetGameManager();

								if (p_game_manager &&
									this->m_p_manager_session_editor)
								{
									zircon_session_editor_interface* p_session =
										this->m_p_manager_session_editor
											->get_session(
												this->m_p_manager_session_editor
													->get_current_session_id());

									KOTEK_ASSERT(p_session,
										"failed to obtain session editor by "
										"id: {}",
										this->m_p_manager_session_editor
											->get_current_session_id());

								}
							}

							p_wrapper_imgui->EndMenu();
						}

						p_wrapper_imgui->EndMenu();
					}

					p_wrapper_imgui->EndMenu();
				}
			}

			p_wrapper_imgui->EndMainMenuBar();
			this->draw_second_bar(p_main_manager);
			this->draw_viewport_labels(p_main_manager);
		}
	}
}

void zircon_editor_ui_window_top_bar::track_toolbar(
	KUN_KOTEK KUN_CORE ktkIImguiWrapper* p_wrapper, const char* p_label) noexcept
{
	zircon_ui_test_track_widget(p_wrapper, this->m_p_widget_registry,
		zircon_ui_test_window_names::kTopBar, p_label);
}

void zircon_editor_ui_window_top_bar::draw_viewport_labels(
	KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager) noexcept
{
	KUN_KOTEK KUN_CORE ktkIImguiWrapper* p_wrapper =
		p_main_manager ? p_main_manager->Get_ImguiWrapper() : nullptr;
	if (!p_wrapper || !this->m_p_manager_session_editor)
		return;

	zircon_session_editor_interface* p_session =
		this->m_p_manager_session_editor->get_session(
			this->m_p_manager_session_editor->get_current_session_id());
	ImGuiViewport* p_viewport = p_wrapper->GetMainViewport();
	if (!p_session || !p_session->get_ui_state() || !p_viewport)
		return;

	const zircon_editor_modelling_state_t& state =
		p_session->get_ui_state()->get_modelling_state();
	const char* view_names[] = {
		"Perspective", "Top", "Bottom", "Front", "Back", "Left", "Right"};
	const char* plane_names[] = {"3D", "XZ", "XZ", "XY", "XY", "ZY", "ZY"};
	const char* overlay_ids[] = {"##ZirconViewportLabel0",
		"##ZirconViewportLabel1", "##ZirconViewportLabel2",
		"##ZirconViewportLabel3"};
	const ImGuiWindowFlags overlay_flags = ImGuiWindowFlags_NoTitleBar |
		ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
		ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings |
		ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing |
		ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoScrollbar;

	for (KUN_KOTEK uint8_t index = 0;
		 index < zircon_editor_active_viewport_count(state); ++index)
	{
		KUN_KOTEK uint16_t x = 0, y = 0, width = 0, height = 0;
		if (!zircon_editor_viewport_rect(state, index,
				static_cast<KUN_KOTEK uint16_t>(p_viewport->Size.x),
				static_cast<KUN_KOTEK uint16_t>(p_viewport->Size.y), x, y, width,
				height))
		{
			continue;
		}

		const KUN_KOTEK uint8_t kind = static_cast<KUN_KOTEK uint8_t>(
			zircon_editor_viewport_kind(state, index));
		const float top_offset = y == 0
			? this->m_main_menu_bottom - p_viewport->Pos.y +
				ZIRCON_DEF_EDITOR_TOOLBAR_HEIGHT_PIXELS
			: 0.0f;
		p_wrapper->SetNextWindowPos(ImVec2(p_viewport->Pos.x + x + 8.0f,
			p_viewport->Pos.y + y + top_offset + 6.0f), ImGuiCond_Always);
		p_wrapper->SetNextWindowBgAlpha(0.42f);
		if (p_wrapper->Begin(overlay_ids[index], nullptr, overlay_flags))
		{
			p_wrapper->TextDisabled("%s  |  %s", view_names[kind], plane_names[kind]);
		}
		p_wrapper->End();
	}
}

void zircon_editor_ui_window_top_bar::draw_second_bar(
	KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager)
{
	KUN_KOTEK KUN_CORE ktkIImguiWrapper* p_wrapper =
		p_main_manager ? p_main_manager->Get_ImguiWrapper() : nullptr;

	if (p_wrapper == nullptr || this->m_p_manager_session_editor == nullptr)
		return;

	zircon_session_editor_interface* p_session =
		this->m_p_manager_session_editor->get_session(
			this->m_p_manager_session_editor->get_current_session_id());

	if (p_session == nullptr || p_session->get_ui_state() == nullptr)
		return;

	zircon_editor_modelling_state_t& state =
		p_session->get_ui_state()->get_modelling_state();
	ImGuiViewport* p_viewport = p_wrapper->GetMainViewport();

	if (p_viewport == nullptr)
		return;

	const float menu_height = this->m_main_menu_bottom > p_viewport->Pos.y
		? this->m_main_menu_bottom - p_viewport->Pos.y
		: p_wrapper->GetFrameHeight();
	p_wrapper->SetNextWindowPos(
		ImVec2(p_viewport->Pos.x, p_viewport->Pos.y + menu_height),
		ImGuiCond_Always);
	p_wrapper->SetNextWindowSize(
		ImVec2(p_viewport->Size.x, ZIRCON_DEF_EDITOR_TOOLBAR_HEIGHT_PIXELS),
		ImGuiCond_Always);
	p_wrapper->PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
	p_wrapper->PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);

	const ImGuiWindowFlags toolbar_flags = ImGuiWindowFlags_NoTitleBar |
		ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
		ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse |
		ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
		ImGuiWindowFlags_NoBringToFrontOnFocus;

	if (p_wrapper->Begin("##ZirconEditorSecondBar", nullptr, toolbar_flags))
	{
		const bool is_csg = state.m_regime ==
			static_cast<KUN_KOTEK uint8_t>(eZirconEditorToolRegime::kCsg);

		if (zircon_editor_toolbar_button(p_wrapper, ZIRCON_UI_ICON_CUBE " Object", !is_csg))
		{
			state.m_regime =
				static_cast<KUN_KOTEK uint8_t>(eZirconEditorToolRegime::kObject);
			state.m_selection_mode =
				static_cast<KUN_KOTEK uint8_t>(eZirconEditorSelectionMode::kObject);
			state.m_active_operation =
				static_cast<KUN_KOTEK uint8_t>(eZirconEditorMeshOperation::kNone);
		}
		this->track_toolbar(p_wrapper, "regime:Object");

		p_wrapper->SameLine();
		if (zircon_editor_toolbar_button(p_wrapper, ZIRCON_UI_ICON_CUBES " CSG", is_csg))
		{
			state.m_regime =
				static_cast<KUN_KOTEK uint8_t>(eZirconEditorToolRegime::kCsg);

			for (KUN_KOTEK uint8_t index = 0;
				 index < p_session->get_imgui_ui_element_count(); ++index)
			{
				KUN_KOTEK KUN_CORE ktkISDKUIElement* p_element =
					p_session->get_imgui_ui_element_at(index);
				if (p_element && p_element->Get_ID() ==
					static_cast<int>(eZirconWindowIDs::kWindow_SDK_Csg))
				{
					p_element->Show();
				}
			}
		}
		this->track_toolbar(p_wrapper, "regime:CSG");

		p_wrapper->SameLine();
		p_wrapper->TextDisabled("|");
		p_wrapper->SameLine();

		const KUN_KOTEK uint8_t selection_modes[] = {
			static_cast<KUN_KOTEK uint8_t>(eZirconEditorSelectionMode::kVertex),
			static_cast<KUN_KOTEK uint8_t>(eZirconEditorSelectionMode::kEdge),
			static_cast<KUN_KOTEK uint8_t>(eZirconEditorSelectionMode::kFace),
			static_cast<KUN_KOTEK uint8_t>(eZirconEditorSelectionMode::kObject)};
		const char* selection_labels[] = {
			ZIRCON_UI_ICON_VERTEX " 1", ZIRCON_UI_ICON_EDGE " 2",
			ZIRCON_UI_ICON_FACE " 3", ZIRCON_UI_ICON_CUBE " 4"};
		const char* selection_track[] = {
			"mode:Vertex", "mode:Edge", "mode:Face", "mode:Object"};

		for (KUN_KOTEK uint8_t index = 0; index < 4; ++index)
		{
			if (index)
				p_wrapper->SameLine();
			if (zircon_editor_toolbar_button(p_wrapper, selection_labels[index],
					state.m_selection_mode == selection_modes[index]))
			{
				state.m_selection_mode = selection_modes[index];
			}
			this->track_toolbar(p_wrapper, selection_track[index]);
		}

		if (is_csg)
		{
			p_wrapper->SameLine();
			p_wrapper->TextDisabled("|");
			p_wrapper->SameLine();

			const KUN_KOTEK uint8_t operations[] = {
				static_cast<KUN_KOTEK uint8_t>(eZirconEditorMeshOperation::kExtrude),
				static_cast<KUN_KOTEK uint8_t>(eZirconEditorMeshOperation::kBevel),
				static_cast<KUN_KOTEK uint8_t>(eZirconEditorMeshOperation::kBridge),
				static_cast<KUN_KOTEK uint8_t>(eZirconEditorMeshOperation::kClip),
				static_cast<KUN_KOTEK uint8_t>(eZirconEditorMeshOperation::kHollow)};
			const char* operation_labels[] = {
				ZIRCON_UI_ICON_EXTRUDE " Extrude", "Bevel",
				ZIRCON_UI_ICON_BRIDGE " Bridge", ZIRCON_UI_ICON_CUT " Cut",
				"Hollow"};
			const char* operation_track[] = {
				"op:Extrude", "op:Bevel", "op:Bridge", "op:Clip", "op:Hollow"};

			for (KUN_KOTEK uint8_t index = 0; index < 5; ++index)
			{
				if (index)
					p_wrapper->SameLine();
				if (zircon_editor_toolbar_button(p_wrapper, operation_labels[index],
						state.m_active_operation == operations[index]))
				{
					state.m_active_operation = operations[index];
					state.m_is_operation_workspace_requested = true;
					state.m_is_clip_active = operations[index] ==
						static_cast<KUN_KOTEK uint8_t>(
							eZirconEditorMeshOperation::kClip);
				}
				this->track_toolbar(p_wrapper, operation_track[index]);
			}
		}

		p_wrapper->SameLine();
		p_wrapper->TextDisabled("|");
		p_wrapper->SameLine();

		if (zircon_editor_toolbar_button(p_wrapper, "Single", state.m_viewport_layout ==
				static_cast<KUN_KOTEK uint8_t>(eZirconEditorViewportLayout::kSingle)))
		{
			state.m_viewport_layout = static_cast<KUN_KOTEK uint8_t>(
				eZirconEditorViewportLayout::kSingle);
		}
		this->track_toolbar(p_wrapper, "view:Single");

		const char* view_labels[] = {"Persp", "Top", "Front", "Right"};
		const eZirconEditorViewportKind view_kinds[] = {
			eZirconEditorViewportKind::kPerspective,
			eZirconEditorViewportKind::kTop,
			eZirconEditorViewportKind::kFront,
			eZirconEditorViewportKind::kRight};
		const char* view_track[] = {
			"view:Perspective", "view:Top", "view:Front", "view:Right"};

		for (KUN_KOTEK uint8_t index = 0; index < 4; ++index)
		{
			p_wrapper->SameLine();
			if (zircon_editor_toolbar_button(p_wrapper, view_labels[index],
					state.m_viewport_layout == static_cast<KUN_KOTEK uint8_t>(
						eZirconEditorViewportLayout::kSingle) &&
					state.m_active_viewport == static_cast<KUN_KOTEK uint8_t>(
						view_kinds[index])))
			{
				state.m_viewport_layout = static_cast<KUN_KOTEK uint8_t>(
					eZirconEditorViewportLayout::kSingle);
				state.m_active_viewport =
					static_cast<KUN_KOTEK uint8_t>(view_kinds[index]);
			}
			this->track_toolbar(p_wrapper, view_track[index]);
		}

		p_wrapper->SameLine();
		if (zircon_editor_toolbar_button(p_wrapper, ZIRCON_UI_ICON_QUAD " Quad",
				state.m_viewport_layout == static_cast<KUN_KOTEK uint8_t>(
					eZirconEditorViewportLayout::kQuad)))
		{
			state.m_viewport_layout = static_cast<KUN_KOTEK uint8_t>(
				eZirconEditorViewportLayout::kQuad);
		}
		this->track_toolbar(p_wrapper, "view:Quad");

		p_wrapper->SameLine();
		if (p_wrapper->Checkbox(ZIRCON_UI_ICON_MAGNET " Snap",
				&state.m_is_snap_enabled))
		{
			p_session->get_ui_state()->get_gizmo_overlay_state()
				.m_is_snap_enabled = state.m_is_snap_enabled;
		}
		this->track_toolbar(p_wrapper, "grid:Snap");

		p_wrapper->SameLine();
		p_wrapper->SetNextItemWidth(72.0f);
		if (p_wrapper->DragFloat("##ZirconGridSpacing", &state.m_grid_spacing,
				0.125f, ZIRCON_DEF_EDITOR_MIN_GRID_SPACING_METERS, 1024.0f,
				"%.3f m"))
		{
			state.m_grid_spacing = state.m_grid_spacing <
					ZIRCON_DEF_EDITOR_MIN_GRID_SPACING_METERS
				? ZIRCON_DEF_EDITOR_MIN_GRID_SPACING_METERS
				: state.m_grid_spacing;
		}
		this->track_toolbar(p_wrapper, "grid:Spacing");

		p_wrapper->SameLine();
		p_wrapper->Checkbox("Grid", &state.m_is_grid_visible);
		this->track_toolbar(p_wrapper, "grid:Visible");
	}

	p_wrapper->End();
	p_wrapper->PopStyleVar(2);
}

int zircon_editor_ui_window_top_bar::Get_ID(void) const
{
	return static_cast<int>(eZirconWindowIDs::kWindow_SDK_TopBar);
}

void zircon_editor_ui_window_top_bar::Show(void)
{
	this->m_is_show_window = true;
}

void zircon_editor_ui_window_top_bar::Hide(void)
{
	this->m_is_show_window = false;
}

bool zircon_editor_ui_window_top_bar::Is_Shown(void) const
{
	return this->m_is_show_window;
}

void zircon_editor_ui_window_top_bar::update_modal_save_scene(
	KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager)
{
	auto* p_wrapper_imgui = p_main_manager->Get_ImguiWrapper();

	if (p_wrapper_imgui)
	{
		auto* p_game_manager = p_main_manager->GetGameManager();

		if (p_game_manager && this->m_p_manager_session_editor)
		{
			zircon_session_editor_interface* p_session =
				this->m_p_manager_session_editor->get_session(
					this->m_p_manager_session_editor->get_current_session_id());

			KOTEK_ASSERT(p_session, "must be valid!");

			if (!p_session)
			{
				KOTEK_MESSAGE_WARNING("initialize session editor please!");
				return;
			}

			zircon_editor_ui_state_interface* p_state = p_session->get_ui_state();

			KOTEK_ASSERT(p_state, "ui state wasn't initialized");

			if (p_state->is_imgui_show_modal_save_scene())
			{
				p_wrapper_imgui->OpenPopup("Save Scene");
			}

			if (p_wrapper_imgui->BeginPopupModal(
					"Save Scene", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
			{
				p_wrapper_imgui->Text(
					"Do you want to save your work before quitting?");

				if (p_wrapper_imgui->Button("Yes"))
				{
					p_main_manager->GetGameManager()
						->GetConsole()
						->Push_Command(static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
							KUN_KOTEK KUN_CORE eConsoleCommandIndex::
								kConsoleCommand_SDK_SaveScene));

					p_main_manager->GetGameManager()
						->GetConsole()
						->Push_Command(static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
										   KUN_KOTEK KUN_CORE eConsoleCommandIndex::
											   kConsoleCommand_App_Close),
							{});

					p_state->set_imgui_show_modal_save_scene(false);
				}

				p_wrapper_imgui->SameLine();

				if (p_wrapper_imgui->Button("No"))
				{
					p_main_manager->GetGameManager()
						->GetConsole()
						->Push_Command(static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
										   KUN_KOTEK KUN_CORE eConsoleCommandIndex::
											   kConsoleCommand_App_Close),
							{});

					p_state->set_imgui_show_modal_save_scene(false);
				}

				p_wrapper_imgui->EndPopup();
			}
		}
	}
}
void zircon_editor_ui_window_top_bar::update_modals(
	KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager)
{
	this->update_modal_save_scene(p_main_manager);
}
