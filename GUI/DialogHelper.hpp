#pragma once
/*
MIT License, Copyright (c) 2025 @chcs1013
Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the “Software”), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:
The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.
THE SOFTWARE IS PROVIDED “AS IS”, WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
*/
#ifndef __cplusplus
#error "Must be included in C++"
#endif

#include "./def.hpp"


namespace w32oop::ui::dialog {
	class TaskDialog final : public w32GUIObject {
	protected:
		TASKDIALOGCONFIG config{
			.dwFlags = TDF_POSITION_RELATIVE_TO_WINDOW,
		};
		struct {
			std::wstring
				title, mainInstruction, content, footer, checkbox;
			// TODO: add more texts
		} strConfig;
		int nButton_ = 0;
		int nRadioButton_ = 0;
		BOOL checked_ = FALSE;

	public:
		struct Button {
			int id;
			std::wstring text;
		};

	protected:
		std::vector<Button> buttons;
		int DefaultButton = 0;
		std::vector<Button> radio_buttons;
		int DefaultRadioButton = 0;

	public:
		TaskDialog() {}
		TaskDialog(std::wstring Title, std::wstring Instruction, std::wstring Content, TASKDIALOG_COMMON_BUTTON_FLAGS dwCommonButtons, PCWSTR Icon) {
			title(Title).instruction(Instruction).content(Content).common_buttons(dwCommonButtons).icon(Icon);
		}
		TaskDialog(HWND hWnd, HINSTANCE Instance, std::wstring Title, std::wstring Instruction, std::wstring Content, TASKDIALOG_COMMON_BUTTON_FLAGS dwCommonButtons, PCWSTR Icon) {
			owner(hWnd).instance(Instance).title(Title).instruction(Instruction).content(Content).common_buttons(dwCommonButtons).icon(Icon);
		}

	public:
		inline const TASKDIALOGCONFIG& getConfig() const {
			return config;
		}
		
#pragma region Magic func area

#pragma region Magic macros

#define DECLARE_FIELD_SETTER_EX(func_name, param_type, field_name, post_process) \
		inline TaskDialog& func_name(param_type value) { \
			config.field_name = post_process; \
			return *this; \
		}

#define DECLARE_FIELD_SETTER(func_name, param_type, field_name) \
		DECLARE_FIELD_SETTER_EX(func_name, param_type, field_name, value)

#define DECLARE_SETTER(func_name, param_type, field_name) \
		inline TaskDialog& func_name(param_type value) { \
			field_name = value; \
			return *this; \
		}

#define DECLARE_BOOL_FLAG(func_name, flag_value) \
		inline TaskDialog& func_name(bool value) { \
			if (value) config.dwFlags |= flag_value; else config.dwFlags &= ~flag_value; \
			return *this; \
		}

#pragma endregion

		DECLARE_BOOL_FLAG(use_hicon_main, TDF_USE_HICON_MAIN);
		DECLARE_BOOL_FLAG(use_hicon_footer, TDF_USE_HICON_FOOTER);

		DECLARE_FIELD_SETTER(instance, HINSTANCE, hInstance);
		DECLARE_FIELD_SETTER_EX(owner, HWND, hwndParent, GetAncestor(value, GA_ROOT));
		DECLARE_FIELD_SETTER(common_buttons, DWORD, dwCommonButtons);
		DECLARE_FIELD_SETTER(override_flags, DWORD, dwFlags);

		DECLARE_BOOL_FLAG(closable, TDF_ALLOW_DIALOG_CANCELLATION);
		DECLARE_BOOL_FLAG(closeable, TDF_ALLOW_DIALOG_CANCELLATION);
		DECLARE_BOOL_FLAG(default_checked, TDF_VERIFICATION_FLAG_CHECKED);
		DECLARE_BOOL_FLAG(default_expanded, TDF_EXPANDED_BY_DEFAULT);

		DECLARE_SETTER(title, std::wstring, strConfig.title);
		DECLARE_SETTER(instruction, std::wstring, strConfig.mainInstruction);
		DECLARE_SETTER(content, std::wstring, strConfig.content);
		DECLARE_SETTER(footer, std::wstring, strConfig.footer);
		DECLARE_SETTER(checkbox_text, std::wstring, strConfig.checkbox);

		DECLARE_SETTER(default_button, int, DefaultButton);
		DECLARE_SETTER(default_radio_button, int, DefaultRadioButton);

		DECLARE_SETTER(set_buttons, decltype(buttons), buttons);
		DECLARE_SETTER(set_radio_buttons, decltype(buttons), radio_buttons);

#undef DECLARE_BOOL_FLAG
#undef DECLARE_SETTER
#undef DECLARE_FIELD_SETTER
#undef DECLARE_FIELD_SETTER_EX
#pragma endregion

		inline TaskDialog& add_button(Button button) {
			buttons.push_back(button); return *this;
		}
		inline TaskDialog& add_radio_button(Button button) {
			radio_buttons.push_back(button); return *this;
		}

#pragma region Icons
		enum class Icon {
			Error,
			Warning,
			Information,
			Question,
			Shield,
		};

		// You can use the system defined values like IDI_APPLICATION, but if you
		// do so, you make sure the `instance` is nullptr, otherwise it will attempt
		// to seek the resource from your app and then fail
		TaskDialog& icon(PCWSTR value) {
			// psz和h是个union，千万不要设置另外一个为NULL
			config.pszMainIcon = value; use_hicon_main(false); return *this;
		};
		TaskDialog& footer_icon(PCWSTR value) {
			config.pszFooterIcon = value; use_hicon_footer(false); return *this;
		};
		TaskDialog& icon(Icon icon);
#pragma endregion

	protected:
		// internal callbacks
		static HRESULT CALLBACK StaticCallback(
			_In_ HWND hwnd, _In_ UINT msg,
			_In_ WPARAM wParam, _In_ LPARAM lParam,
			_In_ LONG_PTR lpRefData
		);

		// TODO: add event callbacks

	public:
		// show, returns false if failed. GetLastError to check the failure reason
		bool show();
		// this is more convenient because you can directly get result, but it will throw if fail, be caution
		inline TaskDialog& showWithResult() {
			if (!show()) throw exceptions::task_dialog_creation_failure_exception();
			return *this;
		}

	public:
		// results
		inline int nButton() const { return nButton_; }
		inline int nRadioButton() const { return nRadioButton_; }
		inline bool checked() const { return checked_; }
	};

	// very thin wrapper to show dialogs
	// if you need more customization you can directly use dialog::TaskDialog or foundation::InputDialog
	void alert(HWND hwnd, std::wstring content, std::wstring title = L"", PCWSTR icon = TD_INFORMATION_ICON);
	bool confirm(HWND hwnd, std::wstring content, std::wstring title = L"", std::wstring instruction = L"", PCWSTR icon = IDI_QUESTION);
	std::optional<std::wstring> prompt(HWND hwnd, std::wstring promptText, std::wstring defaultValue = L"", std::wstring title = L"Input");

}


