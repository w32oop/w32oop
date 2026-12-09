#pragma once
#include "../../../w32use.hpp"

#pragma comment(lib, "bcrypt.lib")
static BYTE myrand() {
	BYTE buf = 0;
	NTSTATUS st = BCryptGenRandom(NULL, &buf, sizeof(buf), BCRYPT_USE_SYSTEM_PREFERRED_RNG);
	if (!BCRYPT_SUCCESS(st)) {
		RaiseFailFastException(0, 0, 1);
		abort();
	}
	return buf;
}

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
		lblHint.create(L"Some useful quick functions", 1, 1);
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
			TaskDialog dlg, dlg2;
			int myState = 0;
			// Both declarative and imperative are supported!
			auto hyperlinkHandler = [&dlg](std::wstring link) -> bool {
				if (link == L"update1") dlg.title(L"New title").content(L"New contents are here now!\nDo "
					L"you want to <a href=\"update2\">try more</a>?").footer(L"Updated footer!");
				else if (link == L"update2") dlg.content(L"update without resizing", true);
				else if (link == L"enable1") dlg.set_radio_button_attributes(202, {
					.disabled = false
				}); // imperative
				else if (link == L"enable2") dlg.set_button_enabled(IDOK, false);
				else if (link == L"copyme!") {
					TaskDialog dlg2 = dlg.asConfiguration();
					dlg2.owner(dlg.get_window_handle()).footer(L"Important: For security reasons "
						L"event handlers will not be copied! You need to manually re-configure them "
						L"otherwise will like this example").show();
				}
				else if (link == L"updicon") {
					dlg.update_icon(TD_INFORMATION_ICON);
					dlg.update_footer_icon(TD_WARNING_ICON);
				}
				else if (link == L"testevt") {
					TaskDialog d;
					d.owner(dlg.get_window_handle()).title(L"Test Event Callbacks")
						.icon(TaskDialog::Icon::Information)
						.content(L"You will be unable to close unless you read agreement!\n"
							L"<a href=\"read\">Read agreement</a>\n")
						.extra_content(L"You can <a href=\"x\">Click me</a> to force close!\nA lot of"
							L" text is here.\ntext...\ntext text...\ntext text text......\nYou can <a "
							L"href=\"mdf\">Modify the 0x203</a>")
						.checkbox_text(L"I don't agree the agreement")
						.default_checked()
						.common_buttons(TDCBF_CANCEL_BUTTON)
						.add_button({ 0x101, L"Continue", {
							.checkbox_require_not_checked = true,
							.require_radio_button_id = 0x201
						} })
						.add_radio_button({ 0x201, L"I have viewed the agreement", { .disabled = true } })
						.add_radio_button({ 0x202, L"I have not viewed the agreement" })
						.add_radio_button({ 0x203, L"Option 3", { .disabled = true, .checkbox_required = true } })
						.default_radio_button(0x202)
						.onButtonClicked([&d](int id) {
							if (id == 0x101) return true;
							dialog::alert(d.get_window_handle(), L"You are clicking " + std::to_wstring(id));
							return false;
						})
						.onRadioChecked([&d](int id) {
							if (id == 0x203) {
								dialog::TaskDialog().title(L"text").icon(dialog::TaskDialog::Icon::Information)
									.main_instruction(L"Chose 0x203")
									.common_buttons(TDCBF_CANCEL_BUTTON)
									.owner(d.get_window_handle()).show();
								return false;
							}
							return true;
						})
						.onCheckboxChecked([&d](bool checked) {
							if (!checked) {
								dialog::alert(d.get_window_handle(), L"I am angry! You did not "
									"view the agreement! :(", L"Angry!", TD_ERROR_ICON);
								return false;
							}
							return true;
						})
						.onExpandedOrCollapsed([&d](bool expanded) {
							d.set_radio_button_attributes(0x201, { .disabled = !expanded });
							return true;
						})
						.onHyperlink([&d](std::wstring link) -> bool {
							if (link == L"x") {
								d.close();
							}
							if (link == L"read") {
								if (dialog::confirm(d.get_window_handle(), L"Here is the agreement content"))
									d.onCheckboxChecked(nullptr).check_checkbox(false);
							}
							if (link == L"mdf") {
								auto newAttr = d.get_radio_button_attributes(0x203);
								newAttr.disabled = !newAttr.disabled;
								d.set_radio_button_attributes(0x203, newAttr);
							}
							return true;
						})
						.show();
					d.ensureClosed();
					dialog::alert(NULL, L"Result: " + std::to_wstring(d.nButton()));
				}
				else dialog::alert(dlg.get_window_handle(), L"You clicked: " + link);
				return true;
			};
			dlg2.owner(hwnd)
				.title(L"Custom TaskDialog")
				.instruction(L"Timeout: 60000")
				.content(L"You can put contents here. And <a href=\"link1\">links</a> supported.")
				.footer(L"Footer text")
				.footer_icon(IDI_INFORMATION)
				.extra_content(L"This is the details text. You can even <a href=\"update1\">update texts</a>"
					L" programmatically.\n<A href=\"enable1\">Click me to enable radio two</a>\nOr <a href=\""
					L"enable2\">disable OK button</a>\n<a href=\"copyme!\">Copy a TaskDialog</a>\nYou can also:"
					L"\n<a href=\"testevt\">Test Event Callbacks</a>\n<a href=\"updicon\">Update Icon</a>")
				.checkbox_text(L"Check me to continue")
				.icon(TaskDialog::Icon::Shield)
				.closable()
				.common_buttons(TDCBF_OK_BUTTON | TDCBF_CANCEL_BUTTON)
				.add_button({ 101, L"Next Page", { .elevation_icon = true, .checkbox_required = true } })
				.add_button({ 102, L"Option B", { .require_radio_button_id = 202 } }) // declarative
				.add_radio_button({ 201, L"Radio one" })
				.add_radio_button({ 202, L"Radio two (check this to use option B)", { .disabled = true } })
				.default_button(101)
				.no_default_radio_button()
				.use_command_links()
				.default_expanded()
				.default_checked()
				.timeout(60000)
				.onHyperlink(hyperlinkHandler)
				.onCreated([](HWND hwnd2) { return dialog::confirm(hwnd2, L"Dialog created! Continue?"); })
				.onHelp([&dlg]() { dialog::alert(dlg.get_window_handle(), L"This is help!"); return true; })
				.onButtonClicked([&dlg, &myState, &hyperlinkHandler](int btnId) -> bool {
					if (btnId != 101) return true;
					dlg.prepare_navigate()
						.title(L"Next Step Page").instruction(L"This is the step 2").content(L"New content (timeout: 20000)")
						.extra_content(L"Detailed information and <a href=\"link2"
							L"\">links</a> present in the extra content slot\nYou can put many content here")
						.footer(L"You can <a href=\"copyme!\">Copy a TaskDialog</a> now and see it is different")
						.closable().size_to_content().set_buttons({})
						.add_button({ 103, L"Next", { .elevation_icon = true, .checkbox_required = true } })
						.checkbox_text(L"Please check me")
						.default_checked(myrand() % 2)
						.common_buttons(TDCBF_CANCEL_BUTTON)
						.default_button(103)
						.timeout(20000)
						.onHyperlink(hyperlinkHandler)
						.onButtonClicked([&dlg, &myState, &hyperlinkHandler](int btnId) -> bool {
							if (btnId != 103) return true;
							dlg.prepare_navigate()
								.title(L"Final Page")
								.instruction(L"This is the final step")
								.content(L"Final content\n\n<a href=\"e\">Make Error</a>")
								.progress_bar()
								.common_buttons(TDCBF_OK_BUTTON)
								.onHyperlink([&dlg, &myState](std::wstring href) -> bool {
									if (href == L"e") {
										auto temp = dlg.get_progress_bar();
										temp.indeterminate = false;
										temp.state = PBST_ERROR;
										dlg.set_progress_bar(temp);
										dlg.set_button_enabled(IDOK);
										myState = 9999;
									}
									return true;
								})
								.onTimer([&dlg, &myState](ULONGLONG duration) -> bool {
									switch (myState) {
									case 0:
										if (duration < 1000) break;
										dlg.set_progress_bar(dialog::TaskDialog::ProgressBarOptionsEx(true));
										myState = 1;
										break;
									case 1:
										if (duration < 2000) break;
										dlg.set_progress_bar(dialog::TaskDialog::ProgressBarOptionsEx(std::false_type{}));
										myState = 2;
										break;
									case 2:
										dlg.set_progress_bar(dialog::TaskDialog::ProgressBarOptionsEx(0, 20, 2));
										myState = 3;
										break;
									case 3:
										if (duration >= 4000) {
											auto temp = dlg.get_progress_bar();
											++temp;
											dlg.set_progress_bar(std::move(temp));
											myState = 4;
										}
										break;
									case 4:
										if (duration >= 5000) {
											auto temp = dlg.get_progress_bar();
											temp += 2;
											dlg.set_progress_bar(temp);
											myState = 5;
										}
										break;
									case 5:
										if (duration < 8000) break;
										dlg.set_progress_bar(dialog::TaskDialog::ProgressBarOptions{0, 20, 8});
										myState = 6;
										break;
									case 6:
										if (duration >= 10000) {
											auto temp = dlg.get_progress_bar();
											temp.state = PBST_PAUSED;
											dlg.set_progress_bar(temp);
											myState = 7;
										}
										break;
									case 7:
										if (duration < 12000) break;
										dlg.set_progress_bar_state(PBST_NORMAL);
										dlg.set_button_enabled(IDOK, true);
										myState = 8;
										break;
									case 8:
										if (duration < 15000) break;
										dlg.set_progress_bar({0, 20, 12});
										myState = 9;
										break;
									case 9:
										if (duration < 18000) break;
										dlg.set_progress_bar_pos(15);
										myState = 10;
										break;
									case 10:
										if (duration < 25000) break;
										dlg.set_progress_bar_pos(20);
										myState = 11;
										break;
									}
									return true;
								})
								.onNavigated([&dlg](HWND hWnd) -> bool {
									Window::center(hWnd, GetParent(hWnd));
									dlg.set_button_enabled(IDOK, false);
									return true;
								})
								.onButtonClicked([&myState](int btn)->bool {
									if (btn != IDCANCEL) return true;
									// The dialog close button (Esc, Alt+F4, System menu, ...) are mapped to IDCANCEL
									// so we can prevent IDCANCEL to prevent close (even if we have only IDOK button)
									return myState > 7;
								})
								.closeable()
								.navigate();
							return false;
						}).navigate();
					return false;
				});
			dlg = std::move(dlg2);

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
		case 103: name = L"Next"; break;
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
