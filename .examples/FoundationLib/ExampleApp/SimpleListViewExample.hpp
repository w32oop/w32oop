#pragma once
#include "../../../w32use.hpp"
#include <shellapi.h>

// SimpleListView example.
//
// SimpleListView owns its rows: the application only supplies columns and
// rows. Item count, cell text, image index, keyboard search and cache
// invalidation are handled by the control, so this file has no
// LVN_GETDISPINFO / LVN_ODFINDITEM code and never calls onGetItem,
// onFindItem, set_item_count or invalidate_item_cache.
//
// The image lists below are the shell's shared system image lists: the
// control borrows the handles, never destroys them, and any number of
// controls may share them.
//
// Row editing buttons show add_row / insert_row / remove_row; the click
// handler reads a row back with get_row().
class SimpleListViewExample : public ChildControlWindow {
public:
	SimpleListViewExample(HWND parent) : ChildControlWindow(parent, L"SimpleListView example", 1, 1) {}

protected:
	ConstraintLayout layout;

	SimpleListView list;
	Static lblInfo;

	Button btnReport, btnIcon, btnSmallIcon, btnList;
	Button btnAdd, btnInsert, btnRemove, btnFullRow;

	int iconIndex = 0;

	void setup_event_handlers() override {
		setLayoutManager(&layout);
	}

	void onCreated() override {
		createList();
		createButtons();
		createInfo();
		updateInfo(L"Ready.");
	}

	static SimpleListView::Row makeRow(int index) {
		SimpleListView::Row row;
		row.cells = {
			L"Item " + std::to_wstring(index),
			std::to_wstring(static_cast<long long>(index) * index),
			(index % 2) ? L"odd" : L"even",
		};
		return row;
	}

	void createList() {
		list.set_parent(this);
		list.create(L"", 1, 1);
		list.set_columns({
			{ L"Item", 220 },
			{ L"Value", 160 },
			{ L"Parity", 100 },
		});

		// The path passed to SHGetFileInfoW only selects which icon is looked
		// up; it supplies no real data. Resolve the system directory instead
		// of hard-coding a drive letter.
		wchar_t systemDir[MAX_PATH]{};
		const UINT systemDirLength = GetSystemDirectoryW(systemDir, MAX_PATH);
		const std::wstring iconSource =
			systemDirLength ? std::wstring(systemDir, systemDirLength) : std::wstring(L".");

		SHFILEINFOW info{};
		auto hSmallImages = reinterpret_cast<HIMAGELIST>(SHGetFileInfoW(
			iconSource.c_str(), 0, &info, sizeof(info), SHGFI_SYSICONINDEX | SHGFI_SMALLICON));
		iconIndex = info.iIcon;
		list.set_small_image_list(hSmallImages);

		auto hLargeImages = reinterpret_cast<HIMAGELIST>(SHGetFileInfoW(
			iconSource.c_str(), 0, &info, sizeof(info), SHGFI_SYSICONINDEX | SHGFI_LARGEICON));
		list.set_large_image_list(hLargeImages);

		std::vector<SimpleListView::Row> rows;
		rows.reserve(1000);
		for (int i = 0; i < 1000; ++i) {
			auto row = makeRow(i);
			row.image = iconIndex;
			rows.push_back(std::move(row));
		}
		list.set_rows(std::move(rows));

		list.onClick([this](EventData&) {
			const int index = list.get_selected_item();
			if (index < 0) {
				updateInfo(L"No selection.");
				return;
			}
			const auto row = list.get_row(index);
			const std::wstring name = row.cells.empty() ? L"" : row.cells.front();
			updateInfo(L"Clicked row " + std::to_wstring(index) + L": " + name);
		});
		list.onDblclick([this](EventData&) {
			updateInfo(L"Double-clicked.");
		});
		list.onAction([this](EventData&) {
			alert(L"Action!!");
		});
		list.onChanged([this](EventData&) {
			updateInfo(L"Selection changed.");
		});
		list.onContextMenu([this](const ListView::ContextMenuInfo& info) {
			showRowMenu(info);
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
		btnReport.set_parent(this);
		btnReport.create(L"Report", 1, 1);
		layout.define(btnReport).width(100).height(26)
			.constraintStart_toStartOf(list)
			.constraintBottom_toTopOf(btnAdd).marginBottom(6);

		btnIcon.set_parent(this);
		btnIcon.create(L"Icon", 1, 1);
		layout.define(btnIcon).width(100).height(26)
			.constraintStart_toEndOf(btnReport).marginStart(8)
			.constraintTop_toTopOf(btnReport);

		btnSmallIcon.set_parent(this);
		btnSmallIcon.create(L"Small icon", 1, 1);
		layout.define(btnSmallIcon).width(100).height(26)
			.constraintStart_toEndOf(btnIcon).marginStart(8)
			.constraintTop_toTopOf(btnReport);

		btnList.set_parent(this);
		btnList.create(L"List", 1, 1);
		layout.define(btnList).width(100).height(26)
			.constraintStart_toEndOf(btnSmallIcon).marginStart(8)
			.constraintTop_toTopOf(btnReport);

		btnAdd.set_parent(this);
		btnAdd.create(L"Add row", 1, 1);
		layout.define(btnAdd).width(120).height(26)
			.constraintStart_toStartOf(btnReport)
			.constraintBottom_toTopOf(lblInfo).marginBottom(6);

		btnInsert.set_parent(this);
		btnInsert.create(L"Insert row", 1, 1);
		layout.define(btnInsert).width(120).height(26)
			.constraintStart_toEndOf(btnAdd).marginStart(8)
			.constraintTop_toTopOf(btnAdd);

		btnRemove.set_parent(this);
		btnRemove.create(L"Remove row", 1, 1);
		layout.define(btnRemove).width(120).height(26)
			.constraintStart_toEndOf(btnInsert).marginStart(8)
			.constraintTop_toTopOf(btnAdd);

		btnFullRow.set_parent(this);
		btnFullRow.create(L"Toggle full row", 1, 1);
		layout.define(btnFullRow).width(140).height(26)
			.constraintStart_toEndOf(btnRemove).marginStart(8)
			.constraintTop_toTopOf(btnAdd);

		btnReport.onClick([this](EventData&) {
			list.set_view(SimpleListView::View::Report);
			updateInfo(L"Report view.");
		});
		btnIcon.onClick([this](EventData&) {
			list.set_view(SimpleListView::View::Icon);
			updateInfo(L"Icon view.");
		});
		btnSmallIcon.onClick([this](EventData&) {
			list.set_view(SimpleListView::View::SmallIcon);
			updateInfo(L"Small icon view.");
		});
		btnList.onClick([this](EventData&) {
			list.set_view(SimpleListView::View::List);
			updateInfo(L"List view.");
		});
		btnAdd.onClick([this](EventData&) {
			const int index = list.row_count();
			list.add_row(makeRow(index));
			list.ensure_visible(index);
			updateInfo(L"Row appended.");
		});
		btnInsert.onClick([this](EventData&) {
			const int selected = list.get_selected_item();
			const int index = selected < 0 ? list.row_count() : selected + 1;
			list.insert_row(index, makeRow(index));
			list.ensure_visible(index);
			updateInfo(L"Row inserted at " + std::to_wstring(index) + L".");
		});
		btnRemove.onClick([this](EventData&) {
			const int selected = list.get_selected_item();
			if (selected < 0) {
				updateInfo(L"Select a row first.");
				return;
			}
			list.remove_row(selected);
			updateInfo(L"Row " + std::to_wstring(selected) + L" removed.");
		});
		btnFullRow.onClick([this](EventData&) {
			list.full_row_select(!list.full_row_select());
			updateInfo(list.full_row_select() ? L"Full row select enabled." : L"Full row select disabled.");
		});
	}

	// Right-click menu. screenPos is already logical screen coordinates, so it
	// goes straight into Menu::pop(); item is the row under the cursor, or -1
	// on empty space.
	void showRowMenu(const ListView::ContextMenuInfo& info) {
		const int item = info.item;
		const int cell = info.subItem;
		const bool hasRow = item >= 0;
		updateInfo(hasRow
			? L"Right-click row " + std::to_wstring(item) + L"."
			: L"Right-click outside a row.");
		if (!hasRow) return;

		Menu menu(std::vector<MenuItem>{
			MenuItem(L"Copy cell (not selected)", 1, [this, item, cell] {
				try {
					ClipboardSession(hwnd).setText(list.get_cell(item, cell));
					updateInfo(L"Copied");
				}
				catch (std::exception& exc) {
					updateInfo(L"Cannot copy: " + w32oop::util::str::converts::str_wstr(exc.what()));
				}
			}),
			MenuItem::separator(),
			MenuItem(L"Insert row above", 2, [this, item] {
				list.insert_row(item, makeRow(item));
				list.ensure_visible(item);
				updateInfo(L"Row inserted at " + std::to_wstring(item) + L".");
			}),
			MenuItem(L"Insert row below", 3, [this, item] {
				const int index = item + 1;
				list.insert_row(index, makeRow(index));
				list.ensure_visible(index);
				updateInfo(L"Row inserted at " + std::to_wstring(index) + L".");
			}),
			MenuItem(L"Insert row below using clipboard text", 4, [this, item] {
				const int index = item + 1;
				try {
					list.insert_row(index, SimpleListView::Row{ .cells = {
						ClipboardSession(hwnd).getText().value_or(L"No text in clipboard"),
						std::to_wstring(static_cast<long long>(index) * index),
						(index % 2) ? L"odd" : L"even",
					} });
					list.ensure_visible(index);
					updateInfo(L"Row inserted at " + std::to_wstring(index) + L".");
				}
				catch (std::exception& exc) {
					updateInfo(L"Cannot execute: " + w32oop::util::str::converts::str_wstr(exc.what()));
				}
			}),
			MenuItem::separator(),
			MenuItem(L"Remove row", 5, [this, item] {
				list.remove_row(item);
				updateInfo(L"Row " + std::to_wstring(item) + L" removed.");
			}),
			MenuItem(L"Clear all rows", 6, [this] {
				list.clear_rows();
				updateInfo(L"All rows cleared.");
			}),
		});

		auto& items = menu.get_children();
		items[7].enable(list.row_count() > 0);

		menu.pop(info.screenPos, &list);
	}

	void createInfo() {
		lblInfo.set_parent(this);
		lblInfo.create(L"", 1, 1);
		layout.define(lblInfo).width(layout.MATCH_CONSTRAINT).height(52)
			.constraintStart_toStartOf(nullptr).marginStart(10)
			.constraintEnd_toEndOf(nullptr).marginEnd(10)
			.constraintBottom_toBottomOf(nullptr).marginBottom(10);
	}

	static const wchar_t* viewName(SimpleListView::View view) {
		switch (view) {
		case SimpleListView::View::Icon: return L"Icon";
		case SimpleListView::View::SmallIcon: return L"Small icon";
		case SimpleListView::View::List: return L"List";
		case SimpleListView::View::Report: return L"Report";
		}
		return L"Unknown";
	}

	void updateInfo(const std::wstring& message) {
		if (!lblInfo.created()) return;
		std::wstring text = message;
		text += L"\r\nView: ";
		text += viewName(list.get_view());
		text += L" | Rows: " + std::to_wstring(list.row_count());
		const std::vector<int> selected = list.get_selected_items();
		text += L" | Selected: ";
		if (selected.empty()) {
			text += L"none";
		}
		else {
			constexpr std::size_t shown = 5;
			for (std::size_t i = 0; i < selected.size() && i < shown; ++i) {
				if (i) text += L", ";
				text += std::to_wstring(selected[i]);
			}
			if (selected.size() > shown) text += L", ...";
			text += L" (" + std::to_wstring(selected.size()) + L")";
		}
		lblInfo.text(text);
	}
};
