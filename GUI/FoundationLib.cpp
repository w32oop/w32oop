#include "FoundationLib.hpp"
#include "../Utility/Memory.hpp"
#include "../Utility/StringUtil/converts.hpp"
#include <cwctype>
using namespace std;
using namespace w32oop;
std::atomic<unsigned long long> w32oop::ui::BaseSystemWindow::ctlid_generator = 0;




static unsigned long long MapToRange(unsigned long long x, unsigned long long min1, unsigned long long max1) {
	if (max1 <= min1) return min1;
	unsigned long long span = max1 - min1;
	if (span == (std::numeric_limits<unsigned long long>::max)()) return x;
	return min1 + (x % (span + 1));
}

unsigned long long w32oop::ui::BaseSystemWindow::generate_ctlid() {
	auto value = ++ctlid_generator;
	return MapToRange(value, 0x1000, 0x7FFF);
}

bool w32oop::ui::BaseSystemWindow::class_registered() const {
	return true;
}


HWND w32oop::ui::foundation::ChildControlWindow::new_window() {
	auto cls = get_class_name();
	HWND w = CreateWindowExW(
		setup_info->styleEx,
		cls.c_str(),
		setup_info->title.c_str(),
		setup_info->style,
		scaled(setup_info->x), scaled(setup_info->y),
		scaled(setup_info->width), scaled(setup_info->height),
		setup_info->parent,
		(HMENU)(LONG_PTR)(ctlid), GetModuleHandleW(NULL), this
	);
	if (!w) return NULL;
	return w;
}

void w32oop::ui::foundation::StaticEx::onSize(EventData&) {
	RECT rc = client_rect();
	_MyStatic.resize(0, 0, rc.right - rc.left, rc.bottom - rc.top);
}

void w32oop::ui::foundation::StaticEx::onGetFont(EventData& ev) {
	if (!_MyStatic.is_alive()) return;
	ev.returnValue(_MyStatic.send((UINT)ev.message, ev.wParam, ev.lParam));
}

void w32oop::ui::foundation::StaticEx::onSetFont(EventData& ev) {
	if (!_MyStatic.is_alive()) return;
	ev.returnValue(_MyStatic.send((UINT)ev.message, ev.wParam, ev.lParam));
}

void w32oop::ui::foundation::StaticEx::onSetText(EventData& ev) {
	if (!_MyStatic.is_alive()) return;
	// only forward message, no prevent
	_MyStatic.send((UINT)ev.message, ev.wParam, ev.lParam);
}

void w32oop::ui::foundation::StaticEx::onCtlColor(EventData& ev) {
	HDC hdcStatic = (HDC)ev.wParam;
	SetTextColor(hdcStatic, frontColor);
	SetBkColor(hdcStatic, bgColor);
	ev.returnValue((INT_PTR)bgBrush.get());
}

void w32oop::ui::foundation::StaticEx::setup_event_handlers() {
	RECT rc{}; GetClientRect(hwnd, &rc);
	_MyStatic = Static(hwnd, text(), rc.right - rc.left, rc.bottom - rc.top, 0, 0, GetWindowLongW(hwnd, GWL_STYLE));
	_MyStatic.create();
	WINDOW_add_handler(WM_SIZE, onSize);
	WINDOW_add_handler(WM_GETFONT, onGetFont);
	WINDOW_add_handler(WM_SETFONT, onSetFont);
	WINDOW_add_handler(WM_SETTEXT, onSetText);
	WINDOW_add_handler(WM_CTLCOLORSTATIC, onCtlColor);
}

void w32oop::ui::foundation::ListView::set_view(View view) {
	validate_hwnd();
	LONG_PTR style = get_style() & ~LVS_TYPEMASK;
	switch (view) {
	case View::Icon: style |= LVS_ICON; break;
	case View::SmallIcon: style |= LVS_SMALLICON; break;
	case View::List: style |= LVS_LIST; break;
	case View::Report: style |= LVS_REPORT; break;
	}
	override_style(style);
	SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
		SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
	InvalidateRect(hwnd, NULL, TRUE);
	int lvView = -1;
	switch (view) {
	case View::Icon: lvView = LV_VIEW_ICON; break;
	case View::SmallIcon: lvView = LV_VIEW_SMALLICON; break;
	case View::List: lvView = LV_VIEW_LIST; break;
	case View::Report: lvView = LV_VIEW_DETAILS; break;
	}
	if (lvView >= 0) send(LVM_SETVIEW, (WPARAM)lvView, 0);
}

w32oop::ui::foundation::ListView::View w32oop::ui::foundation::ListView::get_view() const {
	switch (get_style() & LVS_TYPEMASK) {
	case LVS_SMALLICON: return View::SmallIcon;
	case LVS_LIST: return View::List;
	case LVS_REPORT: return View::Report;
	default: return View::Icon;
	}
}

int w32oop::ui::foundation::ListView::add_column(const std::wstring& text, int width, int format) {
	validate_hwnd();
	LVCOLUMNW column{};
	column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT | LVCF_SUBITEM;
	column.fmt = format;
	column.cx = scaled(width);
	column.pszText = const_cast<LPWSTR>(text.c_str());
	column.iSubItem = column_count();
	return (int)send(LVM_INSERTCOLUMNW, (WPARAM)column.iSubItem, (LPARAM)&column);
}

void w32oop::ui::foundation::ListView::set_column_text(int index, const std::wstring& text) {
	validate_hwnd();
	if (index < 0 || index >= column_count()) return;
	LVCOLUMNW column{};
	column.mask = LVCF_TEXT;
	column.pszText = const_cast<LPWSTR>(text.c_str());
	send(LVM_SETCOLUMNW, (WPARAM)index, (LPARAM)&column);
}

void w32oop::ui::foundation::ListView::set_column_width(int index, int width) {
	validate_hwnd();
	if (index < 0 || index >= column_count()) return;
	send(LVM_SETCOLUMNWIDTH, (WPARAM)index, MAKELPARAM(scaled(width), 0));
}

int w32oop::ui::foundation::ListView::get_column_width(int index) const {
	if (index < 0 || index >= column_count()) return 0;
	return unscaled((int)send(LVM_GETCOLUMNWIDTH, (WPARAM)index, 0));
}

int w32oop::ui::foundation::ListView::column_count() const {
	HWND header = (HWND)send(LVM_GETHEADER, 0, 0);
	return header ? (int)::SendMessageW((header), (0x1200 + 0), 0, 0L) : 0;
}

void w32oop::ui::foundation::ListView::delete_column(int index) {
	validate_hwnd();
	if (index < 0 || index >= column_count()) return;
	send(LVM_DELETECOLUMN, (WPARAM)index, 0);
	retireCellCache();
}

void w32oop::ui::foundation::ListView::clear_columns() {
	for (int index = column_count() - 1; index >= 0; --index) {
		delete_column(index);
	}
}

void w32oop::ui::foundation::ListView::set_item_count(int count, bool keepScroll) {
	validate_hwnd();
	if (count < 0) count = 0;
	retireCellCache();
	send(LVM_SETITEMCOUNT, (WPARAM)count, (LPARAM)(keepScroll ? LVSICF_NOSCROLL : 0));
}

int w32oop::ui::foundation::ListView::item_count() const {
	return (int)send(LVM_GETITEMCOUNT, 0, 0);
}

std::wstring w32oop::ui::foundation::ListView::item_text(int item, int subItem) const {
	if (item < 0 || item >= item_count() || subItem < 0 || !itemProvider) return {};
	return itemProvider(item, subItem).text;
}

void w32oop::ui::foundation::ListView::onGetItem(ItemProvider provider) {
	itemProvider = std::move(provider);
	retireCellCache();
}

void w32oop::ui::foundation::ListView::onFindItem(FindHandler handler) {
	findHandler = std::move(handler);
}

void w32oop::ui::foundation::ListView::invalidate_item_cache() {
	retireCellCache();
}

void w32oop::ui::foundation::ListView::retireCellCache() {
	if (cellCache.empty()) return;
	retiredCellCaches.emplace_back(std::move(cellCache));
	cellCache.clear();
}

bool w32oop::ui::foundation::ListView::multiple() const {
	return !(get_style() & LVS_SINGLESEL);
}

void w32oop::ui::foundation::ListView::multiple(bool enable) {
	validate_hwnd();
	if (enable) {
		remove_style(LVS_SINGLESEL);
		return;
	}
	const int keep = get_selected_item();
	add_style(LVS_SINGLESEL);
	clear_selection();
	if (keep >= 0) set_selection_state(true, keep);
}

int w32oop::ui::foundation::ListView::get_selected_item() const {
	return (int)send(LVM_GETNEXTITEM, (WPARAM)-1, LVNI_SELECTED);
}

std::vector<int> w32oop::ui::foundation::ListView::get_selected_items() const {
	std::vector<int> result;
	int index = -1;
	while ((index = (int)send(LVM_GETNEXTITEM, (WPARAM)index, LVNI_SELECTED)) != -1) {
		result.push_back(index);
	}
	return result;
}

int w32oop::ui::foundation::ListView::selection_count() const {
	return (int)send(LVM_GETSELECTEDCOUNT, 0, 0);
}

void w32oop::ui::foundation::ListView::set_selection_state(bool selected, int index) {
	validate_hwnd();
	if (index < 0 || index >= item_count()) return;
	LVITEMW item{};
	item.stateMask = LVIS_SELECTED | LVIS_FOCUSED;
	item.state = selected ? (LVIS_SELECTED | LVIS_FOCUSED) : 0;
	send(LVM_SETITEMSTATE, (WPARAM)index, (LPARAM)&item);
	if (selected) ensure_visible(index);
}

void w32oop::ui::foundation::ListView::select_all() {
	LVITEMW _macro_lvi{}; _macro_lvi.stateMask = (0x0002); _macro_lvi.state = (0x0002);
	send((0x1000 + 43), (WPARAM)(-1), (LPARAM)(LVITEMW*)&_macro_lvi);
}

void w32oop::ui::foundation::ListView::clear_selection() {
	validate_hwnd();
	LVITEMW item{};
	item.stateMask = LVIS_SELECTED | LVIS_FOCUSED;
	item.state = 0;
	send(LVM_SETITEMSTATE, (WPARAM)-1, (LPARAM)&item);
}

int w32oop::ui::foundation::ListView::get_top_index() const {
	return (int)send(LVM_GETTOPINDEX, 0, 0);
}

void w32oop::ui::foundation::ListView::ensure_visible(int index) {
	validate_hwnd();
	if (index < 0 || index >= item_count()) return;
	send(LVM_ENSUREVISIBLE, (WPARAM)index, FALSE);
}

void w32oop::ui::foundation::ListView::set_large_image_list(HIMAGELIST imageList) {
	validate_hwnd();
	send(LVM_SETIMAGELIST, LVSIL_NORMAL, (LPARAM)imageList);
}

void w32oop::ui::foundation::ListView::set_small_image_list(HIMAGELIST imageList) {
	validate_hwnd();
	send(LVM_SETIMAGELIST, LVSIL_SMALL, (LPARAM)imageList);
}

void w32oop::ui::foundation::ListView::set_state_image_list(HIMAGELIST imageList) {
	validate_hwnd();
	send(LVM_SETIMAGELIST, LVSIL_STATE, (LPARAM)imageList);
}

HIMAGELIST w32oop::ui::foundation::ListView::get_large_image_list() const {
	return (HIMAGELIST)send(LVM_GETIMAGELIST, LVSIL_NORMAL, 0);
}

HIMAGELIST w32oop::ui::foundation::ListView::get_small_image_list() const {
	return (HIMAGELIST)send(LVM_GETIMAGELIST, LVSIL_SMALL, 0);
}

HIMAGELIST w32oop::ui::foundation::ListView::get_state_image_list() const {
	return (HIMAGELIST)send(LVM_GETIMAGELIST, LVSIL_STATE, 0);
}

void w32oop::ui::foundation::ListView::extended_view_style(DWORD styles) {
	validate_hwnd();
	send(LVM_SETEXTENDEDLISTVIEWSTYLE, 0, (LPARAM)styles);
}

DWORD w32oop::ui::foundation::ListView::extended_view_style() const {
	return (DWORD)send(LVM_GETEXTENDEDLISTVIEWSTYLE, 0, 0);
}

bool w32oop::ui::foundation::ListView::full_row_select() const {
	return (extended_view_style() & LVS_EX_FULLROWSELECT) != 0;
}

void w32oop::ui::foundation::ListView::full_row_select(bool enable) {
	DWORD styles = extended_view_style();
	if (enable) styles |= LVS_EX_FULLROWSELECT;
	else styles &= ~LVS_EX_FULLROWSELECT;
	extended_view_style(styles);
}

void w32oop::ui::foundation::ListView::onAction(CEventHandler handler) {
	onActionHandler = std::move(handler);
}

void w32oop::ui::foundation::ListView::onClick(CEventHandler handler) {
	onClickHandler = std::move(handler);
}

void w32oop::ui::foundation::ListView::onDblclick(CEventHandler handler) {
	onDblclickHandler = std::move(handler);
}

void w32oop::ui::foundation::ListView::onRightClick(CEventHandler handler) {
	onRightClickHandler = std::move(handler);
}

void w32oop::ui::foundation::ListView::onRightDblclick(CEventHandler handler) {
	onRightDblclickHandler = std::move(handler);
}

void w32oop::ui::foundation::ListView::onActivated(CEventHandler handler) {
	onActivatedHandler = std::move(handler);
}

void w32oop::ui::foundation::ListView::onChanged(CEventHandler handler) {
	onChangedHandler = std::move(handler);
}

void w32oop::ui::foundation::ListView::onChanging(CEventHandler handler) {
	onChangingHandler = std::move(handler);
}

void w32oop::ui::foundation::ListView::onDragStart(CEventHandler handler) {
	onDragStartHandler = std::move(handler);
}

void w32oop::ui::foundation::ListView::onRightDragStart(CEventHandler handler) {
	onRightDragStartHandler = std::move(handler);
}

void w32oop::ui::foundation::ListView::onKeyDown(CEventHandler handler) {
	onKeyDownHandler = std::move(handler);
}

void w32oop::ui::foundation::ListView::onColumnClick(CEventHandler handler) {
	onColumnClickHandler = std::move(handler);
}

void w32oop::ui::foundation::ListView::onColumnDropdown(CEventHandler handler) {
	onColumnDropdownHandler = std::move(handler);
}

void w32oop::ui::foundation::ListView::onContextMenu(ContextMenuHandler handler) {
	onContextMenuHandler = std::move(handler);
}

w32oop::ui::foundation::ListView::ContextMenuInfo
w32oop::ui::foundation::ListView::makeContextMenuInfo(POINT physicalClientPos, bool keyboard, int itemOverride) const {
	ContextMenuInfo info{};
	info.keyboard = keyboard;
	if (keyboard) {
		info.item = itemOverride;
		if (info.item >= 0) info.subItem = 0;
	}
	else {
		LVHITTESTINFO hit{};
		hit.pt = physicalClientPos;
		send((0x1000 + 57), 0, (LPARAM)(LPLVHITTESTINFO)(&hit));
		info.item = hit.iItem;
		info.subItem = hit.iSubItem;
		info.hitFlags = hit.flags;
	}
	POINT screenPos = physicalClientPos;
	ClientToScreen(hwnd, &screenPos);
	info.clientPos = unscale_point(physicalClientPos);
	info.screenPos = unscale_point(screenPos);
	info.realPos = screenPos;
	return info;
}

void w32oop::ui::foundation::ListView::handleContextMenuMessage(EventData& ev) {
	if (!onContextMenuHandler) return;
	const int x = GET_X_LPARAM(ev.lParam);
	const int y = GET_Y_LPARAM(ev.lParam);
	// The mouse path arrives through NM_RCLICK first; also handling the mouse
	// WM_CONTEXTMENU would open the menu a second time. Only the keyboard
	// request, which uses (-1, -1), is handled here.
	if (x != -1 || y != -1) return;

	int item = (int)send((0x1000 + 12), (WPARAM)(int)(-1),
		((LPARAM)(DWORD)((LONG)(((WORD)(((DWORD_PTR)((0x0001))) & 0xffff)) |
			((DWORD)((WORD)(((DWORD_PTR)(0)) & 0xffff))) << 16))));
	if (item < 0) item = (int)send((0x1000 + 12), (WPARAM)(int)(-1),
		((LPARAM)(DWORD)((LONG)(((WORD)(((DWORD_PTR)((0x0002))) & 0xffff))
			| ((DWORD)((WORD)(((DWORD_PTR)(0)) & 0xffff))) << 16))));

	POINT clientPos{};
	RECT rc{};
	if (item >= 0 && (BOOL)send((0x1000 + 14), (WPARAM)(int)(item), ((&rc) ?
		(((RECT*)(&rc))->left = (0), (LPARAM)(RECT*)(&rc)) : (LPARAM)(RECT*)0))) {
		clientPos.x = (rc.left + rc.right) / 2;
		clientPos.y = (rc.top + rc.bottom) / 2;
	}
	else {
		item = -1;
		GetClientRect(hwnd, &rc);
		clientPos.x = (rc.left + rc.right) / 2;
		clientPos.y = (rc.top + rc.bottom) / 2;
	}

	ev.preventDefault();
	onContextMenuHandler(makeContextMenuInfo(clientPos, true, item));
}

void w32oop::ui::foundation::ListView::handleContextMenuNotification(EventData& ev) {
	if (!onContextMenuHandler || !ev.lParam) return;
	// ptAction is in client coordinates. iItem is not reliable outside the
	// first report column, so always hit-test the point.
	NMITEMACTIVATE activate{};
	if (!util::memory::MemoryChecker().read(reinterpret_cast<NMITEMACTIVATE*>(ev.lParam), &activate))
		return;
	onContextMenuHandler(makeContextMenuInfo(activate.ptAction, false, -1));
}

void w32oop::ui::foundation::ListView::handle_LVM_GETISEARCHSTRING(EventData& ev) {
	if (ev.message == LVM_GETISEARCHSTRINGW || ev.message == LVM_GETISEARCHSTRINGA) {
		// https://learn.microsoft.com/zh-cn/windows/win32/controls/lvm-getisearchstring
		// this message is too dangerous. we block this message
		ev.preventDefault();
	}
}

void w32oop::ui::foundation::ListView::handle_WM_GETDLGCODE(EventData& ev) {
	if (onActionHandler && ev.wParam == VK_RETURN) {
		ev.preventDefault();
		ev.returnValue(DLGC_WANTMESSAGE);
	}
}

void w32oop::ui::foundation::ListView::register_notification(msg_t code, CEventHandler* handler) {
	addEventListener(code + WINDOW_NOTIFICATION_CODES, [this, handler](EventData& ev) {
		if (ev.hwnd != hwnd || !ev.is_notification() || !handler || !*handler) return;
		ev.preventDefault();
		(*handler)(ev);
	});
}

void w32oop::ui::foundation::ListView::handleGetDispInfo(EventData& ev) {
	retiredCellCaches.clear();
	if (!itemProvider || !ev.lParam) return;
	auto lpInfo = reinterpret_cast<NMLVDISPINFOW*>(ev.lParam);
	if (!util::memory::MemoryChecker().validate(lpInfo)) return; // need both readable and writable
	auto& info = *lpInfo;
	LVITEMW& lv = info.item;
	const UINT requestedMask = lv.mask;
	if (!(requestedMask & (LVIF_TEXT | LVIF_IMAGE))) return;
	const int row = lv.iItem;
	const int column = lv.iSubItem;
	if (row < 0 || column < 0) return;

	Item value = itemProvider(row, column);
	const unsigned long long key =
		(static_cast<unsigned long long>(static_cast<unsigned int>(row)) << 32)
		| static_cast<unsigned int>(column);
	if (requestedMask & LVIF_TEXT) {
		auto entry = cellCache.try_emplace(key);
		if (entry.second) entry.first->second = std::move(value.text);
		std::wstring& cached = entry.first->second;

		if (lv.pszText && lv.pszText != LPSTR_TEXTCALLBACKW && lv.cchTextMax > 0) {
			wcsncpy_s(lv.pszText, static_cast<std::size_t>(lv.cchTextMax),
				cached.c_str(), _TRUNCATE);
		}
		else {
			lv.pszText = cached.data();
		}
	}
	if (requestedMask & LVIF_IMAGE) {
		lv.iImage = value.image >= 0 ? value.image : I_IMAGENONE;
	}
}

void w32oop::ui::foundation::ListView::handleFindItem(EventData& ev) {
	if (!findHandler || !ev.lParam) return;
	NMLVFINDITEMW info{};
	if (!util::memory::MemoryChecker().read(reinterpret_cast<NMLVFINDITEMW*>(ev.lParam), &info)) return;
	// Windows usually sets LVFI_STRING | LVFI_PARTIAL, but do not depend on it:
	// pass the search text whenever there is one.
	std::wstring text;
	if (info.lvfi.psz) {
		if (!util::memory::szSafeRead(info.lvfi.psz, text)) return;
	}
	ev.returnValue(findHandler(text, info.iStart));
}

void w32oop::ui::foundation::ListView::handleLvnKeydown(EventData& ev) {
	NMLVKEYDOWN key{};
	if (!util::memory::MemoryChecker().read(reinterpret_cast<NMLVKEYDOWN*>(ev.lParam), &key)) return;
	if (key.wVKey == 'A' && (GetKeyState(VK_CONTROL) & 0x8000) &&
		!(GetKeyState(VK_SHIFT) & 0x8000) &&
		!(GetKeyState(VK_MENU) & 0x8000) &&
		!(GetKeyState(VK_LWIN) & 0x8000) &&
		!(GetKeyState(VK_RWIN) & 0x8000)
	) {
		if (!multiple()) return;
		ev.preventDefault();
		select_all();
	}
}

void w32oop::ui::foundation::ListView::setup_event_handlers() {
	WINDOW_EVENT_HANDLER_SUPER(BaseSystemWindow);
	if (!(GetWindowLongPtrW(hwnd, GWL_STYLE) & LVS_OWNERDATA)) {
		throw window_illegal_state_exception("ListView requires LVS_OWNERDATA");
	}
	// These two carry data requests, not user-facing events.
	WINDOW_add_notification_handler(LVN_GETDISPINFO, handleGetDispInfo);
	WINDOW_add_notification_handler(LVN_ODFINDITEM, handleFindItem);
	WINDOW_add_notification_handler(LVN_KEYDOWN, handleLvnKeydown);
	// High-level context menu: the mouse path comes from NM_RCLICK, the
	// keyboard path (Shift+F10 / VK_APPS) from WM_CONTEXTMENU.
	WINDOW_add_handler(WM_CONTEXTMENU, handleContextMenuMessage);
	WINDOW_add_notification_handler(NM_RCLICK, handleContextMenuNotification);
	// self messages
	WINDOW_add_handler(LVM_GETISEARCHSTRINGW, handle_LVM_GETISEARCHSTRING);
	WINDOW_add_handler(LVM_GETISEARCHSTRINGA, handle_LVM_GETISEARCHSTRING);
	WINDOW_add_handler(WM_GETDLGCODE, handle_WM_GETDLGCODE);
	// User-facing notifications.
	register_notification(NM_CLICK, &onClickHandler);
	register_notification(NM_DBLCLK, &onDblclickHandler);
	register_notification(NM_RCLICK, &onRightClickHandler);
	register_notification(NM_RDBLCLK, &onRightDblclickHandler);
	register_notification(LVN_ITEMACTIVATE, &onActivatedHandler);
	register_notification(LVN_ITEMCHANGED, &onChangedHandler);
	register_notification(LVN_ITEMCHANGING, &onChangingHandler);
	register_notification(LVN_BEGINDRAG, &onDragStartHandler);
	register_notification(LVN_BEGINRDRAG, &onRightDragStartHandler);
	register_notification(LVN_KEYDOWN, &onKeyDownHandler);
	register_notification(LVN_COLUMNCLICK, &onColumnClickHandler);
	register_notification(LVN_COLUMNDROPDOWN, &onColumnDropdownHandler);
	// onAction
	addEventListener(NM_CLICK + WINDOW_NOTIFICATION_CODES, [this](EventData& ev) {
		if (ev.hwnd != hwnd || !ev.is_notification()) return;
		if (single_click_open_) if (onActionHandler) onActionHandler(ev);
	});
	addEventListener(NM_DBLCLK + WINDOW_NOTIFICATION_CODES, [this](EventData& ev) {
		if (ev.hwnd != hwnd || !ev.is_notification()) return;
		if (!single_click_open_) if (onActionHandler) onActionHandler(ev);
	});
	addEventListener(LVN_KEYDOWN + WINDOW_NOTIFICATION_CODES, [this](EventData& ev) {
		if (ev.hwnd != hwnd || !ev.is_notification()) return;
		LV_KEYDOWN LvKey{};
		if (!util::memory::MemoryChecker().read((LV_KEYDOWN*)ev.lParam, &LvKey)) return;
		if (LvKey.wVKey == VK_RETURN) if (onActionHandler) onActionHandler(ev);
	});
}

void w32oop::ui::foundation::SimpleListView::install_default_handlers() {
	const auto& data = model;
	onGetItem([data](int row, int column) {
		ListView::Item item;
		if (row < 0 || static_cast<std::size_t>(row) >= data->rows.size()) return item;
		const SimpleListView::Row& value = data->rows[static_cast<std::size_t>(row)];
		if (column >= 0 && static_cast<std::size_t>(column) < value.cells.size()) {
			item.text = value.cells[static_cast<std::size_t>(column)];
		}
		item.image = column ? -1 : value.image;
		return item;
	});
	onFindItem([data](const std::wstring& text, int startRow) -> int {
		const int count = static_cast<int>(data->rows.size());
		if (text.empty() || count <= 0) return -1;
		int first = startRow;
		if (first < 0 || first >= count) first = 0;
		for (int i = 0; i < count; ++i) {
			const int row = (first + i) % count;
			const std::vector<std::wstring>& cells = data->rows[static_cast<std::size_t>(row)].cells;
			if (cells.empty() || cells.front().size() < text.size()) continue;
			const std::wstring& value = cells.front();
			bool matches = true;
			for (std::size_t c = 0; c < text.size(); ++c) {
				if (std::towlower(value[c]) != std::towlower(text[c])) {
					matches = false;
					break;
				}
			}
			if (matches) return row;
		}
		return -1;
	});
}

void w32oop::ui::foundation::SimpleListView::set_columns(const std::vector<Column>& newColumns) {
	columns = newColumns;
	apply_columns();
}

void w32oop::ui::foundation::SimpleListView::apply_columns() {
	if (!is_alive()) return;
	clear_columns();
	for (const Column& column : columns) {
		add_column(column.text, column.width, column.format);
	}
}

void w32oop::ui::foundation::SimpleListView::sync_item_count(bool keepScroll) {
	invalidate_item_cache();
	if (!is_alive()) return;
	const int count = row_count();
	if (item_count() != count) {
		set_item_count(count, keepScroll);
	}
	else if (count > 0) {
		send(LVM_REDRAWITEMS, 0, count - 1);
	}
}

void w32oop::ui::foundation::SimpleListView::onCreated() {
	Window::onCreated();
	apply_columns();
	sync_item_count(false);
}

void w32oop::ui::foundation::SimpleListView::set_rows(std::vector<Row> newRows) {
	model->rows = std::move(newRows);
	sync_item_count(false);
	if (is_alive()) clear_selection();
}

void w32oop::ui::foundation::SimpleListView::insert_row(int index, Row row) {
	const int count = row_count();
	if (index < 0) index = 0;
	if (index > count) index = count;
	model->rows.insert(model->rows.begin() + index, std::move(row));
	sync_item_count(true);
}

void w32oop::ui::foundation::SimpleListView::set_row(int index, Row row) {
	if (index < 0 || index >= row_count()) return;
	model->rows[static_cast<std::size_t>(index)] = std::move(row);
	invalidate_item_cache();
	if (!is_alive()) return;
	send(LVM_REDRAWITEMS, (WPARAM)index, (LPARAM)index);
}

void w32oop::ui::foundation::SimpleListView::remove_row(int index) {
	if (index < 0 || index >= row_count()) return;
	model->rows.erase(model->rows.begin() + index);
	sync_item_count(true);
}

void w32oop::ui::foundation::SimpleListView::clear_rows() {
	model->rows.clear();
	sync_item_count(false);
	if (is_alive()) clear_selection();
}

w32oop::ui::foundation::SimpleListView::Row
w32oop::ui::foundation::SimpleListView::get_row(int index) const {
	if (index < 0 || index >= row_count()) return Row{};
	return model->rows[static_cast<std::size_t>(index)];
}

std::wstring w32oop::ui::foundation::SimpleListView::get_cell(int index, int column) const {
	if (index < 0 || index >= row_count() || column < 0) return {};
	const std::vector<std::wstring>& cells = model->rows[static_cast<std::size_t>(index)].cells;
	if (static_cast<std::size_t>(column) >= cells.size()) return {};
	return cells[static_cast<std::size_t>(column)];
}

wstring w32oop::ui::foundation::StatusBar::get_text(int part) const {
	int len = LOWORD(send(SB_GETTEXTLENGTHW, part, 0));
	if (!len || len < 0 || len > 32768) return wstring();
	auto buffer = std::make_unique<WCHAR[]>(static_cast<size_t>(len) + 1);
	if (old_wndproc) ::CallWindowProcW(old_wndproc, hwnd, SB_GETTEXTW, part, (LPARAM)buffer.get());
	else throw window_illegal_state_exception("Window procedure is lost!");
	return buffer.get();
}

void w32oop::ui::foundation::StatusBar::set_text(int index, const std::wstring& t) {
	send(SB_SETTEXTW, (index), (LPARAM)t.c_str());
}

void w32oop::ui::foundation::StatusBar::handleDangerMessages(EventData& ev) {
	switch (ev.message) {
	case SB_GETTIPTEXTW:
	case SB_GETTIPTEXTA:
		// these two messages are completely a shit because it can't even get required
		// buffer size so we just directly f**k them
		break;
	case SB_GETTEXTW:
	case SB_GETTEXTA:
		// although they can get required buffer size, they are also unsafe because
		// an evil process can fake a message to us and if we just accept it, any
		// memory write will happen, so we also **ck them. Our app is not impacted
		// because we directly call the old window procedure.
		break;
	default:
		return;
	}
	ev.preventDefault();
}

void w32oop::ui::foundation::TrackBar::onThumbPosChanging(EventData& ev) {
	if (!callback) return;
	NMTRBTHUMBPOSCHANGING data{};
	if (!util::memory::MemoryChecker().read((NMTRBTHUMBPOSCHANGING*)ev.lParam, &data)) return;
	DWORD min_ = (DWORD)send(TBM_GETRANGEMIN);
	DWORD max_ = (DWORD)send(TBM_GETRANGEMAX);
	if ((signed long)data.dwPos < (signed long)min_ || (signed long)data.dwPos >(signed long)max_) {
		if ((signed long)data.dwPos < (signed long)min_) data.dwPos = min_;
		if ((signed long)data.dwPos > (signed long)max_) data.dwPos = max_;
		if (!util::memory::MemoryChecker().write((NMTRBTHUMBPOSCHANGING*)ev.lParam, &data)) return;
	}
	callback(ev);
	if (ev.defaultPrevented()) ev.returnValue(TRUE);
}

void w32oop::ui::foundation::InputDialog::register_class_if_needed() {
	if (!class_registered()) {
		wstring class_name = get_class_name();

		WNDCLASSEXW wcex{};
		wcex.cbSize = sizeof(WNDCLASSEXW);
		wcex.style = CS_HREDRAW | CS_VREDRAW | CS_DROPSHADOW;
		wcex.lpfnWndProc = StaticWndProc;
		wcex.cbClsExtra = 0;
		wcex.cbWndExtra = 0;
		wcex.hInstance = GetModuleHandleW(NULL);
		wcex.hIcon = wcex.hIconSm = get_window_icon();
		wcex.hCursor = LoadCursor(nullptr, IDC_ARROW);
		wcex.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
		wcex.lpszMenuName = NULL;
		wcex.lpszClassName = class_name.c_str();

		if (!RegisterClassExW(&wcex)) {
			if (GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
				throw window_class_registration_failure_exception();
			}
		}
	}
}

void w32oop::ui::foundation::InputDialog::onCreated() {
	// GetDpiForSystem 在实时切换缩放后可能返回旧值，以窗口实际 DPI 为准校正。
	UINT actualDpi = w32oop::ui::compatibility::get_window_dpi(hwnd);
	float actualScale = (float)actualDpi / 96.0f;
	if (actualScale != m_scale) {
		m_scale = actualScale;
		RECT rc{}; GetWindowRect(hwnd, &rc);
		SetWindowPos(hwnd, nullptr, rc.left, rc.top,
			(int)(_logical_width * actualScale + 0.5f),
			(int)(_logical_height * actualScale + 0.5f),
			SWP_NOZORDER | SWP_NOACTIVATE);
	}

	// 在这里创建 paint 中所需的字体。
	promptFont = Font(Window::get_default_font().name(), 15);
	promptFont.scale_factor(m_scale);
	systemFont = Font(L"System", 16);
	systemFont.scale_factor(m_scale);

	// 调整窗口位置
	center();

	WCHAR okText[32]{}, cancelText[32]{};
	w32BaseHandle<HMODULE, false, FreeLibrary, std::runtime_error> user32 = LoadLibraryW(L"user32.dll");
	/*
  800, 	"确定"
  801, 	"取消"
  802, 	"中止(&A)"
  803, 	"重试(&R)"
  804, 	"忽略(&I)"
  805, 	"是(&Y)"
  806, 	"否(&N)"
  807, 	"关闭(&C)"
  808, 	"帮助"
  809, 	"重试(&T)"
  810, 	"继续(&C)"
	*/
	LoadStringW(user32, 800, okText, 32);
	LoadStringW(user32, 801, cancelText, 32);
	if (!okText[0]) memcpy(okText, L"OK", 6);
	if (!cancelText[0]) memcpy(cancelText, L"Cancel", 14);

	staticVirtualA11yHelper = Static(hwnd, L"", 1, 1, -1, -1); staticVirtualA11yHelper.create();
	// 编辑框前面有一个Static就能在UIA中自动获得一个Name，不需要static显示出来（但不能没有）
	staticVirtualA11yHelper.hide();
	editBox = Edit(hwnd, L"", 1, 1, 0, 0, Edit::STYLE | WS_BORDER | (_usePassmode ? ES_PASSWORD : 0), 0); editBox.create();
	accept = Button(hwnd, okText, 1, 1, 0, 0, 0, Button::STYLE | BS_DEFPUSHBUTTON);
	reject = Button(hwnd, cancelText, 1, 1, 0, 0, IDCANCEL);
	accept.create(); reject.create();
	accept.onClick([this](EventData&) { rejected = false; close(); });
	reject.onClick([this](EventData&) { rejected = true; close(); });
	uiFont.scale_factor(m_scale);
	accept.set_font_object(uiFont);
	reject.set_font_object(uiFont);

	auto onOk = [this](HotKeyProcData& ev) {
		if (ES_MULTILINE & GetWindowLongPtrW(editBox, GWL_STYLE)) return;
		ev.preventDefault();
		rejected = false;
		close();
	};
	auto onOk2 = [this](HotKeyProcData& ev) {
		ev.preventDefault();
		rejected = false;
		close();
	};
	auto onCancel = [this](HotKeyProcData& ev) {
		ev.preventDefault();
		rejected = true;
		close();
	};
	register_hot_key(0, 0, 0, VK_RETURN, onOk, HotKeyOptions::Windowed);
	register_hot_key(1, 0, 0, VK_RETURN, onOk2, HotKeyOptions::Windowed);
	register_hot_key(1, 0, 1, VK_RETURN, onOk2, HotKeyOptions::Windowed);
	register_hot_key(0, 0, 0, VK_ESCAPE, onCancel, HotKeyOptions::Windowed);

	editBox.set_font_object(promptFont);

	// 布局控件
	isCreated = true;
	send(WM_SIZE);
}

void w32oop::ui::foundation::InputDialog::onDestroy() {
	// promptFont 由 w32FontHandle 自动释放。
	isCreated = false;
}

void w32oop::ui::foundation::InputDialog::paint(EventData& ev) {
	ev.preventDefault();
	PAINTSTRUCT ps{};
	HDC dc = BeginPaint(hwnd, &ps);

	RECT rc{}; GetClientRect(hwnd, &rc);
	auto w = rc.right - rc.left;
	auto h = rc.bottom - rc.top;
	// 绘制边框。
	SetDCPenColor(dc, 0); // 边框颜色：黑色
	Rectangle(dc, 0, 0, w, h);
	// 在 (1, 1)--(w - 1, s(40)) 绘制标题栏
	{
		HBRUSH titleBarBrush = CreateSolidBrush(isActive ?
			RGB(204, 213, 240) : RGB(204, 204, 204));
		RECT titleRect = { 1, 1, w - 1, s(40) };
		FillRect(dc, &titleRect, titleBarBrush);
		DeleteObject(titleBarBrush);
		HBRUSH closeBtnBrush = CreateSolidBrush(RGB(255, 0, 0));
		RECT cbRect = { w - s(40), 1, w - 1, s(40) };
		FillRect(dc, &cbRect, closeBtnBrush);
		DeleteObject(closeBtnBrush);
	}
	{
		// 保存原始 DC 状态
		HFONT oldFont = (HFONT)SelectObject(dc, promptFont.get());
		COLORREF oldColor = SetTextColor(dc, RGB(0, 0, 0));
		int oldBkMode = SetBkMode(dc, TRANSPARENT);

		// 标题栏： promptFont
		RECT textRect = { s(10), 1, w - s(50), s(39) };
		DrawTextW(dc, text().c_str(), -1, &textRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
		// prompt： promptFont
		//SelectObject(dc, promptFont.get());
		textRect = { s(10), s(45), w - s(20), s(65) };
		DrawTextW(dc, prompt.c_str(), -1, &textRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
		// 关闭按钮： systemFont
		SelectObject(dc, systemFont.get());
		SetTextColor(dc, RGB(0xFF, 0xFF, 0xFF));
		textRect = { w - s(40), 1, w - 1, s(40) };
		DrawTextW(dc, L"x", -1, &textRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

		// 恢复 DC 状态
		SetBkMode(dc, oldBkMode);
		SetTextColor(dc, oldColor);
		SelectObject(dc, oldFont);
	}

	EndPaint(hwnd, &ps);
}

void w32oop::ui::foundation::InputDialog::onHittest(EventData& ev) {
	int ret = HTCAPTION;
	RECT rc{}; GetWindowRect(hwnd, &rc);
	auto w = rc.right - rc.left, h = rc.bottom - rc.top;
	POINT pt{ GET_X_LPARAM(ev.lParam), GET_Y_LPARAM(ev.lParam) };
	ScreenToClient(hwnd, &pt);
	auto x = pt.x, y = pt.y;
	if ((x >= 0 && x <= s(10)) && (y >= 0 && y <= s(10))) ret = HTTOPLEFT;
	else if ((x >= w - s(10) && x <= w) && (y >= 0 && y <= s(10))) ret = HTTOPRIGHT;
	else if ((x >= 0 && x <= s(10)) && (y >= h - s(10) && y <= h)) ret = HTBOTTOMLEFT;
	else if ((x >= w - s(10) && x <= w) && (y >= h - s(10) && y <= h)) ret = HTBOTTOMRIGHT;
	else if (x >= 0 && x <= w && (y >= 0 && y <= s(10))) ret = HTTOP;
	else if (x >= 0 && x <= w && (y >= h - s(10) && y <= h)) ret = HTBOTTOM;
	else if ((x >= 0 && x <= s(10)) && (y >= 0 && y <= h)) ret = HTLEFT;
	else if ((x >= w - s(10) && x <= w) && (y >= 0 && y <= h)) ret = HTRIGHT;
	else if (hittest_closeButton(x, y, w, h)) ret = HTCLIENT;
	else if (y <= s(40)) ret = HTCAPTION;
	else ret = HTCLIENT;
	ev.returnValue(ret);
}

void w32oop::ui::foundation::InputDialog::doLayout(EventData&) {
	if (!editBox || !accept || !reject) return;

	// 窗口级虚拟化已关闭：GetClientRect 返回物理客户区；固定偏移量按 m_scale 缩放。
	RECT rc{}; GetClientRect(hwnd, &rc);
	auto w = rc.right - rc.left, h = rc.bottom - rc.top;

	staticVirtualA11yHelper.resize(-1, -1, 1, 1);
	editBox.resize(s(10), s(70), w - s(20), h - s(120));
	accept.resize(s(10), h - s(40), (w - s(30)) / 2, s(30));
	reject.resize(s(20) + ((w - s(30)) / 2), h - s(40), (w - s(30)) / 2, s(30));
}

void w32oop::ui::foundation::InputDialog::onDpiChanged(EventData& ev) {
	UINT newDpi = HIWORD(ev.wParam);
	float new_scale = (float)newDpi / 96.0f;
	if (new_scale == m_scale) return;
	m_scale = new_scale;

	promptFont.scale_factor(m_scale);
	systemFont.scale_factor(m_scale);
	uiFont.scale_factor(m_scale);
	if (this->editBox && this->accept && this->reject) {
		this->editBox.update_dpi_scale_factor(m_scale);
		this->editBox.get_font_object().scale_factor(m_scale);
		this->editBox.update_font();
		this->accept.update_dpi_scale_factor(m_scale);
		this->accept.get_font_object().scale_factor(m_scale);
		this->accept.update_font();
		this->reject.update_dpi_scale_factor(m_scale);
		this->reject.get_font_object().scale_factor(m_scale);
		this->reject.update_font();
	}

	const RECT* suggested = reinterpret_cast<const RECT*>(ev.lParam);
	if (suggested) {
		SetWindowPos(hwnd, nullptr,
			suggested->left, suggested->top,
			suggested->right - suggested->left,
			suggested->bottom - suggested->top,
			SWP_NOZORDER | SWP_NOACTIVATE);
	}
	post(WM_SIZE);
	update();
}

void w32oop::ui::foundation::InputDialog::onNcCalcSize(EventData& ev) {
	if (!ev.wParam) return;
	ev.returnValue(0);
}

void w32oop::ui::foundation::InputDialog::onNcActivate(EventData& ev) {
	isActive = ev.wParam;
	if (!noEditTopmostState) set_topmost(isActive);
	update();
	ev.returnValue(TRUE);
}

void w32oop::ui::foundation::InputDialog::onSetCursor(EventData& ev) {
	if (LOWORD(ev.lParam) == HTCLIENT) {
		RECT rc{}; GetClientRect(hwnd, &rc);
		auto w = rc.right - rc.left, h = rc.bottom - rc.top;
		POINT pt{}; GetCursorPos(&pt);
		ScreenToClient(hwnd, &pt);
		auto x = pt.x, y = pt.y;
		if (hittest_closeButton(x, y, w, h)) {
			ev.returnValue(TRUE);
			static HCURSOR hHand = NULL;
			if (!hHand) hHand = LoadCursor(NULL, IDC_HAND);
			SetCursor(hHand);
		}
	}
}

void w32oop::ui::foundation::InputDialog::onGetMinMax(EventData& ev) {
	if (!created()) return;
	PMINMAXINFO info = (PMINMAXINFO)ev.lParam;
	if (!info || !util::memory::MemoryChecker().validate(info)) return;
	info->ptMinTrackSize.x = (std::max)(info->ptMinTrackSize.x, static_cast<LONG>(s(100)));
	info->ptMinTrackSize.y = (std::max)(info->ptMinTrackSize.y, static_cast<LONG>(s(DEFAULT_HEIGHT)));
	ev.returnValue(0);
}

void w32oop::ui::foundation::InputDialog::onLButtonUp(EventData& ev) {
	ev.preventDefault();
	RECT rc{}; GetWindowRect(hwnd, &rc);
	auto w = rc.right - rc.left, h = rc.bottom - rc.top;
	POINT pt{ GET_X_LPARAM(ev.lParam), GET_Y_LPARAM(ev.lParam) };
	auto x = pt.x, y = pt.y;
	if (hittest_closeButton(x, y, w, h)) {
		close();
	}
}

void w32oop::ui::foundation::InputDialog::updateA11yHelper() {
	if (!staticVirtualA11yHelper.created()) return;
	staticVirtualA11yHelper.text(getPrompt());
}

void w32oop::ui::foundation::InputDialog::setMultiple(bool multiple) {
	if (!isCreated) throw window_not_initialized_exception();
	constexpr auto v = ES_MULTILINE | ES_WANTRETURN | ES_AUTOHSCROLL | ES_AUTOVSCROLL | WS_HSCROLL | WS_VSCROLL;
	// 由于创建后无法修改样式，只能先销毁再创建
	editBox = Edit(hwnd, L"", 1, 1, 0, 0, Edit::STYLE | WS_BORDER | (multiple ? v : 0), 0);
	editBox.create();
	editBox.set_font_object(promptFont);
	post(WM_SIZE); // 更新布局
}


