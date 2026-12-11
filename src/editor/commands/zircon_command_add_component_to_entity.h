#pragma once

#include "zircon_command_definitions.h"
#include "zircon_command_registry.h"
#include "../../ecs/zircon_component_interface.h"

class zircon_factory;
class zircon_session_editor_manager_interface;

class zircon_command_add_component_to_entity
	: public KUN_KOTEK KUN_CORE ktkISDKRedoUndo,
	  public zircon_interface_command_delta
{
public:
	zircon_command_add_component_to_entity(
		zircon_session_editor_manager_interface* p_manager_session_editor,
		KUN_KOTEK entity_t id, const char* component_string);
	// for command history (journal reconstruction)
	zircon_command_add_component_to_entity(
		zircon_session_editor_manager_interface* p_manager_session_editor);

	~zircon_command_add_component_to_entity();

	void Execute(void) override;
	void Undo(void) override;
	const char* GetName() override;

	KUN_KOTEK entity_t GetEntityID(void) const noexcept override;
	void SetEntityID(KUN_KOTEK entity_t id) noexcept override;

	KUN_KOTEK enum_base_t GetCommandType() noexcept override;

	/// @brief \~english deprecated file serialization from the old
	/// streaming design, the journal uses Serialize_Delta instead
	KUN_KOTEK size_t Serialize(KUN_KOTEK KUN_CORE ktkFileHandleType file) noexcept override;

	/// @brief \~english delta = entity id + component name +
	/// component state (captured eagerly by Execute)
	bool Serialize_Delta(
		zircon_command_delta_writer& writer
	) noexcept override;
	bool Deserialize_Delta(
		zircon_command_delta_reader& reader
	) noexcept override;

	void serialize_state();
	bool is_state_serialized() const noexcept;
	eZirconComponentType get_component_type();

private:
	bool m_is_serialized;
	KUN_KOTEK entity_t m_id;
	KUN_KOTEK static_cstring_t<zircon_DEF_MAX_COMPONENT_NAME_SIZE>
		m_component_name;
	zircon_session_editor_manager_interface* m_p_manager_session_editor;
	zircon_command_text_state m_serialized_state_of_deleted_component;
};
