#pragma once

#include "../../ecs/zircon_component_interface.h"
#include "zircon_component_field_editor.h"

class zircon_factory;
class zircon_editor_ui_state_interface;
class zircon_session_editor_manager_interface;
class zircon_ui_test_widget_registry;

class zircon_editor_ui_window_component_inspector
	: public KUN_KOTEK KUN_CORE ktkISDKUIElement
{
public:
	zircon_editor_ui_window_component_inspector(
		zircon_session_editor_manager_interface* p_manager_session_editor,
		zircon_editor_ui_state_interface* p_sdk_ui,
		zircon_factory* p_factory,
		zircon_ui_test_widget_registry* p_widget_registry = nullptr
	);
	~zircon_editor_ui_window_component_inspector();

	void Initialize(void) override;
	void Shutdown(void) override;
	void Draw(KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager
	) override;

	int Get_ID(void) const override;

	void Show(void) override;
	void Hide(void) override;
	bool Is_Shown(void) const override;

private:
	bool HasComponent(
		eZirconComponentType component_type, KUN_KOTEK entity_t id
	) noexcept;

	void update_modal_windows(
		KUN_KOTEK KUN_CORE ktkIImguiWrapper* p_wrapper_imgui
	);

private:
	bool m_is_show_window;
	KUN_KOTEK uint32_t m_current_item_name;
	zircon_editor_ui_state_interface* m_p_manager_sdk_ui;
	zircon_factory* m_p_factory;
	zircon_session_editor_manager_interface* m_p_manager_session_editor;
	const char* m_p_list_selected_item_allocator;
	/// task Z17: the UI harness's widget rect sink (nullptr / inactive =
	/// the tracking calls are no-op branches)
	zircon_ui_test_widget_registry* m_p_widget_registry;
	zircon_component_field_editor m_field_editor;
	float m_layout_backup_x;
	float m_layout_backup_y;
	float m_layout_backup_width;
	float m_layout_backup_height;
	bool m_has_layout_backup;
	bool m_was_field_test_layout;
};