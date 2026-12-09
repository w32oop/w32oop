#include <w32use.hpp>

#pragma comment(linker,"\"/manifestdependency:type='win32' \
name='Microsoft.Windows.Common-Controls' version='6.0.0.0' \
processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

using namespace std;

int WINAPI wWinMain(
	_In_ HINSTANCE hInstance,
	_In_opt_ HINSTANCE hPrevInstance,
	_In_ PWSTR pCmdLine,
	_In_ int nCmdShow)
{
	UNREFERENCED_PARAMETER(hInstance);
	UNREFERENCED_PARAMETER(hPrevInstance);
	UNREFERENCED_PARAMETER(pCmdLine);
	UNREFERENCED_PARAMETER(nCmdShow);

	dialog::TaskDialog wizard;
	wizard.title(L"w32oop Setup").instruction(L"This wizard will guide you to install w32oop to "
		L"your projects.").content(L"Click Next to continue.").add_button({ 0x101, L"Next" })
		.common_buttons(TDCBF_CANCEL_BUTTON).icon(dialog::TaskDialog::Icon::Information).show();
	return 0;
}
