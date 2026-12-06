#pragma once
#include "../../../w32use.hpp"

class RgbColorExample : public ChildControlWindow {
public:
	RgbColorExample(HWND parent) : ChildControlWindow(parent, L"", 1, 1) {}

protected:
	LinearLayout coreLayout;
	ConstraintLayout layout;
	StaticEx text;
	StaticEx colorText; Edit color; Button colorChoose;
	StaticEx bgcolorText; Edit bgcolor; Button bgcolorChoose;
	StatusBar statu;

	void setup_event_handlers() override {
		setLayoutManager(&coreLayout);
	}

	std::optional<COLORREF> chooseColor(DWORD current) {
		CHOOSECOLOR cc{};               // common dialog box structure 
		static COLORREF acrCustClr[16]; // array of custom colors 
		static DWORD rgbCurrent;        // initial color selection

		// Initialize CHOOSECOLOR
		cc.lStructSize = sizeof(cc);
		cc.hwndOwner = hwnd;
		cc.lpCustColors = (LPDWORD)acrCustClr;
		//cc.rgbResult = rgbCurrent;
		cc.rgbResult = current;
		cc.Flags = CC_FULLOPEN | CC_RGBINIT;

		if (ChooseColorW(&cc) == TRUE) {
			rgbCurrent = cc.rgbResult;
			return cc.rgbResult;
		}
		return std::nullopt;
	}

	void onChooseColor(Edit* targetBox, EventData&) {
		COLORREF cur = 0;
		try {
			cur = ParseRgbColorRt(color.text());
		}
		catch (...) {}
		auto value = chooseColor(cur);
		if (value.has_value()) {
			auto value2 = value.value();
			targetBox->text(std::format(L"#{:02X}{:02X}{:02X}",
				GetRValue(value2), GetGValue(value2), GetBValue(value2)));
			EventData temp;
			update2(temp);
		}
	}

	void update2(EventData&) {
		try {
			text.color(ParseRgbColorRt(color.text()));
			statu.set_text(0, L"Color updated");
		}
		catch (std::exception& exc) {
			statu.set_text(0, w32oop::util::str::converts::str_wstr(exc.what()));
		}
		try {
			text.backgroundColor(ParseRgbColorRt(bgcolor.text()));
			statu.set_text(1, L"Background updated");
		}
		catch (std::exception& exc) {
			statu.set_text(1, w32oop::util::str::converts::str_wstr(exc.what()));
		}
	}

	void onCreated() override {
		text.create(this, L"Here is the static text", 1, 1, 0, 0, Static::STYLE | SS_CENTERIMAGE);
		text.get_font_object().size(16); text.update_font();
		layout.define(text).constraintStart_toStartOf(nullptr).constraintEnd_toEndOf(nullptr)
			.constraintTop_toTopOf(nullptr).width(layout.MATCH_CONSTRAINT).height(30);

		colorText.backgroundColor(RgbColor("#fff"));
		colorText.create(this, L"Color:", 1, 1, 0, 0, Static::STYLE | SS_CENTERIMAGE);
		color.create(this, L"#000"); color.font(Font(L"Consolas"));
		colorChoose.create(this, L"…");
		layout.define(colorText).constraintStart_toStartOf(nullptr).constraintTop_toBottomOf(text)
			.width(80).height(30).marginTop(10);
		layout.define(colorChoose).constraintEnd_toEndOf(nullptr).constraintTop_toBottomOf(text)
			.width(30).height(30).marginTop(10);
		layout.define(color).constraintStart_toEndOf(colorText).constraintEnd_toStartOf(colorChoose)
			.constraintTop_toBottomOf(text).width(layout.MATCH_CONSTRAINT).height(30)
			.marginTop(10).marginStart(10).marginEnd(10);

		bgcolorText.backgroundColor(RgbColor("#fff"));
		bgcolorText.create(this, L"Background:", 1, 1, 0, 0, Static::STYLE | SS_CENTERIMAGE);
		bgcolor.create(this, L"#fff"); bgcolor.font(Font(L"Consolas"));
		bgcolorChoose.create(this, L"…");
		layout.define(bgcolorText).constraintStart_toStartOf(nullptr).constraintTop_toBottomOf(colorText)
			.width(80).height(30).marginTop(10);
		layout.define(bgcolorChoose).constraintEnd_toEndOf(nullptr).constraintTop_toBottomOf(colorText)
			.width(30).height(30).marginTop(10);
		layout.define(bgcolor).constraintStart_toEndOf(bgcolorText).constraintEnd_toStartOf(bgcolorChoose)
			.constraintTop_toBottomOf(colorText).width(layout.MATCH_CONSTRAINT).height(30)
			.marginTop(10).marginStart(10).marginEnd(10);

		statu.create(this, L"");
		int widths[]{ 250, -1 };
		statu.set_parts(2, widths);
		layout.define(statu).constraintStart_toStartOf(nullptr).constraintTop_toTopOf(nullptr).width(1).height(1);

		color.onChange(std::bind(&RgbColorExample::update2, this, std::placeholders::_1));
		bgcolor.onChange(std::bind(&RgbColorExample::update2, this, std::placeholders::_1));
		colorChoose.onClick(std::bind(&RgbColorExample::onChooseColor, this, &color, std::placeholders::_1));
		bgcolorChoose.onClick(std::bind(&RgbColorExample::onChooseColor, this, &bgcolor, std::placeholders::_1));

		EventData tmp;
		update2(tmp);
		statu.set_text(0, L"Ready");
		statu.set_text(1, L"");

		coreLayout.define(layout).width(300).margin(10).gravityCenter();
	}
};
