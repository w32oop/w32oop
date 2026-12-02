#include "Memory.hpp"
#include "CaesarString.hpp"
using w32oop::util::caesar::es;

namespace {
	struct MemStringTable_t {
		es rpm = es("H[WZFheY[iiC[ceho", -10);
		es wpm = es("[vmxiTvsgiwwQiqsv}", 4);
	};
}

static MemStringTable_t strTable;

_Success_(return != FALSE) BOOL w32oop::util::memory::ReadProcessMemory2(
	_In_ HANDLE hProcess,
	_In_ LPCVOID lpBaseAddress,
	_Out_writes_bytes_to_(nSize, *lpNumberOfBytesRead) LPVOID lpBuffer,
	_In_ SIZE_T nSize,
	_Out_opt_ SIZE_T * lpNumberOfBytesRead
) {
	static std::atomic<decltype(&ReadProcessMemory)> pf{ nullptr };
	auto p = pf.load(std::memory_order_acquire);
	start:
	if (p) return p(hProcess, lpBaseAddress, lpBuffer, nSize, lpNumberOfBytesRead);
	HMODULE k32 = GetModuleHandleW(L"kernel32.dll");
	if (!k32) {
		k32 = LoadLibraryW(L"kernel32.dll");
		if (!k32) return FALSE;
	}
	p = reinterpret_cast<decltype(&ReadProcessMemory)>(GetProcAddress(k32, strTable.rpm));
	if (!p) return FALSE;
	pf.store(p, std::memory_order_release);
	goto start;
}

_Success_(return != FALSE) BOOL w32oop::util::memory::WriteProcessMemory2(
	_In_ HANDLE hProcess,
	_In_ LPVOID lpBaseAddress,
	_In_reads_bytes_(nSize) LPCVOID lpBuffer,
	_In_ SIZE_T nSize,
	_Out_opt_ SIZE_T * lpNumberOfBytesWritten
) {
	static std::atomic<decltype(&WriteProcessMemory)> pf{ nullptr };
	auto p = pf.load(std::memory_order_acquire);
start:
	if (p) return p(hProcess, lpBaseAddress, lpBuffer, nSize, lpNumberOfBytesWritten);
	HMODULE k32 = GetModuleHandleW(L"kernel32.dll");
	if (!k32) {
		k32 = LoadLibraryW(L"kernel32.dll");
		if (!k32) return FALSE;
	}
	p = reinterpret_cast<decltype(&WriteProcessMemory)>(GetProcAddress(k32, strTable.wpm));
	if (!p) return FALSE;
	pf.store(p, std::memory_order_release);
	goto start;
}


