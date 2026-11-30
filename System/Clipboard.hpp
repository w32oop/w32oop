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


namespace w32oop::exceptions {
	w32oop_declare_exception_class_from(clipboard, system_exception);
	w32oop_declare_exception_class_from(clipboard_open_failed, clipboard_exception);
	w32oop_declare_exception_class_from(clipboard_read_failed, clipboard_exception);
	w32oop_declare_exception_class_from(clipboard_write_failed, clipboard_exception);
	w32oop_declare_exception_class_from(clipboard_clear_failed, clipboard_write_failed_exception);
}


namespace w32oop::def {
	class w32ClipboardObject : public w32SystemObject {
	public:
		w32ClipboardObject() = default;
		~w32ClipboardObject() = default;
	};
}


namespace w32oop::system {
	class ClipboardSession;
	class Clipboard : public w32ClipboardObject {
	public:
		static ClipboardSession openSession(HWND hwndOwner, DWORD timeoutMs = 1000);
	};
	// single thread API, do not access with multiple threads
	class ClipboardSession : public w32ClipboardObject {
		friend class Clipboard;
	protected:
		class Lock final {
		public:
			explicit Lock(HWND owner, DWORD timeoutMs = 1000) : owner_(owner) {
				const DWORD start = ::GetTickCount();
				for (;;) {
					if (::OpenClipboard(owner_)) { open_ = true; return; }
					if (::GetTickCount() - start >= timeoutMs)
						throw exceptions::clipboard_open_failed_exception();
					::Sleep(10);
				}
			}
			~Lock() { if (open_) ::CloseClipboard(); }
			Lock(const Lock&) = delete;
			Lock& operator=(const Lock&) = delete;
			void empty() {
				if (!::EmptyClipboard()) throw exceptions::clipboard_clear_failed_exception();
			}
		private:
			HWND owner_;
			bool open_ = false;
		};
	protected:
		Lock lock;
		bool cleared = false;
		ClipboardSession(HWND hWnd, DWORD timeoutMs) : lock(hWnd, timeoutMs) {}

		static HGLOBAL CreateGlobalObject(const void* src, SIZE_T bytes);
	public:
		// management api
		virtual void clear() { lock.empty(); cleared = true; }
		virtual bool empty() const {
			return !::IsClipboardFormatAvailable(CF_UNICODETEXT)
				&& !::IsClipboardFormatAvailable(CF_HDROP)
				&& !::IsClipboardFormatAvailable(CF_DIB);
		}
		virtual void put(UINT fmt, HGLOBAL h) {
			if (!::SetClipboardData(fmt, h)) {
				::GlobalFree(h);
				throw exceptions::clipboard_write_failed_exception();
			}
		}
		// data api
		virtual std::optional<std::wstring> getText();
		virtual void setText(const std::wstring& text);
		virtual std::optional<std::vector<std::wstring>> getFiles();
		virtual void setFiles(const std::vector<std::wstring>& files);
		virtual std::optional<std::vector<std::byte>> getBytes(UINT fmt);
		virtual void setBytes(UINT fmt, const std::vector<std::byte>& bytes);
	};
}


