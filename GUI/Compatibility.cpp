#include "Compatibility.hpp"
#include <ShellScalingApi.h>


static class {
public:
	operator HMODULE() {
		static HMODULE m = LoadLibraryW(L"user32.dll");
		if (!m) ::terminate();
		return m;
	}
} user32;
static class {
public:
	operator HMODULE() {
		static HMODULE m = LoadLibraryW(L"SHCore.dll");
		return m;
	}
} SHCore;


namespace w32oop::ui::compatibility {
	UINT get_system_dpi() {
		auto pGetDpiForSystem = (UINT(WINAPI*)())GetProcAddress(user32, "GetDpiForSystem");
		if (pGetDpiForSystem) return pGetDpiForSystem();
		HDC screen = GetDC(NULL);
		UINT dpi = (UINT)GetDeviceCaps(screen, LOGPIXELSX);
		ReleaseDC(NULL, screen);
		return dpi ? dpi : 96;
	}
	UINT get_window_dpi(HWND hwnd) {
		auto pGetDpiForWindow = (UINT(WINAPI*)(HWND))GetProcAddress(user32, "GetDpiForWindow");
		if (pGetDpiForWindow) {
			UINT dpi = pGetDpiForWindow(hwnd);
			if (dpi) return dpi;
		}
		if (SHCore) {
			auto pf = (decltype(&::GetDpiForMonitor))GetProcAddress(SHCore, "GetDpiForMonitor");
			auto mfw = (decltype(&::MonitorFromWindow))GetProcAddress(user32, "MonitorFromWindow");
			if (pf && mfw) {
				HMONITOR hMon = mfw(hwnd, MONITOR_DEFAULTTONEAREST);
				if (hMon) {
					UINT dpiX, dpiY;
					HRESULT hr = pf(hMon, MDT_EFFECTIVE_DPI, &dpiX, &dpiY);
					if (SUCCEEDED(hr)) return dpiX;
				}
			}
		}
		return get_system_dpi();
	}
	float system_dpi_scale_factor() {
		return (float)get_system_dpi() / 96.0f;
	}
}


namespace w32oop::ui::compatibility {
	DPI_AWARENESS_CONTEXT get_dpi_awareness_context(HWND hwnd) {
		// Windows 10 1607 +
		static auto upf = (decltype(&::GetWindowDpiAwarenessContext))
			GetProcAddress(user32, "GetWindowDpiAwarenessContext");
		if (upf) return upf(hwnd);
		// https://learn.microsoft.com/windows/win32/api/shellscalingapi/nf-shellscalingapi-getprocessdpiawareness
		if (SHCore) {
			// Windows 8.1 +
			auto pf = (decltype(&::GetProcessDpiAwareness))GetProcAddress(SHCore, "GetProcessDpiAwareness");
			if (pf) {
				PROCESS_DPI_AWARENESS value;
				if (SUCCEEDED(pf(NULL, &value))) switch (value) {
				case PROCESS_DPI_UNAWARE:
					return DPI_AWARENESS_CONTEXT_UNAWARE;
				case PROCESS_SYSTEM_DPI_AWARE:
					return DPI_AWARENESS_CONTEXT_SYSTEM_AWARE;
				case PROCESS_PER_MONITOR_DPI_AWARE:
					return DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE;
				}
			}
		}
		// Windows Vista +
		static auto f2 = (BOOL(WINAPI*)())GetProcAddress(user32, "IsProcessDPIAware");
		if (f2) return f2() ? DPI_AWARENESS_CONTEXT_SYSTEM_AWARE : DPI_AWARENESS_CONTEXT_UNAWARE;
		// What the f**k?
		return DPI_AWARENESS_CONTEXT_UNAWARE;
	}

	BOOL are_dpi_awareness_contexts_equal(DPI_AWARENESS_CONTEXT a, DPI_AWARENESS_CONTEXT b) {
		static auto pf = (decltype(&::AreDpiAwarenessContextsEqual))
			GetProcAddress(user32, "AreDpiAwarenessContextsEqual");
		if (pf) return pf(a, b);
		// new DPI awareness context not supported
		return (a == b) ? TRUE : FALSE;
	}

	BOOL enable_nonclient_dpi_scaling(HWND hwnd) {
		// Windows 10 1607 +
		static auto pf = (decltype(&::EnableNonClientDpiScaling))GetProcAddress(user32, "EnableNonClientDpiScaling");
		if (pf) return pf(hwnd);
		return FALSE;
	}
}


