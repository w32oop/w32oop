#include "DialogHelper.hpp"
#include "FoundationLib.hpp"
#include "../Utility/RAII.hpp"
#include <chrono>

#pragma comment(linker,"\"/manifestdependency:type='win32' \
name='Microsoft.Windows.Common-Controls' version='6.0.0.0' \
processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#pragma comment(lib, "ComCtl32.lib")

namespace {
	inline ULONGLONG qpcms() {
		return (ULONGLONG)std::chrono::duration_cast<std::chrono::milliseconds>(
			std::chrono::steady_clock::now().time_since_epoch()).count();
	}

	static std::atomic<LONG_PTR> managed_counter;
	static std::unordered_map<LONG_PTR, w32oop::ui::dialog::TaskDialog*> managed;
	static SRWLOCK managed_lock = SRWLOCK_INIT;
}

void w32oop::ui::dialog::TaskDialog::AssocateSelfWithManaged() {
	if (unique_id) {
		util::SRWLockGuard gg(&managed_lock, util::SRWLockGuard::Exclusive);
		managed.insert_or_assign(unique_id, this);
	}
}

void w32oop::ui::dialog::TaskDialog::DetachSelfWithManaged() {
	util::SRWLockGuard gg(&managed_lock, util::SRWLockGuard::Exclusive);
	managed.erase(unique_id);
	unique_id = 0;
}

HRESULT w32oop::ui::dialog::TaskDialog::StaticCallback(
	_In_ HWND hwnd, _In_ UINT msg,
	_In_ WPARAM wParam, _In_ LPARAM lParam,
	_In_ LONG_PTR lpRefData
) {
	w32oop::ui::dialog::TaskDialog* that = nullptr;
	{
		util::SRWLockGuard gg(&managed_lock, util::SRWLockGuard::Shared);
		auto it = managed.find(lpRefData);
		if (it != managed.end()) that = it->second;
	}
	if (!that) return S_OK;
	return that->MyCallback(hwnd, msg, wParam, lParam);
}

HRESULT w32oop::ui::dialog::TaskDialog::MyCallback(
	_In_ HWND hWnd, _In_ UINT msg,
	_In_ WPARAM wParam, _In_ LPARAM lParam
) {
	CallbacksContainer cbcache = callbacks; // copy it so that lambdas does not get invalidated
	switch (msg) {
	case TDN_DIALOG_CONSTRUCTED:
		this->hwnd = hWnd;
		break;
	case TDN_CREATED:
		firstStartup_InitState();
		updateButtonState();
		if (cbcache.created) if (!cbcache.created(hWnd)) {
			close();
			break;
		}
		break;
	case TDN_NAVIGATED:
		if (isClosing) break;
		// fix dialog buttons (only custom buttons support elev status)
		firstStartup_InitState();
		updateButtonState();
		if (cbcache.navigated) if (!cbcache.navigated(hWnd)) {
			close();
			break;
		}
		break;
	case TDN_DESTROYED:
		this->hwnd = NULL;
		this->isClosing = false;
		this->ignoreCallbacksCounter = {};
		this->evtDestroyed.set();
		break;
	case TDN_TIMER: 
		if (isClosing) break;
		else {
			ULONGLONG cost = qpcms() - _start_time;
			// user handler will be first invoked before the timeout check.
			if (cbcache.timer) if (!cbcache.timer(cost)) {
				close();
				break;
			}
			if (timeout_ != 0 && cost >= timeout_) close(true);
		}
		break;
	case TDN_HELP:
		if (cbcache.help) if (!cbcache.help()) close();
		break;
	case TDN_HYPERLINK_CLICKED:
		if (cbcache.link) if (!cbcache.link(std::wstring((LPCWSTR)(LPVOID)lParam))) close();
		break;
	case TDN_BUTTON_CLICKED:
		if (isClosing) break;
		if (cbcache.buttonClicked) if (!cbcache.buttonClicked((int)wParam)) return S_FALSE;
		break;
	case TDN_VERIFICATION_CLICKED:
		_temp_checked_cb = bool(wParam);
		updateButtonState();
		if (isClosing) break;
		if (ignoreCallbacksCounter.checkbox > 0) {
			--ignoreCallbacksCounter.checkbox;
			break;
		}
		if (cbcache.checkboxChecked) if (!cbcache.checkboxChecked(_temp_checked_cb)) {
			// the "check" or "click" action may not finish immediately, so use a bool might cause deadlock
			// so we use a counter
			++ignoreCallbacksCounter.checkbox;
			check_checkbox(!bool(wParam), true);
		}
		break;
	case TDN_RADIO_BUTTON_CLICKED:
		do {
			//int prev = _temp_checked_radio;
			_temp_checked_radio = int(wParam);
			updateButtonState();
			if (isClosing) break;
			if (cbcache.radioChecked) if (!cbcache.radioChecked(_temp_checked_radio)) {
				// unlike checkbox, radio buttons can't be simply "reverted" because of itself
				// We cannot "unset" a radio button after one is checked, so if the initial state
				// is "unset" we cannot revert, because check_radio_button(0) will not work
				// So we do nothing here to avoid infinite loop
			}
		} while (0);
		break;
	case TDN_EXPANDO_BUTTON_CLICKED:
		if (isClosing) break;
		// we cannot expand or collapse dynamically
		if (cbcache.expandorcollapse) cbcache.expandorcollapse(bool(wParam));
		break;
	default:
		break;
	}
	return S_OK;
}

void w32oop::ui::dialog::TaskDialog::firstStartup_InitState() {
	auto& currentConfig = CurrentRuntime()->c;
	if (currentConfig.dwFlags & TDF_VERIFICATION_FLAG_CHECKED) _temp_checked_cb = true;
	if (currentConfig.nDefaultRadioButton) _temp_checked_radio = currentConfig.nDefaultRadioButton;
	if (currentConfig.dwFlags & TDF_SHOW_MARQUEE_PROGRESS_BAR) _prev_progress_bar_indet = true;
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

w32oop::ui::dialog::TaskDialog& w32oop::ui::dialog::TaskDialog::timeout(decltype(timeout_) value) {
	timeout_ = value;
	_start_time = qpcms();
	return *this;
};

w32oop::ui::dialog::TaskDialog& w32oop::ui::dialog::TaskDialog::title(std::wstring value) {
	strConfig.title = value;
	if (hwnd) SetWindowTextW(hwnd, value.c_str());
	return *this;
}

w32oop::ui::dialog::TaskDialog& w32oop::ui::dialog::TaskDialog::instruction(
	std::wstring value, bool noResize
) {
	strConfig.mainInstruction = value;
	if (hwnd) send(noResize ? TDM_UPDATE_ELEMENT_TEXT : TDM_SET_ELEMENT_TEXT,
		TDE_MAIN_INSTRUCTION, (LPARAM)value.c_str());
	return *this;
};

w32oop::ui::dialog::TaskDialog& w32oop::ui::dialog::TaskDialog::content(
	std::wstring value, bool noResize
) {
	strConfig.content = value;
	if (hwnd) send(noResize ? TDM_UPDATE_ELEMENT_TEXT : TDM_SET_ELEMENT_TEXT,
		TDE_CONTENT, (LPARAM)value.c_str());
	return *this;
};

w32oop::ui::dialog::TaskDialog& w32oop::ui::dialog::TaskDialog::footer(
	std::wstring value, bool noResize
) {
	strConfig.footer = value;
	if (hwnd) send(noResize ? TDM_UPDATE_ELEMENT_TEXT : TDM_SET_ELEMENT_TEXT,
		TDE_FOOTER, (LPARAM)value.c_str());
	return *this;
}

w32oop::ui::dialog::TaskDialog& w32oop::ui::dialog::TaskDialog::extra_content(
	std::wstring value, bool noResize
) {
	strConfig.extraContent = value;
	if (hwnd) send(noResize ? TDM_UPDATE_ELEMENT_TEXT : TDM_SET_ELEMENT_TEXT,
		TDE_EXPANDED_INFORMATION, (LPARAM)value.c_str());
	return *this;
}

w32oop::ui::dialog::TaskDialog::Runtime w32oop::ui::dialog::TaskDialog::BuildRuntime() {
	Runtime runtime;
	runtime.c = config;
	auto& c = runtime.c;
	c.cbSize = sizeof(config);
	// texts
	runtime.strings = strConfig;
	// buttons
	c.nDefaultButton = DefaultButton;
	c.nDefaultRadioButton = DefaultRadioButton;
	c.cButtons = (UINT)buttons.size();
	c.cRadioButtons = (UINT)radio_buttons.size();
	// buttons data need to be kept so that runtime does not get invalid pointer
	for (auto& i : buttons) runtime.buttons.MyButtons.push_back(TASKDIALOG_BUTTON{
		.nButtonID = i.id, .pszButtonText = i.text.c_str()
	});
	for (auto& i : radio_buttons) runtime.buttons.MyButtons2.push_back(TASKDIALOG_BUTTON{
		.nButtonID = i.id, .pszButtonText = i.text.c_str()
	});
	// callbacks
	c.pfCallback = StaticCallback;
	c.lpCallbackData = (LONG_PTR)0; // fill later
	c.dwFlags |= TDF_CALLBACK_TIMER;
	// finalize
	return runtime;
}

void w32oop::ui::dialog::TaskDialog::Runtime::FixPointers() {
	c.pButtons = buttons.MyButtons.data();
	c.pRadioButtons = buttons.MyButtons2.data();

	c.pszWindowTitle = strings.title.c_str();
	c.pszContent = strings.content.c_str();
	c.pszMainInstruction = c.pszFooter = c.pszVerificationText = nullptr;
	c.pszExpandedControlText = c.pszCollapsedControlText = c.pszExpandedInformation = nullptr;
	if (!strings.mainInstruction.empty()) c.pszMainInstruction = strings.mainInstruction.c_str();
	if (!strings.footer.empty()) c.pszFooter = strings.footer.c_str();
	if (!strings.checkbox.empty()) c.pszVerificationText = strings.checkbox.c_str();
	if (!strings.extraContent.empty()) c.pszExpandedInformation = strings.extraContent.c_str();
	if (!strings.expandBtnText.empty()) c.pszCollapsedControlText = strings.expandBtnText.c_str();
	if (!strings.collapseBtnText.empty()) c.pszExpandedControlText = strings.collapseBtnText.c_str();
}

w32oop::ui::dialog::TaskDialog::Runtime* w32oop::ui::dialog::TaskDialog::AddRuntimeToCache(Runtime data) {
	Runtime* current;
	if (!RuntimeCache_.currentSlot) {
		// using 1
		current = &RuntimeCache_.slot2;
		RuntimeCache_.currentSlot = true;
	}
	else {
		// using 2
		current = &RuntimeCache_.slot1;
		RuntimeCache_.currentSlot = false;
	}
	*current = data;
	return current;
}

w32oop::ui::dialog::TaskDialog::Runtime* w32oop::ui::dialog::TaskDialog::CurrentRuntime() {
	return RuntimeCache_.currentSlot ? &RuntimeCache_.slot2 : &RuntimeCache_.slot1;
}

void w32oop::ui::dialog::TaskDialog::RollbackRuntimeCache() {
	RuntimeCache_.currentSlot = !RuntimeCache_.currentSlot;
}

bool w32oop::ui::dialog::TaskDialog::send(UINT message, WPARAM wParam, LPARAM lParam) {
	if (!hwnd) throw exceptions::task_dialog_not_created_exception();
	SetLastError(0);
	return SendMessageTimeoutW(hwnd, message, wParam, lParam,
		SMTO_ABORTIFHUNG | SMTO_BLOCK | SMTO_ERRORONEXIT, 5000, NULL);
}

bool w32oop::ui::dialog::TaskDialog::show() {
	// not allowed to show twice; please use navigate
	if (hwnd) throw exceptions::task_dialog_already_created_exception();
	// copy a configuration so that they get independent memories and allow navigate page
	Runtime* runtime = AddRuntimeToCache(BuildRuntime());
	runtime->FixPointers();
	// show
	nButton_ = nRadioButton_ = 0;
	checked_ = FALSE;
	_start_time = qpcms();
	unique_id = ++managed_counter;
	LONG_PTR local_id = unique_id;
	{
		util::SRWLockGuard gg(&managed_lock, util::SRWLockGuard::Exclusive);
		managed.insert(std::make_pair(local_id, this));
	}
	runtime->c.lpCallbackData = local_id;
	_temp_checked_radio = 0;
	_temp_checked_cb = false;
	isClosing = false;
	ignoreCallbacksCounter = {};
	evtDestroyed.reset();
	int nButtonTemp = 0, nRadioTemp = 0;
	BOOL checkedTemp = FALSE;
	auto res = TaskDialogIndirect(&runtime->c, &nButtonTemp, &nRadioTemp, &checkedTemp);
	decltype(this) newThis = nullptr;
	{
		util::SRWLockGuard gg(&managed_lock, util::SRWLockGuard::Shared);
		auto it = managed.find(local_id);
		if (it != managed.end()) newThis = it->second;
	}
	if (!newThis) newThis = this;
	{
		util::SRWLockGuard gg(&managed_lock, util::SRWLockGuard::Exclusive);
		newThis->unique_id = 0;
		newThis->isClosing = false;
		newThis->ignoreCallbacksCounter = {};
		newThis->nButton_ = nButtonTemp;
		newThis->nRadioButton_ = nRadioTemp;
		newThis->checked_ = checkedTemp;
		newThis->hwnd = NULL;
		managed.erase(local_id);
	}
	if (res == S_OK) return true;
	SetLastError(res);
	return false;
}

bool w32oop::ui::dialog::TaskDialog::navigate() {
	if (!hwnd) return false;
	// copy a configuration so that they get independent memories and allow navigate page
	Runtime* runtime = AddRuntimeToCache(BuildRuntime());
	runtime->FixPointers();
	runtime->c.lpCallbackData = unique_id;
	// update
	if (!send(TDM_NAVIGATE_PAGE, 0, (LPARAM)(LPVOID)&runtime->c)) {
		RollbackRuntimeCache();
		return false;
	}
	// now the old cache is safely replaced
	nButton_ = nRadioButton_ = 0;
	checked_ = FALSE;
	_start_time = qpcms();
	return true;
}

bool w32oop::ui::dialog::TaskDialog::click_button(int btnId) {
	return send(TDM_CLICK_BUTTON, (WPARAM)btnId, 0);
}

bool w32oop::ui::dialog::TaskDialog::click_radio_button(int btnId) {
	return send(TDM_CLICK_RADIO_BUTTON, (WPARAM)btnId, 0);
}

bool w32oop::ui::dialog::TaskDialog::check_checkbox(bool check, bool focus) {
	return send(TDM_CLICK_VERIFICATION, check ? 1 : 0, focus ? 1 : 0);
}

bool w32oop::ui::dialog::TaskDialog::shouldEnableButton(const Button& btn) const {
	if (btn.attributes.disabled) return false;
	if (!(btn.attributes.checkbox_required && btn.attributes.checkbox_require_not_checked)) {
		if (btn.attributes.checkbox_required && !is_checkbox_checked()) return false;
		if (btn.attributes.checkbox_require_not_checked && is_checkbox_checked()) return false;
	}
	if (btn.attributes.require_radio_button_id &&
		current_checked_radio_button() != btn.attributes.require_radio_button_id) return false;
	return true;
}

void w32oop::ui::dialog::TaskDialog::updateButtonState() {
	for (const auto& i : buttons) {
		set_button_enabled(i.id, shouldEnableButton(i));
		send(TDM_SET_BUTTON_ELEVATION_REQUIRED_STATE, (WPARAM)i.id,
			i.attributes.elevation_icon ? 1 : 0);
	}
	for (const auto& i : radio_buttons) {
		set_radio_button_enabled(i.id, shouldEnableButton(i));
	}
	// If the flag is not set then sending these messages is useless, so check first
	if (CurrentRuntime()->c.dwFlags & (TDF_SHOW_PROGRESS_BAR | TDF_SHOW_MARQUEE_PROGRESS_BAR)) {
		if (_progress_bar.indeterminate) {
			if (!_prev_progress_bar_indet) {
				send(TDM_SET_MARQUEE_PROGRESS_BAR, TRUE, 0);
				send(TDM_SET_PROGRESS_BAR_MARQUEE, TRUE, (LPARAM)_progress_bar.indeterminate_speed);
				_prev_progress_bar_range = 0;
				_prev_progress_bar_indet = true;
			}
		}
		else {
			if (_prev_progress_bar_indet) {
				send(TDM_SET_PROGRESS_BAR_MARQUEE, FALSE, 0);
				send(TDM_SET_MARQUEE_PROGRESS_BAR, FALSE, 0);
				_prev_progress_bar_indet = false;
			}
			send(TDM_SET_PROGRESS_BAR_STATE, _progress_bar.state, 0);
			LONG newRange = MAKELONG((_progress_bar.min), (_progress_bar.max));
			if (newRange != _prev_progress_bar_range) {
				_prev_progress_bar_range = newRange;
				send(TDM_SET_PROGRESS_BAR_RANGE, 0, newRange);
			}
			send(TDM_SET_PROGRESS_BAR_POS, (WPARAM)_progress_bar.pos, 0);
		}
	}
}

w32oop::ui::dialog::TaskDialog& w32oop::ui::dialog::TaskDialog::close(bool isTimeout) {
	// isTimeout influences the processing order.
	// isTimeout = Yes: Default button will be tried first.
	// Otherwise: Cancel button will be tried first (just like the user click close button)
	if (!hwnd) throw exceptions::task_dialog_not_created_exception();
	isClosing = true;
	// find a suitable button
	bool defBtnOk = false;
	Button* defBtn = nullptr;
	auto& currentConfig = CurrentRuntime()->c;
	if (DefaultButton) try { defBtn = &getButtonById(DefaultButton); } catch (...) {}
	if (defBtn && (!shouldEnableButton(*defBtn))) defBtn = nullptr;
	if (isTimeout) {
		if (defBtn) {
			click_button(defBtn->id);
			defBtnOk = true;
		}
	}
	if (!defBtnOk) {
		bool hasCancelButton = currentConfig.dwCommonButtons & TDCBF_CANCEL_BUTTON;
		if (hasCancelButton) {
			click_button(IDCANCEL);
			defBtnOk = true;
		}
	}
	if (!defBtnOk) {
		// find cancel button
		if (defBtn) {
			click_button(defBtn->id);
		}
		else // find first custom button
			if (!buttons.empty()) click_button(buttons.at(0).id);
			else // find first common button
			{
				int btn = 0; // IDCANCEL already handled.
				if (currentConfig.dwCommonButtons & TDCBF_OK_BUTTON) btn = IDOK;
				else if (currentConfig.dwCommonButtons & TDCBF_YES_BUTTON) btn = IDYES;
				else if (currentConfig.dwCommonButtons & TDCBF_NO_BUTTON) btn = IDNO;
				else if (currentConfig.dwCommonButtons & TDCBF_RETRY_BUTTON) btn = IDRETRY;
				else if (currentConfig.dwCommonButtons & TDCBF_CLOSE_BUTTON) btn = IDCLOSE;
				else {
					// if no button present, then OK button will be present 
					// https://learn.microsoft.com/zh-cn/windows/win32/api/commctrl/ns-commctrl-taskdialogcurrentConfig
					btn = IDOK;
				}
				click_button(btn);
			}
	}
	return *this;
}

void w32oop::ui::dialog::TaskDialog::waitForClosed() const {
	if (!hwnd) throw exceptions::task_dialog_not_created_exception();
	// make sure the dialog to die. It is no use to just pump some messages
	// [EndDialog does not destroy the dialog box immediately.]
	// https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-enddialog?utm_source=chatgpt.com
	// so we use an event
	SendMessageW(hwnd, WM_NULL, 0, 0);
	evtDestroyed.wait();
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
	return w32oop::ui::foundation::InputDialog(hwnd, title).getInput<std::wstring>(promptText, defaultValue);
}
