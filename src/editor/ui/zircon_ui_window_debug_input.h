#pragma once

class zircon_editor_ui_window_debug_input : public KUN_KOTEK KUN_CORE ktkISDKUIElement
{
public:
	zircon_editor_ui_window_debug_input();
	~zircon_editor_ui_window_debug_input();

	void Initialize(void) override;
	void Shutdown(void) override;
	void Draw(KUN_KOTEK KUN_CORE ktkMainManager* main_manager) override;
	int Get_ID(void) const override;

	void Show(void) override;
	void Hide(void) override;
	bool Is_Shown(void) const override;

private:
	bool m_is_show_window;
	KUN_KOTEK array_t<char, 512> m_state_keys_buffer;
};
