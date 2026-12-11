#pragma once

#include "zircon_command_definitions.h"
#include "zircon_command_registry.h"
#include "../../ecs/zircon_component_interface.h"

class zircon_session_editor_manager_interface;
class zircon_factory;

class zircon_command_delete_component_from_entity
	: public KUN_KOTEK KUN_CORE ktkISDKRedoUndo,
	  public zircon_interface_command_delta
{
public:
	zircon_command_delete_component_from_entity(
		zircon_session_editor_manager_interface* p_manager_session_editor,
		zircon_factory* p_factory,
		KUN_KOTEK entity_t id,
		const char* p_component_name
	);

	// for command history (journal reconstruction)
	zircon_command_delete_component_from_entity(
		zircon_session_editor_manager_interface* p_manager_session_editor,
		zircon_factory* p_factory
	);

	~zircon_command_delete_component_from_entity();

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
	/// component state before the deletion
	bool Serialize_Delta(
		zircon_command_delta_writer& writer
	) noexcept override;
	bool Deserialize_Delta(
		zircon_command_delta_reader& reader
	) noexcept override;

	eZirconComponentType get_component_type();

private:
	KUN_KOTEK entity_t m_id;
	zircon_session_editor_manager_interface* m_p_manager_session_editor;
	zircon_factory* m_p_factory;
	KUN_KOTEK static_cstring_t<zircon_DEF_MAX_COMPONENT_NAME_SIZE>
		m_component_name;
	zircon_command_text_state m_serialized_state_of_deleted_component;
};
