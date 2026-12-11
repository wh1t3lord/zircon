#include "zircon_component_ui_camera.h"

zircon_component_ui_camera::zircon_component_ui_camera() :
	m_is_enabled{true}
{
}

zircon_component_ui_camera::~zircon_component_ui_camera() {}

/*
void zircon_component_ui_camera::draw_imgui(
    KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager
) noexcept
{
    if (p_main_manager)
    {
        auto* p_wrapper_imgui =
            p_main_manager->Get_ImguiWrapper();

        if (p_wrapper_imgui)
        {
            if (p_wrapper_imgui->CollapsingHeader(
                    "Component UI camera"
                ))
            {
                if (p_wrapper_imgui->Button("set current page"))
                {
                }
                p_wrapper_imgui->SameLine();
                if (p_wrapper_imgui->Button(
                        "add page for loading..."
                    ))
                {
                }

                if (p_wrapper_imgui->Button("clear current page"
                    ))
                {
                }
                p_wrapper_imgui->SameLine();
                if (p_wrapper_imgui->Button(
                        "clear pages for loading"
                    ))
                {
                }
                p_wrapper_imgui->SameLine();
                if (p_wrapper_imgui->Button("clear all"))
                {
                }

                if (this->m_current_page.empty())
                {
                    p_wrapper_imgui->Text("No current page");
                }
                else
                {
                    p_wrapper_imgui->Text(
                        KUN_KOTEK KUN_KTK format(
                            "current page: {}",
                            this->m_current_page
                        )
                            .c_str()
                    );
                }

                if (this->m_predefined_pages.empty())
                {
                    p_wrapper_imgui->Text("No pages for loading"
                    );
                }
                else
                {
                    p_wrapper_imgui->Text("pages for loading:");
                    for (const auto& page_name :
                         this->m_predefined_pages)
                    {
                        p_wrapper_imgui->Text(page_name.c_str()
                        );
                    }
                }
            }
        }
    }
}*/

KUN_KOTEK uint8_t
zircon_component_ui_camera::get_component_type(void
) const noexcept
{
	return static_cast<KUN_KOTEK uint8_t>(
		eZirconComponentType::kzircon_component_ui_camera
	);
}

bool zircon_component_ui_camera::is_enabled(void) const noexcept
{
	return this->m_is_enabled;
}

void zircon_component_ui_camera::set_enabled(bool status
) noexcept
{
	this->m_is_enabled = status;
}

const KUN_KOTEK KUN_KTK cstring&
zircon_component_ui_camera::get_current_page(void
) const noexcept
{
	return this->m_current_page;
}

void zircon_component_ui_camera::set_current_page(
	const KUN_KOTEK KUN_KTK cstring& page_name
) noexcept
{
	KOTEK_ASSERT(
		page_name.empty() == false,
		"you must pass a not empty string"
	);

	this->m_current_page = page_name;
}

void zircon_component_ui_camera::clear_current_page(void
) noexcept
{
	this->m_current_page.clear();
}

const KUN_KOTEK static_vector_t<KUN_KOTEK cstring_t,
	ZIRCON_DEF_COMPONENT_UI_CAMERA_MAX_PREDEFINED_PAGES>&
zircon_component_ui_camera::get_predefined_pages(void
) const noexcept
{
	return this->m_predefined_pages;
}

void zircon_component_ui_camera::add_page(
	const KUN_KOTEK KUN_KTK cstring& page_name
) noexcept
{
	KOTEK_ASSERT(
		page_name.empty() == false,
		"you can't pass an empty string!"
	);

	for (const auto& page : this->m_predefined_pages)
	{
		if (page == page_name)
			return;
	}

	KOTEK_ASSERT(!this->m_predefined_pages.full(),
		"too many predefined UI camera pages");
	if (this->m_predefined_pages.full())
		return;

	this->m_predefined_pages.push_back(page_name);
}

void zircon_component_ui_camera::clear_predefined_pages(void
) noexcept
{
	this->m_predefined_pages.clear();
}

void zircon_component_ui_camera::clear_all(void) noexcept
{
	this->clear_current_page();
	this->clear_predefined_pages();
}
