#include "Clipboard.hpp"
#include <ShlObj.h>
using namespace w32oop::system;

namespace {
	class GlobalLockGuard {
	public:
		explicit GlobalLockGuard(HANDLE h) : h_(h), p_(::GlobalLock(h)) {}
		~GlobalLockGuard() { if (p_) ::GlobalUnlock(h_); }
		GlobalLockGuard(const GlobalLockGuard&) = delete;
		GlobalLockGuard& operator=(const GlobalLockGuard&) = delete;
		void* get() const noexcept { return p_; }
		explicit operator bool() const noexcept { return p_ != nullptr; }
	private:
		HANDLE h_;
		void* p_;
	};
}


ClipboardSession w32oop::system::Clipboard::openSession(HWND hwndOwner, DWORD timeoutMs) {
	return ClipboardSession(hwndOwner, timeoutMs);
}

HGLOBAL w32oop::system::ClipboardSession::CreateGlobalObject(const void* src, SIZE_T bytes) {
	HGLOBAL h = ::GlobalAlloc(GMEM_MOVEABLE, bytes);
	if (!h) throw exceptions::clipboard_write_failed_exception();
	if (bytes == 0) return h;

	GlobalLockGuard g(h);
	if (!g) {
		::GlobalFree(h);
		throw exceptions::clipboard_write_failed_exception();
	}
	std::memcpy(g.get(), src, bytes);
	return h;
}

std::optional<std::wstring> w32oop::system::ClipboardSession::getText() {
	if (HANDLE h = ::GetClipboardData(CF_UNICODETEXT)) {
		GlobalLockGuard g(h);
		if (!g) throw exceptions::clipboard_read_failed_exception();
		return std::wstring(static_cast<const wchar_t*>(g.get()));
	}
	if (HANDLE h = ::GetClipboardData(CF_TEXT)) {
		std::string s;
		{
			GlobalLockGuard g(h);
			if (!g) throw exceptions::clipboard_read_failed_exception();
			s = static_cast<const char*>(g.get());
		}
		if (s.empty()) return std::wstring{};
		int wlen = ::MultiByteToWideChar(CP_ACP, 0, s.data(), (int)s.size(), nullptr, 0);
		if (wlen <= 0) throw exceptions::clipboard_read_failed_exception();
		std::wstring out(wlen, L'\0');
		::MultiByteToWideChar(CP_ACP, 0, s.data(), (int)s.size(), out.data(), wlen);
		return out;
	}
	return std::nullopt;
}

void w32oop::system::ClipboardSession::setText(const std::wstring& text) {
	if (!cleared) clear();
	const SIZE_T bytes = (text.size() + 1) * sizeof(wchar_t);
	put(CF_UNICODETEXT, CreateGlobalObject(text.c_str(), bytes));
}

std::optional<std::vector<std::wstring>> w32oop::system::ClipboardSession::getFiles() {
	HANDLE h = ::GetClipboardData(CF_HDROP);
	if (!h) return std::nullopt;

	HDROP drop = static_cast<HDROP>(h);
	UINT n = ::DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
	std::vector<std::wstring> out;
	out.reserve(n);
	for (UINT i = 0; i < n; ++i) {
		UINT len = ::DragQueryFileW(drop, i, nullptr, 0);
		std::wstring buf(len + 1, L'\0');
		::DragQueryFileW(drop, i, buf.data(), len + 1);
		buf.resize(len);
		out.push_back(std::move(buf));
	}
	return out;
}

void w32oop::system::ClipboardSession::setFiles(const std::vector<std::wstring>& files) {
	if (!cleared) clear();
	SIZE_T charBytes = sizeof(wchar_t);
	for (auto& f : files) charBytes += (f.size() + 1) * sizeof(wchar_t);

	const SIZE_T total = sizeof(DROPFILES) + charBytes;
	HGLOBAL h = ::GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, total);
	if (!h) throw exceptions::clipboard_write_failed_exception();

	{
		GlobalLockGuard g(h);
		if (!g) {
			::GlobalFree(h);
			throw exceptions::clipboard_write_failed_exception();
		}
		auto* df = static_cast<DROPFILES*>(g.get());
		df->pFiles = sizeof(DROPFILES);
		df->fWide = TRUE;

		auto* p = reinterpret_cast<wchar_t*>(
			reinterpret_cast<std::byte*>(df) + sizeof(DROPFILES));
		for (auto& f : files) {
			std::memcpy(p, f.c_str(), (f.size() + 1) * sizeof(wchar_t));
			p += f.size() + 1;
		}
		*p = L'\0';
	}
	put(CF_HDROP, h);
}

std::optional<std::vector<std::byte>> w32oop::system::ClipboardSession::getBytes(UINT fmt) {
	HANDLE h = ::GetClipboardData(fmt);
	if (!h) return std::nullopt;

	SIZE_T sz = ::GlobalSize(h);
	GlobalLockGuard g(h);
	if (!g) throw exceptions::clipboard_read_failed_exception();
	auto* p = static_cast<std::byte*>(g.get());
	return std::vector<std::byte>(p, p + sz);
}

void w32oop::system::ClipboardSession::setBytes(UINT fmt, const std::vector<std::byte>& bytes) {
	if (!cleared) clear();
	put(fmt, CreateGlobalObject(bytes.data(), bytes.size()));
}


