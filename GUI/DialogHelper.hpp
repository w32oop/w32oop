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
#include "../Concurrency/EventObject.hpp"


namespace w32oop::ui::dialog::internal {
	struct TaskDialog_StrConfigContainer {
		std::wstring
			title, mainInstruction, content, footer, checkbox,
			expandBtnText, collapseBtnText, extraContent;
	};
	// This contains data and configurations, which can be copied safely
	class TaskDialogConfigurationCentral : public w32GUIObject {
	protected:
		// only call this when copying config from other
		virtual void applyInternalFix() {
			// clear these flags that were introduced by some other things
			// why we dont do this in constructor: if we do that, compiler will NOT
			// help us copy members, causing long and fat codes
			config.dwFlags &= ~TDF_ENABLE_HYPERLINKS;
		}

	protected:
		TASKDIALOGCONFIG config{
			.dwFlags = TDF_POSITION_RELATIVE_TO_WINDOW,
		};
		TaskDialog_StrConfigContainer strConfig;
		ULONGLONG timeout_ = 0;

	public:
		struct Button {
			int id; // should not change after creation!
			std::wstring text;
			struct ButtonAttributes {
				bool disabled = false; // set to true to completely disable. If you dynamically changed this, please updateButtonState
				bool elevation_icon = false; // this is just a ui style; we never use this to enable or disable button
				bool checkbox_required = false;
				bool checkbox_require_not_checked = false; // set both required and require not checked will be ignored
				int require_radio_button_id = 0;
			} attributes;
		};

		enum class Icon {
			Error,
			Warning,
			Information,
			Question,
			Shield,
		};

	protected:
		std::vector<Button> buttons;
		int DefaultButton = 0;
		std::vector<Button> radio_buttons;
		int DefaultRadioButton = 0;

	public:
		virtual void resetConfig() {
			*this = {};
		}
	};
	// This class is for internal use only!!
	class TaskDialogExtRuntimeData {
	public:
		struct ProgressBarOptions {
			int  min = 0;   // Caution: although they seems like int (for convinence) they can contain up to WORD
			int  max = 100; // Caution: although they seems like int (for convinence) they can contain up to WORD
			int  pos = 0;
			int  state = PBST_NORMAL;
			bool indeterminate = false;
			UINT indeterminate_speed = 0;
		};
		struct ProgressBarOptionsEx : public ProgressBarOptions {
		public:
			ProgressBarOptionsEx() = default;
			ProgressBarOptionsEx(const ProgressBarOptions& base)
				: ProgressBarOptions(base) {
			}
			ProgressBarOptionsEx(ProgressBarOptions&& base) noexcept
				: ProgressBarOptions(std::move(base)) {
			}
			ProgressBarOptionsEx(const ProgressBarOptionsEx&) = default;
			ProgressBarOptionsEx(ProgressBarOptionsEx&&) noexcept = default;
			ProgressBarOptionsEx& operator=(const ProgressBarOptions& other) {
				ProgressBarOptions::operator=(other);
				return *this;
			}
			ProgressBarOptionsEx& operator=(ProgressBarOptions&& other) noexcept {
				ProgressBarOptions::operator=(std::move(other));
				return *this;
			}
			ProgressBarOptionsEx& operator=(const ProgressBarOptionsEx&) = default;
			ProgressBarOptionsEx& operator=(ProgressBarOptionsEx&&) noexcept = default;

			template <typename... Args>
				requires (sizeof...(Args) > 2) && std::constructible_from<ProgressBarOptions, Args...>
			ProgressBarOptionsEx(Args&&... args) : ProgressBarOptions(std::forward<Args>(args)...) {}

			// custom constructors
			template<bool Indeterminate>
			ProgressBarOptionsEx(std::integral_constant<bool, Indeterminate>) : ProgressBarOptions{ .indeterminate = Indeterminate } {}
			template <typename T> requires std::same_as<std::remove_cvref_t<T>, bool>
			ProgressBarOptionsEx(T&& indeterminate) noexcept : ProgressBarOptions{ .indeterminate = static_cast<bool>(indeterminate) } {}
			ProgressBarOptionsEx(int min, int max) : ProgressBarOptions{ .min = min, .max = max } {}
			ProgressBarOptionsEx(int pos) : ProgressBarOptions{ .pos = pos } {}

		protected:
			void clampPos() {
				int lo = static_cast<int>(min);
				int hi = static_cast<int>(max);
				if (lo > hi) std::swap(lo, hi);
				if (pos < lo)      pos = lo;
				else if (pos > hi) pos = hi;
			}
			void addToPos(long long delta) noexcept {
				long long r = static_cast<long long>(pos) + delta;
				if (r < INT_MIN)      r = INT_MIN;
				else if (r > INT_MAX) r = INT_MAX;
				pos = static_cast<int>(r);
				clampPos();
			}
		public:
			ProgressBarOptionsEx& operator+=(int delta) noexcept {
				addToPos(delta);
				return *this;
			}
			ProgressBarOptionsEx& operator-=(int delta) noexcept {
				addToPos(-static_cast<long long>(delta));
				return *this;
			}
			ProgressBarOptionsEx operator+(int delta) const {
				ProgressBarOptionsEx tmp = *this;
				tmp += delta;
				return tmp;
			}
			ProgressBarOptionsEx operator-(int delta) const {
				ProgressBarOptionsEx tmp = *this;
				tmp -= delta;
				return tmp;
			}
			ProgressBarOptionsEx& operator++() noexcept {
				addToPos(1);
				return *this;
			}
			ProgressBarOptionsEx operator++(int) noexcept {
				ProgressBarOptionsEx old = *this;
				addToPos(1);
				return old;
			}
			ProgressBarOptionsEx& operator--() noexcept {
				addToPos(-1);
				return *this;
			}
			ProgressBarOptionsEx operator--(int) noexcept {
				ProgressBarOptionsEx old = *this;
				addToPos(-1);
				return old;
			}
		};

	protected:
		// This class contains runtime state.
		volatile HWND hwnd = NULL;
		int nButton_ = 0;
		int nRadioButton_ = 0;
		int _temp_checked_radio = 0;
		bool _temp_checked_cb = false;
		bool isClosing = false;
		struct {
			int32_t checkbox = 0; // ignore checkbox callbacks
		} ignoreCallbacksCounter;
		BOOL checked_ = FALSE;
		ULONGLONG _start_time = 0;
		LONG_PTR unique_id = 0;
		ProgressBarOptionsEx _progress_bar;
		LONG _prev_progress_bar_range = 0;
		bool _prev_progress_bar_indet = false;

	protected:
		struct CallbacksContainer {
			std::function<bool(HWND)> created;
			std::function<bool(HWND)> navigated;
			std::function<bool(ULONGLONG)> timer;
			std::function<bool()> help;
			std::function<bool(int)> buttonClicked;
			std::function<bool(bool)> checkboxChecked;
			std::function<bool(int)> radioChecked;
			std::function<bool(bool)> expandorcollapse;
			std::function<bool(std::wstring)> link;
		} callbacks;

	protected:
		struct Runtime {
			TASKDIALOGCONFIG c{};
			struct ButtonsHolder {
				std::vector<TASKDIALOG_BUTTON> MyButtons, MyButtons2;
			} buttons;
			TaskDialog_StrConfigContainer strings;
			void FixPointers();
		};
		struct RuntimeCache {
			Runtime slot1, slot2;
			bool currentSlot = false;
		} RuntimeCache_;

		concurrency::EventObject evtDestroyed;
	};
}

namespace w32oop::ui::dialog {
	class TaskDialog final : public internal::TaskDialogConfigurationCentral, public internal::TaskDialogExtRuntimeData {
	protected:
		void AssocateSelfWithManaged();
		void DetachSelfWithManaged();

	public:
		TaskDialog() {}
		TaskDialog(std::wstring Title, std::wstring Instruction, std::wstring Content, TASKDIALOG_COMMON_BUTTON_FLAGS dwCommonButtons, PCWSTR Icon) {
			title(Title).instruction(Instruction).content(Content).common_buttons(dwCommonButtons).icon(Icon);
		}
		TaskDialog(HWND hWnd, HINSTANCE Instance, std::wstring Title, std::wstring Instruction, std::wstring Content, TASKDIALOG_COMMON_BUTTON_FLAGS dwCommonButtons, PCWSTR Icon) {
			owner(hWnd).instance(Instance).title(Title).instruction(Instruction).content(Content).common_buttons(dwCommonButtons).icon(Icon);
		}

		TaskDialog(const TaskDialog&) = delete;
		TaskDialog& operator=(const TaskDialog&) = delete;
		TaskDialog(TaskDialog&& other) noexcept : internal::TaskDialogConfigurationCentral(std::move(other)), internal::TaskDialogExtRuntimeData(std::move(other)) {
			((internal::TaskDialogExtRuntimeData&&)other) = {};
			if (unique_id) AssocateSelfWithManaged();
		};
		TaskDialog& operator=(TaskDialog&& other) noexcept {
			if (this != &other) {
				if (hwnd) close();
				if (unique_id) DetachSelfWithManaged();
				internal::TaskDialogConfigurationCentral::operator=(std::move(other));
				internal::TaskDialogExtRuntimeData::operator=(std::move(other));
				((internal::TaskDialogExtRuntimeData&&)other) = {}; // so we do not get stack overflow; if directly use `other = {}` then stack will be f**ked
				if (unique_id) AssocateSelfWithManaged();
			}
			return *this;
		};

		TaskDialog(const internal::TaskDialogConfigurationCentral& other) : internal::TaskDialogConfigurationCentral(other) {
			applyInternalFix();
		};
		TaskDialog& operator=(const internal::TaskDialogConfigurationCentral& other) {
			if (this != &other) {
				if (hwnd) close();
				if (unique_id) DetachSelfWithManaged();
				internal::TaskDialogConfigurationCentral::operator=(other);
				applyInternalFix();
			}
			return *this;
		};

	public:
		// For security reasons, event callbacks are not supported to copy. (although it is copiable in fact)
		inline const internal::TaskDialogConfigurationCentral& asConfiguration() const {
			return *this;
		}

		// this is readonly and only provide for READ purpose
		inline const TASKDIALOGCONFIG& getConfig() const {
			return config;
		}

		void resetConfig() override {
			internal::TaskDialogConfigurationCentral::resetConfig();
			nButton_ = nRadioButton_ = 0;
			_temp_checked_radio = 0;
			_temp_checked_cb = FALSE;
			checked_ = FALSE;
			_start_time = 0;
			_progress_bar = ProgressBarOptionsEx{};
			_prev_progress_bar_range = 0;
			_prev_progress_bar_indet = false;
			callbacks = {};
			// runtime should not be reset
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

#define DECLARE_SETTER(func_name, field_name) \
		inline TaskDialog& func_name(decltype(field_name) value) { \
			field_name = value; \
			return *this; \
		}

#define DECLARE_BOOL_FLAG(func_name, flag_value) \
		inline TaskDialog& func_name(bool value = true) { \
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

		DECLARE_BOOL_FLAG(rtl, TDF_RTL_LAYOUT);
		DECLARE_BOOL_FLAG(closable, TDF_ALLOW_DIALOG_CANCELLATION);
		DECLARE_BOOL_FLAG(closeable, TDF_ALLOW_DIALOG_CANCELLATION);
		DECLARE_BOOL_FLAG(default_checked, TDF_VERIFICATION_FLAG_CHECKED);
		DECLARE_BOOL_FLAG(default_expanded, TDF_EXPANDED_BY_DEFAULT);
		DECLARE_BOOL_FLAG(use_command_links, TDF_USE_COMMAND_LINKS);
		DECLARE_BOOL_FLAG(use_command_links_no_icon, TDF_USE_COMMAND_LINKS_NO_ICON);
		DECLARE_BOOL_FLAG(can_be_minimized, TDF_CAN_BE_MINIMIZED);
		DECLARE_BOOL_FLAG(size_to_content, TDF_SIZE_TO_CONTENT);

		// Width is in DU , not physical; set to 0 to automatically compute
		DECLARE_FIELD_SETTER(width, UINT, cxWidth);

		DECLARE_SETTER(default_button, DefaultButton);
		// Note: If you need to set "do not check a radio button by default" please use no_default_radio_button
		DECLARE_SETTER(default_radio_button, DefaultRadioButton);
		DECLARE_BOOL_FLAG(no_default_radio_button, TDF_NO_DEFAULT_RADIO_BUTTON);

		DECLARE_SETTER(set_buttons, buttons);
		DECLARE_SETTER(set_radio_buttons, radio_buttons);

		// The dialog timeout in milliseconds. 0 indicates no timeout
		// Notice: If you call this after dialog creation, timer will be reset
		TaskDialog& timeout(decltype(timeout_) value);

#pragma region Strings and Buttons
		// manual set strs because they can change
		TaskDialog& title(std::wstring value);
		TaskDialog& instruction(std::wstring value, bool noResize = false);
		TaskDialog& content(std::wstring value, bool noResize = false);
		TaskDialog& footer(std::wstring value, bool noResize = false);
		TaskDialog& extra_content(std::wstring value, bool noResize = false);
		// alias for compatibility
		inline TaskDialog& main_instruction(std::wstring value, bool noResize = false) {
			return instruction(value, noResize);
		}

		// the following content cannot be updated dynamically
		DECLARE_SETTER(checkbox_text, strConfig.checkbox);
		DECLARE_SETTER(expand_button_text, strConfig.expandBtnText);
		DECLARE_SETTER(collapse_button_text, strConfig.collapseBtnText);

		// buttons
		inline TaskDialog& add_button(Button button) {
			buttons.push_back(button); return *this;
		}
		inline TaskDialog& add_radio_button(Button button) {
			radio_buttons.push_back(button); return *this;
		}
	protected:
		Button& getButtonById(int id) {
			auto button = std::find_if(buttons.begin(), buttons.end(), [id](const Button& btn) { return btn.id == id; });
			if (button == buttons.end()) throw exceptions::task_dialog_button_not_found_exception("Button with specific id cannot be found");
			return *button;
		}
		Button& getRadioButtonById(int id) {
			auto button = std::find_if(radio_buttons.begin(), radio_buttons.end(), [id](const Button& btn) { return btn.id == id; });
			if (button == radio_buttons.end()) throw exceptions::task_dialog_button_not_found_exception("Button with specific id cannot be found");
			return *button;
		}
		const Button& getButtonById(int id) const {
			auto button = std::find_if(buttons.begin(), buttons.end(), [id](const Button& btn) { return btn.id == id; });
			if (button == buttons.end()) throw exceptions::task_dialog_button_not_found_exception("Button with specific id cannot be found");
			return *button;
		}
		const Button& getRadioButtonById(int id) const {
			auto button = std::find_if(radio_buttons.begin(), radio_buttons.end(), [id](const Button& btn) { return btn.id == id; });
			if (button == radio_buttons.end()) throw exceptions::task_dialog_button_not_found_exception("Button with specific id cannot be found");
			return *button;
		}
		bool shouldEnableButton(const Button& btn) const;

	public:
		inline const Button::ButtonAttributes& get_button_attributes(int id) const {
			return getButtonById(id).attributes;
		}
		inline const Button::ButtonAttributes& get_radio_button_attributes(int id) const {
			return getRadioButtonById(id).attributes;
		}
		inline TaskDialog& set_button_attributes(int id, Button::ButtonAttributes newAttr) {
			auto& btn = getButtonById(id);
			btn.attributes = newAttr;
			if (hwnd) updateButtonState(btn);
			return *this;
		}
		inline TaskDialog& set_radio_button_attributes(int id, Button::ButtonAttributes newAttr) {
			auto& btn = getRadioButtonById(id);
			btn.attributes = newAttr;
			if (hwnd) updateRadioButtonState(btn);
			return *this;
		}

	public:
		// You must set progress_bar otherwise the progress bar configurations will not work at all
		inline TaskDialog& progress_bar(bool value = true) {
			// a marquee progress bar can behave like normal, but normal cannot, that's why we directly use marquee bar
			if (value) config.dwFlags |= TDF_SHOW_MARQUEE_PROGRESS_BAR;
			else config.dwFlags &= ~TDF_SHOW_MARQUEE_PROGRESS_BAR;
			return *this;
		};
		inline ProgressBarOptionsEx get_progress_bar() const {
			return _progress_bar;
		}
		inline TaskDialog& set_progress_bar(const ProgressBarOptionsEx& value) {
			_progress_bar = value;
			if (hwnd) updateButtonState();
			return *this;
		}
		inline TaskDialog& set_progress_bar(ProgressBarOptionsEx&& value) {
			_progress_bar = std::move(value);
			if (hwnd) updateButtonState();
			return *this;
		}
		inline TaskDialog& indeterminate_progress_bar(bool value = true) {
			if (value) {
				config.dwFlags |= TDF_SHOW_MARQUEE_PROGRESS_BAR; _progress_bar.indeterminate = true;
			}
			else {
				config.dwFlags &= ~TDF_SHOW_MARQUEE_PROGRESS_BAR; _progress_bar.indeterminate = false;
			}
			if (hwnd) updateButtonState();
			return *this;
		};
		// utility
		inline TaskDialog& set_progress_bar_pos(int value) {
			_progress_bar.pos = value;
			if (hwnd) updateButtonState();
			return *this;
		}
		inline TaskDialog& set_progress_bar_state(int value) {
			_progress_bar.state = value;
			if (hwnd) updateButtonState();
			return *this;
		}

#pragma endregion

#undef DECLARE_BOOL_FLAG
#undef DECLARE_SETTER
#undef DECLARE_FIELD_SETTER
#undef DECLARE_FIELD_SETTER_EX
#pragma endregion

#pragma region Icons
		TaskDialog& icon(Icon icon);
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
		TaskDialog& icon(HICON value) {
			config.hMainIcon = value; use_hicon_main(true); return *this;
		};
		TaskDialog& footer_icon(HICON value) {
			config.hFooterIcon = value; use_hicon_footer(true); return *this;
		};
#pragma endregion

	protected:
		// internal callbacks
		static HRESULT CALLBACK StaticCallback(
			_In_ HWND hwnd, _In_ UINT msg,
			_In_ WPARAM wParam, _In_ LPARAM lParam,
			_In_ LONG_PTR lpRefData
		);
		HRESULT CALLBACK MyCallback(
			_In_ HWND hWnd, _In_ UINT msg,
			_In_ WPARAM wParam, _In_ LPARAM lParam
		);

		void firstStartup_InitState();

#pragma region Callbacks
	public:
#define DECLARE_CALLBACK_SETTER(intfName, fieldName) inline TaskDialog& intfName(decltype(callbacks.fieldName) value) { \
			callbacks.fieldName = value; \
			return *this; \
		}

		// callback: return true = normal continue; return false = close dialog
		// arg: HWND: the window handle
		// note: do not obfuscate this with `onNavigated` -- this will not be called after navigated
		DECLARE_CALLBACK_SETTER(onCreated, created);
		// callback: return true = normal continue; return false = close dialog
		// arg: HWND: the window handle
		DECLARE_CALLBACK_SETTER(onNavigated, navigated);
		// callback: return true = normal continue; return false = close dialog
		// arg: The time cost (milliseconds)
		DECLARE_CALLBACK_SETTER(onTimer, timer);
		// callback: return true = normal continue; return false = close dialog
		// arg: no arg
		DECLARE_CALLBACK_SETTER(onHelp, help);
		// callback: return true = close the dialog and return the button id; return false = do not close the dialog (prevent)
		// arg: clicked button id
		DECLARE_CALLBACK_SETTER(onButtonClicked, buttonClicked);
		// callback: return true = normal continue; return false = rollback checkbox state
		// arg: the new checked state
		DECLARE_CALLBACK_SETTER(onCheckboxChecked, checkboxChecked);
		// callback: return true = normal continue; return false = normal continue
		// arg: the id of the new radio button checked
		DECLARE_CALLBACK_SETTER(onRadioChecked, radioChecked);
		// callback: return true = normal continue; return false = normal continue
		// arg: true if expanded
		DECLARE_CALLBACK_SETTER(onExpandedOrCollapsed, expandorcollapse);

		// set hyperlink handler and automatically enable hyperlink processing
		// callback: return true = normal finish; return false = close dialog
		inline TaskDialog& onHyperlink(decltype(callbacks.link) value) {
			callbacks.link = value;
			if (value) {
				config.dwFlags |= TDF_ENABLE_HYPERLINKS;
			}
			else {
				config.dwFlags &= ~TDF_ENABLE_HYPERLINKS;
			}
			return *this;
		};

#undef DECLARE_CALLBACK_SETTER
#pragma endregion

	protected:
		Runtime BuildRuntime();
		Runtime* AddRuntimeToCache(Runtime data);
		Runtime* CurrentRuntime();
		void RollbackRuntimeCache();

		bool send(UINT message, WPARAM wParam, LPARAM lParam);

#pragma region Runtime methods
	public:
		// show, returns false if failed. GetLastError to check the failure reason
		bool show();
		// this is more convenient because you can directly get result, but it will throw if fail, be caution
		inline TaskDialog& showWithResult() {
			if (!show()) throw exceptions::task_dialog_creation_failure_exception();
			return *this;
		}
		// clear internal state for a new page. Prepare for navigate.
		inline TaskDialog& prepare_navigate() {
			resetConfig();
			return *this;
		}
		// navigate, see also: https://learn.microsoft.com/zh-cn/windows/win32/controls/tdm-navigate-page
		// you must show first, then prepare_navigate, then navigate. navigate returns immediately
		bool navigate();
		// click a button
		bool click_button(int btnId);
	protected:
		// click a radio button
		// This function is too bugful, so we disabled it for public users, please avoid use it because it leads to very strange events
		bool click_radio_button(int btnId);
	public:
		// click checkbox
		bool check_checkbox(bool check = true, bool focus = false);
		// enable or disable a button.
		// Not recommended to manually call for **your** buttons -- in this case please use `disabled` attribute
		// However if you want to control the common buttons you have to use this.
		inline bool set_button_enabled(int btnId, bool enabled = true) {
			return send(TDM_ENABLE_BUTTON, (WPARAM)btnId, enabled ? 1 : 0);
		}
		// enable or disable a radio button.
		// avoid call this manually; set the button attributes instead
		inline bool set_radio_button_enabled(int btnId, bool enabled = true) {
			return send(TDM_ENABLE_RADIO_BUTTON, (WPARAM)btnId, enabled ? 1 : 0);
		}
		// update icon.
		// Important: The arg type must same as what was used to create the dialog
		// if you created the dialog with a HICON, you cannot updateIcon with PCWSTR
		// to learn more please view https://learn.microsoft.com/zh-cn/windows/win32/controls/tdm-update-icon
		inline bool update_icon(PCWSTR value) {
			return send(TDM_UPDATE_ICON, TDIE_ICON_MAIN, (LPARAM)value);
		}
		// Important: The arg type must same as what was used to create the dialog
		// if you created the dialog with a PCWSTR, you cannot updateIcon with HICON
		inline bool update_icon(HICON value) {
			return send(TDM_UPDATE_ICON, TDIE_ICON_MAIN, (LPARAM)value);
		}
		// update footer icon. the rules are same as @update_icon.
		inline bool update_footer_icon(PCWSTR value) {
			return send(TDM_UPDATE_ICON, TDIE_ICON_FOOTER, (LPARAM)value);
		}
		inline bool update_footer_icon(HICON value) {
			return send(TDM_UPDATE_ICON, TDIE_ICON_FOOTER, (LPARAM)value);
		}
		// update button state
		void updateButtonState();
		inline void updateButtonState(Button btnObj) {
			set_button_enabled(btnObj.id, shouldEnableButton(btnObj));
		}
		inline void updateButtonState(int btnId) {
			updateButtonState(getButtonById(btnId));
		}
		inline void updateRadioButtonState(Button btnObj) {
			set_radio_button_enabled(btnObj.id, shouldEnableButton(btnObj));
		}
		inline void updateRadioButtonState(int btnId) {
			updateRadioButtonState(getRadioButtonById(btnId));
		}
		// get current state
		inline bool is_checkbox_checked() const {
			return _temp_checked_cb;
		}
		inline int current_checked_radio_button() const {
			return _temp_checked_radio;
		}
		// close the dialog using its default button
		// after call this the dialog will be closed as soon as possible,
		// but must after a return from a dialog callback. so dont expect
		// it to close entirely; to make sure closed use waitForClosed or ensureClosed
		TaskDialog& close(bool isTimeout = false);
		// wait for an alive dialog to be closed. the dialog must be alive.
		// NEVER call this during processing event; otherwise deadlock will occur!
		void waitForClosed() const;
		// make sure the dialog is closed.
		inline void ensureClosed() const {
			if (hwnd) waitForClosed();
		}
		// DO NOT try to send control messages directly to the window!
		inline HWND get_window_handle() { return hwnd; }

		// TODO: implement more runtime API, see https://learn.microsoft.com/zh-cn/windows/win32/controls/tdm-enable-button and etc
#pragma endregion

#pragma region Results
	public:
		// results
		inline int nButton() const { return nButton_; }
		inline int nRadioButton() const { return nRadioButton_; }
		inline bool checked() const { return checked_; }
#pragma endregion
	};

	// very thin wrapper to show dialogs
	// if you need more customization you can directly use dialog::TaskDialog or foundation::InputDialog
	void alert(HWND hwnd, std::wstring content, std::wstring title = L"", PCWSTR icon = TD_INFORMATION_ICON);
	bool confirm(HWND hwnd, std::wstring content, std::wstring title = L"", std::wstring instruction = L"", PCWSTR icon = IDI_QUESTION);
	std::optional<std::wstring> prompt(HWND hwnd, std::wstring promptText, std::wstring defaultValue = L"", std::wstring title = L"Input");

}


