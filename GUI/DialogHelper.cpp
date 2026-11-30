#include "DialogHelper.hpp"
#include "FoundationLib.hpp"

#pragma comment(linker,"\"/manifestdependency:type='win32' \
name='Microsoft.Windows.Common-Controls' version='6.0.0.0' \
processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#pragma comment(lib, "ComCtl32.lib")

HRESULT w32oop::ui::dialog::TaskDialog::StaticCallback(
	_In_ HWND hwnd, _In_ UINT msg,
	_In_ WPARAM wParam, _In_ LPARAM lParam,
	_In_ LONG_PTR lpRefData
) {
	auto lpThis = (w32oop::ui::dialog::TaskDialog*)lpRefData;
	// TODO: call user callbacks
	UNREFERENCED_PARAMETER(hwnd);
	UNREFERENCED_PARAMETER(msg);
	UNREFERENCED_PARAMETER(wParam);
	UNREFERENCED_PARAMETER(lParam);
	UNREFERENCED_PARAMETER(lpThis);
	return S_OK;
}

w32oop::ui::dialog::TaskDialog& w32oop::ui::dialog::TaskDialog::icon(Icon icon) {
	use_hicon_main(false);
	config.hMainIcon = NULL;
	switch (icon) {
	case Icon::Error:
		config.pszMainIcon = TD_ERROR_ICON;
		break;
	case Icon::Warning:
		config.pszMainIcon = TD_WARNING_ICON;
		break;
	case Icon::Information:
		config.pszMainIcon = TD_INFORMATION_ICON;
		break;
	case Icon::Shield:
		config.pszMainIcon = TD_SHIELD_ICON;
		break;
	case Icon::Question:
		config.pszMainIcon = IDI_QUESTION;
		break;
	default:
		config.pszMainIcon = NULL;
	}
	return *this;
}

bool w32oop::ui::dialog::TaskDialog::show() {
	config.cbSize = sizeof(config);
	// texts
	config.pszWindowTitle = strConfig.title.c_str();
	config.pszContent = strConfig.content.c_str();
	if (!strConfig.mainInstruction.empty()) config.pszMainInstruction = strConfig.mainInstruction.c_str();
	if (!strConfig.footer.empty()) config.pszFooter = strConfig.footer.c_str();
	if (!strConfig.checkbox.empty()) config.pszVerificationText = strConfig.checkbox.c_str();
	// buttons
	config.nDefaultButton = DefaultButton;
	config.nDefaultRadioButton = DefaultRadioButton;
	config.cButtons = (UINT)buttons.size();
	config.cRadioButtons = (UINT)radio_buttons.size();
	std::vector<TASKDIALOG_BUTTON> MyButtons, MyButtons2;
	for (auto& i : buttons)
		MyButtons.push_back(TASKDIALOG_BUTTON{ .nButtonID = i.id,.pszButtonText = i.text.c_str() });
	for (auto& i : radio_buttons)
		MyButtons2.push_back(TASKDIALOG_BUTTON{ .nButtonID = i.id,.pszButtonText = i.text.c_str() });
	config.pButtons = MyButtons.data();
	config.pRadioButtons = MyButtons2.data();
	// callbacks
	config.pfCallback = StaticCallback;
	config.lpCallbackData = (LONG_PTR)this;
	// show
	auto res = TaskDialogIndirect(&config, &nButton_, &nRadioButton_, &checked_);
	if (res == S_OK) return true;
	SetLastError(res);
	return false;
}


// --------


void w32oop::ui::dialog::alert(HWND hwnd, std::wstring content, std::wstring title, PCWSTR icon) {
	dialog::TaskDialog dlg;
	dlg.owner(hwnd).content(content).title(title).icon(icon).closable(true).show();
}

bool w32oop::ui::dialog::confirm(HWND hwnd, std::wstring content, std::wstring title, std::wstring instruction, PCWSTR icon) {
	dialog::TaskDialog dlg;
	dlg.owner(hwnd).content(content).title(title).instruction(instruction).icon(icon)
		.common_buttons(TDCBF_YES_BUTTON | TDCBF_NO_BUTTON).closable(true).show();
	return dlg.nButton() == IDYES;
}

std::optional<std::wstring> w32oop::ui::dialog::prompt(
	HWND hwnd, std::wstring promptText, std::wstring defaultValue, std::wstring title
) {
	w32oop::ui::foundation::InputDialog dlg(hwnd, title);
	return dlg.getInput<std::wstring>(promptText, defaultValue);
}


