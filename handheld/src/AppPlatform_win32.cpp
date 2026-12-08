#include "AppPlatform_win32.h"
#include "util/Mth.h"
#include <windows.h>
#include <cstring>

int AppPlatform_win32::getScreenWidth()  { return 854; }
int AppPlatform_win32::getScreenHeight() { return 480; }

float AppPlatform_win32::getPixelsPerMillimeter() {
	// assuming 24" @ 1920x1200
	const int w = 1920;
	const int h = 1200;
	const float pixels = Mth::sqrt(w*w + h*h);
	const float mm	   = 24 * 25.4f;
	return pixels / mm;
}

bool AppPlatform_win32::supportsTouchscreen()  { return false; }
bool AppPlatform_win32::hasBuyButtonWhenInvalidLicense() { return true; }

// Windows' clipboard: plain text
bool AppPlatform_win32::setClipboardText(const std::string& text)
{
	if (!OpenClipboard(NULL)) return false;
	EmptyClipboard();
	HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, text.size() + 1);
	bool ok = false;
	if (mem) {
		char* dst = (char*)GlobalLock(mem);
		if (dst) {
			memcpy(dst, text.c_str(), text.size() + 1);
			GlobalUnlock(mem);
			ok = SetClipboardData(CF_TEXT, mem) != NULL;
		}
		if (!ok) GlobalFree(mem);
	}
	CloseClipboard();
	return ok;
}
