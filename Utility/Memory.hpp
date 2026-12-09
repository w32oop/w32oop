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

namespace w32oop::util::memory {
	w32oop_declare_exception_class(memory_check_failed);

	_Success_(return != FALSE) BOOL ReadProcessMemory2(
		_In_ HANDLE hProcess,
		_In_ LPCVOID lpBaseAddress,
		_Out_writes_bytes_to_(nSize, *lpNumberOfBytesRead) LPVOID lpBuffer,
		_In_ SIZE_T nSize,
		_Out_opt_ SIZE_T * lpNumberOfBytesRead
	);

	_Success_(return != FALSE) BOOL WriteProcessMemory2(
		_In_ HANDLE hProcess,
		_In_ LPVOID lpBaseAddress,
		_In_reads_bytes_(nSize) LPCVOID lpBuffer,
		_In_ SIZE_T nSize,
		_Out_opt_ SIZE_T * lpNumberOfBytesWritten
	);

	class MemoryChecker : public w32Object {
	public:
		MemoryChecker() {};
		~MemoryChecker() {};

	public:
		bool validate(void* address, size_t size) {
			return readable(address, size) && writable(address, size);
		}
		template<typename Ty> bool validate(Ty* address) {
			return validate(address, sizeof(Ty));
		}

		std::unique_ptr<uint8_t[]> read(const void* address, size_t size) {
			auto buffer = std::make_unique<uint8_t[]>(size);
			SIZE_T nRead = 0;
			if (!w32oop::util::memory::ReadProcessMemory2(GetCurrentProcess(), address, buffer.get(), size, &nRead) || nRead != size) {
				throw memory_check_failed_exception();
			}
			return buffer;
		}
		template<typename Ty> std::unique_ptr<uint8_t[]> read(const Ty* address) {
			return read(address, sizeof(Ty));
		}
		template<typename Ty> bool read(const Ty* address, Ty* out) {
			constexpr size_t size = sizeof(Ty);
			SIZE_T nRead = 0;
			if (!w32oop::util::memory::ReadProcessMemory2(GetCurrentProcess(), address, out, size, &nRead) || nRead != size) {
				return false;
			}
			return true;
		}
		bool readable(const void* address, size_t size) {
			try {
				read(address, size);
				return true;
			}
			catch (const memory_check_failed_exception&) {
				return false;
			}
		}
		template<typename Ty> bool readable(const Ty* address) {
			return readable(address, sizeof(Ty));
		}

		void write(void* address, const void* value, size_t size) {
			SIZE_T nWritten = 0;
			if (!w32oop::util::memory::WriteProcessMemory2(GetCurrentProcess(), address, value, size, &nWritten) || nWritten != size) {
				throw memory_check_failed_exception();
			}
		}
		template<typename Ty> bool write(Ty* address, const void* value) {
			SIZE_T nWritten = 0;
			if (!w32oop::util::memory::WriteProcessMemory2(GetCurrentProcess(), address, value, sizeof(Ty), &nWritten) || nWritten != sizeof(Ty)) {
				return false;
			}
			return true;
		}
		bool writable(void* address, size_t size) {
			try {
				auto original = read(address, size);
				write(address, original.get(), size);
				return true;
			}
			catch (const memory_check_failed_exception&) {
				return false;
			}
		}
		template<typename Ty> bool writable(Ty* address) {
			return writable(address, sizeof(Ty));
		}
	};

	template <typename Ty>
	concept CharacterType = std::same_as<Ty, char> || std::same_as<Ty, wchar_t> ||
		std::same_as<Ty, char8_t> || std::same_as<Ty, char16_t> || std::same_as<Ty, char32_t>;
	
	template <typename Ty, typename ResultTy = std::basic_string<Ty, std::char_traits<Ty>, std::allocator<Ty>>>
		requires CharacterType<Ty> && std::is_same_v<ResultTy, std::basic_string<Ty, std::char_traits<Ty>, std::allocator<Ty>>>
	bool szSafeRead(const Ty* input, ResultTy& output, HANDLE hProcess = GetCurrentProcess()) {
		output.clear();
		if (!hProcess) return false;
		if (!input) return false;
		Ty buffer{};
		constexpr SIZE_T sizeToRead = sizeof(buffer);
		SIZE_T read{};
		ResultTy buffer2{};
		do {
			if (!w32oop::util::memory::ReadProcessMemory2(hProcess, input, &buffer, sizeToRead, &read) || sizeToRead != read) {
				return false;
			}
			++input;
			if (buffer) buffer2.push_back(buffer);
		} while (buffer);
		output = std::move(buffer2);
		return true;
	}
}
