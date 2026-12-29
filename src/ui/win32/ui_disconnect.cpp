#if defined(_WIN64)
#include <bgame/impl.h>
#include <windows.h>

void UI_FinishCgameDisconnect() {
	// UI_INIT and UI_SET_ACTIVE_MENU can still be nested inside the
	// disconnect. Only a subsequent refresh is safe for the last release.
	HMODULE image = GetModuleHandleW(L"cgame_mp_x64.dll");
	if (!image) return;
	using TakeRef = HMODULE (*)();
	auto take = reinterpret_cast<TakeRef>(GetProcAddress(image, "Xmod_TakePendingCgameRef"));
	if (take && take() == image) FreeLibrary(image);
}
#endif
