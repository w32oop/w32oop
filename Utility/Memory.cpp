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

static HMODULE getK32Real() {
	HMODULE k32 = GetModuleHandleW(L"kernel32.dll");
	if (k32) return k32;
	k32 = LoadLibraryW(L"kernel32.dll");
	if (k32) return k32;
	RaiseFailFastException(NULL, NULL, FAIL_FAST_GENERATE_EXCEPTION_ADDRESS);
	abort(); // to suppress compiler warning
}
static HMODULE getK32() {
	static HMODULE k32 = getK32Real();
	return k32;
}
template<typename ty> requires std::is_pointer_v<ty> && std::is_function_v<std::remove_pointer_t<ty>>
static ty getKfn(const char* name, bool makeSure = false) {
	ty fp = reinterpret_cast<ty>(GetProcAddress(getK32(), name));
	if (fp) return fp;
	if (!makeSure) return nullptr;
	RaiseFailFastException(NULL, NULL, FAIL_FAST_GENERATE_EXCEPTION_ADDRESS);
	abort();
}

_Success_(return != FALSE) BOOL w32oop::util::memory::ReadProcessMemory2(
	_In_ HANDLE hProcess,
	_In_ LPCVOID lpBaseAddress,
	_Out_writes_bytes_to_(nSize, *lpNumberOfBytesRead) LPVOID lpBuffer,
	_In_ SIZE_T nSize,
	_Out_opt_ SIZE_T * lpNumberOfBytesRead
) {
	static auto pf = getKfn<decltype(&ReadProcessMemory)>(strTable.rpm, true);
	return pf(hProcess, lpBaseAddress, lpBuffer, nSize, lpNumberOfBytesRead);
}

_Success_(return != FALSE) BOOL w32oop::util::memory::WriteProcessMemory2(
	_In_ HANDLE hProcess,
	_In_ LPVOID lpBaseAddress,
	_In_reads_bytes_(nSize) LPCVOID lpBuffer,
	_In_ SIZE_T nSize,
	_Out_opt_ SIZE_T * lpNumberOfBytesWritten
) {
	static auto pf = getKfn<decltype(&WriteProcessMemory)>(strTable.wpm, true);
	return pf(hProcess, lpBaseAddress, lpBuffer, nSize, lpNumberOfBytesWritten);
}


