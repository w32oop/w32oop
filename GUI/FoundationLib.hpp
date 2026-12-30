#pragma once
/*
MIT License, Copyright (c) 2025 @chcs1013
Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the “Software”), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:
The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.
THE SOFTWARE IS PROVIDED “AS IS”, WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
*/
#ifndef __cplusplus
#error "Must be included in C++"
#endif

#include "./def.hpp"
#include "./Window.hpp"
#include "./Compatibility.hpp"


namespace w32oop::ui {
// can only use to quick find-replace; do NOT directly use as long as there are extra members
#define w32oop_ui_foundation_quick_add_mover(c, base) \
	c(c&& other) noexcept : w32oop_ui_window_move_ctor_super(base, other) {} \
	c& operator=(c&& other) noexcept { \
		w32oop_ui_window_move_assignment_start(other); \
		w32oop_ui_window_move_super(base, other); \
		w32oop_ui_window_move_assignment_end(); \
	}

namespace foundation {
	// abstract base control class
	// DO NOT super this class when setup_event_handlers!
	class ChildControlWindow : public Window {
	public:
		ChildControlWindow(HWND parent, const std::wstring& title, int width, int height, int x = 0, int y = 0, LONG style = WS_CHILD, LONG styleEx = 0, unsigned long long ctlid_p = 0)
			: ctlid(ctlid_p), Window(title, width, height, x, y, style, styleEx, HMENU(ctlid_p), parent) {
		}
		ChildControlWindow(ChildControlWindow&& other) noexcept :
			w32oop_ui_window_move_ctor_super(Window, other)
		{
			w32oop_ui_window_move_value(ctlid, other);
		}
		ChildControlWindow& operator=(ChildControlWindow&& other) noexcept {
			w32oop_ui_window_move_assignment_start(other);
			w32oop_ui_window_move_super(Window, other);
			w32oop_ui_window_move_value(ctlid, other);
			w32oop_ui_window_move_assignment_end();
		}
		virtual void set_parent(HWND parent) {
			if (setup_info) setup_info->parent = parent;
			ChildControlWindow__set_parent_final_impl(parent);
		}
		virtual void set_parent(Window* pParent) {
			HWND value = pParent ? *pParent : NULL;
			if (setup_info) setup_info->parent = value;
			ChildControlWindow__set_parent_final_impl(value);
		}
	protected:
		unsigned long long ctlid;
		HWND new_window() override;
	private:
		void ChildControlWindow__set_parent_final_impl(HWND hWnd) {
			if (created() && is_alive()) SetParent(this->hwnd, hWnd);
		}
	};
}

class BaseSystemWindow : public foundation::ChildControlWindow {
public:
	BaseSystemWindow(HWND parent, const std::wstring& title, int width, int height, int x = 0, int y = 0, LONG style = WS_CHILD, LONG styleEx = 0, unsigned long long ctlid_p = 0)
		// IsDialogMessage might handle Esc and other standard control id differently so we need to use larger Control ID to avoid conflict
		: ChildControlWindow(parent, title, width, height, x, y, style, styleEx, (ctlid_p != 0 ? ctlid_p : generate_ctlid())) {
	}
	BaseSystemWindow(BaseSystemWindow&& other) noexcept :
		w32oop_ui_window_move_ctor_super(ChildControlWindow, other)
	{
	}
	BaseSystemWindow& operator=(BaseSystemWindow&& other) noexcept {
		w32oop_ui_window_move_assignment_start(other);
		w32oop_ui_window_move_super(ChildControlWindow, other);
		w32oop_ui_window_move_assignment_end();
	}
protected:
	static std::atomic<unsigned long long> ctlid_generator;
	static unsigned long long generate_ctlid();
	bool class_registered() const override;
	virtual void setup_event_handlers() override {
		// 此为顶层控件类，不需要继续super
		// 保存原始窗口过程，以便把消息（尤其是 WM_DESTROY / WM_NCDESTROY）
		// 转发给控件本身；old_wndproc 由 Window 持有，销毁期间仍然可用。
		old_wndproc = (WNDPROC)GetWindowLongPtrW(hwnd, GWLP_WNDPROC);
		SetWindowLongPtrW(hwnd, GWLP_WNDPROC, (LONG_PTR)Window::StaticWndProc);
	}

public:
	using CEventHandler = std::function<void(EventData&)>;
	virtual BaseSystemWindow& on(msg_t event, CEventHandler handler) {
		addEventListener((::w32oop::ui::WINDOW_NOTIFICATION_CODES)+(event),
			[this, handler](EventData& data) {
				if (data.hwnd != this->hwnd || (!data.is_notification())) return; handler(data);
			});;
		return *this;
	}
	virtual BaseSystemWindow& un(msg_t event) {
		removeEventListener((::w32oop::ui::WINDOW_NOTIFICATION_CODES)+(event));
		return *this;
	}
	virtual void addHandler(msg_t msg, CEventHandler handler) final {
		addEventListener(msg, handler);
	}
	virtual void removeHandler(msg_t msg, CEventHandler handler) final {
		removeEventListener(msg, handler);
	}
	virtual void removeHandler(msg_t msg) final {
		removeEventListener(msg);
	}
};


#pragma region w32oop Foundation Classes
namespace foundation {


/* Important security notice:
Some messages are extremely dangerous. A hacker can send the message to your application,
then cause either application crash (access violation) or even worse -- any memory write
so we either block them or handle them specially. If you are adding new controls who has
the following messages, please be caution. To learn more, please see

https://learn.microsoft.com/zh-cn/windows/win32/controls/sec-comctls

Here is the list of dangerous messages and its control and its current state:

CB_GETLBTEXT				ComboBox	Currently not implemented, so not impacted
LVM_GETISEARCHSTRING[WA]	ListView	Directly blocked in ListView::handle_LVM_GETISEARCHSTRING
SB_GETTEXT[WA]				StatusBar	Directly blocked in StatusBar::handleDangerMessages
SB_GETTIPTEXT[WA]			StatusBar	Directly blocked in StatusBar::handleDangerMessages
TB_GETBUTTONTEXT[WA]		ToolBar		Currently not implemented, so not impacted
TTM_GETTEXT[WA]				Tooltip		Currently not implemented, so not impacted
TVM_GETISEARCHSTRING[WA]	TreeView	Currently not implemented, so not impacted

*/
	

#pragma region Standard controls (they are registered by user32 so we can directly use them)

// Basic Static class. Directly uses system Static class, no extra windows.
class Static : public BaseSystemWindow {
public:
	static const LONG STYLE = WS_CHILD | WS_VISIBLE;
	Static(HWND parent, const std::wstring& text, int width, int height, int x = 0, int y = 0, LONG style = STYLE)
		: BaseSystemWindow(parent, text, width, height, x, y, style) {
	}
	Static() : BaseSystemWindow(0, L"", 0, 0, 1, 1, STYLE) {}
	Static(Static&& other) noexcept : w32oop_ui_window_move_ctor_super(BaseSystemWindow, other) {}
	Static& operator=(Static&& other) noexcept {
		w32oop_ui_window_move_assignment_start(other);
		w32oop_ui_window_move_super(BaseSystemWindow, other);
		w32oop_ui_window_move_assignment_end();
	}
	~Static() override {}
protected:
	const std::wstring get_class_name() const override {
		return L"Static";
	}
protected:
	virtual void setup_event_handlers() override {
		WINDOW_EVENT_HANDLER_SUPER(BaseSystemWindow);
	}
};

// Extended static control, with supports like customize colors. A thin wrapper is applied.
class StaticEx : public ChildControlWindow {
public:
	static const LONG STYLE = WS_CHILD | WS_VISIBLE;
	StaticEx(HWND parent, const std::wstring& text, int width, int height, int x = 0, int y = 0, LONG style = STYLE)
		: ChildControlWindow(parent, text, width, height, x, y, style, WS_EX_CONTROLPARENT) {
	}
	StaticEx() : ChildControlWindow(0, L"", 0, 0, 1, 1, STYLE, WS_EX_CONTROLPARENT) {}
	StaticEx(StaticEx&& other) noexcept : w32oop_ui_window_move_ctor_super(ChildControlWindow, other),
		w32oop_ui_window_move_ctor_object(_MyStatic, other),
		w32oop_ui_window_move_ctor_object(bgBrush, other)
	{
		w32oop_ui_window_move_value(frontColor, other);
		w32oop_ui_window_move_value(bgColor, other);
	}
	StaticEx& operator=(StaticEx&& other) noexcept {
		w32oop_ui_window_move_assignment_start(other);
		w32oop_ui_window_move_super(ChildControlWindow, other);
		w32oop_ui_window_move_object(_MyStatic, other);
		w32oop_ui_window_move_object(bgBrush, other);
		w32oop_ui_window_move_value(frontColor, other);
		w32oop_ui_window_move_value(bgColor, other);
		w32oop_ui_window_move_assignment_end();
	}
	~StaticEx() override {}
protected:
	Static _MyStatic;
	w32BrushHandle bgBrush = CreateSolidBrush(RGB(0xf0, 0xf0, 0xf0));
	COLORREF frontColor = RGB(0, 0, 0);
	COLORREF bgColor = RGB(0xf0, 0xf0, 0xf0);
	void onSize(EventData& ev);
	void onGetFont(EventData& ev);
	void onSetFont(EventData& ev);
	void onSetText(EventData& ev);
	void onCtlColor(EventData& ev);
	virtual void setup_event_handlers() override;
public:
	constexpr COLORREF color() const { return frontColor; }
	constexpr COLORREF backgroundColor() const { return bgColor; }
	void color(COLORREF c) { frontColor = c; if (is_alive()) update(); }
	void backgroundColor(COLORREF c) { bgColor = c; bgBrush = CreateSolidBrush(c); if (is_alive()) update(); }
};

class Edit : public BaseSystemWindow {
public:
	static const LONG STYLE = WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL;
	static const LONG EXSTYLE = WS_EX_CLIENTEDGE;
	Edit(HWND parent, const std::wstring& text, int width, int height, int x = 0, int y = 0, LONG style = STYLE, LONG exStyle = EXSTYLE)
		: BaseSystemWindow(parent, text, width, height, x, y, style, exStyle) {
	}
	Edit() : BaseSystemWindow(0, L"", 0, 0, 1, 1, STYLE, EXSTYLE) {}
	Edit(Edit&& other) noexcept : w32oop_ui_window_move_ctor_super(BaseSystemWindow, other),
		w32oop_ui_window_move_ctor_object(onChangeHandler, other)
	{
	}
	Edit& operator=(Edit&& other) noexcept {
		w32oop_ui_window_move_assignment_start(other);
		w32oop_ui_window_move_super(BaseSystemWindow, other);
		w32oop_ui_window_move_object(onChangeHandler, other);
		w32oop_ui_window_move_assignment_end();
	}
	~Edit() override {}
	void onChange(CEventHandler handler) {
		onChangeHandler = handler;
	}
	void undo() {
		validate_hwnd();
		send(EM_UNDO);
	}
	void redo() {
		undo(); // win32控件的迷惑设计。。。参考：https://learn.microsoft.com/zh-cn/windows/win32/controls/em-undo
	}
	void max_length(int length) {
		validate_hwnd();
		if (length < 0) throw std::invalid_argument("Length must be greater than 0");
		((void)send(EM_LIMITTEXT, (WPARAM)(length)));
	}
	WCHAR password_char() {
		validate_hwnd();
		return ((WCHAR)(DWORD)send(EM_GETPASSWORDCHAR));
	}
	void password_char(WCHAR ch) {
		validate_hwnd();
		((void)send(EM_SETPASSWORDCHAR, (WPARAM)(UINT)(ch)));
	}
	std::size_t line_count() {
		validate_hwnd();
		return (std::size_t)send(EM_GETLINECOUNT);
	}
	std::wstring get_line(int line) {
		validate_hwnd();
		if (line < 0) return {};
		LRESULT lineStart = send(EM_LINEINDEX, (WPARAM)line);
		if (lineStart < 0) return {};
		LRESULT lineLength = send(EM_LINELENGTH, (WPARAM)lineStart);
		if (lineLength <= 0) return {};
		const size_t capacity = static_cast<size_t>(lineLength);
		std::wstring buffer(capacity + 1, L'\0');
		*reinterpret_cast<WORD*>(buffer.data()) = static_cast<WORD>(capacity);
		LRESULT copied = send(EM_GETLINE, (WPARAM)line, (LPARAM)buffer.data());
		if (copied <= 0) return {};
		buffer.resize(static_cast<size_t>(copied));
		return buffer;
	}
	void readonly(bool readonly) {
		validate_hwnd();
		((BOOL)(DWORD)send(EM_SETREADONLY, (WPARAM)(BOOL)(readonly)));
	}
protected:
	const std::wstring get_class_name() const override {
		return L"Edit";
	}
private:
	CEventHandler onChangeHandler;
	void onEditChanged(EventData& data) {
		if (onChangeHandler) {
			data.preventDefault();
			onChangeHandler(data);
		}
	}
protected:
	virtual void setup_event_handlers() override {
		WINDOW_EVENT_HANDLER_SUPER(BaseSystemWindow);
		addEventListener(WM_KEYDOWN, [this](EventData& data) {
			if (data.hwnd != this->hwnd) return;
			if (data.wParam == VK_ESCAPE && (get_style() & ES_MULTILINE)) data.preventDefault(); // otherwise parent window will be f**ked
		});
		WINDOW_add_notification_handler(EN_CHANGE, onEditChanged);
	}
};

class Button : public BaseSystemWindow {
public:
	static const LONG STYLE = WS_CHILD | BS_CENTER | BS_PUSHBUTTON | WS_VISIBLE | WS_TABSTOP;
	Button(HWND parent, const std::wstring& text, int width, int height, int x = 0, int y = 0, int ctlid = 0, LONG style = STYLE)
		: BaseSystemWindow(parent, text, width, height, x, y, style, ctlid) {}
	Button() : BaseSystemWindow(0, L"", 0, 0, 1, 1, STYLE) {}
	Button(Button&& other) noexcept : w32oop_ui_window_move_ctor_super(BaseSystemWindow, other),
		w32oop_ui_window_move_ctor_object(onClickHandler, other)
	{
		w32oop_ui_window_move_value(cursor, other);
	}
	Button& operator=(Button&& other) noexcept {
		w32oop_ui_window_move_assignment_start(other);
		w32oop_ui_window_move_super(BaseSystemWindow, other);
		w32oop_ui_window_move_object(onClickHandler, other);
		w32oop_ui_window_move_value(cursor, other);
		w32oop_ui_window_move_assignment_end();
	}
	~Button() override {}
	void onClick(CEventHandler handler) {
		onClickHandler = handler;
	}
	HCURSOR cursor = NULL;
protected:
	const std::wstring get_class_name() const override {
		return L"Button";
	}
private:
	CEventHandler onClickHandler;
	void onBtnClicked(EventData& data) {
		if (onClickHandler) {
			data.preventDefault();
			onClickHandler(data);
		}
	}
	void onSetCursor(EventData& ev) {
		ev.returnValue(TRUE);
		SetCursor(cursor);
	}
protected:
	// for Win32 controls, we use the notification instead of the event
	virtual void setup_event_handlers() override {
		WINDOW_EVENT_HANDLER_SUPER(BaseSystemWindow);
		WINDOW_add_notification_handler(BN_CLICKED, onBtnClicked);
		cursor = LoadCursor(NULL, IDC_HAND);
		WINDOW_add_handler(WM_SETCURSOR, onSetCursor);
	}
};

class CheckBox : public Button {
public:
	static constexpr LONG STYLE = WS_CHILD | BS_AUTOCHECKBOX | WS_VISIBLE | WS_TABSTOP;
	CheckBox(HWND parent, const std::wstring& text, int width, int height, int x = 0, int y = 0, int ctlid = 0, LONG style = STYLE)
		: Button(parent, text, width, height, x, y, ctlid, style) {
	}
	CheckBox() : Button(0, L"", 0, 0, 1, 1, 0, STYLE) {}
	CheckBox(CheckBox&& other) noexcept : w32oop_ui_window_move_ctor_super(Button, other),
		w32oop_ui_window_move_ctor_object(onChangeHandler, other)
	{}
	CheckBox& operator=(CheckBox&& other) noexcept {
		w32oop_ui_window_move_assignment_start(other);
		w32oop_ui_window_move_super(Button, other);
		w32oop_ui_window_move_object(onChangeHandler, other);
		w32oop_ui_window_move_assignment_end();
	}
	void onCreated() {
		Button::onCreated();
	}
	inline bool checked() {
		validate_hwnd();
		return Button_GetCheck(hwnd) == BST_CHECKED;
	}
	inline void check(bool checked = true) {
		validate_hwnd();
		Button_SetCheck(hwnd, checked ? BST_CHECKED : BST_UNCHECKED);
	};
	inline void uncheck() {
		check(false);
	}
	void onChanged(CEventHandler handler) {
		onChangeHandler = handler;
	}
protected:
	virtual void setup_event_handlers() override {
		WINDOW_EVENT_HANDLER_SUPER(Button);
		WINDOW_add_notification_handler(BN_CLICKED, onBtnChecked);
	}
private:
	CEventHandler onChangeHandler;
	void onBtnChecked(EventData& data) {
		if (onChangeHandler) {
			data.preventDefault();
			onChangeHandler(data);
		}
	}
};

class ListBox : public BaseSystemWindow {
public:
	static const LONG STYLE = WS_CHILD | WS_VISIBLE | WS_TABSTOP | LBS_NOTIFY | WS_VSCROLL | WS_BORDER;
	ListBox(HWND parent, const std::wstring& text, int width, int height, int x = 0, int y = 0, LONG style = STYLE)
		: BaseSystemWindow(parent, text, width, height, x, y, style) {
	}
	ListBox() : BaseSystemWindow(0, L"", 0, 0, 1, 1, STYLE) {}
	ListBox(ListBox&& other) noexcept : w32oop_ui_window_move_ctor_super(BaseSystemWindow, other),
		w32oop_ui_window_move_ctor_object(onDblclickHandler, other),
		w32oop_ui_window_move_ctor_object(onChangeHandler, other) {
		w32oop_ui_window_move_value(lastSelection, other);
	}
	ListBox& operator=(ListBox&& other) noexcept {
		w32oop_ui_window_move_assignment_start(other);
		w32oop_ui_window_move_super(BaseSystemWindow, other);
		w32oop_ui_window_move_object(onDblclickHandler, other);
		w32oop_ui_window_move_object(onChangeHandler, other);
		w32oop_ui_window_move_value(lastSelection, other);
		w32oop_ui_window_move_assignment_end();
	}
	~ListBox() override {}
protected:
	virtual void setup_event_handlers() override {
		WINDOW_EVENT_HANDLER_SUPER(BaseSystemWindow);
		WINDOW_add_notification_handler(LBN_DBLCLK, onDoubleClicked);
		WINDOW_add_notification_handler(LBN_SELCHANGE, onChange);
		WINDOW_add_notification_handler(LBN_SELCANCEL, onChange);
	}
protected:
	const std::wstring get_class_name() const override {
		return WC_LISTBOXW;
	}
	int lastSelection = -1;
protected:
	CEventHandler onDblclickHandler;
	CEventHandler onChangeHandler;
	void onDoubleClicked(EventData& data) {
		if (onDblclickHandler) {
			data.preventDefault();
			onDblclickHandler(data);
		}
	}
	void onChange(EventData& data) {
		// ignore compare when multiple: users should check by themselves in multiple mode
		if ((multiple() ? true : (lastSelection != getCurrentSelection())) && onChangeHandler) {
			data.preventDefault();
			lastSelection = getCurrentSelection();
			onChangeHandler(data);
		}
	}
public:
	void onDblclick(CEventHandler handler) {
		onDblclickHandler = handler;
	}
	void onChange(CEventHandler handler) {
		onChangeHandler = handler;
	}
public:
	bool multiple() const {
		return get_style() & LBS_MULTIPLESEL;
	}
	void multiple(bool f) {
		if (f) {
			add_style(LBS_MULTIPLESEL | LBS_EXTENDEDSEL);
		}
		else {
			remove_style(LBS_MULTIPLESEL);
			remove_style(LBS_EXTENDEDSEL);
		}
	}
	int getCount() const {
		return ((int)(DWORD)send(LB_GETCOUNT));
	}
	void resetContent() {
		send(LB_RESETCONTENT);
	}
	int getCurrentSelection() const {
		int value = ((int)(DWORD)send(LB_GETCURSEL));
		return value;
	}
	void setCurrentSelection(int index) {
		lastSelection = index;
		((int)(DWORD)send(LB_SETCURSEL, (WPARAM)(int)(index), 0L));
	}
	void clearSelection() {
		lastSelection = -1;
		// LB_SETCURSEL only moves the focus in a multiple-selection list box,
		// so the selection has to be cleared with LB_SETSEL(-1) there.
		if (multiple()) ((int)(DWORD)send(LB_SETSEL, (WPARAM)(BOOL)(0), (LPARAM)(-1)));
		else ((int)(DWORD)send(LB_SETCURSEL, (WPARAM)(int)(-1), 0L));
	}
	int addItem(const std::wstring& itemText) {
		return ((int)(DWORD)send(LB_ADDSTRING, 0L, (LPARAM)(LPCTSTR)(itemText.c_str())));
	}
	int deleteItem(int index) {
		return ((int)(DWORD)send(LB_DELETESTRING, (WPARAM)(int)(index), 0L));
	}
	int insertItem(int index, const std::wstring& itemText) {
		return ((int)(DWORD)send(LB_INSERTSTRING, (WPARAM)(int)(index), (LPARAM)(LPCTSTR)(itemText.c_str())));
	}
	LRESULT getItemData(int index) const {
		return ((LRESULT)(ULONG_PTR)send(LB_GETITEMDATA, (WPARAM)(int)(index), 0L));
	}
	void setItemData(int index, LPARAM data) {
		((int)(DWORD)send(LB_SETITEMDATA, (WPARAM)(int)(index), (LPARAM)(data)));
	}
	std::wstring getItemText(int index) const {
		validate_hwnd();
		int len = ((int)(DWORD)send(LB_GETTEXTLEN, (WPARAM)(int)(index), 0L));
		if (len <= 0 || len > 1073741824) return {};
		std::wstring buffer(static_cast<size_t>(len) + 1, L'\0');
		int copied = ((int)(DWORD)send(LB_GETTEXT, (WPARAM)(int)(index), (LPARAM)(LPCTSTR)(buffer.data())));
		if (copied <= 0) return {};
		buffer.resize(static_cast<size_t>(copied));
		return buffer;
	}
	void setItemText(const std::wstring& newText, int index) {
		auto OldData = getItemData(index);
		auto currentSelection = getCurrentSelection();
		((int)(DWORD)send(LB_DELETESTRING, (WPARAM)(int)(index), 0L));
		((int)(DWORD)send(LB_INSERTSTRING, (WPARAM)(int)(index), (LPARAM)(LPCTSTR)(newText.c_str())));
		setItemData(index, OldData);
		setCurrentSelection(currentSelection);
	}
	int getSelectionCount() const {
		return ((int)(DWORD)send(LB_GETSELCOUNT));
	}
	int getTopIndex() const {
		return ((int)(DWORD)send(LB_GETTOPINDEX));
	}
	std::vector<int> getSelectedItems() const {
		auto cnt = getSelectionCount();
		if (cnt <= 0) return {};
		// The vector must be sized, not only reserved: ListBox_GetSelItems
		// writes into the buffer and the size is what the caller iterates.
		std::vector<int> value(static_cast<size_t>(cnt));
		int copied = ((int)(DWORD)send(LB_GETSELITEMS, (WPARAM)(int)(cnt), (LPARAM)(int*)(value.data())));
		if (copied <= 0) return {};
		value.resize(static_cast<size_t>(copied));
		return value;
	}
	// only use this for multiple box
	void setSelectionState(bool selectionState,int index) {
		((int)(DWORD)send(LB_SETSEL, (WPARAM)(BOOL)(selectionState), (LPARAM)(index)));
	}
};

#pragma endregion



#pragma region Common controls. You should InitCommonControlsEx before using them.

class ListView : public BaseSystemWindow {
public:
	enum class View { Icon, SmallIcon, List, Report };

	// One cell of the virtual list. image < 0 means "no image".
	struct Item {
		std::wstring text;
		int image = -1;
	};

	using ItemProvider = std::function<Item(int row, int column)>;
	// Returns the row that matches text, or -1. startRow is where the search
	// should begin (already normalized by the framework).
	using FindHandler = std::function<int(const std::wstring& text, int startRow)>;

	static constexpr LONG STYLE_ICON =
		WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | LVS_SHOWSELALWAYS | LVS_OWNERDATA | LVS_ICON;
	static constexpr LONG STYLE_SMALLICON =
		WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | LVS_SHOWSELALWAYS | LVS_OWNERDATA | LVS_SMALLICON;
	static constexpr LONG STYLE_LIST =
		WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | LVS_SHOWSELALWAYS | LVS_OWNERDATA | LVS_LIST;
	static constexpr LONG STYLE_REPORT =
		WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | LVS_SHOWSELALWAYS | LVS_OWNERDATA | LVS_REPORT;
	static constexpr LONG STYLE = STYLE_REPORT;

	ListView(HWND parent, int width, int height, int x = 0, int y = 0, LONG style = STYLE_REPORT)
		: BaseSystemWindow(parent, L"", width, height, x, y, style) {
	}
	ListView() : BaseSystemWindow(0, L"", 0, 0, 1, 1, STYLE_REPORT) {}
	ListView(ListView&& other) noexcept : w32oop_ui_window_move_ctor_super(BaseSystemWindow, other),
		w32oop_ui_window_move_ctor_object(itemProvider, other),
		w32oop_ui_window_move_ctor_object(findHandler, other),
		w32oop_ui_window_move_ctor_object(cellCache, other),
		w32oop_ui_window_move_ctor_object(retiredCellCaches, other),
		w32oop_ui_window_move_ctor_object(onActionHandler, other),
		w32oop_ui_window_move_ctor_object(onClickHandler, other),
		w32oop_ui_window_move_ctor_object(onDblclickHandler, other),
		w32oop_ui_window_move_ctor_object(onRightClickHandler, other),
		w32oop_ui_window_move_ctor_object(onContextMenuHandler, other),
		w32oop_ui_window_move_ctor_object(onRightDblclickHandler, other),
		w32oop_ui_window_move_ctor_object(onActivatedHandler, other),
		w32oop_ui_window_move_ctor_object(onChangedHandler, other),
		w32oop_ui_window_move_ctor_object(onChangingHandler, other),
		w32oop_ui_window_move_ctor_object(onDragStartHandler, other),
		w32oop_ui_window_move_ctor_object(onRightDragStartHandler, other),
		w32oop_ui_window_move_ctor_object(onKeyDownHandler, other),
		w32oop_ui_window_move_ctor_object(onColumnClickHandler, other),
		w32oop_ui_window_move_ctor_object(onColumnDropdownHandler, other) {
		w32oop_ui_window_move_value(single_click_open_, other);
	}
	ListView& operator=(ListView&& other) noexcept {
		w32oop_ui_window_move_assignment_start(other);
		w32oop_ui_window_move_super(BaseSystemWindow, other);
		w32oop_ui_window_move_value(single_click_open_, other);
		w32oop_ui_window_move_object(itemProvider, other);
		w32oop_ui_window_move_object(findHandler, other);
		w32oop_ui_window_move_object(cellCache, other);
		w32oop_ui_window_move_object(retiredCellCaches, other);
		w32oop_ui_window_move_object(onActionHandler, other);
		w32oop_ui_window_move_object(onClickHandler, other);
		w32oop_ui_window_move_object(onDblclickHandler, other);
		w32oop_ui_window_move_object(onRightClickHandler, other);
		w32oop_ui_window_move_object(onContextMenuHandler, other);
		w32oop_ui_window_move_object(onRightDblclickHandler, other);
		w32oop_ui_window_move_object(onActivatedHandler, other);
		w32oop_ui_window_move_object(onChangedHandler, other);
		w32oop_ui_window_move_object(onChangingHandler, other);
		w32oop_ui_window_move_object(onDragStartHandler, other);
		w32oop_ui_window_move_object(onRightDragStartHandler, other);
		w32oop_ui_window_move_object(onKeyDownHandler, other);
		w32oop_ui_window_move_object(onColumnClickHandler, other);
		w32oop_ui_window_move_object(onColumnDropdownHandler, other);
		w32oop_ui_window_move_assignment_end();
	}
	~ListView() override {}

protected:
	const std::wstring get_class_name() const override {
		return WC_LISTVIEWW;
	}
	virtual void setup_event_handlers() override;

	bool single_click_open_ = false;

public:
	// View mode
	void set_view(View view);
	View get_view() const;

	// Report columns
	int add_column(const std::wstring& text, int width, int format = LVCFMT_LEFT);
	void set_column_text(int index, const std::wstring& text);
	void set_column_width(int index, int width);
	int get_column_width(int index) const;
	int column_count() const;
	void delete_column(int index);
	void clear_columns();

	// Owner data
	void set_item_count(int count, bool keepScroll = false);
	int item_count() const;
	std::wstring item_text(int item, int subItem = 0) const;
	void onGetItem(ItemProvider provider);
	void onFindItem(FindHandler handler);
	// Drops the framework's cached cell strings so the next paint asks
	// onGetItem() again. Use it when the provider's data changes.
	void invalidate_item_cache();

	// Selection and scrolling
	bool multiple() const;
	void multiple(bool enable);
	inline constexpr bool single_click_open() const noexcept { return single_click_open_; }
	inline void single_click_open(bool value) noexcept { single_click_open_ = value; }
	int get_selected_item() const;
	std::vector<int> get_selected_items() const;
	int selection_count() const;
	void set_selection_state(bool selected, int index);
	void select_all();
	void clear_selection();
	int get_top_index() const;
	void ensure_visible(int index);

	// Image lists. The handles are owned by the caller, may be shared by any
	// number of ListViews and slots, and are never destroyed by the framework.
	void set_large_image_list(HIMAGELIST imageList);
	void set_small_image_list(HIMAGELIST imageList);
	void set_state_image_list(HIMAGELIST imageList);
	HIMAGELIST get_large_image_list() const;
	HIMAGELIST get_small_image_list() const;
	HIMAGELIST get_state_image_list() const;

	// Extended styles
	void extended_view_style(DWORD styles);
	DWORD extended_view_style() const;
	
	// full row select
	bool full_row_select() const;
	void full_row_select(bool enable);

	// Notifications. Each handler receives the usual EventData; for
	// onChanging, call ev.returnValue(TRUE) to veto the change.
	void onAction(CEventHandler handler);
	void onClick(CEventHandler handler);
	void onDblclick(CEventHandler handler);
	void onRightClick(CEventHandler handler);
	void onRightDblclick(CEventHandler handler);

	struct ContextMenuInfo {
		POINT clientPos{};
		POINT screenPos{};
		POINT realPos{};
		// Important: item and subItem is hit-test result!! If you need to perform operations
		// for selected items, you need to get the selected item(s) by yourself, not depending
		// on this field
		int item = -1;
		int subItem = -1;
		UINT hitFlags = 0;
		bool keyboard = false;
	};
	using ContextMenuHandler = std::function<void(const ContextMenuInfo&)>;
	void onContextMenu(ContextMenuHandler handler);
	void onActivated(CEventHandler handler);
	void onChanged(CEventHandler handler);
	void onChanging(CEventHandler handler);
	void onDragStart(CEventHandler handler);
	void onRightDragStart(CEventHandler handler);
	void onKeyDown(CEventHandler handler);
	void onColumnClick(CEventHandler handler);
	void onColumnDropdown(CEventHandler handler);
private:
	ItemProvider itemProvider;
	FindHandler findHandler;
	// Retired cache generations stay alive until another LVN_GETDISPINFO arrives,
	// preserving pointers previously returned to the control across invalidation.
	using CellCache = std::unordered_map<unsigned long long, std::wstring>;
	CellCache cellCache;
	std::vector<CellCache> retiredCellCaches;
	CEventHandler onActionHandler;
	CEventHandler onClickHandler;
	CEventHandler onDblclickHandler;
	CEventHandler onRightClickHandler;
	CEventHandler onRightDblclickHandler;
	CEventHandler onActivatedHandler;
	CEventHandler onChangedHandler;
	CEventHandler onChangingHandler;
	CEventHandler onDragStartHandler;
	CEventHandler onRightDragStartHandler;
	CEventHandler onKeyDownHandler;
	CEventHandler onColumnClickHandler;
	CEventHandler onColumnDropdownHandler;
	ContextMenuHandler onContextMenuHandler;
	
	void register_notification(msg_t code, CEventHandler* handler);
	void retireCellCache();
	void handleGetDispInfo(EventData& ev);
	void handleFindItem(EventData& ev);
	void handleLvnKeydown(EventData& ev);
	void handleContextMenuMessage(EventData& ev);
	void handleContextMenuNotification(EventData& ev);
	// self events
	void handle_LVM_GETISEARCHSTRING(EventData& ev);
	void handle_WM_GETDLGCODE(EventData& ev);
	// physicalClientPos is the raw Win32 client-area point: it is used for
	// hit-testing and kept verbatim in realPos, while the returned info
	// also carries logical coordinates.
	ContextMenuInfo makeContextMenuInfo(POINT physicalClientPos, bool keyboard, int itemOverride) const;
};

class SimpleListView : public ListView {
public:
	struct Column {
		std::wstring text;
		int width;
		int format = LVCFMT_LEFT;
	};

	// cells holds one string per report column; image is an index into the
	// image list used by the current view (-1 means no image).
	struct Row {
		std::vector<std::wstring> cells;
		int image = -1;
	};

	SimpleListView(HWND parent, int width, int height, int x = 0, int y = 0, LONG style = STYLE_REPORT)
		: ListView(parent, width, height, x, y, style) {
		install_default_handlers();
	}
	SimpleListView() : ListView() {
		install_default_handlers();
	}
	SimpleListView(SimpleListView&& other) noexcept :
		w32oop_ui_window_move_ctor_super(ListView, other),
		w32oop_ui_window_move_ctor_object(model, other),
		w32oop_ui_window_move_ctor_object(columns, other) {
	}
	SimpleListView& operator=(SimpleListView&& other) noexcept {
		w32oop_ui_window_move_assignment_start(other);
		w32oop_ui_window_move_super(ListView, other);
		w32oop_ui_window_move_object(model, other);
		w32oop_ui_window_move_object(columns, other);
		w32oop_ui_window_move_assignment_end();
	}
	~SimpleListView() override {}

	// Columns. Can be called before or after create(); repeated calls replace
	// the previous columns.
	void set_columns(std::initializer_list<Column> newColumns) {
		set_columns(std::vector<Column>(newColumns));
	}
	void set_columns(const std::vector<Column>& columns);

	// Rows
	void set_rows(std::vector<Row> rows); // replace everything
	void add_row(Row row) { insert_row(row_count(), std::move(row)); }
	void insert_row(int index, Row row); // index is clamped to [0, row_count()]
	void set_row(int index, Row row);
	void remove_row(int index);
	void clear_rows();

	// Reading
	int row_count() const {
		return static_cast<int>(model->rows.size());
	}
	Row get_row(int index) const;                                    // empty Row when out of range
	const std::vector<Row>& rows() const { return model->rows; }     // valid until the next change
	std::wstring get_cell(int index, int column) const;              // empty string when out of range

protected:
	void onCreated() override;

private:
	struct Model {
		std::vector<Row> rows;
	};
	std::shared_ptr<Model> model = std::make_shared<Model>();
	std::vector<Column> columns;

	void install_default_handlers();
	void apply_columns();
	void sync_item_count(bool keepScroll);
};

class StatusBar : public BaseSystemWindow {
public:
	static const LONG STYLE = WS_CHILD | WS_VISIBLE;
	StatusBar(HWND parent, const std::wstring& text, int width, int height, int x = 0, int y = 0, LONG style = STYLE)
		: BaseSystemWindow(parent, text, width, height, x, y, style) {
	}
	StatusBar() : BaseSystemWindow(0, L"", 0, 0, 1, 1, STYLE) {}
	StatusBar(StatusBar&& other) noexcept : w32oop_ui_window_move_ctor_super(BaseSystemWindow, other),
		w32oop_ui_window_move_ctor_object(logical_parts, other)
	{
		w32oop_ui_window_move_value(is_simple, other);
	}
	StatusBar& operator=(StatusBar&& other) noexcept {
		w32oop_ui_window_move_assignment_start(other);
		w32oop_ui_window_move_super(BaseSystemWindow, other);
		w32oop_ui_window_move_object(logical_parts, other);
		w32oop_ui_window_move_value(is_simple, other);
		w32oop_ui_window_move_assignment_end();
	}
	~StatusBar() override {}
	inline void simple(bool isSimple) {
		send(SB_SIMPLE, isSimple ? TRUE : FALSE, 0);
		is_simple = isSimple;
		if (!is_simple) apply_parts();
	}
	std::wstring text() const override {
		return get_text(0);
	}
	std::wstring get_text(int part = 0) const;
	void text(const std::wstring& t) override {
		return set_text(SB_SIMPLEID, t);
	}
	void set_text(int index, const std::wstring& t);
	void set_parts(int count, const int* widths) {
		if (count <= 0 || widths == nullptr) return;
		logical_parts.assign(widths, widths + count);
		apply_parts();
	}
protected:
	const std::wstring get_class_name() const override {
		return STATUSCLASSNAMEW;
	}
protected:
	std::vector<int> logical_parts;
	bool is_simple = false;

	void apply_parts() {
		if (logical_parts.empty() || is_simple) return;
		std::vector<int> edges(logical_parts.size());
		for (size_t i = 0; i < logical_parts.size(); ++i) {
			edges[i] = (logical_parts[i] < 0) ? logical_parts[i] : scaled(logical_parts[i]);
		}
		send(SB_SETPARTS, static_cast<int>(edges.size()), (LPARAM)edges.data());
	}
	void onDpiChanged(EventData&) {
		apply_parts();
	}
	void handleDangerMessages(EventData&);
	virtual void setup_event_handlers() override {
		WINDOW_EVENT_HANDLER_SUPER(BaseSystemWindow);
		WINDOW_add_handler(0x02E2, onDpiChanged); // WM_DPICHANGED_BEFOREPARENT ; to be compatible with old WINVER
		WINDOW_add_handler(SB_GETTEXTW, handleDangerMessages);
		WINDOW_add_handler(SB_GETTEXTA, handleDangerMessages);
		WINDOW_add_handler(SB_GETTIPTEXTW, handleDangerMessages);
		WINDOW_add_handler(SB_GETTIPTEXTA, handleDangerMessages);
	}
};

class TrackBar : public BaseSystemWindow {
public:
	static const LONG STYLE = WS_CHILD | WS_VISIBLE | TBS_ENABLESELRANGE | TBS_NOTIFYBEFOREMOVE;
	TrackBar(HWND parent, int width, int height, int x = 0, int y = 0, LONG style = STYLE)
		: BaseSystemWindow(parent, L"", width, height, x, y, style) {
	}
	TrackBar() : BaseSystemWindow(0, L"", 0, 0, 1, 1, STYLE) {}
	TrackBar(TrackBar&& other) noexcept : w32oop_ui_window_move_ctor_super(BaseSystemWindow, other),
		w32oop_ui_window_move_ctor_object(callback, other)
	{
	}
	TrackBar& operator=(TrackBar&& other) noexcept {
		w32oop_ui_window_move_assignment_start(other);
		w32oop_ui_window_move_super(BaseSystemWindow, other);
		w32oop_ui_window_move_object(callback, other);
		w32oop_ui_window_move_assignment_end();
	}
	~TrackBar() override {}
protected:
	const std::wstring get_class_name() const override {
		return TRACKBAR_CLASSW;
	}
protected:
	virtual void setup_event_handlers() override {
		WINDOW_EVENT_HANDLER_SUPER(BaseSystemWindow);
		WINDOW_add_notification_handler(TRBN_THUMBPOSCHANGING, onThumbPosChanging);
	}
public:
	void set_range(int min_, int max_) {
		send(TBM_SETRANGEMIN, FALSE, (LPARAM)min_);
		send(TBM_SETRANGEMAX, TRUE, (LPARAM)max_);
	}
	void set_page_size(int size) {
		send(TBM_SETPAGESIZE, 0, size);
	}
	void set_selection(int min_, int max_) {
		send(TBM_SETSEL, 0, MAKELONG(min_, max_));
	}
	void set_tick_frequency(int freq) {
		send(TBM_SETTICFREQ, freq, 0);
	}
	void set_ticks(int ticks) {
		send(TBM_SETTIC, 0, ticks);
	}
	void pos(int pos) {
		send(TBM_SETPOS, TRUE, pos);
	}
	int pos() const {
		return (int)send(TBM_GETPOS, 0, 0);
	}
protected:
	std::function<void(EventData&)> callback;
	virtual void onThumbPosChanging(EventData& ev);
public:
	void onbeforechange(std::function<void(EventData&)> callback2) {
		this->callback = callback2;
	}
};

#pragma endregion





#pragma region Dialogs

template<typename T>
concept InputDialog_ValueTypes = std::same_as<T, std::wstring> ||
(std::is_integral_v<T> && (sizeof(T) <= sizeof(std::int64_t)));

// One-time use. To reuse please create new instance
class InputDialog : public Window {
public:
	constexpr static int DEFAULT_WIDTH = 320;
	constexpr static int DEFAULT_HEIGHT = 144;
	InputDialog(std::wstring title = L"Input", int width = DEFAULT_WIDTH, int height = DEFAULT_HEIGHT, HWND ownerWindow = NULL) :
		Window(title, (int)(width* w32oop::ui::compatibility::system_dpi_scale_factor() + 0.5f),
			(int)(height* w32oop::ui::compatibility::system_dpi_scale_factor() + 0.5f), 0, 0, WS_POPUP | WS_SYSMENU | WS_SIZEBOX | WS_CLIPCHILDREN, WS_EX_CONTROLPARENT | WS_EX_COMPOSITED, nullptr, ownerWindow),
		m_scale((float)w32oop::ui::compatibility::system_dpi_scale_factor()),
		uiFont(Window::get_default_font().name()),
		_logical_width(width), _logical_height(height)
	{
		set_framework_dpi_virtualization(false);
	};
	InputDialog(HWND ownerWindow, std::wstring title = L"Input", int width = DEFAULT_WIDTH, int height = DEFAULT_HEIGHT) :
		Window(title, (int)(width* w32oop::ui::compatibility::system_dpi_scale_factor() + 0.5f),
			(int)(height* w32oop::ui::compatibility::system_dpi_scale_factor() + 0.5f), 0, 0, WS_POPUP | WS_SYSMENU | WS_SIZEBOX | WS_CLIPCHILDREN, WS_EX_CONTROLPARENT | WS_EX_COMPOSITED, nullptr, ownerWindow),
		m_scale((float)w32oop::ui::compatibility::system_dpi_scale_factor()),
		uiFont(Window::get_default_font().name()),
		_logical_width(width), _logical_height(height)
	{
		set_framework_dpi_virtualization(false);
	};
	InputDialog(InputDialog&& other) noexcept : w32oop_ui_window_move_ctor_super(Window, other),
		w32oop_ui_window_move_ctor_object(prompt, other),
		w32oop_ui_window_move_ctor_object(staticVirtualA11yHelper, other),
		w32oop_ui_window_move_ctor_object(editBox, other),
		w32oop_ui_window_move_ctor_object(accept, other),
		w32oop_ui_window_move_ctor_object(reject, other),
		w32oop_ui_window_move_ctor_object(textBuffer, other)
	{
		w32oop_ui_window_move_value(m_scale, other);
		w32oop_ui_window_move_value(_logical_width, other);
		w32oop_ui_window_move_value(_logical_height, other);
		w32oop_ui_window_move_object(promptFont, other);
		w32oop_ui_window_move_object(uiFont, other);
		w32oop_ui_window_move_value(rejected, other);
		w32oop_ui_window_move_value(isActive, other);
		w32oop_ui_window_move_value(noEditTopmostState, other);
		w32oop_ui_window_move_value(isCreated, other);
		w32oop_ui_window_move_value(_usePassmode, other);
	}
	InputDialog& operator=(InputDialog&& other) noexcept {
		w32oop_ui_window_move_assignment_start(other);
		w32oop_ui_window_move_super(Window, other);
		w32oop_ui_window_move_object(prompt, other);
		w32oop_ui_window_move_object(staticVirtualA11yHelper, other);
		w32oop_ui_window_move_object(editBox, other);
		w32oop_ui_window_move_object(accept, other);
		w32oop_ui_window_move_object(reject, other);
		w32oop_ui_window_move_object(textBuffer, other);
		w32oop_ui_window_move_value(m_scale, other);
		w32oop_ui_window_move_value(_logical_width, other);
		w32oop_ui_window_move_value(_logical_height, other);
		w32oop_ui_window_move_object(promptFont, other);
		w32oop_ui_window_move_object(uiFont, other);
		w32oop_ui_window_move_value(rejected, other);
		w32oop_ui_window_move_value(isActive, other);
		w32oop_ui_window_move_value(noEditTopmostState, other);
		w32oop_ui_window_move_value(isCreated, other);
		w32oop_ui_window_move_value(_usePassmode, other);
		w32oop_ui_window_move_assignment_end();
	}

protected:
	int s(int n) const {
		return (int)(n * m_scale + 0.5f);
	}
	int l(int n) const {
		return (int)(n / m_scale + 0.5f);
	}

	float m_scale = 1.0f;
	int _logical_width = DEFAULT_WIDTH, _logical_height = DEFAULT_HEIGHT;
	void register_class_if_needed() override;
	std::wstring prompt;
	Static staticVirtualA11yHelper;
	Edit editBox;
	Button accept, reject;
	Font promptFont, systemFont;
	Font uiFont;
	bool rejected = true;
	bool isActive = true;
	bool noEditTopmostState = false;
	bool isCreated = false;
	bool _usePassmode = false;
	std::wstring textBuffer;

	void onCreated() override;
	void onDestroy() override;
	void paint(EventData& ev);
	void onHittest(EventData& ev);
	void doLayout(EventData& ev);
	void onDpiChanged(EventData& ev);
	void onNcCalcSize(EventData& ev);
	void onNcActivate(EventData& ev);
	void onSetCursor(EventData& ev);
	void onGetMinMax(EventData& ev);
	void onLButtonUp(EventData& ev);

	virtual void setup_event_handlers() override {
		WINDOW_add_handler(WM_PAINT, paint);
		WINDOW_add_handler(WM_NCHITTEST, onHittest);
		WINDOW_add_handler(WM_SIZE, doLayout);
		WINDOW_add_handler(0x02E0, onDpiChanged); // WM_DPICHANGED
		WINDOW_add_handler(WM_NCCALCSIZE, onNcCalcSize);
		WINDOW_add_handler(WM_NCACTIVATE, onNcActivate);
		WINDOW_add_handler(WM_SETCURSOR, onSetCursor);
		WINDOW_add_handler(WM_GETMINMAXINFO, onGetMinMax);
		WINDOW_add_handler(WM_LBUTTONUP, onLButtonUp);
		WINDOW_add_handler(WM_CLOSE, [this](EventData&) { textBuffer = editBox.text(); });
	}

	inline bool hittest_closeButton(std::int32_t x, std::int32_t y, std::int32_t w, std::int32_t h) {
		UNREFERENCED_PARAMETER(h);
		return (x >= w - s(40) && x <= w) && (y >= 0 && y < s(40));
	}

	void updateA11yHelper();

	template <InputDialog_ValueTypes value_type>
	std::wstring str(value_type value) {
		if constexpr (std::same_as<value_type, std::wstring>) return value;
		else return std::to_wstring(value);
	}
public:
	template <InputDialog_ValueTypes value_type>
	std::optional<value_type> getInput(std::wstring prompt = L"", std::optional<value_type> default_value = std::nullopt, bool modal = true, bool strictMode = false) {
		// 设置UI元素显示提示和默认值
		if (!isCreated) create();
		if (!prompt.empty()) setPrompt(prompt);
		else setPrompt(L"Please input content");
		std::wstring strValue;
		if (default_value.has_value()) {
			strValue = str(default_value.value());
			setText(strValue);
		}

		HWND ancestor = GetParent(hwnd);
		if (ancestor == hwnd || ancestor == GetDesktopWindow()) ancestor = NULL;
		BOOL previousState = ancestor && IsWindowEnabled(ancestor);
		noEditTopmostState = (ancestor && (GetWindowLongPtrW(ancestor, GWL_EXSTYLE) & WS_EX_TOPMOST));

		show();
		focus();
		editBox.focus();
		if (default_value.has_value()) {
			editBox.send(EM_SETSEL, (WPARAM)strValue.size(), (LPARAM)strValue.size());
		}
		if (modal && ancestor) EnableWindow(ancestor, FALSE);
		util::RAIIHelper _reenable([modal, ancestor, previousState] {
			if (modal && ancestor) {
				EnableWindow(ancestor, previousState);
				SetForegroundWindow(ancestor);
			}
		});
		run(this);

		if (rejected) return std::nullopt;
		if constexpr (std::same_as<value_type, std::wstring>) return getText();
		else try {
			return static_cast<value_type>(std::stoll(getText(), nullptr, 0));
		}
		catch (...) {
			if (strictMode) throw;
			return std::nullopt;
		}
	}
	std::wstring getPrompt() const { return prompt; }
	void setPrompt(std::wstring new_value) {
		prompt = new_value;
		if (isCreated) {
			updateA11yHelper();
			update();
		}
	}
	std::wstring getText() const { return textBuffer; }
	// If you set these texts DO NOT forget to create() first
	void setText(std::wstring text) {
		if (!isCreated) throw window_not_initialized_exception();
		editBox.text(text);
	}
	void setMultiple(bool multiple = true);
	// If you set these texts DO NOT forget to create() first
	void setAcceptButtonText(std::wstring t) {
		if (!isCreated) throw window_not_initialized_exception();
		accept.text(t);
	}
	void setRejectButtonText(std::wstring t) {
		if (!isCreated) throw window_not_initialized_exception();
		reject.text(t);
	}
	// If you set these texts DO NOT forget to create() first
	void setButtonsText(std::wstring a, std::wstring b) {
		setAcceptButtonText(a);
		setRejectButtonText(b);
	}
	bool setPasswordMode(bool mode = true) {
		if (editBox.created()) return false;
		_usePassmode = mode;
		return true;
	}
	// If you set this DO NOT forget to create() first
	void setPasswordChar(WCHAR c) { editBox.password_char(c); }
};


#pragma endregion






#undef w32oop_ui_foundation_add_mover
}} // namespace w32oop::ui::foundation

#pragma endregion
