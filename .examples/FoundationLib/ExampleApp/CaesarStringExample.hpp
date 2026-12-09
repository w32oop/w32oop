#pragma once
#include "../../../w32use.hpp"

class CaesarStringExample : public ChildControlWindow {
public:
	CaesarStringExample(HWND parent) : ChildControlWindow(parent, L"", 1, 1) {}

protected:
	LinearLayout coreLayout;
	ConstraintLayout layout;
	Static sTextRaw; Edit textRaw;
	Static sTextOut; Edit textOut;
	Static sPasswrd; Edit passwrd;
	Button encrypt, decrypt;
	LinearLayout layout2;

	void setup_event_handlers() override {
		setLayoutManager(&coreLayout);
	}

	void doAction(bool isEncrypt, EventData&) {
		using namespace std;
		wstring old = textRaw.text();
		string mbText = w32oop::util::str::encodings::utf16_utf8(old);
		if (!isEncrypt) {
			// parse the \x
			string parsedText;
			for (size_t i = 0; i < mbText.length(); ++i) {
				if (mbText[i] == '\\' && i + 3 < mbText.length() && mbText[i + 1] == 'x') {
					string hexStr = mbText.substr(i + 2, 2);
					char* endPtr;
					long byteVal = strtol(hexStr.c_str(), &endPtr, 16);
					if (*endPtr == '\0') {
						parsedText.push_back(static_cast<char>(byteVal));
						i += 3;
						continue;
					}
				}
				parsedText.push_back(mbText[i]);
			}
			mbText = parsedText;
		}
		signed char pass = 0;
		try {
			long long i = std::stoll(passwrd.text(), nullptr, 0);
			pass = (decltype(pass))(i % 128);
		}
		catch (std::exception& exc) {
			dialog::TaskDialog().owner(hwnd).title(L"Error").instruction(L"Invalid password")
				.content(w32oop::util::str::converts::str_wstr(typeid(exc).name() + ": "s + exc.what()))
				.common_buttons(TDCBF_CANCEL_BUTTON).icon(TD_ERROR_ICON).show(); return;
		}
		string out((PCSTR)w32oop::util::caesar::es(mbText, (isEncrypt ? -1 : 1) * pass), mbText.size());
		std::string outStrBuf;
		if (!isEncrypt) outStrBuf = out;
		else for (auto& i : out) {
			if ((unsigned char)i >= 0x20 && (unsigned char)i <= 0x7E) outStrBuf.push_back(i);
			else outStrBuf.append(std::format("\\x{:02x}", (unsigned char)i));
		}
		textOut.text(w32oop::util::str::encodings::utf8_utf16(outStrBuf));
	}

	void onCreated() override {
		sTextRaw.create(this, L"Text:");
		textRaw.create(this, L"");
		sTextOut.create(this, L"Output:");
		textOut.create(this, L""); textOut.readonly(true);
		sPasswrd.create(this, L"Password:");
		passwrd.create(this, L"");
		encrypt.create(this, L"&Encrypt");
		decrypt.create(this, L"&Decrypt");

		layout.define(sTextRaw).constraintStart_toStartOf(nullptr).constraintTop_toTopOf(nullptr)
			.width(60).height(20);
		layout.define(textRaw).constraintStart_toEndOf(sTextRaw).constraintTop_toTopOf(nullptr)
			.constraintEnd_toEndOf(nullptr).width(layout.MATCH_CONSTRAINT).height(20).marginLeft(10);

		layout.define(sTextOut).constraintStart_toStartOf(nullptr).constraintTop_toBottomOf(sTextRaw)
			.width(60).height(20).marginTop(10);
		layout.define(textOut).constraintStart_toEndOf(sTextOut).constraintTop_toBottomOf(sTextRaw)
			.constraintEnd_toEndOf(nullptr).width(layout.MATCH_CONSTRAINT).height(20).marginLeft(10).marginTop(10);

		layout.define(sPasswrd).constraintStart_toStartOf(nullptr).constraintTop_toBottomOf(sTextOut)
			.width(60).height(20).marginTop(10);
		layout.define(passwrd).constraintStart_toEndOf(sTextOut).constraintTop_toBottomOf(sTextOut)
			.constraintEnd_toEndOf(nullptr).width(layout.MATCH_CONSTRAINT).height(20).marginLeft(10).marginTop(10);

		layout2.orientation(LinearLayout::Orientation::Horizontal);
		layout2.define(encrypt).weight(1).height(layout2.MATCH_PARENT);
		layout2.define(decrypt).weight(1).height(layout2.MATCH_PARENT).marginLeft(10);
		layout.define(layout2).constraintStart_toStartOf(nullptr).constraintEnd_toEndOf(nullptr)
			.constraintTop_toBottomOf(sPasswrd).width(layout.MATCH_CONSTRAINT).height(30).marginTop(10);

		coreLayout.define(layout).margin(10).width(400).gravityCenter();

		encrypt.onClick(std::bind(&CaesarStringExample::doAction, this, true, std::placeholders::_1));
		decrypt.onClick(std::bind(&CaesarStringExample::doAction, this, false, std::placeholders::_1));
	}
};
