#pragma once
#include "../../../w32use.hpp"

#pragma region Examples import
#include "StaticExample.hpp"
#include "StaticExExample.hpp"
#include "ButtonExample.hpp"
#include "EditExample.hpp"
#include "CheckBoxExample.hpp"
#include "ListBoxExample.hpp"
#include "ListViewExample.hpp"
#include "SimpleListViewExample.hpp"
#include "TrackBarExample.hpp"
#include "StatusBarExample.hpp"
#include "TaskDialogExample.hpp"
#include "RgbColorExample.hpp"
#include "CaesarStringExample.hpp"
#include "AboutView.hpp"
#include "OptionsView.hpp"
#pragma endregion


using MyExample = std::pair<std::wstring, std::function<std::shared_ptr<Window>(HWND)>>;
static const std::vector<MyExample> Examples {
	MyExample(L"--- [Controls] ---", [](HWND) { return nullptr; }),
	MyExample(L"Static", [](HWND parent) { return std::make_shared<StaticExample>(parent); }),
	MyExample(L"StaticEx", [](HWND parent) { return std::make_shared<StaticExExample>(parent); }),
	MyExample(L"Button", [](HWND parent) { return std::make_shared<ButtonExample>(parent); }),
	MyExample(L"Edit", [](HWND parent) { return std::make_shared<EditExample>(parent); }),
	MyExample(L"CheckBox", [](HWND parent) { return std::make_shared<CheckBoxExample>(parent); }),
	MyExample(L"ListBox", [](HWND parent) { return std::make_shared<ListBoxExample>(parent); }),
	MyExample(L"ListView", [](HWND parent) { return std::make_shared<ListViewExample>(parent); }),
	MyExample(L"SimpleListView", [](HWND parent) { return std::make_shared<SimpleListViewExample>(parent); }),
	MyExample(L"TrackBar", [](HWND parent) { return std::make_shared<TrackBarExample>(parent); }),
	MyExample(L"StatusBar", [](HWND parent) { return std::make_shared<StatusBarExample>(parent); }),
	MyExample(L"--- [Dialogs] ---", [](HWND) { return nullptr; }),
	MyExample(L"InputDialog", [](HWND parent) {
		InputDialog dlg(parent, L"Dialog Title", 500, 200);
		dlg.create();
		dlg.setMultiple();
		auto value = dlg.getInput<std::wstring>(L"Please input. Can multiple.", L"Default\r\npresent");
		dialog::TaskDialog().owner(parent).title(L"Input result").main_instruction(L"This is your input:")
			.content(value.value_or(L"You didn't input or cancelled input")).icon(TD_INFORMATION_ICON)
			.closable().show();
		return nullptr;
	}),
	MyExample(L"TaskDialog", [](HWND parent) { return std::make_shared<TaskDialogExample>(parent); }),
	MyExample(L"--- [Utilities] ---", [](HWND) { return nullptr; }),
	MyExample(L"RgbColor", [](HWND parent) { return std::make_shared<RgbColorExample>(parent); }),
	MyExample(L"CaesarString", [](HWND parent) { return std::make_shared<CaesarStringExample>(parent); }),
	MyExample(L"--- [Tests] ---", [](HWND) { return nullptr; }),
	MyExample(L"Benchmark", [](HWND hwnd) {
		if (!dialog::confirm(hwnd, L"Are you sure? This will create a lot of windows!!!", L"Warning")) return nullptr;
		std::vector<std::shared_ptr<Window>> ws;
		size_t s = 0;
		for (size_t i = 0; i < 1000; ++i) try {
			auto w = std::make_shared<SimpleListViewExample>(hwnd);
			w->create();
			w->show();
			ws.push_back(w);
			s = ws.size();
		}
		catch (std::exception& exc) {
			s = ws.size();
			ws.clear();
			dialog::alert(hwnd, std::format(L"Created {} windows then failed at #{}!\r\nError: {}", s, i + 1,
				w32oop::util::str::converts::str_wstr(exc.what())).c_str(),
				L"Benchmark");
			break;
		}
		dialog::alert(hwnd, std::format(L"Created {} windows", s).c_str(), L"Success");
		return nullptr;
	}),
	MyExample(L"--- [Advanced] ---", [](HWND) { return nullptr; }),
	MyExample(L"About", [](HWND parent) { return std::make_shared<AboutView>(parent); }),
	MyExample(L"Options", [](HWND parent) { return std::make_shared<OptionsView>(parent); }),
	MyExample(L"More", [](HWND parent) {
		Menu({
			MenuItem(L"Center main window", 1, [parent] { Window::center(parent, GetParent(parent)); }),
		}).pop();
		return nullptr;
	}),
	MyExample(L"Quit", [](HWND hwnd) {
		if (dialog::confirm(hwnd, L"Are you sure?", L"Quit"))
			PostMessageW(hwnd, WM_CLOSE, 0, 0);
		return nullptr;
	}),
};
