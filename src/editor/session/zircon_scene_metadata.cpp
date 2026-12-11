#include "zircon_scene_metadata.h"

#include <kotek.core.containers.json/include/kotek_json_key_codec.h>

bool zircon_scene_metadata::save_render_passes(
	KUN_KOTEK KUN_CORE ktkIFileSystem* p_filesystem,
	const char* p_scene_folder_path,
	const char* p_comma_separated_names) noexcept
{
	KOTEK_ASSERT(
		p_filesystem, "you must pass a valid filesystem instance!");
	KOTEK_ASSERT(p_scene_folder_path && p_scene_folder_path[0] != '\0',
		"you must pass a valid scene folder path!");
	KOTEK_ASSERT(p_comma_separated_names,
		"pass a valid comma-separated pass-name list (never nullptr)");
	KOTEK_ASSERT(p_comma_separated_names &&
			p_comma_separated_names[0] != '\0',
		"an empty pass list must never reach the scene file — the "
		"resolution chain handles fallbacks, an empty key on disk would "
		"read as corruption");

	if (!p_filesystem || !p_scene_folder_path ||
		p_scene_folder_path[0] == '\0' || !p_comma_separated_names ||
		p_comma_separated_names[0] == '\0')
	{
		return false;
	}

	ktk_filesystem_path path_to_file(p_scene_folder_path);
	path_to_file /= kZirconSceneMetadata_FileName;

	KUN_KOTEK KUN_CORE ktkResourceText<1024, 2048, false> scene_metadata(
		kZirconSceneMetadata_FileName);

	scene_metadata.Write(
		kZirconSceneMetadata_KeyRenderPasses, p_comma_separated_names);

	const bool status =
		KUN_KOTEK KUN_CORE write_json(p_filesystem, path_to_file, scene_metadata);
	KOTEK_ASSERT(
		status, "failed to write scene metadata file: {}", path_to_file);

	return status;
}

bool zircon_scene_metadata::load_render_passes(
	KUN_KOTEK KUN_CORE ktkIFileSystem* p_filesystem,
	const char* p_scene_folder_path,
	KUN_KOTEK static_cstring_t<ZIRCON_DEF_CONFIG_RENDER_PASS_LIST_MAX_LENGTH>&
		out_list) noexcept
{
	KOTEK_ASSERT(
		p_filesystem, "you must pass a valid filesystem instance!");
	KOTEK_ASSERT(p_scene_folder_path && p_scene_folder_path[0] != '\0',
		"you must pass a valid scene folder path!");

	if (!p_filesystem || !p_scene_folder_path ||
		p_scene_folder_path[0] == '\0')
	{
		return false;
	}

	ktk_filesystem_path path_to_file(p_scene_folder_path);
	path_to_file /= kZirconSceneMetadata_FileName;

	// an absent scene.json is the normal "the level carries no pass
	// set" case (older scenes, fresh scenes) — the caller falls back
	// down the resolution chain, silently by design; the Is_Exists
	// gate keeps read_json's (single, B0-contract) missing-file
	// warning silent
	if (!p_filesystem->Is_Exists(path_to_file))
	{
		return false;
	}

	KUN_KOTEK KUN_CORE ktkResourceText<1024, 2048, false> scene_metadata;

	const bool status =
		KUN_KOTEK KUN_CORE read_json(p_filesystem, path_to_file, scene_metadata);
	KOTEK_ASSERT(status,
		"failed to read scene metadata file: {} — corrupt json?",
		path_to_file);

	if (!status)
	{
		return false;
	}

	const auto& object = scene_metadata.Get_Object();

	auto it = KUN_KOTEK KUN_CORE json_key_find(object, kZirconSceneMetadata_KeyRenderPasses);

	if (it == object.end())
	{
		return false;
	}

	// (*it).value(): the own json backend's const iterator has no
	// operator-> (boost's does) — this spelling compiles against both
	// (same as zircon_config::deserialize)
	if (!(*it).value().is_string())
	{
		KOTEK_MESSAGE_ERROR(
			"scene metadata key '{}' must be a string, ignoring "
			"(file: {})",
			kZirconSceneMetadata_KeyRenderPasses, path_to_file);
		return false;
	}

	const auto& value = (*it).value().as_string();

	if (value.empty())
	{
		return false;
	}

	if (value.size() > ZIRCON_DEF_CONFIG_RENDER_PASS_LIST_MAX_LENGTH)
	{
		KOTEK_MESSAGE_ERROR(
			"scene metadata key '{}' is too long ({} > {}) — corrupt "
			"file, ignoring (file: {})",
			kZirconSceneMetadata_KeyRenderPasses, value.size(),
			ZIRCON_DEF_CONFIG_RENDER_PASS_LIST_MAX_LENGTH, path_to_file);
		return false;
	}

	out_list.assign(value.data(), value.size());

	return true;
}
