// This target is shared outside kotek_add_library, so opt into the same
// process-wide tracker lifetime that module_runtime.cpp provides for kotek
// DLLs. Static game builds must not register a second module runtime.
#if defined(KOTEK_USE_MEMORY_TRACKER) && defined(zircon_game_EXPORTS)
	#define KOTEK_MEMORY_TRACKER_MODULE_RUNTIME
#endif

#include "zircon_game.h"
#include "zircon_game_manager.h"
#include <kotek.render/include/kotek_render.h>
#include <kotek.core.main_manager/include/kotek_plugin_invoke.h>
#include <kotek.core.memory.cpu/include/kotek_memory_crt.h>
#include "../editor/ui/zircon_editor_ui_state.h"
#include "../editor/session/zircon_session_editor.h"
#include "../editor/session/zircon_session_editor_manager.h"

#if defined(KOTEK_PLATFORM_WINDOWS) && \
	(defined(KOTEK_DEBUG) || defined(KOTEK_USE_ASSERT_STDERR_ROUTING))
	#include <crtdbg.h>
#endif

zircon_game_manager g_main_manager;

const char* const kUserInfoField_RendererForLoading =
	("RendererForLoading");
const char* const kUserInfoField_RendererFallback = ("RendererFallback");
const char* const kUserInfoField_RendererForLoadingVersion =
	("RendererForLoading_Version");
const char* const kUserInfoField_RendererFallbackVersion =
	("RendererFallback_Version");

bool SerializeModule_Game(KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager)
{
	auto* p_casted =
		dynamic_cast<zircon_game_manager*>(p_main_manager->GetGameManager());

	KOTEK_ASSERT(p_casted, "you must get valid instance here after casting");

	if (p_casted)
	{
		p_casted->Serialize();
	}

	return true;
}

// TODO: rethink, maybe you need to delete it, because we load information from
// user settings for multiple renderers the same thing we have startup renderer.
// So if we failed to load user settings we use what engine has
void DeserializeRendererConfig(KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager)
{
	if (p_main_manager->Get_Splash())
	{
		p_main_manager->Get_Splash()->Set_Text(
			"[user_game_module]: deserialize [renderer][config]");
		p_main_manager->Get_Splash()->Set_Progress();
	}
}

bool DeserializeModule_Game(KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager)
{
	if (p_main_manager->Get_Splash())
	{
		p_main_manager->Get_Splash()->Set_Text(
			"[user_game_module]: deserialize [game]");
		p_main_manager->Get_Splash()->Set_Progress();
	}

	KOTEK_ASSERT(p_main_manager,
		"engine must pass a valid pointer to ktkMainManager instance!");

	auto* p_casted =
		dynamic_cast<zircon_game_manager*>(p_main_manager->GetGameManager());

	KOTEK_ASSERT(p_casted, "you must get valid instance here after casting");

	if (p_casted)
	{
		p_casted->Deserialize();
	}

	return true;
}

bool InitializeModule_Game(KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager)
{
#if defined(KOTEK_DEBUG) && defined(KOTEK_PLATFORM_WINDOWS)
	// The early module hook and this initialization share one allocation policy
	// in native and CLI builds; assertion routing stays independently configured.
	ktkMemoryDisablePerModuleDebugHeap();
#endif
#ifdef KOTEK_USE_ASSERT_STDERR_ROUTING
	setvbuf(stderr, nullptr, _IONBF, 0);
	#ifdef KOTEK_PLATFORM_WINDOWS
	// automation configuration (-DKOTEK_ASSERT_STDERR_ROUTING=ON): route
	// CRT asserts to stderr instead of the modal dialog as early as
	// possible (the game library is the first user code that runs after
	// the engine core). Default configuration keeps the modal dialog.
	_CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
	_CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
	_CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
	_CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
	#endif
#endif
#if defined(KOTEK_USE_ASSERT_STDERR_ROUTING) || \
	(defined(KOTEK_DEBUG) && defined(KOTEK_USE_TESTS_RUNTIME))
	fprintf(stderr, "[boot]: InitializeModule_Game entered\n");
#endif

	if (p_main_manager->Get_Splash())
	{
		p_main_manager->Get_Splash()->Set_Text("[user_game_module]: init");
		p_main_manager->Get_Splash()->Set_Progress();
	}

#ifdef KOTEK_CPU_PROFILER
	p_main_manager->GetProfiler()->Initialize();
#endif

	p_main_manager->SetGameManager(&g_main_manager);

#ifdef KOTEK_USE_DEVELOPMENT_TYPE_SHARED
	KUN_KOTEK Set_LoggerMain(
		p_main_manager->Get_Logger()->Get(KUN_KOTEK kLoggerMainName));
	KUN_KOTEK Set_LoggerMsvcOutput(
		p_main_manager->Get_Logger()->Get(KUN_KOTEK kLoggerMsvcOutputWindowName));
#endif

	if (p_main_manager->Get_EngineConfig()
			->IsContainsConsoleCommandLineArgument(
				KUN_KOTEK kConsoleCommandArg_Editor))
	{
#ifdef KOTEK_USE_SDK
		KOTEK_MESSAGE("SDK is running...");
		auto argc = p_main_manager->Get_EngineConfig()->GetARGC();

		wxApp::SetInstance(new zircon::sdk::ui::zircon_App(p_main_manager));
		KOTEK_ASSERT(
			wxEntryStart(argc, p_main_manager->Get_EngineConfig()->GetARGV()),
			"can't initialize wxWidgets. Abort...");

		wxTheApp->CallOnInit();

		KOTEK_MESSAGE("SDK is initialized!");
#endif
	}

	if (p_main_manager->Get_EngineConfig()
			->IsContainsConsoleCommandLineArgument(
				KUN_KOTEK kConsoleCommandArg_Editor_ImGui))
	{
		p_main_manager->Get_EngineConfig()->SetFeatureStatus(
			KUN_KOTEK KUN_CORE eEngineFeatureSDK::kEngine_Feature_SDK_ImGui, true);
	}

#if defined(KOTEK_USE_ASSERT_STDERR_ROUTING) || \
	(defined(KOTEK_DEBUG) && defined(KOTEK_USE_TESTS_RUNTIME))
	fprintf(stderr, "[boot]: InitializeModule_Game finished\n");
#endif

	return true;
}

bool ShutdownModule_Game(KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager)
{
	SerializeModule_Game(p_main_manager);

#ifdef KOTEK_CPU_PROFILER
	p_main_manager->GetProfiler()->Shutdown();
#endif

	if (p_main_manager->Get_EngineConfig()
			->IsContainsConsoleCommandLineArgument(
				KUN_KOTEK kConsoleCommandArg_Editor))
	{
#ifdef KOTEK_USE_SDK
		wxTheApp->OnExit();
		wxEntryCleanup();
#endif
	}

	// task Z24 B3b: the NRI frame passes hold geometry-seam handles into
	// the NRI device — destroy them (through the passlib, the cross-CRT
	// rule) BEFORE the render module shutdown takes the device + the
	// geometry manager down (the zircon game manager's own teardown runs
	// after that invoke — too late for GPU-owning passes)
	g_main_manager.Destroy_Nri_Frame_Passes();

	KOTEK_INVOKE_MODULE(SHUTDOWN, RENDER, ShutdownModule_Render, p_main_manager);

	g_main_manager.Shutdown(p_main_manager);

	g_main_manager.GetWindow()->Shutdown();

	return true;
}

void UpdateModule_Game(KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager)
{
	if (p_main_manager->Get_EngineConfig()
			->IsContainsConsoleCommandLineArgument(
				KUN_KOTEK kConsoleCommandArg_Editor))
	{
		// TODO: rethink about architecture duplicating code is not good....
#ifdef KOTEK_USE_SDK
		zircon::sdk::ui::zircon_App* p_app =
			static_cast<zircon::sdk::ui::zircon_App*>(wxTheApp);
		p_app->ShowWindow();
		wxTheApp->OnRun();
#endif
	}
	else
	{
		KUN_KOTEK KUN_CORE ktkIConsole* p_console =
			p_main_manager->GetGameManager()->GetConsole();

		auto* p_game_manager =
			static_cast<zircon_game_manager*>(p_main_manager->GetGameManager());

		KUN_KOTEK KUN_CORE ktkIWindowManager* p_window_manager =
			p_main_manager->Get_WindowManager();

		auto* p_renderer = p_game_manager->GetRenderer();

		// --kotek_frames=N (smoke testing / CI): exit the loop after N frames
		KUN_KOTEK uint32_t frames_executed{};
		const KUN_KOTEK uint32_t frames_limit =
			p_main_manager->Get_EngineConfig()->Get_FramesLimit();
		const float fixed_time_step =
			p_main_manager->Get_EngineConfig()->Get_FixedTimeStep();
		auto previous_frame_time = KUN_KOTEK KUN_KTK chrono::steady_clock::now();

		if (fixed_time_step > 0.0f ||
			p_main_manager->Get_EngineConfig()->Is_SeedSpecified())
		{
			KOTEK_MESSAGE("[determinism]: seed={} fixed_step_us={}",
				p_main_manager->Get_EngineConfig()->Get_Seed(),
				static_cast<KUN_KOTEK uint32_t>(fixed_time_step * 1000000.0f));
		}

		KOTEK_MESSAGE("[zircon]: entering frame loop (frames_limit=%u)",
			frames_limit);

		while (p_main_manager->Get_EngineConfig()->IsApplicationWorking())
		{
			float frame_delta = fixed_time_step;
			if (fixed_time_step <= 0.0f)
			{
				const auto now = KUN_KOTEK KUN_KTK chrono::steady_clock::now();
				frame_delta = KUN_KOTEK KUN_KTK chrono::duration<float>(
					now - previous_frame_time).count();
				previous_frame_time = now;
			}

			bool is_should_close =
				p_window_manager->ActiveWindow_ShouldToClose();
			if (is_should_close)
			{
				if (p_main_manager->Get_EngineConfig()
						->IsContainsConsoleCommandLineArgument(
							KUN_KOTEK kConsoleCommandArg_Editor_ImGui))
				{
					is_should_close = false;

					// todo: optimize execution for shipping configuration since
					// we will have only one game session and one render graph
					// without these "changing" abilities and switching scenes
					zircon_session_editor* p_session =
						p_game_manager->get_session_editor(
							p_game_manager->get_session_editor_manager()
								->get_current_session_id());

					KOTEK_ASSERT(p_session, "you need to set session editor!");

					if (p_session->get_ui_state()
							->is_imgui_show_modal_save_scene() == false)
					{
						p_game_manager->GetConsole()->Push_Command(static_cast<
							KUN_KOTEK enum_base_t>(
							KUN_KOTEK KUN_CORE eConsoleCommandIndex::
								kConsoleCommand_SDK_ShowModalWindow_SaveAndCloseOrCloseScene));
					}
				}
				else
				{
					g_main_manager.GetWindow()->HideWindow();
					p_console->Push_Command(
						static_cast<KUN_KOTEK enum_base_t>(
							KUN_KOTEK KUN_CORE eConsoleCommandIndex::
								kConsoleCommand_App_Close),
						{});
				}
			}

			// TODO: make one function for sdk and this part
			p_console->Flush();

			if (!is_should_close)
			{
				p_game_manager->Update(frame_delta);
				p_renderer->draw();

				p_window_manager->ActiveWindow_PollEvents();
			}
#ifdef KOTEK_USE_CPU_PROFILER
			p_main_manager->GetProfiler()->FrameMark();
#endif

			if (frames_limit && (++frames_executed >= frames_limit))
			{
				KOTEK_MESSAGE(
					"exiting after {} frames (--kotek_frames)",
					frames_executed);
				break;
			}
		}

		if (fixed_time_step > 0.0f)
		{
			KOTEK_MESSAGE("[determinism]: frames={} elapsed_ms={}",
				frames_executed,
				static_cast<KUN_KOTEK uint32_t>(
					p_game_manager->get_elapsed_time() * 1000.0));
		}
	}
}

bool InitializeModule_Render(KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager)
{
	if (p_main_manager->Get_Splash())
	{
		p_main_manager->Get_Splash()->Set_Text(
			"[user_game_module]: init [render]");
		p_main_manager->Get_Splash()->Set_Progress();
	}

	DeserializeRendererConfig(p_main_manager);

#if defined(KOTEK_USE_ASSERT_STDERR_ROUTING) || \
	(defined(KOTEK_DEBUG) && defined(KOTEK_USE_TESTS_RUNTIME))
	fprintf(stderr, "[boot]: before kotek render module init\n");
#endif

	KOTEK_INVOKE_MODULE(INIT, RENDER, InitializeModule_Render, p_main_manager);

#if defined(KOTEK_USE_ASSERT_STDERR_ROUTING) || \
	(defined(KOTEK_DEBUG) && defined(KOTEK_USE_TESTS_RUNTIME))
	fprintf(stderr, "[boot]: after kotek render module init\n");
#endif

	g_main_manager.Initialize(p_main_manager);

	KOTEK_MESSAGE("[zircon]: game manager initialized, entering main loop");
	DeserializeModule_Game(p_main_manager);

	return true;
}
