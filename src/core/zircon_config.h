#pragma once

#include "zircon_defs.h"

// for ZIRCON_DEF_LOCALIZATION_LANGUAGE_NAME_MAX_LENGTH and
// kZirconLocalization_DefaultLanguage — the config persists the
// localization manager's active tags, so both sides share the one
// capacity/default definition (no drift)
#include "zircon_localization_manager.h"

/// the data-carrying SDK features are a handful by design (bool features
/// live directly in the flag enums, see m_features_sdk/m_features_game) —
/// lookup-table-on-vector (rule 2), never a hash map; capacities are named
/// and bounded (rule 9)
#define ZIRCON_DEF_CONFIG_MAX_FEATURE_DATA_COUNT 8
/// string-valued features stay allocation-free (a static string inside the
/// variant; 32 chars covers ids/names of future features)
#define ZIRCON_DEF_CONFIG_FEATURE_STRING_MAX_LENGTH 32
/// one comma-separated render-pass list: the longest registered pass name
/// today is "no_streaming::zircon_render_graph_pass_editor_model_static_
/// bgfx" (62 chars); the default editor set of 5 passes (task Z25 A2 added
/// editor_csg) measures 287 — 512 holds it with headroom for two more
/// full-length names
#define ZIRCON_DEF_CONFIG_RENDER_PASS_LIST_MAX_LENGTH 512

/// fixed JSON DOM storage for game_config.json (no realloc). The own-JSON
/// backend stores values and object growth inline; the current 756-byte,
/// 11-key document exceeds 7129 bytes during its 16-slot object growth.
/// 16384 leaves headroom for the existing graphics-development fields.
/// Raise only from a measured larger config; failure is deliberately loud.
#define ZIRCON_DEF_CONFIG_JSON_MEMORY_SIZE 16384
/// maximum serialized input bytes accepted by Create_FromMemory. Parsing
/// writes directly into the final DOM storage above; this is no longer a
/// second DOM allocation. The current document is 756 bytes.
#define ZIRCON_DEF_CONFIG_JSON_PARSER_MEMORY_SIZE 2048

// the translate functions return const char* (string literals, zero cost)
// — static_cstring_t would CONSTRUCT a string per call for nothing
const char* translate_zircon_sdk_features(eZirconSDKFeatures features);
const char* translate_zircon_game_features(eZirconGameFeatures features);

const char* const kZirconConfig_FileName = "game_config.json";

// render-pass set keys (task Z3 P1): each value is a comma-separated list
// of pass class names as registered in the generated
// zircon_render_pass_factory; absent/empty key = the defaults below, which
// reproduce the pre-config hardcoded sets exactly. The editor set keeps
// imgui LAST (it draws the UI over everything); the grid (task Z3 P2d)
// sits between the present clear and the gizmo, under the scene geometry;
// the editor CSG draw (task Z25 A2) is scene geometry right after the grid
// (depth-tested over it, under the gizmo overlay); the gizmo (task Z3 P2e)
// is a depth-test-off overlay between the CSG draw and imgui so the
// handles always read over the scene
const char* const kZirconConfig_KeyRenderPassesEditor =
	"render_passes_editor";
const char* const kZirconConfig_KeyRenderPassesGame =
	"render_passes_game";
const char* const kZirconConfig_DefaultRenderPassesEditor =
	"no_streaming::zircon_render_graph_pass_editor_present_bgfx,"
	"no_streaming::zircon_render_graph_pass_editor_grid_bgfx,"
	"no_streaming::zircon_render_graph_pass_editor_csg_bgfx,"
	"no_streaming::zircon_render_graph_pass_editor_gizmo_own_bgfx,"
	"no_streaming::zircon_render_graph_pass_editor_imgui_bgfx";
const char* const kZirconConfig_DefaultRenderPassesGame =
	"no_streaming::zircon_render_graph_pass_present_bgfx,"
	"no_streaming::zircon_render_graph_pass_model_static_bgfx";

// passes whose interactive disable can remove the user's only way back to
// the editor: ESC restores them through the renderer's recovery flags
const char* const kZirconConfig_RenderPassEditorPresentName =
	"no_streaming::zircon_render_graph_pass_editor_present_bgfx";
const char* const kZirconConfig_RenderPassEditorImguiName =
	"no_streaming::zircon_render_graph_pass_editor_imgui_bgfx";
const char* const kZirconConfig_RenderPassGamePresentName =
	"no_streaming::zircon_render_graph_pass_present_bgfx";

// the game pass pair of the GPU-driven A/B (task Z24 B1): the per-item
// CPU path (model_static, the house default above) and the GPU-driven
// chunked path are ALTERNATE members of the game pass set — the
// render_passes_game_toggle_ab console command swaps one for the other
// live (the renderer's frame-boundary rebuild), a scene.json
// render_passes key pins either. These single-source names keep the
// toggle and the tests spelling the same string
const char* const kZirconConfig_RenderPassGameModelStaticName =
	"no_streaming::zircon_render_graph_pass_model_static_bgfx";
const char* const kZirconConfig_RenderPassGameModelStaticGpuDrivenName =
	"no_streaming::zircon_render_graph_pass_model_static_gpu_driven_bgfx";

// the gizmo pair (tasks Z3 P2e/P2f): the two editor gizmo variants are
// MUTUALLY EXCLUSIVE members of the editor pass set — the Render Passes
// window enforces it (enabling one disables the other; both disabled = no
// gizmo, which is legal). The own gizmo is the house default (it is in the
// default editor set above); the ImGuizmo variant is opt-in through the
// window/config. These single-source names keep the window, the
// imguizmo-hosting ui window and the tests spelling the same string
const char* const kZirconConfig_RenderPassEditorGizmoOwnName =
	"no_streaming::zircon_render_graph_pass_editor_gizmo_own_bgfx";
const char* const kZirconConfig_RenderPassEditorGizmoImguizmoName =
	"no_streaming::zircon_render_graph_pass_editor_gizmo_imguizmo_bgfx";

// graphics-development mode (task Z3 P3a): the CLI override
// (--graphics_development, folded into the config feature at boot) — the
// persisted side is the kSDK_Feature_GraphicsDevelopment flag, written
// through translate_zircon_sdk_features as "graphics_development"
const char* const kZirconConfig_ConsoleArg_GraphicsDevelopment =
	"--graphics_development";

// the UI-press test harness (task Z17): "--ui_test=<name|all>" — runs the
// named UI test (or the whole catalog) in the frame loop of an
// --editor_imgui boot, after the regular ktk_test suites; pair with
// --kotek_frames=N as the safety cap (the harness stops the application
// itself when the run finishes)
const char kZirconConfig_ConsoleArg_UiTest[] = "--ui_test=";

// the classic/nanite geometry-path toggle (task Z24 B3c): the persisted
// selection of the RENDERER + pass-set pair — "classic" = the bgfx
// chunked GPU-driven path (the house default), "nanite" = the NRI
// cluster pipeline (the B3a/B3b/B3c arc). Applied at BOOT (the render
// device + the pass sets install at module init — a runtime device
// switch is out of scope for v1; the console command
// render_geometry_path flips the persisted value). The CLI
// --render_nri_dx12 wins over the key when both are present (the
// explicit user choice). 19 chars — under the config Write's 32-char
// key truncation limit
const char* const kZirconConfig_KeyRenderGeometryPath =
	"render_geometry_path";
const char* const kZirconConfig_RenderGeometryPathClassic = "classic";
const char* const kZirconConfig_RenderGeometryPathNanite = "nanite";
/// the value's capacity (the longest value + NUL)
#define ZIRCON_DEF_CONFIG_RENDER_GEOMETRY_PATH_MAX_LENGTH 16

// localization (task Z22): the active language tag per
// zircon_localization_manager instance — the value names the
// data_game/configs/locale/<editor|game>/<tag>.json file the instance
// loads. Default "en" (the ctor initializes it, an absent key keeps the
// default); 28/26 chars — under the config Write's 32-char key
// truncation limit, keep them there
const char* const kZirconConfig_KeyLocalizationEditorLanguage =
	"localization_editor_language";
const char* const kZirconConfig_KeyLocalizationGameLanguage =
	"localization_game_language";

class zircon_config
{
public:
	zircon_config(void);
	~zircon_config(void);

	void set_feature(eZirconSDKFeatures feature, bool status) noexcept;
	void set_feature(eZirconSDKFeatures feature, int data) noexcept;

	template <typename Type>
	Type get_feature(eZirconSDKFeatures feature) const noexcept
	{
		for (const auto& entry : this->m_features_data_sdk)
		{
			if (entry.first == feature &&
				KUN_KOTEK KUN_KTK holds_alternative<Type>(entry.second))
			{
				return KUN_KOTEK KUN_KTK get<Type>(entry.second);
			}
		}

		return Type{};
	}

	void set_feature(eZirconGameFeatures feature, bool status) noexcept;

	bool is_feature_enabled(eZirconSDKFeatures feature) const;
	bool is_feature_enabled(eZirconGameFeatures feature) const;

	void serialize(KUN_KOTEK KUN_CORE ktkIFileSystem* p_filesystem) noexcept;
	void deserialize(KUN_KOTEK KUN_CORE ktkIFileSystem* p_filesystem) noexcept;

	bool is_current_session_editor(void) const;
	void set_current_session(
		KUN_KOTEK uint8_t session_id, bool is_editor) noexcept;

	/// raw comma-separated pass-name lists (see the key constants above);
	/// never empty in practice — constructed with the defaults and
	/// deserialize only overwrites on a non-empty value
	const char* get_render_passes_editor(void) const noexcept;
	const char* get_render_passes_game(void) const noexcept;

	/// overwrite the in-memory lists (the Render Passes window's Save
	/// path, task Z3 P2a); the value must fit
	/// ZIRCON_DEF_CONFIG_RENDER_PASS_LIST_MAX_LENGTH — the caller checks
	/// the joined length before calling (a loud assert fires otherwise)
	void set_render_passes_editor(const char* p_comma_separated_names) noexcept;
	void set_render_passes_game(const char* p_comma_separated_names) noexcept;

	/// the localization instances' active language tags (task Z22);
	/// never empty in practice — constructed with the default ("en") and
	/// deserialize only overwrites on a non-empty value
	const char* get_localization_editor_language(void) const noexcept;
	const char* get_localization_game_language(void) const noexcept;

	/// internal data (the game manager mirrors the localization
	/// manager's live tags into the config at save) — the value must fit
	/// ZIRCON_DEF_LOCALIZATION_LANGUAGE_NAME_MAX_LENGTH, a loud assert
	/// fires otherwise
	void set_localization_editor_language(const char* p_language) noexcept;
	void set_localization_game_language(const char* p_language) noexcept;

	/// \~english the persisted geometry-path selection (task Z24 B3c) —
	/// never empty in practice: the ctor installs
	/// kZirconConfig_RenderGeometryPathClassic and deserialize only
	/// overwrites on a non-empty value
	const char* get_render_geometry_path(void) const noexcept;

	/// \~english overwrites the persisted selection (the
	/// render_geometry_path console command); the value must be
	/// kZirconConfig_RenderGeometryPathClassic/...Nanite, a loud assert
	/// fires otherwise
	void set_render_geometry_path(const char* p_path) noexcept;

private:
	void initialize_default() noexcept;

private:
	bool m_is_session_editor;
	KUN_KOTEK uint8_t m_current_session_id;
	eZirconGameFeatures m_features_game;
	eZirconSDKFeatures m_features_sdk;

	KUN_KOTEK static_cstring_t<ZIRCON_DEF_CONFIG_RENDER_PASS_LIST_MAX_LENGTH>
		m_render_passes_editor;
	KUN_KOTEK static_cstring_t<ZIRCON_DEF_CONFIG_RENDER_PASS_LIST_MAX_LENGTH>
		m_render_passes_game;

	// the localization instances' persisted language tags (task Z22) —
	// same capacity as the manager's own member, so a value the manager
	// accepted always fits here and vice versa
	KUN_KOTEK static_cstring_t<ZIRCON_DEF_LOCALIZATION_LANGUAGE_NAME_MAX_LENGTH>
		m_localization_editor_language;
	KUN_KOTEK static_cstring_t<ZIRCON_DEF_LOCALIZATION_LANGUAGE_NAME_MAX_LENGTH>
		m_localization_game_language;

	// the persisted geometry-path selection (task Z24 B3c)
	KUN_KOTEK static_cstring_t<ZIRCON_DEF_CONFIG_RENDER_GEOMETRY_PATH_MAX_LENGTH>
		m_render_geometry_path;

	// the variant carries every non-bool feature value; the string
	// alternative is a static_cstring_t so no value ever allocates
	using zircon_feature_data_t =
		KUN_KOTEK KUN_KTK static_variant<int, double, float,
			KUN_KOTEK static_cstring_t<ZIRCON_DEF_CONFIG_FEATURE_STRING_MAX_LENGTH>>;

	KUN_KOTEK static_vector_t<
		KUN_KOTEK KUN_KTK pair<eZirconSDKFeatures, zircon_feature_data_t>,
		ZIRCON_DEF_CONFIG_MAX_FEATURE_DATA_COUNT>
		m_features_data_sdk;
};
