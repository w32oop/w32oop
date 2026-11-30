#pragma once
#include "../../../w32use.hpp"
#include <shellapi.h>

// ListView example.
//
// The framework ListView is owner-data only. The application never sees
// NMLVDISPINFO or NMLVFINDITEM: onGetItem() returns one cell at a time and
// onFindItem() implements keyboard search. The framework keeps the returned
// text alive for as long as the control may need it.
//
// Things worth noticing:
//   * LVS_OWNERDATA is part of every ListView::STYLE_* constant; the control
//     refuses to be created without it
//   * item text and images come from onGetItem(); item_text() can be used to
//     fetch the same text programmatically
//   * the view mode is switched at runtime between report, icon, small icon
//     and list; in the icon views the large image list is used
//   * both image lists below are the shell's shared system image lists. The
//     ListView only borrows the handles; it never destroys them, and any
//     number of list views may share them
//
// Layout: the ListView is constrained to the parent's top, left and right
// edges and to the top of the button row below it, so it fills all remaining
// client space while the rows stay pinned below.
class ListViewExample : public ChildControlWindow {
public:
	ListViewExample(HWND parent) : ChildControlWindow(parent, L"ListView example", 1, 1) {}

protected:
	ConstraintLayout layout;

	ListView list;
	Static lblInfo;

	Button btnReport, btnIcon, btnSmallIcon, btnList;
	Button btnSelect, btnClearSelection, btnFullRow;
	CheckBox chkMulti;

	static constexpr int itemCount = 1000;
	int smallIconIndex = 0;
	int largeIconIndex = 0;
	int nextSelection = 0;

	void setup_event_handlers() override {
		setLayoutManager(&layout);
	}

	void onCreated() override {
		createList();
		createButtons();
		createInfo();
		updateInfo(L"Ready.");
	}

	void createList() {
		list.set_parent(this);
		list.create(L"", 1, 1);
		list.add_column(L"Item", 220);
		list.add_column(L"Value", 160);
		list.add_column(L"Parity", 100);
		list.set_item_count(itemCount);

		// The shell owns these image lists and many controls share them. The
		// ListView must never destroy them, and the same handle could also be
		// assigned to another ListView instance.
		WCHAR sysdir[260]{};
		GetSystemDirectoryW(sysdir, 260);
		sysdir[3] = 0;

		SHFILEINFOW info{};
		auto hSmallImages = reinterpret_cast<HIMAGELIST>(SHGetFileInfoW(
			sysdir, 0, &info, sizeof(info), SHGFI_SYSICONINDEX | SHGFI_SMALLICON));
		smallIconIndex = info.iIcon;
		list.set_small_image_list(hSmallImages);

		auto hLargeImages = reinterpret_cast<HIMAGELIST>(SHGetFileInfoW(
			sysdir, 0, &info, sizeof(info), SHGFI_SYSICONINDEX | SHGFI_LARGEICON));
		largeIconIndex = info.iIcon;
		list.set_large_image_list(hLargeImages);

		// One cell at a time. No Windows notification structures here.
		list.onGetItem([this](int row, int column) {
			ListView::Item item;
			switch (column) {
			case 0: item.text = L"Item " + std::to_wstring(row); break;
			case 1: item.text = std::to_wstring(static_cast<long long>(row) * row); break;
			default: item.text = (row % 2) ? L"odd" : L"even"; break;
			}
			// Icon view uses the large image list, all other views use the
			// small one, and each list has its own index space.
			item.image = column ? -1 : ((list.get_view() == ListView::View::Icon)
				? largeIconIndex : smallIconIndex);
			return item;
		});

		// Case-insensitive prefix search.
		list.onFindItem([](const std::wstring& text, int start) -> int {
			if (text.empty()) return -1;
			int first = start;
			if (first < 0 || first >= itemCount) first = 0;
			for (int i = 0; i < itemCount; ++i) {
				const int row = (first + i) % itemCount;
				const std::wstring candidate = L"Item " + std::to_wstring(row);
				if (_wcsnicmp(candidate.c_str(), text.c_str(), text.size()) == 0) {
					return row;
				}
			}
			return -1;
		});

		list.onChanged([this](EventData&) {
			updateInfo(L"Item changed.");
		});
		list.onClick([this](EventData&) {
			updateInfo(L"Left click.");
		});
		list.onDblclick([this](EventData&) {
			updateInfo(L"Item double-clicked.");
		});
		list.onRightClick([this](EventData&) {
			updateInfo(L"Right click.");
		});
		list.onRightDblclick([this](EventData&) {
			updateInfo(L"Right double-click.");
		});
		list.onActivated([this](EventData&) {
			updateInfo(L"Item activated.");
		});
		list.onDragStart([this](EventData&) {
			updateInfo(L"Left drag start.");
		});
		list.onRightDragStart([this](EventData&) {
			updateInfo(L"Right drag start.");
		});
		list.onKeyDown([this](EventData& ev) {
			auto* info = reinterpret_cast<NMLVKEYDOWN*>(ev.lParam);
			updateInfo(L"Key down: " + std::to_wstring(info->wVKey));
		});
		list.onColumnClick([this](EventData& ev) {
			auto* info = reinterpret_cast<NMLISTVIEW*>(ev.lParam);
			updateInfo(L"Column " + std::to_wstring(info->iSubItem) + L" clicked.");
		});
		list.onContextMenu([this](const ListView::ContextMenuInfo& info) {
			Menu({ MenuItem(L"Example menu", 1, [this] {
				alert(L"Callback is called!");
			}) }).pop(info.screenPos, this);
		});

		// Fill the space above the fixed rows. A MATCH_CONSTRAINT axis needs
		// both anchors, otherwise it resolves to the intrinsic size.
		layout.define(list).width(layout.MATCH_CONSTRAINT).height(layout.MATCH_CONSTRAINT)
			.constraintStart_toStartOf(nullptr).marginStart(10)
			.constraintEnd_toEndOf(nullptr).marginEnd(10)
			.constraintTop_toTopOf(nullptr).marginTop(10)
			.constraintBottom_toTopOf(btnReport).marginBottom(8);
	}

	void createButtons() {
		// Row 1: switch the view mode at runtime.
		btnReport.set_parent(this);
		btnReport.create(L"Report", 1, 1);
		layout.define(btnReport).width(112).height(26)
			.constraintStart_toStartOf(list)
			.constraintBottom_toTopOf(btnSelect).marginBottom(6);

		btnIcon.set_parent(this);
		btnIcon.create(L"Icon", 1, 1);
		layout.define(btnIcon).width(112).height(26)
			.constraintStart_toEndOf(btnReport).marginStart(8)
			.constraintTop_toTopOf(btnReport);

		btnSmallIcon.set_parent(this);
		btnSmallIcon.create(L"Small icon", 1, 1);
		layout.define(btnSmallIcon).width(112).height(26)
			.constraintStart_toEndOf(btnIcon).marginStart(8)
			.constraintTop_toTopOf(btnReport);

		btnList.set_parent(this);
		btnList.create(L"List", 1, 1);
		layout.define(btnList).width(112).height(26)
			.constraintStart_toEndOf(btnSmallIcon).marginStart(8)
			.constraintTop_toTopOf(btnReport);

		// Row 2: selection and the application-controlled extended style.
		btnSelect.set_parent(this);
		btnSelect.create(L"Select next", 1, 1);
		layout.define(btnSelect).width(150).height(26)
			.constraintStart_toStartOf(btnReport)
			.constraintBottom_toTopOf(chkMulti).marginBottom(6);

		btnClearSelection.set_parent(this);
		btnClearSelection.create(L"Clear selection", 1, 1);
		layout.define(btnClearSelection).width(150).height(26)
			.constraintStart_toEndOf(btnSelect).marginStart(8)
			.constraintTop_toTopOf(btnSelect);

		btnFullRow.set_parent(this);
		btnFullRow.create(L"Toggle full row", 1, 1);
		layout.define(btnFullRow).width(150).height(26)
			.constraintStart_toEndOf(btnClearSelection).marginStart(8)
			.constraintTop_toTopOf(btnSelect);

		chkMulti.set_parent(this);
		chkMulti.create(L"Multi-select", 1, 1);
		chkMulti.check(list.multiple());
		layout.define(chkMulti).width(140).height(22)
			.constraintStart_toStartOf(btnSelect)
			.constraintBottom_toTopOf(lblInfo).marginBottom(6);
		chkMulti.onChanged([this](EventData&) {
			list.multiple(chkMulti.checked());
			updateInfo(chkMulti.checked() ? L"Multi-select enabled." : L"Single selection.");
		});

		btnReport.onClick([this](EventData&) {
			list.set_view(ListView::View::Report);
			updateInfo(L"Report view.");
		});
		btnIcon.onClick([this](EventData&) {
			list.set_view(ListView::View::Icon);
			updateInfo(L"Icon view.");
		});
		btnSmallIcon.onClick([this](EventData&) {
			list.set_view(ListView::View::SmallIcon);
			updateInfo(L"Small icon view.");
		});
		btnList.onClick([this](EventData&) {
			list.set_view(ListView::View::List);
			updateInfo(L"List view.");
		});
		btnSelect.onClick([this](EventData&) {
			nextSelection = (nextSelection + 37) % itemCount;
			list.set_selection_state(true, nextSelection);
			updateInfo(L"Selected item " + std::to_wstring(nextSelection) + L".");
		});
		btnClearSelection.onClick([this](EventData&) {
			list.clear_selection();
			updateInfo(L"Selection cleared.");
		});
		btnFullRow.onClick([this](EventData&) {
			list.full_row_select(!list.full_row_select());
			updateInfo(L"Extended style toggled.");
		});
	}

	void createInfo() {
		lblInfo.set_parent(this);
		lblInfo.create(L"", 1, 1);
		layout.define(lblInfo).width(layout.MATCH_CONSTRAINT).height(52)
			.constraintStart_toStartOf(nullptr).marginStart(10)
			.constraintEnd_toEndOf(nullptr).marginEnd(10)
			.constraintBottom_toBottomOf(nullptr).marginBottom(10);
	}

	static const wchar_t* viewName(ListView::View view) {
		switch (view) {
		case ListView::View::Icon: return L"Icon";
		case ListView::View::SmallIcon: return L"Small icon";
		case ListView::View::List: return L"List";
		case ListView::View::Report: return L"Report";
		}
		return L"Unknown";
	}

	void updateInfo(const std::wstring& message) {
		if (!lblInfo.created()) return;
		const std::vector<int> selected = list.get_selected_items();
		std::wstring text = message;
		text += L"\r\nView: ";
		text += viewName(list.get_view());
		text += L" | Virtual items: " + std::to_wstring(list.item_count());
		text += L" | Selected: ";
		if (selected.empty()) {
			text += L"none";
		}
		else {
			constexpr size_t shown = 5;
			for (size_t i = 0; i < selected.size() && i < shown; ++i) {
				if (i) text += L", ";
				text += std::to_wstring(selected[i]);
			}
			if (selected.size() > shown) text += L", ...";
			text += L" (" + std::to_wstring(selected.size()) + L")";
		}
		text += L"\r\nExtended style: ";
		text += (list.extended_view_style() & LVS_EX_FULLROWSELECT) ? L"full row" : L"default";
		lblInfo.text(text);
	}
};
