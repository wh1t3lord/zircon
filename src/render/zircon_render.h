#pragma once

KOTEK_BEGIN_NAMESPACE_KOTEK
	KOTEK_BEGIN_NAMESPACE_CORE
		class ktkMainManager;
	}
}

namespace zircon
{
	namespace Render
	{
		bool InitializeModule_Render(KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager);
		bool ShutdownModule_Render(KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager);
		void UpdateModule_Render(void);
	}
}