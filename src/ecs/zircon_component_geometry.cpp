#include "zircon_component_geometry.h"
#include <kotek.core.main_manager/include/kotek_core_main_manager.h>

#include <cstring>

zircon_component_geometry::zircon_component_geometry(void) :
	m_is_enabled{true},
	m_is_use_model{true}, m_is_visible{true},
	m_geometry_type{KUN_KOTEK KUN_CORE eStaticGeometryType::kUnknown},
	m_p_geometry_name{}
#ifdef KOTEK_USE_SDK_IMGUI
	,
	m_vertex_count{}, m_index_count{}
#endif
{
}

zircon_component_geometry::~zircon_component_geometry(void) {}

KUN_KOTEK size_t zircon_component_geometry::get_vertex_count(void
) const noexcept
{
#ifdef KOTEK_USE_SDK_IMGUI
	return this->m_vertex_count;
#else
	return 0;
#endif
}

void zircon_component_geometry::set_vertex_count(
	KUN_KOTEK size_t count
) noexcept
{
#ifdef KOTEK_USE_SDK_IMGUI
	this->m_vertex_count = count;
#endif
}

KUN_KOTEK size_t zircon_component_geometry::get_index_count(void
) const noexcept
{
#ifdef KOTEK_USE_SDK_IMGUI
	return this->m_index_count;
#else
	return 0;
#endif
}

void zircon_component_geometry::set_index_count(
	KUN_KOTEK size_t count
) noexcept
{
#ifdef KOTEK_USE_SDK_IMGUI
	this->m_index_count = count;
#endif
}

const char* zircon_component_geometry::get_path(void
) const noexcept
{
#ifdef KOTEK_USE_SDK_IMGUI
	return this->m_path.c_str();
#endif
}

void zircon_component_geometry::set_path(
	const KUN_KOTEK KUN_KTK cstring& path
) noexcept
{
#ifdef KOTEK_USE_SDK_IMGUI
	this->m_path = path;
#endif
}

bool zircon_component_geometry::is_visible(void) const noexcept
{
	return this->m_is_visible;
}

void zircon_component_geometry::set_visible(bool status
) noexcept
{
	this->m_is_visible = status;
}
/*

void zircon_component_geometry::draw_imgui(
	KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager
) noexcept
{
	KOTEK_ASSERT(
		this->m_p_manager_session_editor,
		"you had to register session editor manager before "
	    "calling this "
		"method!"
	);

	if (p_main_manager)
	{
		auto* p_wrapper_imgui =
			p_main_manager->Get_ImguiWrapper();

		if (p_wrapper_imgui)
		{
			if (p_wrapper_imgui->CollapsingHeader(
					"Component geometry"
				))
			{
				p_wrapper_imgui->Checkbox(
					"Use model", &this->m_is_use_model
				);
				p_wrapper_imgui->SameLine();

				if (this->m_is_use_model)
				{
					p_wrapper_imgui->Button("Load model");
				}
				else
				{
					this->m_p_geometry_name = KUN_KOTEK KUN_CORE 
						helper::Translate_StaticGeometryType(
							this->m_geometry_type
						);

					if (p_wrapper_imgui->BeginCombo(
							"Static geometry",
							this->m_p_geometry_name
						))
					{
						for (KUN_KOTEK KUN_KTK enum_base_t i = 0;
						     i < static_cast<
									 KUN_KOTEK KUN_KTK enum_base_t>(
									 KUN_KOTEK KUN_CORE 
										 eStaticGeometryType::
											 kEndOfEnum
								 );
						     ++i)
						{
							const auto& translated_name =
								KUN_KOTEK KUN_CORE helper::
									Translate_StaticGeometryType(
										static_cast<
											KUN_KOTEK KUN_CORE 
												eStaticGeometryType>(
											i
										)
									);

							if (p_wrapper_imgui->Selectable(
									translated_name,
									translated_name == this->m_p_geometry_name
								))
							{
								this->m_geometry_type =
									static_cast<
										KUN_KOTEK KUN_CORE 
											eStaticGeometryType>(
										i
									);

								zircon_session_editor* p_session =
									this->m_p_manager_session_editor
										->get_session(
											this->m_p_manager_session_editor
												->get_current_session_id(
												)
										);

								KOTEK_ASSERT(
									p_session,
									"must be initialized"
								);
								if (!p_session)
								{
									KOTEK_MESSAGE_WARNING(
										"failed to obtain "
									    "session editor by "
										"id: {}",
										this->m_p_manager_session_editor
											->get_current_session_id(
											)
									);
									return;
								}

								auto entity_id =
									p_session->get_ui_state()
										->get_selected_entity();

								KOTEK_ASSERT(
									false,
									"todo: implement please!!!"
								);

								/ * todo: re-write when resource
								& asset manager will come to
								this engine in live
								p_main_manager->GetGameManager()
								    ->GetConsole()
								    ->Push_Command(
								        static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
								            KUN_KOTEK KUN_CORE eConsoleCommandIndex::
								                kConsoleCommand_ResourceManager_Load),
								        {KUN_KOTEK KUN_CORE ktkLoadingRequest(
								            KUN_KOTEK KUN_CORE 
								                eResourceThreadingPolicy::
								                    kAsync,
								            KUN_KOTEK KUN_CORE 
								                eResourceLoadingPolicy::kStream,
								            KUN_KOTEK KUN_CORE 
								                eResourceCachingPolicy::
								                    kWithoutCache,
								            KUN_KOTEK KUN_CORE eResourceLoadingType::
								                kModelStatic_Triangle,
								            "",
								            static_cast<KUN_KOTEK uint32_t>(
								                entity_id))});* /
							}
						}

						p_wrapper_imgui->EndCombo();
					}
				}
			}
		}
	}
}
*/

/*
KUN_KOTEK KUN_JSON value zircon_component_geometry::serialize(void
) noexcept
{
	return KUN_KOTEK KUN_JSON value_from(*this);
}

void zircon_component_geometry::deserialize(
	const KUN_KOTEK KUN_JSON value& data
) noexcept
{
	*this =
		KUN_KOTEK KUN_JSON value_to<zircon_component_geometry>(data);
}

KUN_KOTEK KUN_JSON value zircon_component_geometry::serialize(
	unsigned char* p_raw_memory, KUN_KOTEK size_t size
)
{
	KOTEK_ASSERT(
		p_raw_memory, "you passed an invalid part of memory!"
	);
	KUN_KOTEK KUN_JSON static_resource res(p_raw_memory, size);
	KUN_KOTEK KUN_JSON storage_ptr ptr(&res);
	return KUN_KOTEK KUN_JSON value_from(*this, ptr);
}*/

KUN_KOTEK uint8_t
zircon_component_geometry::get_component_type(void
) const noexcept
{
	return static_cast<KUN_KOTEK uint8_t>(
		eZirconComponentType::kzircon_component_geometry
	);
}

bool zircon_component_geometry::is_enabled(void) const noexcept
{
	return this->m_is_enabled;
}

void zircon_component_geometry::set_enabled(bool status
) noexcept
{
	this->m_is_enabled = status;
}

KUN_KOTEK KUN_CORE eStaticGeometryType
zircon_component_geometry::get_geometry_type() const noexcept
{
	return this->m_geometry_type;
}

void zircon_component_geometry::set_geometry_type(
	KUN_KOTEK KUN_CORE eStaticGeometryType type
) noexcept
{
	this->m_geometry_type = type;
}

const char* zircon_component_geometry::get_mesh_name(void
) const noexcept
{
	return this->m_mesh_name.c_str();
}

void zircon_component_geometry::set_mesh_name(
	const char* p_mesh_name
) noexcept
{
	this->m_mesh_name.clear();

	if (p_mesh_name == nullptr)
		return;

	const KUN_KOTEK size_t length = KUN_KOTEK KUN_KTK strlen(p_mesh_name);

	// etl strings assert on an overflowing assign — truncate with a
	// loud assert instead (a file name this long is a content bug)
	KOTEK_ASSERT(
		length <= zircon_DEF_COMPONENT_GEOMETRY_MESH_NAME_MAX_LENGTH,
		"mesh name '{}' exceeds "
		"zircon_DEF_COMPONENT_GEOMETRY_MESH_NAME_MAX_LENGTH",
		p_mesh_name
	);

	this->m_mesh_name.assign(
		p_mesh_name,
		length > zircon_DEF_COMPONENT_GEOMETRY_MESH_NAME_MAX_LENGTH
			? zircon_DEF_COMPONENT_GEOMETRY_MESH_NAME_MAX_LENGTH
			: length
	);
}