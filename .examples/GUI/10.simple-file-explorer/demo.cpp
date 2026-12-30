// w32oop Framework Example
//
// : 10.simple-file-explorer/demo.cpp
// This example demonstrates a simple file explorer using w32oop controls.

#include <w32use.hpp>
#include <shellapi.h>
#include <algorithm>
#include <iomanip>
#include <sstream>

#pragma comment(linker,"\"/manifestdependency:type='win32' \
name='Microsoft.Windows.Common-Controls' version='6.0.0.0' \
processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

using namespace std;

class SimpleFileExplorerWindow : public Window {
public:
	SimpleFileExplorerWindow()
		: Window(L"Simple File Explorer", 760, 520, 0, 0, WS_OVERLAPPEDWINDOW) {
	}

protected:
	struct Entry {
		wstring name;
		wstring path;
		wstring type;
		wstring size;
		wstring modified;
		bool directory = false;
		bool drive = false;
		bool virtualParent = false;
	};

	Edit pathEdit;
	Button goButton;
	SimpleListView list;
	ConstraintLayout layout;
	wstring currentPath;
	vector<Entry> entries;

	void setup_event_handlers() override {
		setLayoutManager(&layout);
	}

	void onCreated() override {
		pathEdit.create(this, L"", 1, 1);
		layout.define(pathEdit)
			.constraintStart_toStartOf(nullptr).constraintTop_toTopOf(nullptr)
			.constraintEnd_toStartOf(goButton)
			.width(ConstraintLayout::MATCH_CONSTRAINT).height(28)
			.marginStart(0).marginTop(0).marginEnd(8);

		goButton.create(this, L"Go to", 1, 1);
		layout.define(goButton)
			.constraintEnd_toEndOf(nullptr).constraintTop_toTopOf(nullptr)
			.width(90).height(28).marginTop(0).marginEnd(0);
		goButton.onClick([this](EventData&) {
			navigate(pathEdit.text());
		});

		list.create(this, L"", 1, 1);
		list.set_columns({
			{ L"Name", 280 },
			{ L"Type", 110 },
			{ L"Size", 110, LVCFMT_RIGHT },
			{ L"Date modified", 180 },
		});
		list.multiple(true);
		list.full_row_select(true);
		layout.define(list)
			.constraintStart_toStartOf(nullptr).constraintEnd_toEndOf(nullptr)
			.constraintTop_toBottomOf(pathEdit).constraintBottom_toBottomOf(nullptr)
			.width(ConstraintLayout::MATCH_CONSTRAINT).height(ConstraintLayout::MATCH_CONSTRAINT)
			.marginStart(0).marginEnd(0).marginTop(10).marginBottom(0);

		list.onAction([this](EventData& event) {
			const int selected = event.message == LVN_KEYDOWN + WINDOW_NOTIFICATION_CODES
				? list.get_selected_item()
				: event.lParam
					? reinterpret_cast<const NMITEMACTIVATE*>(event.lParam)->iItem
					: -1;
			if (selected < 0 || static_cast<size_t>(selected) >= entries.size()) return;
			openEntry(entries[static_cast<size_t>(selected)]);
		});
		list.onContextMenu([this](const ListView::ContextMenuInfo& info) {
			showContextMenu(info);
		});

		refreshDrives();
	}

	static wstring joinPath(const wstring& directory, const wstring& name) {
		if (directory.empty()) return name;
		if (directory.back() == L'\\' || directory.back() == L'/')
			return directory + name;
		return directory + L"\\" + name;
	}

	static wstring fullPath(const wstring& path) {
		wstring result(MAX_PATH, L'\0');
		DWORD length = GetFullPathNameW(path.c_str(), static_cast<DWORD>(result.size()), result.data(), nullptr);
		if (!length) return {};
		if (length >= result.size()) {
			result.resize(static_cast<size_t>(length) + 1);
			length = GetFullPathNameW(path.c_str(), static_cast<DWORD>(result.size()), result.data(), nullptr);
			if (!length || length >= result.size()) return {};
		}
		result.resize(length);
		return result;
	}

	static wstring formatSize(ULARGE_INTEGER value) {
		static const wchar_t* units[] = { L"B", L"KB", L"MB", L"GB", L"TB" };
		double size = static_cast<double>(value.QuadPart);
		size_t unit = 0;
		while (size >= 1024.0 && unit + 1 < _countof(units)) {
			size /= 1024.0;
			++unit;
		}
		wostringstream output;
		output << fixed << setprecision(unit == 0 ? 0 : 1) << size << L" " << units[unit];
		return output.str();
	}

	static wstring formatTime(const FILETIME& fileTime) {
		FILETIME localTime{};
		SYSTEMTIME time{};
		if (!FileTimeToLocalFileTime(&fileTime, &localTime)
			|| !FileTimeToSystemTime(&localTime, &time)) return L"-";
		wostringstream output;
		output << setfill(L'0')
			<< setw(4) << time.wYear << L'-'
			<< setw(2) << time.wMonth << L'-'
			<< setw(2) << time.wDay << L' '
			<< setw(2) << time.wHour << L':'
			<< setw(2) << time.wMinute;
		return output.str();
	}

	static Entry makeEntry(const wstring& path, const wstring& name, bool directory,
		bool drive, ULARGE_INTEGER size, const FILETIME& modified) {
		Entry entry;
		entry.name = name;
		entry.path = path;
		entry.directory = directory;
		entry.drive = drive;
		entry.type = drive ? L"Drive" : (directory ? L"Folder" : L"File");
		entry.size = directory ? L"-" : formatSize(size);
		entry.modified = drive ? L"-" : formatTime(modified);
		return entry;
	}

	void refreshDrives() {
		const DWORD driveMask = GetLogicalDrives();
		if (!driveMask) {
			alert(L"Unable to retrieve the available drives. \n"
				+ ErrorChecker().message(), text(), TD_ERROR_ICON);
			return;
		}

		vector<Entry> newEntries;
		for (unsigned int index = 0; index < 26; ++index) {
			if (!(driveMask & (1u << index))) continue;
			const wchar_t drivePath[] = {
				static_cast<wchar_t>(L'A' + index), L':', L'\\', L'\0'
			};
			ULARGE_INTEGER noSize{};
			FILETIME noTime{};
			newEntries.push_back(makeEntry(drivePath, drivePath, true, true, noSize, noTime));
		}
		currentPath.clear();
		entries = std::move(newEntries);
		pathEdit.text(L"");
		updateList();
	}

	void navigate(const wstring& inputPath) {
		if (inputPath.empty()) {
			refreshDrives();
			return;
		}

		const wstring resolvedPath = fullPath(inputPath);
		if (resolvedPath.empty()) {
			alert(L"Unable to resolve the specified path.", text(), TD_ERROR_ICON);
			pathEdit.text(currentPath);
			return;
		}

		const DWORD attributes = GetFileAttributesW(resolvedPath.c_str());
		if (attributes == INVALID_FILE_ATTRIBUTES || !(attributes & FILE_ATTRIBUTE_DIRECTORY)) {
			alert(L"The specified path is not an accessible folder.", text(), TD_ERROR_ICON);
			pathEdit.text(currentPath);
			return;
		}

		const wstring searchPath = joinPath(resolvedPath, L"*");
		WIN32_FIND_DATAW data{};
		HANDLE find = FindFirstFileW(searchPath.c_str(), &data);
		vector<Entry> newEntries;
		if (find == INVALID_HANDLE_VALUE) {
			if (GetLastError() != ERROR_FILE_NOT_FOUND) {
				alert(L"Unable to read the specified folder. \n"
					+ ErrorChecker().message(), text(), TD_ERROR_ICON);
				pathEdit.text(currentPath);
				return;
			}
		} else {
			do {
				if (wcscmp(data.cFileName, L".") == 0 || wcscmp(data.cFileName, L"..") == 0)
					continue;
				const bool isDirectory = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
				ULARGE_INTEGER size{};
				size.HighPart = data.nFileSizeHigh;
				size.LowPart = data.nFileSizeLow;
				const wstring path = joinPath(resolvedPath, data.cFileName);
				newEntries.push_back(makeEntry(path, data.cFileName, isDirectory, false,
					size, data.ftLastWriteTime));
			} while (FindNextFileW(find, &data));
			const DWORD findError = GetLastError();
			FindClose(find);
			if (findError != ERROR_NO_MORE_FILES) {
				alert(L"An error occurred while reading the folder. \n"
					+ ErrorChecker(findError).message(), text(), TD_ERROR_ICON);
				pathEdit.text(currentPath);
				return;
			}
		}

		sort(newEntries.begin(), newEntries.end(), [](const Entry& left, const Entry& right) {
			if (left.directory != right.directory) return left.directory;
			return CompareStringOrdinal(left.name.c_str(), -1, right.name.c_str(), -1, TRUE)
				== CSTR_LESS_THAN;
		});
		const wstring parentPath = fullPath(joinPath(resolvedPath, L".."));
		if (!resolvedPath.empty()) {
			bool isDriverRoot = CompareStringOrdinal(parentPath.c_str(), -1, resolvedPath.c_str(), -1, TRUE) == CSTR_EQUAL;
			Entry parent;
			parent.name = L"..";
			parent.path = isDriverRoot ? L"" : parentPath;
			parent.type = isDriverRoot ? L"Driver List" : L"Folder";
			parent.size = L"-";
			parent.modified = L"-";
			parent.directory = true;
			parent.virtualParent = true;
			newEntries.insert(newEntries.begin(), std::move(parent));
		}
		currentPath = resolvedPath;
		entries = std::move(newEntries);
		pathEdit.text(currentPath);
		updateList();
	}

	void updateList() {
		vector<SimpleListView::Row> rows;
		rows.reserve(entries.size());
		for (const auto& entry : entries) {
			rows.push_back(SimpleListView::Row{
				.cells = { entry.name, entry.type, entry.size, entry.modified }
			});
		}
		list.set_rows(std::move(rows));
	}

	vector<Entry> selectedEntries() const {
		vector<Entry> selected;
		for (const int index : list.get_selected_items()) {
			if (index >= 0 && static_cast<size_t>(index) < entries.size())
				selected.push_back(entries[static_cast<size_t>(index)]);
		}
		return selected;
	}

	void openEntry(const Entry& entry) {
		if (entry.directory) {
			navigate(entry.path);
			return;
		}
		launchEntry(entry);
	}

	void launchEntry(const Entry& entry) {
		const auto result = reinterpret_cast<INT_PTR>(
			ShellExecuteW(hwnd, L"open", entry.path.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
		if (result <= 32) {
			alert(L"Unable to open the selected file. Shell error: "
				+ to_wstring(result), text(), TD_ERROR_ICON);
		}
	}

	void showContextMenu(const ListView::ContextMenuInfo& info) {
		if (info.item >= 0 && static_cast<size_t>(info.item) < entries.size()) {
			if (entries[static_cast<size_t>(info.item)].virtualParent) return;
			const auto selected = list.get_selected_items();
			if (find(selected.begin(), selected.end(), info.item) == selected.end()) {
				list.clear_selection();
				list.set_selection_state(true, info.item);
			}
		}
		const auto selected = selectedEntries();
		const bool hasDrive = any_of(selected.begin(), selected.end(),
			[](const Entry& entry) { return entry.drive; });

		Menu menu({
			MenuItem(L"Open", 1, [this] {
				const auto items = selectedEntries();
				if (items.size() == 1) {
					openEntry(items.front());
					return;
				}
				for (const auto& entry : items) launchEntry(entry);
			}),
			MenuItem(L"Open in system explorer", 8, [this] {
				openSelectedInSystemExplorer();
			}),
			MenuItem::separator(),
			MenuItem(L"Copy", 2, [this] { copySelectedFiles(); }),
			MenuItem(L"Copy file name", 3, [this] { copySelectedNames(); }),
			MenuItem(L"Copy path", 4, [this] { copySelectedPaths(); }),
			MenuItem::separator(),
			MenuItem(L"Refresh", 9, [this] {
				if (currentPath.empty()) refreshDrives();
				else navigate(currentPath);
			}),
			MenuItem::separator(),
			MenuItem(L"Delete", 5, [this] { deleteSelected(); }),
			MenuItem(L"Rename", 6, [this] { renameSelected(); }),
			MenuItem::separator(),
			MenuItem(L"Properties", 7, [this] { showProperties(); }),
		});
		auto& items = menu.get_children();
		items[0].enable(!selected.empty());
		items[1].enable(!selected.empty() && selected.size() <= 5);
		items[3].enable(!selected.empty());
		items[4].enable(!selected.empty());
		items[5].enable(!selected.empty());
		items[9].enable(!selected.empty() && !hasDrive);
		items[10].enable(!selected.empty() && !hasDrive && selected.size() == 1);
		items[12].enable(selected.size() == 1);
		if (any_of(selected.begin(), selected.end(),
			[](const Entry& entry) { return entry.virtualParent; })) {
				for (auto& i : items) i.enable(false);
				items[7].enable(true);
			}
		menu.pop(info.screenPos, &list);
	}

	void openSelectedInSystemExplorer() {
		for (const auto& entry : selectedEntries()) {
			const wstring arguments = entry.directory
				? L"\"" + entry.path + L"\""
				: L"/select,\"" + entry.path + L"\"";
			const auto result = reinterpret_cast<INT_PTR>(
				ShellExecuteW(hwnd, L"open", L"explorer.exe", arguments.c_str(), nullptr, SW_SHOWNORMAL));
			if (result <= 32) {
				alert(L"Unable to open the selected location in File Explorer. Shell error: "
					+ to_wstring(result), text(), TD_ERROR_ICON);
				return;
			}
		}
	}

	void copySelectedFiles() {
		vector<wstring> paths;
		for (const auto& entry : selectedEntries()) paths.push_back(entry.path);
		try {
			ClipboardSession(hwnd).setFiles(paths);
		} catch (const exception& error) {
			alert(L"Unable to copy the selected items. " + w32oop::util::str::converts::str_wstr(error.what()),
				text(), TD_ERROR_ICON);
		}
	}

	void copySelectedNames() {
		wstring names;
		for (const auto& entry : selectedEntries()) {
			if (!names.empty()) names += L"\r\n";
			names += entry.name;
		}
		copyText(names);
	}

	void copySelectedPaths() {
		wstring paths;
		for (const auto& entry : selectedEntries()) {
			if (!paths.empty()) paths += L"\r\n";
			paths += entry.path;
		}
		copyText(paths);
	}

	void copyText(const wstring& value) {
		try {
			ClipboardSession(hwnd).setText(value);
		} catch (const exception& error) {
			alert(L"Unable to copy text to the clipboard. "
				+ w32oop::util::str::converts::str_wstr(error.what()), text(), TD_ERROR_ICON);
		}
	}

	void deleteSelected() {
		const auto selected = selectedEntries();
		if (selected.empty()) return;

		wstring content;
		if (selected.size() <= 5) {
			for (const auto& entry : selected) {
				if (!content.empty()) content += L"\r\n";
				content += entry.path;
			}
		} else {
			for (size_t i = 0; i < 4; ++i) {
				if (!content.empty()) content += L"\r\n";
				content += selected[i].path;
			}
			content += L"\r\n\u2026 ";
			content += to_wstring(selected.size() - 4);
			content += L" more";
		}

		w32oop::ui::dialog::TaskDialog dialog;
		dialog.owner(hwnd)
			.title(text())
			.instruction(L"Are you sure you want to delete the selected file?")
			.content(content)
			.checkbox_text(L"Delete permanently")
			.icon(w32oop::ui::dialog::TaskDialog::Icon::Question)
			.default_button(IDNO)
			.common_buttons(TDCBF_YES_BUTTON | TDCBF_NO_BUTTON)
			.closable(true);
		if (!dialog.show()) {
			alert(L"Unable to display the delete confirmation. \n"
				+ ErrorChecker().message(), text(), TD_ERROR_ICON);
			return;
		}
		if (dialog.nButton() != IDYES) return;

		wstring sources;
		for (const auto& entry : selected) {
			sources += entry.path;
			sources.push_back(L'\0');
		}
		sources.push_back(L'\0');
		SHFILEOPSTRUCTW operation{};
		operation.hwnd = hwnd;
		operation.wFunc = FO_DELETE;
		operation.pFrom = sources.c_str();
		operation.fFlags = FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT;
		if (!dialog.checked()) operation.fFlags |= FOF_ALLOWUNDO;
		const int result = SHFileOperationW(&operation);
		if (result != 0 || operation.fAnyOperationsAborted) {
			alert(L"Unable to delete all selected items. Shell error: "
				+ to_wstring(result), text(), TD_ERROR_ICON);
		}
		if (currentPath.empty()) refreshDrives();
		else navigate(currentPath);
	}

	void renameSelected() {
		const auto selected = selectedEntries();
		if (selected.size() != 1 || selected.front().drive) return;
		const Entry& entry = selected.front();
		const auto newName = prompt(L"Enter a new name:", entry.name, L"Rename");
		if (!newName || *newName == entry.name) return;
		if (newName->empty() || *newName == L"." || *newName == L".."
			|| newName->find_first_of(L"\\/:*?\"<>|") != wstring::npos) {
			alert(L"Enter a valid file or folder name.", text(), TD_ERROR_ICON);
			return;
		}

		const wstring newPath = joinPath(currentPath, *newName);
		if (!MoveFileW(entry.path.c_str(), newPath.c_str())) {
			alert(L"Unable to rename the selected item. \n"
				+ to_wstring(GetLastError()), text(), TD_ERROR_ICON);
			return;
		}
		navigate(currentPath);
	}

	void showProperties() {
		const auto selected = selectedEntries();
		if (selected.size() != 1) return;
		const Entry& entry = selected.front();
		const DWORD attributes = GetFileAttributesW(entry.path.c_str());
		if (attributes == INVALID_FILE_ATTRIBUTES) {
			alert(L"Unable to read item properties. \n"
				+ to_wstring(GetLastError()), text(), TD_ERROR_ICON);
			return;
		}

		wstring attributeText;
		auto appendAttribute = [&attributeText](DWORD flag, const wchar_t* name) {
			if (!flag) return;
			if (attributeText.empty()) attributeText = name;
			else attributeText += L", " + wstring(name);
		};
		appendAttribute(attributes & FILE_ATTRIBUTE_DIRECTORY, L"Directory");
		appendAttribute(attributes & FILE_ATTRIBUTE_READONLY, L"Read-only");
		appendAttribute(attributes & FILE_ATTRIBUTE_HIDDEN, L"Hidden");
		appendAttribute(attributes & FILE_ATTRIBUTE_SYSTEM, L"System");
		appendAttribute(attributes & FILE_ATTRIBUTE_ARCHIVE, L"Archive");
		appendAttribute(attributes & FILE_ATTRIBUTE_COMPRESSED, L"Compressed");
		appendAttribute(attributes & FILE_ATTRIBUTE_ENCRYPTED, L"Encrypted");
		appendAttribute(attributes & FILE_ATTRIBUTE_REPARSE_POINT, L"Reparse point");
		appendAttribute(attributes & FILE_ATTRIBUTE_TEMPORARY, L"Temporary");
		appendAttribute(attributes & FILE_ATTRIBUTE_OFFLINE, L"Offline");
		appendAttribute(attributes & FILE_ATTRIBUTE_NOT_CONTENT_INDEXED, L"Not content indexed");
		if (attributeText.empty()) attributeText = L"Normal";

		wstring details = L"Name: " + entry.name
			+ L"\r\nPath: " + entry.path
			+ L"\r\nType: " + entry.type;
		if (!entry.drive) {
			WIN32_FILE_ATTRIBUTE_DATA data{};
			if (!GetFileAttributesExW(entry.path.c_str(), GetFileExInfoStandard, &data)) {
				alert(L"Unable to read item properties. \n"
					+ to_wstring(GetLastError()), text(), TD_ERROR_ICON);
				return;
			}
			details += L"\r\nDate modified: " + formatTime(data.ftLastWriteTime);
			if (!entry.directory) {
				ULARGE_INTEGER size{};
				size.HighPart = data.nFileSizeHigh;
				size.LowPart = data.nFileSizeLow;
				details += L"\r\nSize: " + formatSize(size);
			}
		}
		details += L"\r\nAttributes: " + attributeText;
		alert(details, text());
	}
};

int WINAPI wWinMain(
	_In_ HINSTANCE hInstance,
	_In_opt_ HINSTANCE hPrevInstance,
	_In_ PWSTR pCmdLine,
	_In_ int nCmdShow)
{
	UNREFERENCED_PARAMETER(hInstance);
	UNREFERENCED_PARAMETER(hPrevInstance);
	UNREFERENCED_PARAMETER(pCmdLine);

	INITCOMMONCONTROLSEX icce{};
	icce.dwSize = sizeof(icce);
	icce.dwICC = ICC_ALL_CLASSES;
	InitCommonControlsEx(&icce);

	SimpleFileExplorerWindow window;
	window.create();
	window.set_main_window();
	window.center();
	window.show(nCmdShow);
	return window.run();
}
