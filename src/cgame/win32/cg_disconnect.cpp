#if defined(_WIN64)
#include <bgame/impl.h>
#include <windows.h>

// ETLegacy may call CG_SHUTDOWN and unload cgame from inside
// CG_GETSERVERCOMMAND. Win64 still needs this image's unwind tables for
// the return to the engine's frame loop. Keep exactly one temporary ref.
static HMODULE pendingImage;

void CG_RetainForDisconnect() {
	if (!pendingImage) {
		GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
			reinterpret_cast<LPCWSTR>(&pendingImage), &pendingImage);
	}
}

// Both VMs run on the game thread. The UI releases the reference only
// after this function has returned to the next frame, outside cgame.
extern "C" LF_PUBLIC HMODULE Xmod_TakePendingCgameRef() {
	HMODULE image = pendingImage;
	pendingImage = nullptr;
	return image;
}

void CG_ClearPendingDisconnect() {
	// A direct reconnect may skip the menu entirely. By CG_INIT the
	// engine already owns another reference to this module.
	if (HMODULE image = Xmod_TakePendingCgameRef()) FreeLibrary(image);
}
#endif
