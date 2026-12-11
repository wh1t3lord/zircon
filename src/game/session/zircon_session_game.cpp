#include "zircon_session_game.h"
#include "../../world/zircon_world.h"
#include "../../core/zircon_console.h"

// todo: move to config please
// todo#2: create constexpr for render graph id invalid constant
enum : KUN_KOTEK uint8_t
{
	_kInvalidSessionID = 0xFF
};

zircon_session_game::zircon_session_game(KUN_KOTEK uint8_t id) :
#ifdef KOTEK_DEBUG
	m_was_allocated_by_manager{}, m_was_destroyed_by_manager{},
#endif
	m_was_initialized{}, m_was_render_graph_initialized{},
	m_id{id},
	m_render_graph_id{static_cast<KUN_KOTEK uint8_t>(-1)},
	m_p_main_manager{}, m_p_console{}, m_p_world{},
	m_name{"not_inited"}
{
}

zircon_session_game::zircon_session_game(void) :
#ifdef KOTEK_DEBUG
	m_was_allocated_by_manager{}, m_was_destroyed_by_manager{},
#endif
	m_was_initialized{}, m_was_render_graph_initialized{},
	m_id{_kInvalidSessionID},
	m_render_graph_id{static_cast<KUN_KOTEK uint8_t>(-1)},
	m_p_main_manager{}, m_p_console{}, m_p_world{},
	m_name{"not_inited"}
{
}

zircon_session_game::~zircon_session_game(void)
{
	KOTEK_ASSERT(
		!this->m_was_initialized,
		"you forgot to call shutdown method"
	);

#ifdef KOTEK_DEBUG
	KOTEK_ASSERT(
		this->m_was_allocated_by_manager
			? this->m_was_destroyed_by_manager
			: !this->m_was_destroyed_by_manager,
		"if inited_by_manager was true it means this instance "
	    "must be "
		"destroyed through calling from manager but you can't "
	    "by yourself call "
		"a delete operator for destroying this instance."
	);
#endif
}

KUN_KOTEK uint8_t zircon_session_game::get_id(void) const noexcept
{
	return this->m_id;
}

const char* zircon_session_game::get_session_name(void
) const noexcept
{
	return this->m_name.c_str();
}

eZirconSessionType zircon_session_game::get_type(void
) const noexcept
{
	return eZirconSessionType::kGame;
}

void zircon_session_game::shutdown(void)
{
	if (this->m_was_initialized)
	{
		for (KUN_KOTEK KUN_CORE ktkISDKUIElement* p_element :
		     this->m_imgui_ui_elements)
		{
			if (p_element)
			{
				delete p_element;
			}
		}

		this->m_imgui_ui_elements.clear();
		this->m_p_world = nullptr;

		this->m_was_initialized = false;
	}
}

void zircon_session_game::update(void)
{
#ifdef KOTEK_USE_SDK_IMGUI
	this->try_to_initialize_render_graph();
#endif
}

void zircon_session_game::initialize(
	const KUN_KOTEK static_cstring_t<
		ZIRCON_DEF_MAX_SESSION_NAME_LENGTH>& session_name,
	KUN_KOTEK uint8_t id,
	KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager,
	KUN_KOTEK KUN_CORE ktkConsole* p_console,
	zircon_world* p_current_world,
	bool is_need_to_initialize_render_graph
)
{
	KOTEK_ASSERT(
		session_name.empty() == false,
		"you must pass a reasonable name please!"
	);
	KOTEK_ASSERT(p_current_world, "must be a valid world!");
	KOTEK_ASSERT(
		this->m_id != _kInvalidSessionID ? this->m_id == id
										 : true,
		"you must pass a same id as you passed in ctor. "
	    "Otherwise it means "
		"that you won't obtain a right session by id. Default "
	    "ctor was created "
		"for handling rare case where a user needs pure "
	    "deferred "
		"initialization, but when it comes is unknown... So "
	    "generally for "
		"validation of your ::initialize calling you have to "
	    "construct this "
		"instance with ctor that accepts id in order to "
	    "prevent some "
		"misclicking behaviour"
	);
	KOTEK_ASSERT(
		p_current_world->get_ecs_context(),
		"it is supposed that world will have created context "
	    "otherwise world without any entities is like no world "
	    "and then what is the sense of such state?!"
	);
	KOTEK_ASSERT(
		this->m_was_initialized == false,
		"you should call shutdown and then initialize or "
	    "reinitialize method "
		"for calling twice. "
		"Otherwise why do you need to call this method again?"
	);
	KOTEK_ASSERT(
		p_main_manager, "you must pass a valid main manager!"
	);
	KOTEK_ASSERT(p_console, "you must pass a valid console!");

	if (!this->m_was_initialized)
	{
		this->m_name = session_name;
		this->m_id = id;

		this->m_p_world = p_current_world;
		this->m_p_main_manager = p_main_manager;
		this->m_p_console = p_console;

		if (is_need_to_initialize_render_graph)
		{
			// backends without render graphs (NRI phase 1, task K11/Z5)
			// keep the invalid id — there is nothing to initialize
			const KUN_KOTEK uint8_t k_invalid_render_graph_id =
				static_cast<KUN_KOTEK uint8_t>(-1);

			if (this->m_render_graph_id != k_invalid_render_graph_id &&
				this->m_p_console)
			{
				this->m_p_console->Push_Command(
					static_cast<KUN_KOTEK enum_base_t>(
						eZirconConsoleCommands::
							initialize_render_graph
					),
					KUN_KOTEK KUN_KTK make_console_command_args(this->m_render_graph_id)
				);

				// supposed that game session is 'optimized'
				// session so it is expected that you pass
				// render graph for shipping aka release so
				// there's no point for implementing features
				// like changing render graphs and etc it is
				// useful only for SDK development cycle/build
#ifdef KOTEK_USE_SDK_IMGUI
				this->m_was_render_graph_initialized = true;
#endif
			}
		}

		this->m_was_initialized = true;
#ifdef KOTEK_DEBUG
		KOTEK_MESSAGE(
			"initialized game session {} {} with world {}",
			session_name,
			id,
			p_current_world->get_id()
		);
#endif
	}
}

KUN_KOTEK uint8_t zircon_session_game::get_render_graph_id(void
) const noexcept
{
	return this->m_render_graph_id;
}

void zircon_session_game::set_render_graph_id(KUN_KOTEK uint8_t id
) noexcept
{
	if (this->m_render_graph_id != id)
	{
		this->m_render_graph_id = id;
		this->m_was_render_graph_initialized = false;
	}
}

zircon_world* zircon_session_game::get_world(void
) const noexcept
{
	return this->m_p_world;
}

void zircon_session_game::register_imgui_ui_element(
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

KUN_KOTEK uint8_t zircon_session_game::get_imgui_ui_element_count(
	void) const noexcept
{
	return static_cast<KUN_KOTEK uint8_t>(this->m_imgui_ui_elements.size());
}

KUN_KOTEK KUN_CORE ktkISDKUIElement*
zircon_session_game::get_imgui_ui_element_at(
	KUN_KOTEK uint8_t index) const noexcept
{
	return index < this->m_imgui_ui_elements.size()
		? this->m_imgui_ui_elements[index]
		: nullptr;
}

void zircon_session_game::try_to_initialize_render_graph(void
) noexcept
{
#ifdef KOTEK_USE_SDK_IMGUI
	if (!this->m_was_render_graph_initialized)
	{
		KOTEK_ASSERT(
			this->m_p_console,
			"supposed that you should initialize m_p_console "
		    "field so early "
			"calling"
		);

		if (this->m_p_console)
		{
			this->m_p_console->Push_Command(
				static_cast<KUN_KOTEK enum_base_t>(
					eZirconConsoleCommands::
						initialize_render_graph
				),
				KUN_KOTEK KUN_KTK make_console_command_args(this->m_render_graph_id)
			);
		}

		this->m_was_render_graph_initialized = true;
	}
#endif
}
