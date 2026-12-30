#include "Window.hpp"
#include "Compatibility.hpp"
#include "LayoutManager.hpp"
#include "../Utility/RAII.hpp"
#include "../Utility/Memory.hpp"
#include "../Utility/CaesarString.hpp"
#include "../Utility/StringUtil/converts.hpp"
#include "../System/Hooks.hpp"
using namespace std;
using namespace w32oop;
using namespace w32oop::util;
using namespace w32oop::ui;
using w32oop::util::caesar::es;
#pragma warning(push)
#pragma warning(disable: 4458)


static BOOL CALLBACK GetAllChildWindows__EnumChildProc(HWND hwndChild, LPARAM lParam) {
	std::vector<HWND>* pChildHandles = reinterpret_cast<std::vector<HWND>*>(lParam);
	pChildHandles->push_back(hwndChild);
	return TRUE;
}

std::vector<HWND> w32oop::ui::GetAllChildWindows(HWND hParent) {
	std::vector<HWND> childHandles;
	EnumChildWindows(hParent, GetAllChildWindows__EnumChildProc, reinterpret_cast<LPARAM>(&childHandles));
	return childHandles;
}

static es idb = es("\u001AD\u001563F886C!C6D6?E", -47);
static bool MyIsDebuggerPresent2() {
	static auto pf = ([] {
		HMODULE k32 = LoadLibraryW(L"kernel32.dll");
		return k32 ? (decltype(&::IsDebuggerPresent))GetProcAddress(k32, idb) : nullptr;
	})();
	bool value = false;
	if (pf) value = pf();
	return value;
}


unordered_map<HWND, Window*> Window::managed;
SRWLOCK Window::managed_lock = SRWLOCK_INIT;
std::array<long long, Window::Option_Count> Window::global_options{};
SRWLOCK Window::global_options_lock = SRWLOCK_INIT;
Font Window::default_font(L"Segoe UI");
SRWLOCK Window::default_font_lock = SRWLOCK_INIT;
map<Window::HotKeyOptions, function<void(Window::HotKeyProcData&)>> Window::hotkey_handlers;
std::recursive_mutex Window::hotkey_handlers_mutex;
std::atomic<size_t> Window::hotkey_global_count;
bool Window::hook_is_LL;



EventData::EventData() {
	hwnd = 0;
	message = 0;
	wParam = 0;
	lParam = 0;
	bubble = false;
	isTrusted = false;
	_defaultPrevented = false;
	_propagationStopped = false;
	_immediatePropagationStopped = false;
	isNotification = false;
	result = 0;
	_source = nullptr;
}

EventData::EventData(HWND hwnd, ULONGLONG message, WPARAM wParam, LPARAM lParam, Window* source) {
	this->hwnd = hwnd;
	this->message = message;
	this->wParam = wParam;
	this->lParam = lParam;
	bubble = false;
	isTrusted = false;
	_defaultPrevented = false;
	_propagationStopped = false;
	_immediatePropagationStopped = false;
	isNotification = false;
	result = 0;
	_source = source;
}


namespace w32oop::ui::internal {
	class WindowHotkeyHooker : public w32oop::system::Hook {
	public:
		long long user = 0;
		HHOOK getHook() const {
			return hHook.get();
		}
		MyHookProc proc = 0;
		virtual LRESULT callback(int nCode, WPARAM wParam, LPARAM lParam) {
			if (!proc) return w32oop::system::MyCallNextHookEx(hHook, nCode, wParam, lParam);
			return proc(nCode, wParam, lParam, user);
		}
	};
}


const wstring Window::get_class_name() const
{
	auto& type = typeid(*this);
	std::wstring className = w32oop::util::str::converts::str_wstr(
		type.name() + "#"s +
#ifdef _MSVC_LANG
		type.raw_name()
#else
		"C++"
#endif
		+ "#Window"
	);

	const size_t maxLength = 255;
	const std::wstring suffix = L"#Window";

	if (className.length() > maxLength) {
		// 截断到允许的长度(255 - 7个字符后缀)
		className = className.substr(0, maxLength - suffix.length()) + suffix;
	}

	return className;
}

Font Window::get_default_font() {
	SRWLockGuard gg(&default_font_lock, SRWLockGuard::Shared);
	return default_font;
}

void Window::set_default_font(Font font) {
	SRWLockGuard gg(&default_font_lock, SRWLockGuard::Exclusive);
	default_font = font;
}

void Window::set_default_font(wstring font_name) {
	auto newValue = Font(font_name);
	newValue.create(); // fast fail
	SRWLockGuard gg(&default_font_lock, SRWLockGuard::Exclusive);
	default_font = std::move(newValue);
}

void Window::set_accelerator(HACCEL accelerator) {
	validate_thread();
	_accelerator_table = accelerator;
}

// 窗口类注册时需要一个背景画刷，并且该画刷必须在窗口类存续期间保持有效。
// 注册只发生一次，但画刷不能被直接丢弃，否则每个自定义窗口类都会泄漏一个
// GDI 画刷。这里用一个进程级注册表持有它们，退出时统一释放。
namespace {
	struct ClassBackgroundBrushes {
		SRWLOCK lock = SRWLOCK_INIT;
		std::map<std::wstring, w32BrushHandle> brushes;
	};
	ClassBackgroundBrushes& class_background_brushes() {
		static ClassBackgroundBrushes registry;
		return registry;
	}
}

void Window::register_class_if_needed() {
	if (!class_registered()) {
		std::wstring class_name_ = get_class_name();
		auto& registry = class_background_brushes();
		HBRUSH background = NULL;
		// 在加锁前调用虚函数，避免用户重写实现里再次创建窗口时死锁。
		const COLORREF backgroundColor = get_window_background_color();
		{
			SRWLockGuard guard(&registry.lock, SRWLockGuard::Exclusive);
			auto it = registry.brushes.find(class_name_);
			if (it != registry.brushes.end()) {
				background = it->second.get();
			}
			else {
				background = CreateSolidBrush(backgroundColor);
				if (!background) throw window_class_registration_failure_exception();
				registry.brushes.emplace(class_name_, w32BrushHandle(background));
			}
		}

		WNDCLASSEXW wcex{};
		wcex.cbSize = sizeof(WNDCLASSEXW);

		wcex.style = CS_HREDRAW | CS_VREDRAW;
		wcex.lpfnWndProc = StaticWndProc;
		wcex.cbClsExtra = 0;
		wcex.cbWndExtra = 0;
		wcex.hInstance = GetModuleHandleW(NULL);
		wcex.hIcon = wcex.hIconSm = get_window_icon();
		wcex.hCursor = LoadCursor(nullptr, IDC_ARROW);
		//wcex.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
		wcex.hbrBackground = background;
		wcex.lpszMenuName = NULL;
		wcex.lpszClassName = class_name_.c_str();

		if (!RegisterClassExW(&wcex)) {
			// 另一个线程可能刚好注册了同一个类，此时继续使用已注册的类即可。
			if (GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
				SRWLockGuard guard(&registry.lock, SRWLockGuard::Exclusive);
				registry.brushes.erase(class_name_);
				throw window_class_registration_failure_exception();
			}
		}
	}
}

HWND Window::new_window() {
	// 构造器/调用方传入的是逻辑尺寸与坐标，创建时按DPI缩放系数换算为物理像素。
	return CreateWindowExW(
		setup_info->styleEx,
		get_class_name().c_str(),
		setup_info->title.c_str(),
		setup_info->style,
		scaled(setup_info->x), scaled(setup_info->y),
		scaled(setup_info->width), scaled(setup_info->height),
		setup_info->parent, setup_info->hMenu, GetModuleHandleW(NULL), this
	);
}

void Window::_XxxInternalFixDpiForWindow() {
	// GetDpiForSystem 在实时切换缩放后可能返回旧值，以窗口实际 DPI 为准校正。
	UINT actualDpi = compatibility::get_window_dpi(hwnd);
	float actualFactor = (float)actualDpi / 96.0f;
	if (actualFactor != _dpi_scale_factor) {
		_dpi_scale_factor = actualFactor;
		SetWindowPos(hwnd, nullptr,
			scaled(setup_info->x), scaled(setup_info->y),
			scaled(setup_info->width), scaled(setup_info->height),
			SWP_NOZORDER | SWP_NOACTIVATE);
	}
}

void Window::update_dpi_scale_factor(float new_factor, bool _Indirect) {
	_dpi_scale_factor = new_factor;

	UNREFERENCED_PARAMETER(_Indirect);
	//if (!_Indirect) {
	//	auto controls = GetAllChildWindows(hwnd);
	//	for (auto hwnd : controls) try {
	//		// if window is not managed, skip it
	//		{
	//			lock_guard gg(managed_lock);
	//			if (!managed.contains(hwnd)) continue;
	//		}
	//		// send a framework-reserved message to update the factor
	//		::SendMessageW(hwnd, 0x02E3) // WM_DPICHANGED_AFTERPARENT
	//	}
	//	catch (...) {}
	//}
}

bool Window::is_framework_dpi_virtualization_allowed() const {
	if (!((!get_global_option(Option_DisableFrameworkDpiVirtualization)) &&
		(!_disable_framework_dpi_virtualization_for_this_window))) return false;
	// TODO: add caching to improve perf
	const Window* p = try_parent();
	if (!p) return true;
	return p->is_framework_dpi_virtualization_allowed();
}

Window::Window(
	const std::wstring& title,
	int width, int height, int x, int y,
	LONG style, LONG styleEx, HMENU hMenu, HWND hParent
) {
	setup_info = std::make_unique<setup_info_class>();
	setup_info->title = title;
	setup_info->width = width;
	setup_info->height = height;
	setup_info->x = x; setup_info->y = y;
	setup_info->style = style;
	setup_info->styleEx = styleEx;
	setup_info->hMenu = hMenu;
	setup_info->parent = hParent;
	_dpi_scale_factor = (float)compatibility::system_dpi_scale_factor();
}

Window::Window() {
	setup_info = nullptr;
	_dpi_scale_factor = (float)compatibility::system_dpi_scale_factor();
}

#define WINDOW_PROCESS_OBJECT_MEMBERS(use) \
use(setup_info, other), \
use(window_font, other), \
use(__message_router, other), \
use(__invokeLaterList, other)

#define WINDOW_PROCESS_VALUE_MEMBERS() \
w32oop_ui_window_move_value(hwnd, other); \
w32oop_ui_window_move_value(old_wndproc, other); \
w32oop_ui_window_move_value(_owner, other); \
w32oop_ui_window_move_value(_created, other); \
w32oop_ui_window_move_value(is_main_window, other); \
w32oop_ui_window_move_value(_is_compositioning, other); \
w32oop_ui_window_move_value(_disable_framework_dpi_virtualization_for_this_window, other); \
w32oop_ui_window_move_value(_dpi_scale_factor, other); \
w32oop_ui_window_move_value(_MyLayoutManager, other); \
w32oop_ui_window_move_value(_accelerator_table, other); \
w32oop_ui_window_move_value(user, other); \
w32oop_ui_window_move_value(lastFocusedChild_, other); \

Window::Window(Window&& other) noexcept : w32Window(),
WINDOW_PROCESS_OBJECT_MEMBERS(w32oop_ui_window_move_ctor_object)
{
	WINDOW_PROCESS_VALUE_MEMBERS();
	if (hwnd) {
		SRWLockGuard gg(&managed_lock, SRWLockGuard::Exclusive);
		managed[hwnd] = this;
	}
	if (_MyLayoutManager) _MyLayoutManager->attach(this);
}
Window& Window::operator=(Window&& other) noexcept {
	w32oop_ui_window_move_assignment_start(other);

	try {
		if (setup_info) std::exchange(setup_info, nullptr);
		if (_MyLayoutManager) { _MyLayoutManager->detach(); _MyLayoutManager = nullptr; }
		if (hwnd) try {
			_internal_destroy();
		}
		catch (...) {
			std::terminate();
		}

		WINDOW_PROCESS_OBJECT_MEMBERS(w32oop_ui_window_move_object);
		WINDOW_PROCESS_VALUE_MEMBERS();

		// 更新窗口的用户数据指针
		if (hwnd) {
			SRWLockGuard gg(&managed_lock, SRWLockGuard::Exclusive);
			managed[hwnd] = this;
		}

		// 后处理
		if (_MyLayoutManager) _MyLayoutManager->attach(this);
	}
	catch (...) {}

	w32oop_ui_window_move_assignment_end();
}

#undef WINDOW_PROCESS_OBJECT_MEMBERS
#undef WINDOW_PROCESS_VALUE_MEMBERS

void Window::create() {
	if (_created) throw window_already_initialized_exception();
	if (!setup_info) throw window_illegal_state_exception();
	transfer_ownership();
	register_class_if_needed();
	wstring class_name = get_class_name();
	if (get_global_option(Option_DebugMode)) {
		OutputDebugStringW((std::wstring(L"[w32oop::ui::Window]: Creating window `")
			+ class_name + L"` with style `"
			+ std::to_wstring(int(setup_info->style)) + L"` exstyle `"
			+ std::to_wstring(int(setup_info->styleEx)) + L"` and title `"
			+ setup_info->title + L"`\n").c_str());
	}
	hwnd = new_window();
	if (!hwnd) {
		if (get_global_option(Option_DebugMode)) {
			OutputDebugStringW((std::wstring(L"[w32oop::ui::Window]: Cannot create window!! ")
				+ std::to_wstring(GetLastError())
				+ L" where CLASS_NAME = " + class_name + L"\n").c_str());
		}
		throw window_creation_failure_exception();
	}
	try {
		{
			SRWLockGuard gg(&managed_lock, SRWLockGuard::Exclusive);
			managed[hwnd] = this;
		}
		_XxxInternalFixDpiForWindow();
		setup_info = nullptr;
		if (get_global_option(Option_DisableFrameworkDpiVirtualization)) {
			// to ensure consistent state (for those windows when created with global disabled, )
			// (persist the field to its local store so that global option change doesnt affect it later)
			set_framework_dpi_virtualization(false);
		}
		if (!window_font.is_valid()) {
			window_font = get_default_font();
			window_font.update(true); // fail fast
		}
		setup_event_handlers();
		update_font();
		m_onCreated();
		_created = true;
		onCreated();
		if (_MyLayoutManager) try { _MyLayoutManager->doLayout(); } catch (...) {}
	}
	catch (std::exception& exc) {
		DestroyWindow(hwnd);
		hwnd = nullptr;
		if (get_global_option(Option_DebugMode)) {
			OutputDebugStringA(("[w32oop::ui::Window]: Cannot create window: "s + exc.what() + "\n").c_str());
		}
		throw;
	}
}

void Window::create(
	const std::wstring &title, int width, int height, int x, int y,
	LONG style, LONG styleEx, HMENU hMenu
) {
	if (_created) throw window_already_initialized_exception();
	if (!setup_info) setup_info = std::make_unique<setup_info_class>();
	setup_info->title = title;
	setup_info->width = width;
	setup_info->height = height;
	setup_info->x = x; setup_info->y = y;
	if (style) setup_info->style = style;
	if (styleEx) setup_info->styleEx = styleEx;
	if (!setup_info->hMenu) setup_info->hMenu = hMenu;
	return create();
}

void Window::create(
	HWND hParent, const std::wstring &title, int width, int height, int x, int y,
	LONG style, LONG styleEx, HMENU hMenu
) {
	if (_created) throw window_already_initialized_exception();
	if (!setup_info) setup_info = std::make_unique<setup_info_class>();
	setup_info->title = title;
	setup_info->width = width;
	setup_info->height = height;
	setup_info->x = x; setup_info->y = y;
	if (style) setup_info->style = style;
	if (styleEx) setup_info->styleEx = styleEx;
	if (!setup_info->hMenu) setup_info->hMenu = hMenu;
	if (!setup_info->parent) setup_info->parent = hParent;
	return create();
}

bool Window::created() const {
	return _created;
}

bool Window::has_parent() const {
	HWND temp = GetAncestor(hwnd, GA_PARENT);
	HWND temp2 = GetDesktopWindow();
	return temp && (temp != hwnd) && (temp != temp2);
}

bool Window::has_managed_parent() const {
	HWND p = GetAncestor(hwnd, GA_PARENT);
	return p && is_framework_window(p);
}

Window& Window::parent() {
	validate_hwnd();
	HWND parent = GetAncestor(hwnd, GA_PARENT);
	if (!parent) throw window_has_no_parent_exception();
	util::SRWLockGuard gg(&managed_lock, util::SRWLockGuard::Shared);
	auto it = managed.find(parent);
	if (it != managed.end() && it->second) return *it->second;
	throw window_parent_not_managed_exception();
}

const Window& Window::parent() const {
	validate_hwnd();
	HWND parent = GetAncestor(hwnd, GA_PARENT);
	if (!parent) throw window_has_no_parent_exception();
	util::SRWLockGuard gg(&managed_lock, util::SRWLockGuard::Shared);
	auto it = managed.find(parent);
	if (it != managed.end() && it->second) return *it->second;
	throw window_parent_not_managed_exception();
}

Window* Window::try_parent() {
	if (hwnd) {
		if (HWND parent = GetAncestor(hwnd, GA_PARENT)) {
			util::SRWLockGuard gg(&managed_lock, util::SRWLockGuard::Shared);
			auto it = managed.find(parent);
			if (it != managed.end() && it->second) {
				return it->second;
			}
		}
	}
	return nullptr;
}

const Window* Window::try_parent() const {
	if (hwnd) {
		if (HWND parent = GetAncestor(hwnd, GA_PARENT)) {
			util::SRWLockGuard gg(&managed_lock, util::SRWLockGuard::Shared);
			auto it = managed.find(parent);
			if (it != managed.end() && it->second) {
				return it->second;
			}
		}
	}
	return nullptr;
}

bool Window::force_focus(DWORD timeout) {
#ifdef W32OOP_GUI_USE_FORCE_FOCUS
	HWND fg = GetForegroundWindow();
	if (!fg) return focus(); // fallback to normal focus
	DWORD pid = 0;
	GetWindowThreadProcessId(fg, &pid);
	if (!pid || pid == GetCurrentProcessId()) return focus();
	// 通过线程注入，强行获取焦点
	HMODULE user32 = GetModuleHandleW(L"user32.dll");
	if (!user32) return focus();
	LPTHREAD_START_ROUTINE AllowSetForegroundWindow = (LPTHREAD_START_ROUTINE)
		GetProcAddress(user32, "AllowSetForegroundWindow");
	if (!AllowSetForegroundWindow) return focus();
	HANDLE hProcess = OpenProcess(
		// https://learn.microsoft.com/zh-cn/windows/win32/api/processthreadsapi/nf-processthreadsapi-createremotethread
		PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION |
		PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ,
		FALSE, pid
	);
	if (!hProcess) return focus();
	HANDLE hThread = CreateRemoteThread(hProcess, NULL, 0, AllowSetForegroundWindow,
		(LPVOID)(size_t)GetCurrentProcessId(), CREATE_SUSPENDED, NULL);
	CloseHandle(hProcess);
	if (!hThread) return focus();
	ResumeThread(hThread);
	if (timeout) {
		WaitForSingleObject(hThread, timeout);
		DWORD exitCode = 0;
		GetExitCodeThread(hThread, &exitCode);
		CloseHandle(hThread);
		return focus();
	} else {
		Sleep(10);
	}
	CloseHandle(hThread);
#else
	UNREFERENCED_PARAMETER(timeout);
#endif
	return focus();
}

RECT* Window::scale_rect(RECT* lpRect) const {
	lpRect->left = scaled(lpRect->left);
	lpRect->top = scaled(lpRect->top);
	lpRect->right = scaled(lpRect->right);
	lpRect->bottom = scaled(lpRect->bottom);
	return lpRect;
}

RECT* Window::unscale_rect(RECT* lpRect) const {
	lpRect->left = unscaled(lpRect->left);
	lpRect->top = unscaled(lpRect->top);
	lpRect->right = unscaled(lpRect->right);
	lpRect->bottom = unscaled(lpRect->bottom);
	return lpRect;
}

RECT Window::scale_rect(const RECT& rc) const {
	RECT r = rc;
	return *scale_rect(&r);
}

RECT Window::unscale_rect(const RECT& rc) const {
	RECT r = rc;
	return *unscale_rect(&r);
}

RECT Window::rect() const {
	RECT rc{}; GetWindowRect(hwnd, &rc);
	return unscale_rect(rc);
}

RECT Window::client_rect() const {
	RECT rc{}; GetClientRect(hwnd, &rc);
	return unscale_rect(rc);
}

void Window::center(std::optional<HWND> parent) {
	if (!parent.has_value()) parent = GetParent(hwnd); // parent or owner
	center(hwnd, parent.value());
}
DECLSPEC_NOINLINE void Window::center(HWND hwnd, HWND parent) {
	int x, y;
	// 移动窗口可能会改变窗口所在的显示器，导致出现DPI变化，进而导致窗口不居中，因此计算多次，
	// 只有计算结果一致后才不再继续更新
	for (size_t i = 0; i < 5; ++i) {
		// 取得窗口尺寸
		RECT rect;
		if (!GetWindowRect(hwnd, &rect)) return;
		// 获得窗口大小
		const int w = rect.right - rect.left;
		const int h = rect.bottom - rect.top;
		x = rect.left;
		y = rect.top;
		if (parent) {
			// 相对于父窗口（或作为参数传入的所有者窗口）居中
			RECT rcParent{};
			if (!GetWindowRect(parent, &rcParent)) return;
			const int w2 = rcParent.right - rcParent.left;
			const int h2 = rcParent.bottom - rcParent.top;
			x = rcParent.left + (w2 - w) / 2;
			y = rcParent.top + (h2 - h) / 2;
		}
		else {
			// 获取窗口当前所在的显示器
			HMONITOR monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
			if (!monitor) return;
			// 获取显示器信息
			MONITORINFO mi{};
			mi.cbSize = sizeof(mi);
			if (!GetMonitorInfoW(monitor, &mi)) return;
			// 使用显示器工作区域（不包含任务栏）
			const RECT& area = mi.rcWork;
			x = area.left + ((area.right - area.left) - w) / 2;
			y = area.top + ((area.bottom - area.top) - h) / 2;
		}
		if (x == rect.left && y == rect.top) break; // 计算结果一致，已经完成
		// 移动窗口到指定的位置
		UINT flags = SWP_NOACTIVATE | SWP_NOSIZE | SWP_NOZORDER;
		flags |= (IsWindowVisible(hwnd) ? 0 : SWP_HIDEWINDOW); // 防止窗口闪烁
		SetWindowPos(hwnd, HWND_TOP, x, y, 1, 1, flags);
	}
}

void Window::close(bool async) {
	validate_hwnd();
	if (async) post(WM_CLOSE);
	else send(WM_CLOSE);
}

void Window::set_main_window(bool isMainWindow) {
	validate_hwnd();
	is_main_window = isMainWindow;
}

HMENU Window::sysmenu() const {
	validate_hwnd();
	return GetSystemMenu(hwnd, FALSE);
}

wstring Window::text() const {
	validate_hwnd();
	int len = GetWindowTextLengthW(hwnd);
	if (len <= 0 || len > 1073741824) return {};
	wstring buffer(static_cast<size_t>(len) + 1, L'\0');
	int copied = GetWindowTextW(
		hwnd,
		buffer.data(),
		static_cast<int>(buffer.size())
	);
	if (copied <= 0) return {};
	buffer.resize(static_cast<size_t>(copied));
	return buffer;
}

void Window::text(const std::wstring& text) {
	validate_hwnd();
	DWORD result = 0;
	DWORD_PTR pResult = DWORD_PTR(&result);
	SendMessageTimeoutW(hwnd, WM_SETTEXT, 0, (LPARAM)text.c_str(), SMTO_ERRORONEXIT, 5000, &pResult);
}

HFONT Window::font() const {
	validate_hwnd();
	return reinterpret_cast<HFONT>(SendMessageW(hwnd, WM_GETFONT, 0, 0));
}

void Window::font(HFONT font) {
	validate_hwnd();
	SendMessageW(hwnd, WM_SETFONT, (WPARAM)font, TRUE);
}

void Window::update_font() {
	validate_hwnd();
	validate_thread();
	if (is_framework_dpi_virtualization_allowed())
		get_font_object().scale_factor(get_dpi_scale_factor());
	SendMessageW(hwnd, WM_SETFONT, (WPARAM)get_render_font(), TRUE);
}

LONG_PTR Window::get_style() const {
	validate_hwnd();
	return GetWindowLongPtrW(hwnd, GWL_STYLE);
}

LONG_PTR Window::get_extended_style() const {
	validate_hwnd();
	return GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
}

void Window::add_style(LONG_PTR style) {
	validate_hwnd();
	SetWindowLongPtrW(hwnd, GWL_STYLE, get_style() | style);
}

void Window::remove_style(LONG_PTR style) {
	validate_hwnd();
	SetWindowLongPtrW(hwnd, GWL_STYLE, get_style() & ~style);
}

void Window::add_style_ex(LONG_PTR styleEx) {
	validate_hwnd();
	SetWindowLongPtrW(hwnd, GWL_EXSTYLE, get_extended_style() | styleEx);
}

void Window::remove_style_ex(LONG_PTR styleEx) {
	validate_hwnd();
	SetWindowLongPtrW(hwnd, GWL_EXSTYLE, get_extended_style() & ~styleEx);
}

void Window::override_style(LONG_PTR style) {
	validate_hwnd();
	SetWindowLongPtrW(hwnd, GWL_STYLE, style);
}

void Window::override_style_ex(LONG_PTR styleEx) {
	validate_hwnd();
	SetWindowLongPtrW(hwnd, GWL_EXSTYLE, styleEx);
}

void Window::destroy() {
	validate_hwnd();
	validate_thread();
	if (!DestroyWindow(hwnd)) {
		if (get_global_option(Option_DebugMode)) {
			OutputDebugStringW((std::wstring(L"[w32oop::ui::Window] Failed to destroy window ")
				+ std::to_wstring((UINT_PTR)hwnd) + L"\n").c_str());
		}
		throw window_destroy_failure_exception("Unable to destroy window");
	}
}

void Window::_internal_destroy() {
	try {
		if (hwnd) destroy();
	}
	catch (window_already_destroyed_exception&) {}
}

void Window::setLayoutManager(LayoutManager* lpLayoutManager) {
	validate_thread(); // 特意不检查hwnd，因为布局管理器被设计为可安全地在窗口创建前调用
	if (_MyLayoutManager && _MyLayoutManager != lpLayoutManager) _MyLayoutManager->detach();
	_MyLayoutManager = lpLayoutManager;
	if (_MyLayoutManager) _MyLayoutManager->attach(this);
}

LRESULT Window::send(UINT msg, WPARAM wParam, LPARAM lParam) const {
	validate_hwnd();
	return SendMessageW(hwnd, msg, wParam, lParam);
}

BOOL Window::post(UINT msg, WPARAM wParam, LPARAM lParam) const {
	validate_hwnd();
	return PostMessageW(hwnd, msg, wParam, lParam);
}

LRESULT Window::StaticWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
	try {
		Window* pThis = nullptr;

		if (msg == WM_CREATE || msg == WM_NCCREATE) {
			CREATESTRUCTW cs{};
			if (!lParam || !util::memory::MemoryChecker().read(reinterpret_cast<CREATESTRUCTW*>(lParam), &cs))
				return DefWindowProcW(hwnd, msg, wParam, lParam);
			pThis = reinterpret_cast<Window*>(cs.lpCreateParams);
			if (!util::memory::MemoryChecker().readable(pThis)) return DefWindowProcW(hwnd, msg, wParam, lParam);
		}
		else {
			SRWLockGuard gg(&managed_lock, SRWLockGuard::Shared);
			auto it = managed.find(hwnd);
			if (it != managed.end()) pThis = it->second;
		}

		if (pThis) {
			if (msg == WM_NCCREATE) pThis->hwnd = hwnd;
			auto result = pThis->_MyWndProc(msg, wParam, lParam);
			pThis->_RunScheduledInvokeLaterTask(msg, wParam, lParam);
			if (msg == WM_NCDESTROY) pThis->hwnd = nullptr;
			return result;
		}
		else {
			return DefWindowProcW(hwnd, msg, wParam, lParam);
		}
	}
	catch (std::exception& exc) {
		if (get_global_option(Option_DebugMode)) OutputDebugStringA(("[w32oop::ui::Window]: "
			"Fatal Error: Unhandled exception in user callback!! Exception details: " +
			std::string(typeid(exc).name()) + ": " + exc.what() + "\n").c_str());
		terminate();
	}
	catch (...) {
		terminate();
	}
}

LRESULT Window::_MyWndProc(UINT msg, WPARAM wParam, LPARAM lParam) {
	if (!hwnd) return 0;
	if (msg == WM_NCDESTROY) {
		return destroy_handler_last_internal(wParam, lParam);
	}
	if (msg == WM_DESTROY) {
		// 窗口被销毁
		return destroy_handler_internal(wParam, lParam);
	}
	if (msg == WM_W32OOP_RESERVED_MESSAGE) {
		return _FrameworkInternalDispatch(wParam, lParam);
	}
	// 处理窗口消息
	_MyInternalWndProc(msg, wParam, lParam);
	// 首先判断特殊的窗口消息，检查源窗口到底是哪个
	if (msg == WM_COMMAND || msg == WM_NOTIFY) {
		HWND targetWindow = NULL;
		WPARAM notifCode = 0;
		if (msg == WM_COMMAND) {
			auto hi = HIWORD(wParam), lo = LOWORD(wParam);
			if (lParam == 0) {
				// “菜单”或者“加速器”（也就是快捷键）消息
				auto id = lo;
				EventData data(hwnd, WM_MENU_CHECKED, id, 0, this);
				data.isNotification = false;
				data.bubble = false;
				data.isTrusted = true;
				dispatchEventForWindow(data);
				if (data.defaultPrevented()) return data.result;
				return dispatchMessageToWindowAndGetResult(msg, wParam, lParam);
			}
			// 来自控件的通知代码。
			// 此时消息实际上并不是我们的窗口，而是控件的窗口。
			// 我们需要将消息转发给对应的窗口进行处理。
			targetWindow = (HWND)lParam;
			notifCode = hi;
		}
		if (msg == WM_NOTIFY) {
			NMHDR* ptrhdr = (NMHDR*)lParam;
			// 检查内存地址是否有效（这是为了提升程序的安全性）。
			NMHDR hdr{};
			bool success = w32oop::util::memory::ReadProcessMemory2(
				GetCurrentProcess(), ptrhdr, &hdr, sizeof(NMHDR), nullptr);
			if (!success) {
				// the message is evil!!
				if (get_global_option(Option_DebugMode)) {
					std::wstring message = L"The message is evil!! at " + to_wstring((ULONGLONG)(void*)hwnd) +
						L", received WM_NOTIFY, lParam = " + to_wstring(lParam) + L"\n";
					OutputDebugStringW(message.c_str());
				}
				return DefWindowProcW(hwnd, msg, wParam, lParam);
			}
			targetWindow = hdr.hwndFrom;
			//notifCode = hdr.idFrom;
			notifCode = hdr.code;
		}
		Window* target = nullptr;
		{
			SRWLockGuard gg(&managed_lock, SRWLockGuard::Shared);
			auto it = managed.find(targetWindow);
			if (it != managed.end()) target = it->second;
		}
		// TODO: 这里可能在极端条件下锁解锁但窗口被销毁，但如果直接整体锁定又可能导致死锁
		// 目前暂时没有良好解决方案，只能尽量避免同一个窗口的控件在另一个线程中创建。
		if (target) {
			// 对于通知消息，处理程序收到的 wParam 是原始消息的消息值；lParam 包含控件句柄，没有必要，被舍弃。
			return target->dispatchMessageToWindowAndGetResult(
				msg_t(notifCode + WINDOW_NOTIFICATION_CODES), (UINT)msg, lParam, true);
		}
		// 对于非framework管理的窗口直接走原始COMMAND或NOTIFY分发流程，以便用户可以处理
	}
	// 现在源窗口应该就是我们的窗口了。
	// 直接处理
	return dispatchMessageToWindowAndGetResult(msg, wParam, lParam, false);
}

void Window::_MyInternalWndProc(UINT msg, WPARAM wParam, LPARAM lParam) {
	switch (msg) {
	case WM_NCCREATE:
		if (
			!get_global_option(Option_DisableNonClientDpiScaling) &&
			!(GetWindowLongPtrW(hwnd, GWL_STYLE) & WS_CHILD) &&
			compatibility::are_dpi_awareness_contexts_equal(
				compatibility::get_dpi_awareness_context(hwnd), DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE)
		) {
			if (compatibility::enable_nonclient_dpi_scaling(hwnd)) {
				if (get_global_option(Option_DebugMode)) {
					OutputDebugStringW((L"[w32oop::ui::Window]: Enabled nonclient DPI scaling for top-"
						L"level window " + to_wstring((ULONGLONG)(void*)hwnd) + L"\n").c_str());
				}
			}
		}
		break;

	case WM_SYSCOLORCHANGE: 
		if (!(GetWindowLongPtrW(hwnd, GWL_STYLE) & WS_CHILD)) {
			// 转发到控件。
			// https://learn.microsoft.com/zh-cn/windows/win32/controls/control-messages
			auto controls = GetAllChildWindows(hwnd);
			for (HWND child : controls) {
				SendMessageW(child, (UINT)msg, wParam, lParam);
			}
		}
		break;

	case WM_SIZE:
		send(WM_W32OOP_RESERVED_MESSAGE, WM_SIZE);
		break;
		
	case 0x02E2: // WM_DPICHANGED_BEFOREPARENT
		if (is_framework_dpi_virtualization_allowed()) send(WM_W32OOP_RESERVED_MESSAGE, 0x2E2);
		break;

	case WM_IME_STARTCOMPOSITION:
		_is_compositioning = true;
		if (auto p = try_parent()) p->_MyInternalWndProc(msg, wParam, lParam); // forward to parent
		break;

	case WM_NCACTIVATE:
		if (wParam) break; // wParam is truthy: activated
		[[fallthrough]]; // deactivated
	case WM_IME_ENDCOMPOSITION:
		invokeLater([](Window* w, EventData&) { w->_is_compositioning = false; });
		if (auto p = try_parent()) p->_MyInternalWndProc(msg, wParam, lParam); // forward to parent
		break;

	case WM_ACTIVATE:
		// focus management
		if (get_global_option(Option_DisableFrameworkFocusManagement)) break;
		if (LOWORD(wParam) == WA_INACTIVE) {
			HWND mCurrentFocus = GetFocus();
			if (mCurrentFocus && IsWindow(mCurrentFocus) && IsChild(hwnd, mCurrentFocus)) {
				lastFocusedChild_ = mCurrentFocus;
			}
		}
		break;
	case WM_SETFOCUS:
		if (get_global_option(Option_DisableFrameworkFocusManagement)) break;
		if (lastFocusedChild_) {
			if (lastFocusedChild_ && IsWindow(lastFocusedChild_) && IsChild(hwnd, lastFocusedChild_)) {
				SetFocus(lastFocusedChild_);
			}
			lastFocusedChild_ = NULL;
		}
		break;

	default:
		return;
	}
}

LRESULT Window::_FrameworkInternalDispatch(WPARAM wParam, LPARAM lParam) {
	// Warning : This function is for internal communication only and is not a stable public API
	// Do not rely on these handling logic below if you are creating application using the framework!
	switch (wParam) {
	case 1:
		return (LRESULT)lParam;
	case WM_SIZE: // Do layout
		if (created() && _MyLayoutManager) _MyLayoutManager->doLayout();
		break;
	case 0x2E2:
		if (is_framework_dpi_virtualization_allowed()) {
			update_dpi_scale_factor((float)compatibility::get_window_dpi(hwnd) / 96.0f, false);
			update_font();
		}
		break;
	}
	return 0;
}

LRESULT Window::dispatchMessageToWindowAndGetResult(msg_t msg, WPARAM wParam, LPARAM lParam, bool isNotification) {
	// 构造EventData
	EventData data(hwnd, msg, wParam, lParam, this);
	data.isNotification = isNotification;
	data.bubble = isNotification; // 只有通知消息才冒泡，否则会出现问题

	// 分发消息
	return dispatchEvent(data, true, data.bubble);
}

LRESULT Window::dispatchEvent(EventData data) {
	// 这是公共API，所以validate；dispatch的私有API不进行检查以优化性能
	validate_hwnd();
	validate_thread(); // 事件分派只能在同一个线程中进行，否则事件处理器可能在意料外的上下文中运行
	return dispatchEvent(data, false, true);
}

LRESULT Window::default_handler(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
	// 对于被子类化的系统控件（Edit/Button/...），必须把消息交回原始窗口过程，
	// 否则控件自身的清理逻辑（例如 EDIT 在销毁时释放内部 GDI 对象）不会执行。
	if (old_wndproc) return ::CallWindowProcW(old_wndproc, hwnd, message, wParam, lParam);
	return ::DefWindowProcW(hwnd, message, wParam, lParam);
}

void Window::_RunScheduledInvokeLaterTask(UINT msg, WPARAM wParam, LPARAM lParam) {
	// 设计保证单线程，不需要锁
	// 但仍然需要确保数据一致性
	if (__invokeLaterList.empty()) return;
	auto copy = vector(__invokeLaterList);
	__invokeLaterList.clear();

	EventData ev(hwnd, msg, wParam, lParam, this);
	ev.isNotification = false;
	ev.bubble = false;
	
	for (auto& i : copy) {
		((void(*)(void*, EventData&))(i))(this, ev);
	}
}

LRESULT Window::dispatchEvent(EventData& data, bool isTrusted, bool shouldBubble) {
	data.isTrusted = isTrusted;
	shouldBubble = shouldBubble && data.bubble;
	dispatchEventForWindow(data);
	if (!data.propagationStopped()) {
		if (shouldBubble) {
			Window* parentWindow = try_parent();
			// bubbles only when the thread is the same, so the message handlers always run in the expected context
			if (parentWindow && parentWindow->owner() == owner()) {
				return parentWindow->dispatchEvent(data);
			}
		}
	}
	if (!data.defaultPrevented() && !data.is_notification()) {
		UINT original = static_cast<UINT>(data.message);
		data.result = this->default_handler(data.hwnd, original, data.wParam, data.lParam);
	}
	return data.result;
}

void Window::dispatchEventForWindow(EventData& data) {
	auto it = __message_router.find(data.message);
	if (it == __message_router.end()) return;
	decltype(it->second) handlers = it->second;
	for (auto& handler : handlers) {
		try {
			if (handler) handler(data);
			else if (get_global_option(Option_DebugMode)) {
				string what = "[w32oop::ui::Window] [WARN]  Invalid event handler function in event handler,"
					" message=" + to_string(data.message) + ", this=" + 
					to_string((ULONGLONG)(void*)this) + "\n";
				OutputDebugStringA(what.c_str());
				if (MyIsDebuggerPresent2()) DebugBreak();
			}
			if (data.immediatePropagationStopped()) break;
		}
		catch (std::exception& e) {
			if (get_global_option(Option_DebugMode)) {
				string what = "[w32oop::ui::Window] [ERROR] Unexpected exception in event handler: ";
				what += e.what();
				what += "\n";
				OutputDebugStringA(what.c_str());
				if (MyIsDebuggerPresent2()) DebugBreak();
			}
			throw;
		}
	}
	if (data.message > 0xFFFFFFFF) {
		data.preventDefault(); // 这不是 Microsoft Windows 的消息，不应该给默认处理器处理
	}
}

Window::~Window() {
	if (setup_info) setup_info = nullptr;
	try {
		if (hwnd) _internal_destroy();
	}
	catch (...) {
		std::terminate();
	}
}

int Window::run() {
	return run(NULL);
}
int Window::run(Window* dialog) {
	MSG msg{}; auto lpMsg = &msg;
	HotKeyProcInternal* myproc_data = nullptr;
	bool useGlobalHook = false;
	WindowRAIIHelper _1([&] {
		if (myproc_data) delete myproc_data;
		if (useGlobalHook) --hotkey_global_count;
	});
	internal::WindowHotkeyHooker hooker;
	
	try {
		volatile bool dialogHandling = !get_global_option(Option_DisableDialogWindowHandling);
		volatile bool acceleratorHandling = !get_global_option(Option_DisableAcceleratorHandling);

		// 设置hook
		if (get_global_option(Option_EnableHotkey) || get_global_option(Option_EnableGlobalHotkey)) do {
			DWORD dwThreadId = (get_global_option(Option_EnableGlobalHotkey) ? 0 : GetCurrentThreadId());
			int idHook = (get_global_option(Option_EnableGlobalHotkey) ? WH_KEYBOARD_LL : WH_KEYBOARD);
			MyHookProc proc = (get_global_option(Option_EnableGlobalHotkey) ? keyboard_proc_LL : keyboard_proc);
			if (proc == keyboard_proc_LL && hotkey_global_count > 0) {
				// 全局热键应该在主线程中进行，否则某个线程结束后对应的全局钩子被移除
				// 那就乱套了
				break;
			}
			if (proc == keyboard_proc_LL) {
				++hotkey_global_count;
				useGlobalHook = true;
			}
			myproc_data = new HotKeyProcInternal();
			hooker.user = (long long)myproc_data;
			hooker.proc = proc;
			hooker.set(idHook, dwThreadId, NULL);
			myproc_data->hHook = hooker.getHook(); // 遗留设计。有时间再清理
			myproc_data->thread_id = GetCurrentThreadId();
		} while (0);

		HWND hRootWnd = NULL;
		bool bUseDlg = (dialog != NULL);
		BOOL error = 0;
		while (1) {
			if (bUseDlg) {
				if (!dialog->is_alive()) break;
			}
			error = GetMessageW(lpMsg, nullptr, 0, 0);
			if (error == (BOOL)-1) return GetLastError();
			if (!error) break;
			if (dialogHandling || acceleratorHandling) {
				hRootWnd = GetAncestor(lpMsg->hwnd, GA_ROOT);
				if (hRootWnd == NULL) hRootWnd = lpMsg->hwnd;
			}
			if (acceleratorHandling && (
				lpMsg->message == WM_KEYDOWN || lpMsg->message == WM_SYSKEYDOWN
			)) {
				HACCEL acceleratorTable = nullptr;
				{
					SRWLockGuard gg(&managed_lock, SRWLockGuard::Shared);
					auto it = managed.find(hRootWnd);
					if (it != managed.end() && it->second) {
						acceleratorTable = it->second->_accelerator_table;
					}
				}
				if (acceleratorTable) if (TranslateAcceleratorW(hRootWnd, acceleratorTable, lpMsg)) {
					continue;
				}
			}
			if (dialogHandling) {
				if (IsDialogMessageW(hRootWnd, lpMsg)) continue;
			}
			// normal message handling
			TranslateMessage(lpMsg);
			DispatchMessageW(lpMsg);
		}
		int returnValue = static_cast<int>(lpMsg->wParam);
		return returnValue;
	}
	catch (const std::exception&) {
		throw;
	}
}

LRESULT __stdcall Window::handlekb(
	int vk, bool ctrl, bool alt, bool shift,
	PKBDLLHOOKSTRUCT pkb,
	int code, WPARAM wParam, LPARAM lParam,
	HotKeyProcInternal* user
) {
	for (auto& pair : hotkey_handlers) {
		if (pair.first.ctrl == ctrl && pair.first.shift == shift && pair.first.alt == alt && pair.first.vk == vk) {
			if (pair.first.scope == HotKeyOptions::Windowed) {
				HWND currentWindow = GetForegroundWindow();
				if (currentWindow != pair.first.source->hwnd) continue;
				if (pair.first.source->is_compositioning()) continue;
			}
			if (pair.first.scope == HotKeyOptions::Thread) {
				HWND currentWindow = GetForegroundWindow();
				if (!currentWindow) continue;
				DWORD tid = GetWindowThreadProcessId(currentWindow, NULL);
				if (tid != pair.first.source->owner()) continue;
			}
			if (pair.first.scope == HotKeyOptions::Process) {
				HWND currentWindow = GetForegroundWindow();
				if (!currentWindow) continue;
				DWORD pid = 0;
				GetWindowThreadProcessId(currentWindow, &pid);
				if (pid != GetCurrentProcessId()) continue;
			}
			HotKeyProcData data;
			bool prevented = false;
			data.preventDefault = [&prevented]() { prevented = true; };
			data.wParam = wParam;
			data.lParam = lParam;
			data.pKbdStruct = pkb;
			data.source = pair.first.source;
			pair.second(data);
			if (prevented) return 1;
			return w32oop::system::MyCallNextHookEx(user->hHook, code, wParam, lParam);
		}
	}
	return w32oop::system::MyCallNextHookEx(user->hHook, code, wParam, lParam);
}

LRESULT Window::keyboard_proc(
	int    code,
	WPARAM wParam,
	LPARAM lParam,
	long long userdata
) {
	HotKeyProcInternal* user = reinterpret_cast<HotKeyProcInternal*>(userdata);
	lock_guard lock(hotkey_handlers_mutex);
	// 如果 代码 小于零，挂钩过程必须将消息传递给 w32oop::system::MyCallNextHookEx 函数，
	// 而无需进一步处理，并且应返回 w32oop::system::MyCallNextHookEx 返回的值。
	// https://learn.microsoft.com/zh-cn/windows/win32/winmsg/keyboardproc
	if (code < 0 || ((lParam >> 31) & 1)) {
		return w32oop::system::MyCallNextHookEx(user->hHook, code, wParam, lParam);
	}
	int key = (int)wParam;
	bool
		ctrl = GetAsyncKeyState(VK_CONTROL) & 0x8000,
		shift = GetAsyncKeyState(VK_SHIFT) & 0x8000,
		alt = ((lParam & (static_cast<long long>(1) << 29)) != 0);
	return handlekb(key, ctrl, alt, shift, 0, code, wParam, lParam, user);
}

LRESULT Window::keyboard_proc_LL(
	int    code,
	WPARAM wParam,
	LPARAM lParam,
	long long userdata
) {
	HotKeyProcInternal* user = reinterpret_cast<HotKeyProcInternal*>(userdata);
	lock_guard lock(hotkey_handlers_mutex);
	PKBDLLHOOKSTRUCT p = reinterpret_cast<PKBDLLHOOKSTRUCT>(lParam);
	if ((code != HC_ACTION) || (wParam != WM_KEYDOWN && wParam != WM_SYSKEYDOWN) || (!p)) {
		return w32oop::system::MyCallNextHookEx(user->hHook, code, wParam, lParam);
	}
	int vk = p->vkCode;
	bool 
		ctrl = GetAsyncKeyState(VK_CONTROL) & 0x8000,
		shift = GetAsyncKeyState(VK_SHIFT) & 0x8000,
		alt = GetAsyncKeyState(VK_MENU) & 0x8000;
	return handlekb(vk, ctrl, alt, shift, p, code, wParam, lParam, user);
}

void Window::onCreated() {}
void Window::onDestroy() {}

void Window::m_onCreated() {
	// 这个由于需要修改返回值不能塞到InternalWndProc
	addEventListener(0x02E0, [this](EventData& ev) { // WM_DPICHANGED
		if (!is_framework_dpi_virtualization_allowed()) return;
		std::vector<HWND> children;
		// 如果不是 PMv2 ，子控件会收不到 02E2 导致布局错误，需要手动通知子控件
		// (但仅用于 framework DPI 处理，如果不是 PMv2 不应该发送假的系统消息)
		if (compatibility::are_dpi_awareness_contexts_equal(
			compatibility::get_dpi_awareness_context(hwnd), DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE))
			children = GetAllChildWindows(hwnd);
		if (!children.empty()) for (auto& i : children) SendMessageW(i, WM_W32OOP_RESERVED_MESSAGE, 0x02E2, 0);
		update_dpi_scale_factor((float)HIWORD(ev.wParam) / 96.0f, false);
		update_font();
		// 顶层窗口按系统建议的矩形调整物理尺寸，保持逻辑尺寸不变。
		const RECT* suggested = reinterpret_cast<const RECT*>(ev.lParam);
		RECT temp{};
		if (suggested && util::memory::MemoryChecker().read(suggested, &temp)) {
			SetWindowPos(hwnd, nullptr, temp.left, temp.top,
				temp.right - temp.left, temp.bottom - temp.top,
				SWP_NOZORDER | SWP_NOACTIVATE);
		}
		post(WM_W32OOP_RESERVED_MESSAGE, WM_SIZE); // relayout
		ev.returnValue(0);
	});
}

LRESULT Window::destroy_handler_internal(WPARAM wParam, LPARAM lParam) {
	_MyLayoutManager = nullptr;
	// cleanups
	onDestroy();
	if (is_main_window) {
		// 确保正确退出
		PostQuitMessage(0);
	}
	auto result = default_handler(hwnd, WM_DESTROY, wParam, lParam);
	// 必须清理钩子
	remove_all_hot_key_on_window();
	return result;
}

LRESULT Window::destroy_handler_last_internal(WPARAM wParam, LPARAM lParam) {
	auto result = default_handler(hwnd, WM_NCDESTROY, wParam, lParam);
	// 清理 managed
	{
		SRWLockGuard gg(&managed_lock, SRWLockGuard::Exclusive);
		managed.erase(hwnd);
	}
	// 检查
	if (get_global_option(Option_QuitWhenWindowAllClosed)) {
		bool should_quit = true;
		SRWLockGuard gg(&managed_lock, SRWLockGuard::Shared);
		for (auto& i : managed) {
			if (i.second->owner() == GetCurrentThreadId() && i.second->is_alive()) {
				should_quit = false;
				break;
			}
		}
		// 当前线程的所有窗口都已经关闭
		if (should_quit) PostQuitMessage(0);
	}
	return result;
}


void Window::addEventListener(msg_t msg, function<void(EventData&)> handler) {
	if (GetCurrentThreadId() != owner()) {
		throw window_dangerous_thread_operation_exception(
			"Not allowed to change event handlers outside the owner thread!");
	}
	if (msg == WM_W32OOP_RESERVED_MESSAGE) {
		if (get_global_option(Option_DebugMode)) {
			OutputDebugStringW((L"[w32oop::ui::Window]: We've noticed that you are attempting to add event"
				L" listener for message " + to_wstring(WM_W32OOP_RESERVED_MESSAGE) + L", which is reserved"
				L" by the framework. Please try to avoid using it. If you extremely need it, you can also "
				L"edit the value of WM_W32OOP_RESERVED_MESSAGE (but usually avoid doing that). Otherwise, "
				L"you need to update your application code to not use this value."
			).c_str());
		}
		throw window_message_is_reserved_exception();
	}
	auto it = __message_router.try_emplace(msg).first;
	it->second.emplace_back(std::move(handler));
}

void Window::removeEventListener(msg_t msg) {
	if (GetCurrentThreadId() != owner()) {
		throw window_dangerous_thread_operation_exception(
			"Not allowed to change event handlers outside the owner thread!");
	}
	__message_router.erase(msg);
}

void Window::removeEventListener(msg_t msg, function<void(EventData&)> handler) {
	if (GetCurrentThreadId() != owner()) {
		throw window_dangerous_thread_operation_exception(
			"Not allowed to change event handlers outside the owner thread!");
	}
	auto mapIt = __message_router.find(msg);
	if (mapIt == __message_router.end()) return;
	auto& handlers = mapIt->second;
	// 查找匹配的 handler
	auto it = std::find_if(handlers.begin(), handlers.end(),
		[&handler](const std::function<void(EventData&)>& func) {
			// 比较两个 std::function 是否指向相同的可调用对象
			return func.target_type() == handler.target_type() &&
				func.target<void(EventData&)>() == handler.target<void(EventData&)>();
		});
	if (it == handlers.end()) return; // 没找到
	if (handlers.size() == 1) {
		__message_router.erase(mapIt);
		return;
	}
	// 如果有多个处理器，移除指定的处理器
	handlers.erase(it);
}


bool Window::hotkey_handler_contains(
	bool ctrl, bool shift, bool alt, int vk_code,
	HotKeyOptions::Scope scope, Window* source
) {
	lock_guard lock(hotkey_handlers_mutex);
	for (auto& pair : hotkey_handlers) {
		auto& item = pair.first;
		if (item.ctrl == ctrl && item.alt == alt && item.shift == shift &&
			item.vk == vk_code && item.scope == scope) {
			if (scope != HotKeyOptions::Scope::Windowed) return true;
			if (item.source == source) return true;
		}
	}
	return false;
}

void Window::register_hot_key(
	bool ctrl, bool alt, bool shift, int vk_code,
	function<void(HotKeyProcData&)> callback, HotKeyOptions::Scope scope
) {
	if (!get_global_option(Option_EnableHotkey))
		set_global_option(Option_EnableHotkey, true);
	if (scope == HotKeyOptions::Scope::System || scope == HotKeyOptions::Scope::Process) {
		if (!get_global_option(Option_EnableGlobalHotkey))
			set_global_option(Option_EnableGlobalHotkey, true);
	}

	HotKeyOptions options;
	options.ctrl = ctrl;
	options.alt = alt;
	options.shift = shift;
	options.vk = vk_code;
	options.scope = scope;
	options.source = this;

	lock_guard lock(hotkey_handlers_mutex);
	if (hotkey_handler_contains(ctrl, alt, shift, vk_code, scope, this)) {
		throw window_hotkey_duplication_exception();
	}
	hotkey_handlers.insert(make_pair(options, callback));
}

void Window::remove_hot_key(
	bool ctrl, bool alt, bool shift, int vk_code,
	HotKeyOptions::Scope scope, Window* source
) {
	lock_guard lock(hotkey_handlers_mutex);
	if (!hotkey_handler_contains(ctrl, alt, shift, vk_code, scope)) {
		return;
	}
	for (auto& pair : hotkey_handlers) {
		if (pair.first.ctrl == ctrl && pair.first.alt == alt && pair.first.shift == shift &&
			pair.first.vk == vk_code && pair.first.scope == scope &&
			(source ? (pair.first.source == source) : true)) {
			hotkey_handlers.erase(pair.first);
			break;
		}
	}
}

void Window::remove_all_hot_key_on_window() {
	lock_guard lock(hotkey_handlers_mutex);
	auto it = hotkey_handlers.begin();
	while (it != hotkey_handlers.end()) {
		if (it->first.source == this) {
			// 安全地移除元素并获取下一个有效的迭代器
			it = hotkey_handlers.erase(it);
		}
		else {
			++it;
		}
	}
}

void Window::remove_all_hot_key_global() {
	lock_guard lock(hotkey_handlers_mutex);
	// 直接清空
	hotkey_handlers.clear();
}


void Window::alert(std::wstring content, std::optional<std::wstring> title, PCWSTR icon) {
	validate_hwnd();
	validate_thread();
	std::wstring myTitle = title.value_or(text());
	dialog::alert(hwnd, content, myTitle, icon);
}

bool Window::confirm(std::wstring content, std::optional<std::wstring> title,
	std::optional<std::wstring> instruction, PCWSTR icon) {
	validate_hwnd();
	validate_thread();
	std::wstring myTitle = title.value_or(text());
	return dialog::confirm(hwnd, content, myTitle, instruction.value_or(L""s), icon);
}

std::optional<std::wstring> Window::prompt(std::wstring promptText, std::wstring defaultValue, std::wstring title) {
	validate_hwnd();
	validate_thread();
	return dialog::prompt(hwnd, promptText, defaultValue, title);
}




#pragma warning(pop)
