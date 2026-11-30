#pragma once
#include "../../../w32use.hpp"

class TaskDialogExample : public ChildControlWindow {
public:
	TaskDialogExample(HWND parent) : ChildControlWindow(parent, L"TaskDialog example", 1, 1) {}

protected:
	// Fully qualified to avoid conflict with the global one
	using TaskDialog = w32oop::ui::dialog::TaskDialog;

	LinearLayout coreLayout;
	ConstraintLayout layout;

	Static lblHint;
	Button btnAlert, btnConfirm, btnWarn, btnPrompt, btnCustom;
	Static lblResult;

	void setup_event_handlers() override {
		setLayoutManager(&coreLayout);
	}

	void onCreated() override {
		lblHint.set_parent(this);
		lblHint.create(L"alert(), confirm() and prompt() are thin wrappers around the "
			L"Win32 task dialog; dialog::TaskDialog is the full API.", 1, 1);
		layout.define(lblHint).width(460).height(40)
			.constraintStart_toStartOf(nullptr)
			.constraintTop_toTopOf(nullptr);

		// Row 1: the two simplest wrappers.
		btnAlert.set_parent(this);
		btnAlert.create(L"alert()", 1, 1);
		layout.define(btnAlert).width(220).height(28)
			.constraintStart_toStartOf(lblHint)
			.constraintTop_toBottomOf(lblHint).marginTop(12);

		btnConfirm.set_parent(this);
		btnConfirm.create(L"confirm()", 1, 1);
		layout.define(btnConfirm).width(220).height(28)
			.constraintStart_toEndOf(btnAlert).marginStart(12)
			.constraintTop_toTopOf(btnAlert);

		// Row 2: an explicit icon constant and the input dialog wrapper.
		btnWarn.set_parent(this);
		btnWarn.create(L"alert(TD_WARNING_ICON)", 1, 1);
		layout.define(btnWarn).width(220).height(28)
			.constraintStart_toStartOf(btnAlert)
			.constraintTop_toBottomOf(btnAlert).marginTop(8);

		btnPrompt.set_parent(this);
		btnPrompt.create(L"prompt()", 1, 1);
		layout.define(btnPrompt).width(220).height(28)
			.constraintStart_toEndOf(btnWarn).marginStart(12)
			.constraintTop_toTopOf(btnWarn);

		// Row 3: a fully customized dialog.
		btnCustom.set_parent(this);
		btnCustom.create(L"Custom TaskDialog", 1, 1);
		layout.define(btnCustom).width(220).height(28)
			.constraintStart_toStartOf(btnWarn)
			.constraintTop_toBottomOf(btnWarn).marginTop(8);

		lblResult.set_parent(this);
		lblResult.create(L"Click a button to run a dialog. The result is shown here.", 1, 1);
		layout.define(lblResult).width(452).height(96)
			.constraintStart_toStartOf(btnCustom)
			.constraintTop_toBottomOf(btnCustom).marginTop(12);

		btnAlert.onClick([this](EventData&) {
			alert(L"alert() shows a task dialog with a single OK button.", L"alert()");
			setStatus(L"alert(): closed");
		});

		// confirm() returns true only when the Yes button is clicked. Closing
		// the dialog is the same as No.
		btnConfirm.onClick([this](EventData&) {
			const bool yes = confirm(L"confirm() returns true only when Yes is clicked.",
				L"confirm()", L"Are you sure?");
			setStatus(yes ? L"confirm(): true (Yes)" : L"confirm(): false (No / closed)");
		});

		// The icon constant is forwarded to TASKDIALOGCONFIG.pszMainIcon.
		btnWarn.onClick([this](EventData&) {
			alert(L"alert() forwards the icon constant to pszMainIcon.",
				L"Warning", TD_WARNING_ICON);
			setStatus(L"alert(TD_WARNING_ICON): closed");
		});

		// prompt() wraps foundation::InputDialog and returns nullopt when the
		// user cancels.
		btnPrompt.onClick([this](EventData&) {
			auto value = prompt(L"Type something:", L"default text", L"prompt()");
			setStatus(value ? L"prompt(): \"" + *value + L"\"" : L"prompt(): cancelled");
		});

		// A fully customized dialog: custom buttons, radio buttons, a
		// verification checkbox, a footer and the shield icon.
		btnCustom.onClick([this](EventData&) {
			TaskDialog dlg;
			dlg.owner(hwnd)
				.title(L"Custom TaskDialog")
				.instruction(L"Built with dialog::TaskDialog")
				.content(L"Custom buttons, radio buttons, a verification checkbox and a footer.")
				.footer(L"Footer text")
				.checkbox_text(L"Do not show this dialog again")
				.icon(TaskDialog::Icon::Shield)
				.closable(true)
				.common_buttons(TDCBF_OK_BUTTON | TDCBF_CANCEL_BUTTON)
				.default_button(101)
				.default_radio_button(201)
				.add_button({ 101, L"Option A" })
				.add_button({ 102, L"Option B" })
				.add_radio_button({ 201, L"Radio one" })
				.add_radio_button({ 202, L"Radio two" });

			if (!dlg.show()) {
				setStatus(L"custom: show() failed, GetLastError()="
					+ std::to_wstring(GetLastError()));
				return;
			}
			setStatus(L"custom: button=" + describeButton(dlg.nButton())
				+ L", radio=" + describeRadio(dlg.nRadioButton())
				+ L", checked=" + std::to_wstring(dlg.checked() ? 1 : 0));
		});

		// Put the whole block in the middle of the example area.
		coreLayout.define(layout).size(460, 260).gravityCenter();
	}

private:
	void setStatus(const std::wstring& message) {
		lblResult.text(message);
	}

	static std::wstring describeButton(int id) {
		std::wstring name;
		switch (id) {
		case IDOK: name = L"OK"; break;
		case IDCANCEL: name = L"Cancel"; break;
		case 101: name = L"Option A"; break;
		case 102: name = L"Option B"; break;
		default: name = L"unknown"; break;
		}
		return std::to_wstring(id) + L" (" + name + L")";
	}

	static std::wstring describeRadio(int id) {
		std::wstring name;
		switch (id) {
		case 0: name = L"none"; break;
		case 201: name = L"Radio one"; break;
		case 202: name = L"Radio two"; break;
		default: name = L"unknown"; break;
		}
		return std::to_wstring(id) + L" (" + name + L")";
	}
};
