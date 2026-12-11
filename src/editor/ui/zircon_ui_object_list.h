#pragma once

class zircon_session_editor_manager_interface;
class zircon_factory;
class zircon_ui_test_widget_registry;

class zircon_editor_ui_window_object_list : public KUN_KOTEK KUN_CORE ktkISDKUIElement
{
public:
	zircon_editor_ui_window_object_list(
		zircon_session_editor_manager_interface* p_manager_session_editor,
		KUN_KOTEK KUN_CORE ktkConsole* p_console,
		zircon_factory* p_factory,
		zircon_ui_test_widget_registry* p_widget_registry = nullptr
	);
	~zircon_editor_ui_window_object_list(void);

	void Initialize(void) override;
	void Shutdown(void) override;
	void Draw(KUN_KOTEK KUN_CORE ktkMainManager* main_manager) override;
	int Get_ID(void) const override;

	void Show(void) override;
	void Hide(void) override;
	bool Is_Shown(void) const override;

private:
	bool m_is_show_window;
	KUN_KOTEK size_t m_amount_of_entites;
	KUN_KOTEK entity_t m_selected_entity_id;
	zircon_session_editor_manager_interface* m_p_manager_session_editor;
	KUN_KOTEK KUN_CORE ktkConsole* m_p_console;
	zircon_factory* m_p_factory;
	/// task Z17: the UI harness's widget rect sink (nullptr / inactive =
	/// the tracking calls are no-op branches)
	zircon_ui_test_widget_registry* m_p_widget_registry;
};