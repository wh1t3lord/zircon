#include "zircon_render_graph_pass_editor_imgui.h"
#include "zircon_render_editor_viewport.h"

#ifdef KOTEK_USE_WINDOW_LIBRARY_WIN32
	// task K17 phase 2: the imgui WndProc chain hook on the concrete
	// window class (the interface stays frozen)
	#include <kotek.core.window.win32/include/kotek_std_window_win32.h>
	#include <kotek.ui.imgui/include/imgui_impl_win32.h>

	// the official imgui win32 handler: dear imgui intentionally keeps
	// this declaration in a #if 0 block and tells consumers to
	// forward-declare it themselves (so the helper header stays
	// windows.h-free); the definition lives in imgui_impl_win32.cpp
	extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(
		HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
#endif
#include "../../../../editor/session/zircon_session_editor.h"
#include "../../../../editor/session/zircon_session_editor_manager.h"

#include "../fs_imgui_image.bin.h"
#include "../fs_ocornut_imgui.bin.h"
#include "../vs_imgui_image.bin.h"
#include "../vs_ocornut_imgui.bin.h"
#include "../droidsans.ttf.h"
#include "../icons_font_awesome.ttf.h"
#include "../icons_kenney.ttf.h"
#include "../robotomono_regular.ttf.h"
#include "../roboto_regular.ttf.h"

const bgfx::EmbeddedShader _kEmbeddedShaders[] = {
	BGFX_EMBEDDED_SHADER(vs_ocornut_imgui),
	BGFX_EMBEDDED_SHADER(fs_ocornut_imgui),
	BGFX_EMBEDDED_SHADER(vs_imgui_image), BGFX_EMBEDDED_SHADER(fs_imgui_image),
	BGFX_EMBEDDED_SHADER_END()};

#define ICON_MIN_KI 0xe900
#define ICON_MAX_KI 0xe9e3
#define ICON_MIN_FA 0xf000
#define ICON_MAX_FA 0xf2e0

inline bool checkAvailTransientBuffers(uint32_t _numVertices,
	const bgfx::VertexLayout& _layout, uint32_t _numIndices)
{
	return _numVertices ==
		bgfx::getAvailTransientVertexBuffer(_numVertices, _layout) &&
		(0 == _numIndices ||
			_numIndices == bgfx::getAvailTransientIndexBuffer(_numIndices));
}

namespace no_streaming
{
	zircon_render_graph_pass_editor_imgui_bgfx::
		zircon_render_graph_pass_editor_imgui_bgfx() :
		zircon_render_graph_pass_editor_bgfx(), m_p_imgui_wrapper{},
		m_program{BGFX_INVALID_HANDLE},
		m_programImage{BGFX_INVALID_HANDLE},
		m_imageLodEnabled{BGFX_INVALID_HANDLE}, m_tex{BGFX_INVALID_HANDLE},
		m_texture{BGFX_INVALID_HANDLE},
		m_font_range_merge{
			{s_iconsKenneyTtf, sizeof(s_iconsKenneyTtf),
				{ICON_MIN_KI, ICON_MAX_KI, 0}},
			{s_iconsFontAwesomeTtf, sizeof(s_iconsFontAwesomeTtf),
				{ICON_MIN_FA, ICON_MAX_FA, 0}}}
	{
	}

	zircon_render_graph_pass_editor_imgui_bgfx::
		~zircon_render_graph_pass_editor_imgui_bgfx(void)
	{
		// the pass can be destroyed before OnCreateResources ever ran
		// (the graphics-development hot-reload, task Z3 P3b, swaps the
		// pass library at a frame boundary — a reload requested by the
		// console on frame 1 hits passes that were created but never
		// initialized): the teardown below dereferences the managers and
		// bgfx handles that only OnCreateResources provides
		if (this->m_p_manager_main == nullptr)
		{
			return;
		}

		bool is_imgui_enabled = false;
		bool is_sdk_enabled = false;

		KUN_KOTEK KUN_CORE ktkIFrameworkConfig* p_config =
			this->m_p_manager_main->Get_EngineConfig();

		if (p_config)
		{
			is_imgui_enabled = p_config->IsFeatureEnabled(
				KUN_KOTEK KUN_CORE eEngineFeatureSDK::kEngine_Feature_SDK_ImGui);
			is_sdk_enabled = p_config->IsFeatureEnabled(
				KUN_KOTEK KUN_CORE eEngineFeatureSDK::kEngine_Feature_SDK);
		}

		if (is_imgui_enabled)
		{
			if (this->m_p_imgui_wrapper)
			{
				if (is_sdk_enabled)
				{
				}
				else
				{
					bgfx::destroy(m_tex);
					bgfx::destroy(m_texture);

					bgfx::destroy(m_imageLodEnabled);
					bgfx::destroy(m_programImage);
					bgfx::destroy(m_program);

#ifdef KOTEK_USE_WINDOW_LIBRARY_GLFW
					this->m_p_imgui_wrapper->ImGui_ShutdownPlatform();
#elif defined(KOTEK_USE_WINDOW_LIBRARY_WIN32)
					// the wrapper maps the glfw-named calls onto the win32
					// backend in this configuration (task K17)
					this->m_p_imgui_wrapper->ImGui_ShutdownPlatform();
#else
	#error not implemented
#endif
				}

				this->m_p_imgui_wrapper->DestroyContext();
			}

			p_config->SetFeatureStatus(KUN_KOTEK KUN_CORE eEngineFeatureSDK::
										   kEngine_Feature_SDK_ImGui_Initialized,
				false);
		}
	}

	void zircon_render_graph_pass_editor_imgui_bgfx::OnCreateResources(
		KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager,
		KUN_KOTEK KUN_CORE ktkIRenderResourceManager* p_manager_resource)
	{
		KOTEK_ASSERT(p_main_manager, "must be valid!");
		KOTEK_ASSERT(p_main_manager->Get_ImguiWrapper(), "must be valid!");

		this->m_p_manager_main = p_main_manager;
		this->m_p_imgui_wrapper = p_main_manager->Get_ImguiWrapper();

		bool is_imgui_enabled = false;
		bool is_sdk_enabled = false;

		KUN_KOTEK KUN_CORE ktkIFrameworkConfig* p_config =
			p_main_manager->Get_EngineConfig();

		if (p_config)
		{
			is_imgui_enabled =
				p_main_manager->Get_EngineConfig()->IsFeatureEnabled(
					KUN_KOTEK KUN_CORE eEngineFeatureSDK::kEngine_Feature_SDK_ImGui);

			is_sdk_enabled =
				p_main_manager->Get_EngineConfig()->IsFeatureEnabled(
					KUN_KOTEK KUN_CORE eEngineFeatureSDK::kEngine_Feature_SDK);
		}

		if (is_imgui_enabled)
		{
			if (this->m_p_imgui_wrapper)
			{
				this->m_p_imgui_wrapper->DebugCheckVersionAndDataLayout(
					IMGUI_VERSION,
					sizeof(ImGuiIO),
					sizeof(ImGuiStyle),
					sizeof(ImVec2),
					sizeof(ImVec4),
					sizeof(ImDrawVert),
					sizeof(ImDrawIdx));

				this->m_p_imgui_wrapper->CreateContext();

				// the editor context is the default one for the imgui
				// multithreading context manager (model 1: single UI thread)
				this->m_p_imgui_wrapper->Get_ContextManager()
					->AdoptDefaultContext(
						this->m_p_imgui_wrapper->GetCurrentContext());

				// user UI state belongs under data_user, never the repo
				// root (owner directive 2026-08-01): imgui.ini ->
				// data_user/sdk/settings — the default "imgui.ini" is
				// cwd-relative; the folder itself is created by the
				// filesystem's Validate_Folders at boot
				this->m_p_manager_main->GetFileSystem()->Make_Path(
					this->m_imgui_ini_path,
					KUN_KOTEK KUN_CORE eFolderIndex::
						kFolderIndex_DataUser_SDK_Settings);
				this->m_imgui_ini_path += "/imgui.ini";
				this->m_p_imgui_wrapper->GetIO().IniFilename =
					this->m_imgui_ini_path.c_str();

				this->m_p_imgui_wrapper->GetIO().ConfigFlags |=
					ImGuiConfigFlags_NavEnableKeyboard;

#ifdef KOTEK_DEBUG
				this->m_p_imgui_wrapper->GetIO()
					.ConfigDebugHighlightIdConflicts = true;
#endif

				bgfx::RendererType::Enum renderer_type =
					bgfx::getRendererType();

				this->m_program = bgfx::createProgram(
					bgfx::createEmbeddedShader(
						_kEmbeddedShaders, renderer_type, "vs_ocornut_imgui"),
					bgfx::createEmbeddedShader(
						_kEmbeddedShaders, renderer_type, "fs_ocornut_imgui"),
					true);

				this->m_imageLodEnabled = bgfx::createUniform(
					"u_imageLodEnabled", bgfx::UniformType::Vec4);

				this->m_programImage = bgfx::createProgram(
					bgfx::createEmbeddedShader(
						_kEmbeddedShaders, renderer_type, "vs_imgui_image"),
					bgfx::createEmbeddedShader(
						_kEmbeddedShaders, renderer_type, "fs_imgui_image"),
					true);

				this->m_layout.begin()
					.add(bgfx::Attrib::Position, 2, bgfx::AttribType::Float)
					.add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
					.add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
					.end();

				this->m_tex =
					bgfx::createUniform("s_tex", bgfx::UniformType::Sampler);

				uint8_t* data;
				int32_t width;
				int32_t height;
				{
					ImFontConfig config =
						this->m_p_imgui_wrapper->ImFontConfig_Create();
					config.FontDataOwnedByAtlas = false;
					config.MergeMode = false;
					//			config.MergeGlyphCenterV = true;

					const ImWchar* ranges =
						this->m_p_imgui_wrapper->FontAtlas_GetGlyphRangesCyrillic(
							this->m_p_imgui_wrapper->GetIO().Fonts);

					m_font[0] =
						this->m_p_imgui_wrapper->FontAtlas_AddFontFromMemoryTTF(
							this->m_p_imgui_wrapper->GetIO().Fonts,
							(void*)s_robotoRegularTtf,
							sizeof(s_robotoRegularTtf), 18.0f,
							&config, ranges);
					m_font[1] =
						this->m_p_imgui_wrapper->FontAtlas_AddFontFromMemoryTTF(
							this->m_p_imgui_wrapper->GetIO().Fonts,
							(void*)s_robotoMonoRegularTtf,
							sizeof(s_robotoMonoRegularTtf),
							18.0f - 3.0f, &config, ranges);

					config.MergeMode = true;
					config.DstFont = m_font[0];

					for (uint32_t ii = 0;
						ii < BX_COUNTOF(this->m_font_range_merge); ++ii)
					{
						const FontRangeMerge& frm =
							this->m_font_range_merge[ii];

						this->m_p_imgui_wrapper->FontAtlas_AddFontFromMemoryTTF(
							this->m_p_imgui_wrapper->GetIO().Fonts,
							(void*)frm.data,
							(int)frm.size, 18.0f - 3.0f, &config,
							frm.ranges);
					}
				}

#ifdef KOTEK_DEBUG
				KOTEK_MESSAGE("[editor_imgui] building font atlas");
#endif
				this->m_p_imgui_wrapper->FontAtlas_GetTexDataAsRGBA32(
					this->m_p_imgui_wrapper->GetIO().Fonts,
					&data, &width, &height);
#ifdef KOTEK_DEBUG
				KOTEK_MESSAGE("[editor_imgui] font atlas ready");
#endif

				this->m_texture = bgfx::createTexture2D((uint16_t)width,
					(uint16_t)height, false, 1, bgfx::TextureFormat::BGRA8, 0,
					bgfx::copy(data, width * height * 4));

#ifdef KOTEK_USE_IMGUI_DOCKING
				this->m_p_imgui_wrapper->GetIO().ConfigFlags |=
					ImGuiConfigFlags_DockingEnable;
#endif

				this->m_p_imgui_wrapper->StyleColorsDark();

#ifdef KOTEK_USE_IMGUI_DOCKING
				if (this->m_p_imgui_wrapper->GetIO().ConfigFlags &
					ImGuiConfigFlags_ViewportsEnable)
				{
					this->m_p_imgui_wrapper->GetStyle().WindowRounding = 0.0f;
					this->m_p_imgui_wrapper->GetStyle()
						.Colors[ImGuiCol_WindowBg]
						.w = 1.0f;
				}
#endif

				if (is_sdk_enabled)
				{
				}
				else
				{
#ifdef KOTEK_USE_WINDOW_LIBRARY_GLFW
					GLFWwindow* p_handle = static_cast<GLFWwindow*>(
						p_main_manager->GetGameManager()->GetWindowHandle());

					// install_callbacks=true — imgui's GLFW backend installs
					// its own mouse/keyboard/char callbacks. This works
					// because the imgui WRAPPER (and thus the initialized
					// backend) lives in kotek.exe alongside the live GLFW
					// copy — the callback path never touches this module's
					// own uninitialized static-GLFW copy. Do NOT hand raw
					// ImGui_ImplGlfw_* addresses to anything else: taken
					// from this module they resolve to its imgui copy whose
					// backend data is null (the 2026-09-03 crash).
					KOTEK_ASSERT(
						this->m_p_imgui_wrapper->ImGui_InitForOther(
							p_handle, true),
						"failed to ImGui_InitForOther");
#elif defined(KOTEK_USE_WINDOW_LIBRARY_WIN32)
					// the own Win32 window backend (task K17): the wrapper
					// maps the init onto ImGui_ImplWin32_Init — the handle
					// is the HWND from GetWindowHandle
					auto* p_handle =
						p_main_manager->GetGameManager()->GetWindowHandle();

					KOTEK_ASSERT(
						this->m_p_imgui_wrapper->ImGui_InitForOther(
							p_handle, false),
						"failed to ImGui_ImplWin32_Init (via the wrapper)");

					// task K17 phase 2: imgui's official win32 handler
					// rides the window's proc chain — without it imgui
					// sees no mouse/keyboard at all on this backend
					if (auto* p_active_window = p_main_manager
							->Get_WindowManager()->Get_ActiveWindow())
					{
						auto* p_win32_window =
							dynamic_cast<KUN_KOTEK KUN_CORE ktkWindowWin32*>(
								p_active_window);
						if (p_win32_window)
						{
							p_win32_window->Set_WndProcChain(
								&ImGui_ImplWin32_WndProcHandler);
						}
					}
#endif
				}
			}

			p_main_manager->Get_EngineConfig()->SetFeatureStatus(
				KUN_KOTEK KUN_CORE eEngineFeatureSDK::
					kEngine_Feature_SDK_ImGui_Initialized,
				true);
		}
	}

	void zircon_render_graph_pass_editor_imgui_bgfx::OnUpdate(
		const KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*
			p_previous_pass,
		KUN_KOTEK KUN_KTK uint32_t my_id_in_queue)
	{
		KUN_KOTEK KUN_CORE ktkIFrameworkConfig* p_config =
			this->m_p_manager_main->Get_EngineConfig();

		bool is_imgui_enabled = false;

		if (p_config)
		{
			is_imgui_enabled = p_config->IsFeatureEnabled(
				KUN_KOTEK KUN_CORE eEngineFeatureSDK::kEngine_Feature_SDK_ImGui);
		}

		if (is_imgui_enabled)
		{
			if (this->m_p_imgui_wrapper)
			{
				// this->m_p_imgui_wrapper->ImGui_ImplOpenGL3_NewFrame();

				this->m_p_imgui_wrapper->ImGui_NewFramePlatform();

				if (this->m_p_imgui_wrapper->GetIO().DeltaTime <= 0.0f)
					this->m_p_imgui_wrapper->GetIO().DeltaTime = 0.00001f;

				this->m_p_imgui_wrapper->NewFrame();
			}

			KOTEK_ASSERT(this->m_p_manager_session_editor,
				"Did you call OnRegisterManagers because session manager "
				"editor is "
				"not initialized!");

			zircon_session_editor* p_session =
				this->m_p_manager_session_editor->get_session(
					this->m_p_manager_session_editor->get_current_session_id());

			KOTEK_ASSERT(p_session, "failed to obtain session editor by id: {}",
				this->m_p_manager_session_editor->get_current_session_id());

			if (!p_session)
			{
				KOTEK_MESSAGE_WARNING(
					"failed to obtain session editor by id: {}",
					this->m_p_manager_session_editor->get_current_session_id());
				return;
			}

			// ESC arbitration (task Z19): the frame is open (NewFrame ran
			// above) and no window has drawn yet — dismissals take effect
			// for THIS frame's draw. The pass feeds ONE semantic cancel
			// event per ESC press into the session's arbiter; the arbiter
			// dismisses at most one consumer (gizmo drag > popup/modal >
			// text input > selection) and ordinary windows are never
			// closed (owner decision 2026-09-03). Edge-only
			// (repeat=false): a held ESC must not drain the whole
			// consumer stack level by level. Phase 2 moves the key source
			// to kotek.core.input — this adapter is the only thing that
			// changes, the arbiter and consumers stay untouched
			if (this->m_p_imgui_wrapper &&
				this->m_p_imgui_wrapper->IsKeyPressed(
					ImGuiKey_Escape, false))
			{
				const char* p_consumed_consumer = nullptr;

				if (p_session->get_cancel_arbiter()->handle_cancel(
						&p_consumed_consumer))
				{
					KOTEK_MESSAGE("[cancel]: ESC dismissed consumer '{}'",
						p_consumed_consumer ? p_consumed_consumer
											: "<unnamed>");
				}
			}

			// the UI-press test harness (task Z17): the frame is open and
			// no window has drawn yet — injected input (queued through the
			// wrapper's backend-callback seam, so it lands in the REAL
			// imgui context exe-side) is processed by the NEXT NewFrame,
			// and the probes read the engine state the previous frame's
			// draws settled. Inert (one branch) unless --ui_test activated
			// the session's harness at boot
			zircon_ui_test_harness* p_ui_test_harness =
				p_session->get_ui_test_harness();

			if (p_ui_test_harness && p_ui_test_harness->is_active())
			{
				p_ui_test_harness->on_frame_pre_draw(
					this->m_p_imgui_wrapper, p_session,
					this->m_p_manager_main);
			}

			const KUN_KOTEK uint8_t element_count =
				p_session->get_imgui_ui_element_count();

			for (KUN_KOTEK uint8_t i = 0; i < element_count; ++i)
			{
				KUN_KOTEK KUN_CORE ktkISDKUIElement* p_element =
					p_session->get_imgui_ui_element_at(i);
				if (p_element)
				{
					p_element->Draw(this->m_p_manager_main);
				}
			}

			if (this->m_p_imgui_wrapper)
			{
				this->m_p_imgui_wrapper->Render();
			}
		}
	}

	void zircon_render_graph_pass_editor_imgui_bgfx::OnRender(
		const KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*
			p_previous_pass,
		KUN_KOTEK KUN_KTK uint32_t my_id_in_queue)
	{
		KUN_KOTEK KUN_CORE ktkIFrameworkConfig* p_config =
			this->m_p_manager_main->Get_EngineConfig();

		bool is_imgui_enabled = false;

		if (p_config)
		{
			is_imgui_enabled = p_config->IsFeatureEnabled(
				KUN_KOTEK KUN_CORE eEngineFeatureSDK::kEngine_Feature_SDK_ImGui);
		}

		if (is_imgui_enabled)
		{
			if (this->m_p_imgui_wrapper)
			{
				ImDrawData* _drawData = this->m_p_imgui_wrapper->GetDrawData();

				// Avoid rendering when minimized, scale coordinates for retina
				// displays (screen coordinates != framebuffer coordinates)
				int32_t dispWidth = int32_t(
					_drawData->DisplaySize.x * _drawData->FramebufferScale.x);
				int32_t dispHeight = int32_t(
					_drawData->DisplaySize.y * _drawData->FramebufferScale.y);
				if (dispWidth <= 0 || dispHeight <= 0)
				{
					return;
				}

				bgfx::setViewName(
					static_cast<bgfx::ViewId>(zircon_editor_view_id(my_id_in_queue, 0)), "ImGui");
				bgfx::setViewMode(static_cast<bgfx::ViewId>(zircon_editor_view_id(my_id_in_queue, 0)),
					bgfx::ViewMode::Sequential);

				const bgfx::Caps* caps = bgfx::getCaps();
				{
					float ortho[16];
					float x = _drawData->DisplayPos.x;
					float y = _drawData->DisplayPos.y;
					float width = _drawData->DisplaySize.x;
					float height = _drawData->DisplaySize.y;

					bx::mtxOrtho(ortho, x, x + width, y + height, y, 0.0f,
						1000.0f, 0.0f, caps->homogeneousDepth);
					bgfx::setViewTransform(
						static_cast<bgfx::ViewId>(zircon_editor_view_id(my_id_in_queue, 0)), NULL, ortho);
					bgfx::setViewRect(static_cast<bgfx::ViewId>(zircon_editor_view_id(my_id_in_queue, 0)), 0, 0,
						uint16_t(width), uint16_t(height));
				}

				const ImVec2 clipPos =
					_drawData->DisplayPos; // (0,0) unless using multi-viewports
				const ImVec2 clipScale =
					_drawData
						->FramebufferScale; // (1,1) unless using retina display
				                            // which are often (2,2)

				// Render command lists
				for (int32_t ii = 0, num = _drawData->CmdListsCount; ii < num;
					++ii)
				{
					bgfx::TransientVertexBuffer tvb;
					bgfx::TransientIndexBuffer tib;

					const ImDrawList* drawList = _drawData->CmdLists[ii];
					uint32_t numVertices = (uint32_t)drawList->VtxBuffer.size();
					uint32_t numIndices = (uint32_t)drawList->IdxBuffer.size();

					if (!checkAvailTransientBuffers(
							numVertices, m_layout, numIndices))
					{
						// not enough space in transient buffer just quit
						// drawing the rest...
						break;
					}

					bgfx::allocTransientVertexBuffer(
						&tvb, numVertices, m_layout);
					bgfx::allocTransientIndexBuffer(
						&tib, numIndices, sizeof(ImDrawIdx) == 4);

					ImDrawVert* verts = (ImDrawVert*)tvb.data;
					bx::memCopy(verts, drawList->VtxBuffer.begin(),
						numVertices * sizeof(ImDrawVert));

					ImDrawIdx* indices = (ImDrawIdx*)tib.data;
					bx::memCopy(indices, drawList->IdxBuffer.begin(),
						numIndices * sizeof(ImDrawIdx));

					bgfx::Encoder* encoder = bgfx::begin();

					for (const ImDrawCmd *cmd = drawList->CmdBuffer.begin(),
										 *cmdEnd = drawList->CmdBuffer.end();
						cmd != cmdEnd; ++cmd)
					{
						if (cmd->UserCallback)
						{
							cmd->UserCallback(drawList, cmd);
						}
						else if (0 != cmd->ElemCount)
						{
							uint64_t state = 0 | BGFX_STATE_WRITE_RGB |
								BGFX_STATE_WRITE_A | BGFX_STATE_MSAA;

							bgfx::TextureHandle th = m_texture;
							bgfx::ProgramHandle program = m_program;

							if (ImU64(0) != cmd->TextureId)
							{
								union
								{
									ImTextureID ptr;
									struct
									{
										bgfx::TextureHandle handle;
										uint8_t flags;
										uint8_t mip;
									} s;
								} texture = {cmd->TextureId};

								state |= 0 != (UINT8_C(0x01) & texture.s.flags)
									? BGFX_STATE_BLEND_FUNC(
										  BGFX_STATE_BLEND_SRC_ALPHA,
										  BGFX_STATE_BLEND_INV_SRC_ALPHA)
									: BGFX_STATE_NONE;
								th = texture.s.handle;

								if (0 != texture.s.mip)
								{
									const float lodEnabled[4] = {
										float(texture.s.mip), 1.0f, 0.0f, 0.0f};
									bgfx::setUniform(
										m_imageLodEnabled, lodEnabled);
									program = m_programImage;
								}
							}
							else
							{
								state |= BGFX_STATE_BLEND_FUNC(
									BGFX_STATE_BLEND_SRC_ALPHA,
									BGFX_STATE_BLEND_INV_SRC_ALPHA);
							}

							// Project scissor/clipping rectangles into
							// framebuffer space
							ImVec4 clipRect;
							clipRect.x =
								(cmd->ClipRect.x - clipPos.x) * clipScale.x;
							clipRect.y =
								(cmd->ClipRect.y - clipPos.y) * clipScale.y;
							clipRect.z =
								(cmd->ClipRect.z - clipPos.x) * clipScale.x;
							clipRect.w =
								(cmd->ClipRect.w - clipPos.y) * clipScale.y;

							if (clipRect.x < dispWidth &&
								clipRect.y < dispHeight && clipRect.z >= 0.0f &&
								clipRect.w >= 0.0f)
							{
								const uint16_t xx =
									uint16_t(bx::max(clipRect.x, 0.0f));
								const uint16_t yy =
									uint16_t(bx::max(clipRect.y, 0.0f));
								encoder->setScissor(xx, yy,
									uint16_t(
										bx::min(clipRect.z, 65535.0f) - xx),
									uint16_t(
										bx::min(clipRect.w, 65535.0f) - yy));

								encoder->setState(state);
								encoder->setTexture(0, m_tex, th);
								encoder->setVertexBuffer(
									0, &tvb, cmd->VtxOffset, numVertices);
								encoder->setIndexBuffer(
									&tib, cmd->IdxOffset, cmd->ElemCount);
								encoder->submit(
									static_cast<bgfx::ViewId>(zircon_editor_view_id(my_id_in_queue, 0)), program);
							}
						}
					}

					bgfx::end(encoder);
				}

#ifdef KOTEK_USE_IMGUI_DOCKING
				if (this->m_p_imgui_wrapper->GetIO().ConfigFlags &
					ImGuiConfigFlags_ViewportsEnable)
				{
	#ifdef KOTEK_USE_WINDOW_LIBRARY_GLFW
					GLFWwindow* p_current_context = glfwGetCurrentContext();

					this->m_p_imgui_wrapper->UpdatePlatformWindows();
					this->m_p_imgui_wrapper->RenderPlatformWindowsDefault();
					glfwMakeContextCurrent(p_current_context);
	#elif defined(KOTEK_USE_WINDOW_LIBRARY_WIN32)
					// docking viewports need the platform-windows wiring of
					// the window backend — phase 2 (task K17); the win32
					// backend still renders the main viewport
	#else
		#error not implemented
	#endif
				}
#endif
			}

		}
	}
} // namespace no_streaming