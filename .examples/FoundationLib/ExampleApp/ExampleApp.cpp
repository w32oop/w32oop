#include "../../../w32use.hpp"
#include "examples_registry.hpp"
#include <TlHelp32.h>

#pragma comment(linker,"\"/manifestdependency:type='win32' \
name='Microsoft.Windows.Common-Controls' version='6.0.0.0' \
processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

#pragma comment(lib, "comctl32.lib") 

using namespace std;

class MainWindowClass : public Window {
public:
	MainWindowClass() : Window(L"w32oop Foundation Libraries Example", 640, 480, 0, 0, WS_OVERLAPPEDWINDOW) {}
private:
	ListBox ChooseExample;
	shared_ptr<Window> lpExample;
	void onCreated() override {
		auto tips = make_shared<StaticEx>(hwnd, L"Please select one of the examples from the list left.", 
			1, 1, 0, 0, StaticEx::STYLE | SS_CENTER | SS_CENTERIMAGE);
		tips->create();
		tips->backgroundColor(RgbColor("#fff"));
		lpExample = tips;
		
		ChooseExample.set_parent(this);
		ChooseExample.create(L"", 1, 1);
		ChooseExample.onChange([this](EventData&) {
			lpExample = nullptr;
			auto sel = ChooseExample.getCurrentSelection();
			if (sel < 0 || sel >= Examples.size()) {
				return;
			}
			lpExample = Examples.at(sel).second(hwnd);
			if (lpExample) {
				lpExample->create();
				lpExample->add_style(WS_BORDER);
				lpExample->add_style_ex(WS_EX_CONTROLPARENT);
				lpExample->show();
			}
			doLayout();
		});
		for (auto& i : Examples) ChooseExample.addItem(i.first);
	}
protected:
	void doLayout() {
		RECT rc = client_rect();
		constexpr LONG LeftWidth = 120;
		if (ChooseExample) ChooseExample.resize(10, 10, LeftWidth, rc.bottom - rc.top - 20);
		if (lpExample) lpExample->resize(LeftWidth + 20, 10, rc.right - rc.left - LeftWidth - 20 - 10, rc.bottom - rc.top - 20);
	}
	virtual void setup_event_handlers() override {
		WINDOW_add_handler(WM_SIZE, [this](EventData&) { doLayout(); });
	}
};

static DWORD GetParentIdentifier(DWORD Identifier) {
	if (Identifier == 0) {
		return 0;
	}

	DWORD dwParentId = 0;

	HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
	if (hSnapshot == INVALID_HANDLE_VALUE) {
		return 0;
	}

	PROCESSENTRY32W pe = {};
	pe.dwSize = sizeof(pe);
	if (Process32FirstW(hSnapshot, &pe)) {
		do {
			if (pe.th32ProcessID == Identifier) {
				dwParentId = pe.th32ParentProcessID;
				break;
			}
		} while (Process32NextW(hSnapshot, &pe));
	}

	CloseHandle(hSnapshot);
	return dwParentId;
}

static void BlockSubprocess() {
	HMODULE k32 = GetModuleHandleW(L"kernel32.dll");
	if (!k32) { RaiseFailFastException(0, 0, 1); abort(); }
	PROCESS_MITIGATION_CHILD_PROCESS_POLICY f{};
	f.NoChildProcessCreation = 1;
	auto SetProcessMitigationPolicy = reinterpret_cast<decltype(&::SetProcessMitigationPolicy)>(GetProcAddress(k32, "SetProcessMitigationPolicy"));
	SetProcessMitigationPolicy(ProcessChildProcessPolicy, &f, sizeof f);
}

int WINAPI wWinMain(
	_In_ HINSTANCE hInstance,
	_In_opt_ HINSTANCE hPrevInstance,
	_In_ PWSTR pCmdLine,
	_In_ int nCmdShow)
{
	UNREFERENCED_PARAMETER(hInstance);
	UNREFERENCED_PARAMETER(hPrevInstance);
	
	Window::set_global_option(Window::Option_DebugMode, 1);

	std::wstring action = pCmdLine;

	if (action == L"/daemon") {
		w32ProcessHandle hProcess = OpenProcess(SYNCHRONIZE, FALSE, GetParentIdentifier(GetCurrentProcessId()));
		if (!hProcess.is_valid()) return GetLastError();
		DWORD code = 0;
		WaitForSingleObject(hProcess, INFINITE);
		GetExitCodeProcess(hProcess, &code);
		return (int)code;
	}

	if (!action.empty()) try {
		auto options = w32oop::util::str::operations::toSplit(action, L",");
		if (options.size() < size_t(Window::Option_Count - 1)) throw std::exception("Bad param");
		for (Window::GlobalOptions i = Window::Option_Unknown; i < Window::Option_Count; i = Window::GlobalOptions(i + 1)) {
			if (!i) continue;
			Window::set_global_option(i, std::stoll(options.at(size_t(i) - 1)));
		}
	}
	catch (std::exception& exc) {
		dialog::TaskDialog().title(L"Error").instruction(L"Invalid startup command line detected")
			.content(w32oop::util::str::converts::str_wstr(typeid(exc).name() + "\n"s + exc.what()))
			.icon(dialog::TaskDialog::Icon::Error).common_buttons(TDCBF_CANCEL_BUTTON).show();
		return ERROR_INVALID_PARAMETER;
	}

	w32ProcessHandle hDaemon = ([]() -> HANDLE {
		STARTUPINFOW si{}; PROCESS_INFORMATION pi{};
		auto app = make_unique<WCHAR[]>(32768);
		if (!GetModuleFileNameW(NULL, app.get(), 32768)) return NULL;
		WCHAR cmd[] = L"_ /daemon";
		if (!CreateProcessW(app.get(), cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
			return NULL;
		}
		CloseHandle(pi.hThread);
		return pi.hProcess;
	})();
	BlockSubprocess();
	if (!hDaemon) {
		ErrorChecker err;
		dialog::alert(NULL, err.message(), L"Cannot Create Process", TD_ERROR_ICON);
		return (int)err.get();
	}

	if (Window::get_global_option(Window::Option_DisableFrameworkDpiVirtualization)) {
		HMODULE u32 = GetModuleHandleW(L"user32.dll");
		if (u32) {
			auto pf = (decltype(&SetThreadDpiAwarenessContext))GetProcAddress(u32, "SetThreadDpiAwarenessContext");
			if (pf) if (!pf(DPI_AWARENESS_CONTEXT_UNAWARE)) {
				dialog::alert(NULL, L"Cannot set awareness context", L"Error", TD_ERROR_ICON);
			}
		}
	}

	INITCOMMONCONTROLSEX icce{};
	icce.dwSize = sizeof(icce);
	icce.dwICC = ICC_ALL_CLASSES;
	InitCommonControlsEx(&icce);

	start:
	MainWindowClass window;
	window.create();
	window.set_main_window();
	window.center();
	window.show(nCmdShow);
	int result = 0;
	loop_start:
	do { result = window.run(); } while (result == 0x1001);
	if (result == 0x1002) {
		window.set_main_window(false);
		goto start;
	}
	if (result == 0x1003) {
		wstring options;
		for (Window::GlobalOptions i = Window::Option_Unknown; i < Window::Option_Count; i = Window::GlobalOptions(i + 1)) {
			if (!i) continue;
			options += to_wstring(Window::get_global_option(i));
			options.push_back(L',');
		}
		options.pop_back();

		STARTUPINFOEXW si{}; PROCESS_INFORMATION pi{};
		std::unique_ptr<uint8_t[]> attributeList;
		DWORD flags = CREATE_SUSPENDED | EXTENDED_STARTUPINFO_PRESENT;
		SIZE_T need{};
		HANDLE temp = hDaemon;
		InitializeProcThreadAttributeList(0, 1, 0, &need);
		if (need && need < 32768) {
			attributeList = make_unique<uint8_t[]>(need);
			if (InitializeProcThreadAttributeList((PPROC_THREAD_ATTRIBUTE_LIST)attributeList.get(),
				1, 0, &need)) {
				UpdateProcThreadAttribute(
					(PPROC_THREAD_ATTRIBUTE_LIST)attributeList.get(), 0,
					PROC_THREAD_ATTRIBUTE_PARENT_PROCESS,
					&temp,
					sizeof(HANDLE),
					NULL, NULL
				);
			}
		}
		si.StartupInfo.cb = sizeof(si);
		si.lpAttributeList = PPROC_THREAD_ATTRIBUTE_LIST(attributeList ? attributeList.get() : nullptr);
		auto app = make_unique<WCHAR[]>(32768);
		if (!GetModuleFileNameW(NULL, app.get(), 32768)) return NULL;
		wstring cmd = L"_ " + options;
		if (!CreateProcessW(app.get(), cmd.data(), NULL, NULL, FALSE, flags, NULL, NULL, &si.StartupInfo, &pi)) {
			dialog::alert(NULL, ErrorChecker().message(), L"Cannot Create Process", TD_ERROR_ICON);
		}
		else {
			ResumeThread(pi.hThread);
			CloseHandle(pi.hThread);
			CloseHandle(pi.hProcess);
		}
		goto loop_start;
	}
	return result;
}
