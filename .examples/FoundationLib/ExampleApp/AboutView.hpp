#pragma once
#include "../../../w32use.hpp"
#include "resource.h"

class AboutView : public ChildControlWindow {
public:
	AboutView(HWND parent) : ChildControlWindow(parent, L"", 1, 1) {}

protected:
	ConstraintLayout layout;
	Edit text;

	void setup_event_handlers() override {
		setLayoutManager(&layout);
	}

	void onCreated() override {
		text.set_parent(this);
		text.create(L"", 1, 1, 0, 0, Edit::STYLE | ES_READONLY | ES_AUTOHSCROLL | WS_HSCROLL |
			ES_AUTOVSCROLL | WS_VSCROLL | ES_MULTILINE | ES_WANTRETURN);
		layout.define(text)
			.constraintStart_toStartOf(nullptr).constraintEnd_toEndOf(nullptr)
			.constraintTop_toTopOf(nullptr).constraintBottom_toBottomOf(nullptr)
			.width(layout.MATCH_CONSTRAINT).height(layout.MATCH_CONSTRAINT)
			.margin(10);

		WCHAR buffer[4096]{};
		LoadStringW(GetModuleHandleW(NULL), IDS_STRING101, buffer, 4096);
		text.text(w32oop::util::str::operations::toReplaced(buffer, L"{version}",
			w32oop::util::str::converts::str_wstr(w32oop::version_string())));
	}
};
