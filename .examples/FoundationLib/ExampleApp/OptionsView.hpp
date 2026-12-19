#pragma once
#include "../../../w32use.hpp"

class OptionsView : public ChildControlWindow {
public:
	OptionsView(HWND parent) : ChildControlWindow(parent, L"", 1, 1) {}

protected:
	LinearLayout coreLayout;
	ConstraintLayout layout;
	
	Static desc;
	CheckBox
		DebugMode,
		DisableDialogWindowHandling,
		DisableAcceleratorHandling,
		EnableHotkey,
		EnableGlobalHotkey,
		QuitWhenWindowAllClosed,
		DisableFrameworkDpiVirtualization,
		DisableFrameworkFocusManagement,
		DisableNonClientDpiScaling;
	Button reloop, rerun, runnew;

	COLORREF get_window_background_color() override {
		return RgbColor(0xf0f0f0);
	}

	void setup_event_handlers() override {
		setLayoutManager(&coreLayout);
	}

	void onCreated() override {
#define DefineOption(Name, PrevName, Extra) \
		Name.create(this, L ## # Name " (" + std::to_wstring(Window::Option_ ## Name) + L") " Extra); \
		Name.check(Window::get_global_option(Window::Option_ ## Name)); \
		Name.onChanged([this](EventData&) { Window::set_global_option(Window::Option_ ## Name, Name.checked() ? 1 : 0); }); \
		layout.define(Name).constraintStart_toStartOf(nullptr).constraintEnd_toEndOf(nullptr) \
			.constraintTop_toBottomOf(PrevName).width(ConstraintLayout::MATCH_CONSTRAINT).height(20).marginTop(5);

		desc.create(this, L"Description: Options change with * take effect only after a new message loop; with ** take "
			L"effect only after new application windows.\tWarning: Some features are convenient. If you disable them "
			L"explicitly, please make sure you have your own ways to implement them to avoid breaking user experience.");
		layout.define(desc).constraintStart_toStartOf(nullptr).constraintEnd_toEndOf(nullptr)
			.constraintTop_toTopOf(nullptr).width(ConstraintLayout::MATCH_CONSTRAINT).height(70);

		DefineOption(DebugMode, desc, "");
		DefineOption(DisableDialogWindowHandling, DebugMode, "*");
		DefineOption(DisableAcceleratorHandling, DisableDialogWindowHandling, "*");
		DefineOption(EnableHotkey, DisableAcceleratorHandling, "*");
		DefineOption(EnableGlobalHotkey, EnableHotkey, "*");
		DefineOption(QuitWhenWindowAllClosed, EnableGlobalHotkey, "*");
		DefineOption(DisableFrameworkDpiVirtualization, QuitWhenWindowAllClosed, "**");
		DefineOption(DisableFrameworkFocusManagement, DisableFrameworkDpiVirtualization, "");
		DefineOption(DisableNonClientDpiScaling, DisableFrameworkFocusManagement, "*");

		reloop.create(this, L"Rerun Message Loop");
		reloop.onClick([this](EventData&) {
			PostQuitMessage(0x1001);
		});
		layout.define(reloop).constraintStart_toStartOf(nullptr).constraintEnd_toEndOf(nullptr)
			.constraintTop_toBottomOf(DisableNonClientDpiScaling)
			.width(ConstraintLayout::MATCH_CONSTRAINT).height(30).marginTop(10);

		rerun.create(this, L"Recreate Application");
		rerun.onClick([this](EventData&) {
			PostQuitMessage(0x1002);
		});
		layout.define(rerun).constraintStart_toStartOf(nullptr).constraintEnd_toEndOf(nullptr)
			.constraintTop_toBottomOf(reloop)
			.width(ConstraintLayout::MATCH_CONSTRAINT).height(30).marginTop(10);

		runnew.create(this, L"Run New Instance Using Specific Options");
		runnew.onClick([this](EventData&) {
			PostQuitMessage(0x1003);
		});
		layout.define(runnew).constraintStart_toStartOf(nullptr).constraintEnd_toEndOf(nullptr)
			.constraintTop_toBottomOf(rerun)
			.width(ConstraintLayout::MATCH_CONSTRAINT).height(30).marginTop(10);

		coreLayout.define(layout).width(450).margin(10).gravityCenter();
#undef DefineOption
	}
};
