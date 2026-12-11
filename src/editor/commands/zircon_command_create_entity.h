#pragma once

#include "zircon_command_registry.h"

class zircon_world;
class zircon_editor_command_history_interface;
class zircon_session_editor_interface;
class zircon_session_editor_manager_interface;
class zircon_factory;

class zircon_command_create_entity
	: public KUN_KOTEK KUN_CORE ktkISDKRedoUndo,
	  public zircon_interface_command_delta
{
public:
	zircon_command_create_entity(
		zircon_session_editor_manager_interface* p_session_manager_editor,
		zircon_factory* p_factory
	);
	~zircon_command_create_entity();

	void Execute() override;
	void Undo() override;
	const char* GetName() override;

	KUN_KOTEK entity_t GetEntityID(void) const noexcept override;
	void SetEntityID(KUN_KOTEK entity_t id) noexcept override;

	KUN_KOTEK KUN_KTK enum_base_t GetCommandType() noexcept override;

	/// @brief \~english deprecated file serialization from the old
	/// streaming design, the journal uses Serialize_Delta instead
	KUN_KOTEK KUN_KTK size_t Serialize(
		KUN_KOTEK KUN_CORE ktkFileHandleType file
	) noexcept override;

	/// @brief \~english delta = the created entity id
	bool Serialize_Delta(
		zircon_command_delta_writer& writer
	) noexcept override;
	bool Deserialize_Delta(
		zircon_command_delta_reader& reader
	) noexcept override;

private:
	KUN_KOTEK entity_t m_created_entity;
	KUN_KOTEK entity_t m_entity_previous_id;
	zircon_session_editor_manager_interface* m_p_editor_session_manager;
	zircon_factory* m_p_factory;
};
