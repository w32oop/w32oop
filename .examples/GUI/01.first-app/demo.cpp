// w32oop Framework Example
// 
// : 01.first-app/demo.cpp
// This example demonstrates a simple GUI application using the w32oop framework.

#include <w32use.hpp>
#include <commctrl.h>

using namespace std;
class MyFirstApp : public Window {
public:
    MyFirstApp() : Window(L"My First App", 480, 320, 0, 0, WS_OVERLAPPEDWINDOW) {}
protected:
    void onClicked(EventData&) {
        alert(L"You did it!\nThe window was clicked.");
    }
    void onPaint(EventData& event) {
        event.preventDefault();
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        TextOutW(hdc, scaled(10), scaled(10), L"You did it!", 11);
        EndPaint(hwnd, &ps);
    }
    virtual void setup_event_handlers() override {
        WINDOW_add_handler(WM_LBUTTONDOWN, onClicked);
        WINDOW_add_handler(WM_PAINT, onPaint);
    }
};

int WINAPI wWinMain(
    _In_ HINSTANCE hInstance,
    _In_opt_ HINSTANCE hPrevInstance,
    _In_ PWSTR pCmdLine,
    _In_ int nCmdShow
) {
    UNREFERENCED_PARAMETER(hInstance);
    UNREFERENCED_PARAMETER(hPrevInstance);
    UNREFERENCED_PARAMETER(pCmdLine);
    // Optional: Enabling debug mode
    Window::set_global_option(Window::GlobalOptions::Option_DebugMode, true);
    // Running your app
    MyFirstApp app;
    app.create();
    app.set_main_window();
    app.center();
    app.show(nCmdShow);
    return app.run();
}