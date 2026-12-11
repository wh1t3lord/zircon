#include "zircon_ui_window_history_command_log.h"
#include "../../core/zircon_editor_command_history_interface.h"
#include "../../core/zircon_session_editor_interface.h"
#include "../../core/zircon_editor_ui_state_interface.h"
#include "zircon_ui_test_harness.h"

zircon_editor_ui_window_history_command_log::zircon_editor_ui_window_history_command_log(
	zircon_editor_command_history_interface* p_manager_history,
	zircon_session_editor_manager_interface* p_manager_session_editor,
	zircon_ui_test_widget_registry* p_widget_registry) :
	m_is_show_window(false), m_p_manager_history{p_manager_history},
	m_p_manager_session_editor{p_manager_session_editor},
	m_p_widget_registry{p_widget_registry}
{
	KOTEK_ASSERT(this->m_p_manager_history,
		"you can't pass an invalid pointer to instance "
		"zircon_editor_command_history_interface");
	KOTEK_ASSERT(this->m_p_manager_session_editor,
		"you can't pass an invalid pointer to instance "
		"zircon_session_editor_manager_interface");
}

zircon_editor_ui_window_history_command_log::~zircon_editor_ui_window_history_command_log() {}

void zircon_editor_ui_window_history_command_log::Initialize(void) {}

void zircon_editor_ui_window_history_command_log::Shutdown(void) {}

void zircon_editor_ui_window_history_command_log::Draw(
	KUN_KOTEK KUN_CORE ktkMainManager* main_manager)
{
	if (!this->m_is_show_window)
		return;

	auto* p_wrapper_imgui = main_manager->Get_ImguiWrapper();

	if (p_wrapper_imgui)
	{
		if (p_wrapper_imgui->Begin("History Command Log"))
		{
			auto* p_manager = 
				main_manager->GetGameManager();

			if (p_manager)
			{
				zircon_session_editor_interface* p_session =
					this->m_p_manager_session_editor->get_session(
						this->m_p_manager_session_editor
							->get_current_session_id());

				KOTEK_ASSERT(p_session,
					"failed to obtain session editor by id: {}",
					this->m_p_manager_session_editor->get_current_session_id());

				if (!p_session)
				{
					KOTEK_MESSAGE_WARNING("initialize session editor please!");
					return;
				}

				auto* p_history = p_session->get_command_history();

				KOTEK_ASSERT(p_history,
					"session editor_{}#{} has invalid command history",
					p_session->get_session_name(), p_session->get_id());

				if (p_history)
				{
					KUN_KOTEK array_t<char, 64> button_name{};
					for (int i = 0;
						i < zircon_DEF_STREAMING_COMMAND_STORAGE_SIZE; ++i)
					{
						auto* p_command = p_history->get_command_at_slot(
							static_cast<KUN_KOTEK uint8_t>(i));

						if (p_command)
						{
							KUN_KOTEK KUN_KTK sprintf(button_name.data(),
								button_name.size(), "[%d] %s", i,
								p_command->GetName());

							bool selected{};

							auto current_index = p_history->get_cursor_index() %
								zircon_DEF_STREAMING_COMMAND_STORAGE_SIZE;
							selected = i == current_index;

							if (i > current_index)
								p_wrapper_imgui->BeginDisabled();

							p_wrapper_imgui->Selectable(button_name.data(), &selected);

							if (i > current_index)
								p_wrapper_imgui->EndDisabled();

							// task Z17: rows are tracked as "row:<slot
							// index>" so the harness can pin the shown
							// count against the live command pool
							if (this->m_p_widget_registry &&
								this->m_p_widget_registry->is_active() &&
								this->m_p_widget_registry
									->is_unbounded_row_tracking_enabled())
							{
								KUN_KOTEK array_t<char, 24> row_label{};
								KUN_KOTEK KUN_KTK sprintf(row_label.data(),
									row_label.size(), "row:%d", i);

								zircon_ui_test_track_widget(p_wrapper_imgui,
									this->m_p_widget_registry,
									zircon_ui_test_window_names::
										kHistoryCommandLog,
									row_label.data());
							}
						}
					}
				}
			}
		}

		p_wrapper_imgui->End();
	}
}

int zircon_editor_ui_window_history_command_log::Get_ID(void) const
{
	return static_cast<int>(eZirconWindowIDs::kWindow_SDK_HistoryCommandLog);
}

void zircon_editor_ui_window_history_command_log::Show(void)
{
	this->m_is_show_window = true;
}

void zircon_editor_ui_window_history_command_log::Hide(void)
{
	this->m_is_show_window = false;
}

bool zircon_editor_ui_window_history_command_log::Is_Shown(void) const
{
	return this->m_is_show_window;
}
