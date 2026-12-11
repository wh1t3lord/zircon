#pragma once

class zircon_session_editor_manager_interface;
class zircon_ui_test_widget_registry;

class zircon_editor_ui_window_top_bar : public KUN_KOTEK KUN_CORE ktkISDKUIElement
{
public:
	zircon_editor_ui_window_top_bar(zircon_session_editor_manager_interface* p_manager_session_editor,
		zircon_ui_test_widget_registry* p_widget_registry = nullptr);
	~zircon_editor_ui_window_top_bar(void);

	void Initialize(void) override;
	void Shutdown(void) override;
	void Draw(KUN_KOTEK KUN_CORE ktkMainManager* main_manager) override;

	int Get_ID(void) const override;

	void Show(void) override;
	void Hide(void) override;
	bool Is_Shown(void) const override;

private:
	void update_modal_save_scene(KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager);
	void update_modals(KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager);
	void draw_second_bar(KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager);
	void draw_viewport_labels(KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager) noexcept;
	void track_toolbar(KUN_KOTEK KUN_CORE ktkIImguiWrapper* p_wrapper,
		const char* p_label) noexcept;

private:
	bool m_is_show_window;
	float m_main_menu_bottom{0.0f};
	zircon_session_editor_manager_interface* m_p_manager_session_editor;
	/// task Z17: the UI harness's widget rect sink (nullptr / inactive =
	/// the tracking calls are no-op branches)
	zircon_ui_test_widget_registry* m_p_widget_registry;
};
