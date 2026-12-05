# w32oop
C++ Win32 Object-Oriented Programming Framework

### Note: This project is still under development.

## Development Progress

- [x] [Core](./Core/)
  - [x] [w32def](./Core/w32def.hpp)
  - [x] [w32BaseHandle](./Core/w32handle.hpp) (the primitive for `HANDLE` and all related handle types)
- [ ] [Concurrency](./Concurrency/)
  - [ ] [Process](./Concurrency/Process.hpp) (`hProcess`)
  - [ ] [Thread](./Concurrency/Thread.hpp) (`hThread`)
  - [x] [EventObject](./Concurrency/EventObject.hpp) (`hEvent`)
- [x] [GUI](./GUI/)
  - [x] [Dialog Helpers](./GUI/DialogHelper.hpp)
  - [x] [Font](./GUI/Font.hpp) (`HFONT`)
  - [x] [RgbColor](./GUI/ParseColor.hpp) (`RGB`)
  - [x] [Window](./GUI/Window.hpp) (`HWND`)
  - [x] [FoundationLib](./GUI/FoundationLib.hpp) (Common controls)
  - [x] [LayoutManager](./GUI/LayoutManager.hpp)
  - [x] [Menu](./GUI/Menu.hpp) (`HMENU`)
  - [x] [TrayIcon](./GUI/TrayIcon.hpp) (`Shell_NotifyIconW`)
- [ ] [IO](./IO/)
  - [ ] [File](./IO/File.hpp) (`hFile`)
  - [ ] [PipeClient](./IO/PipeClient.hpp) (named pipe client)
  - [ ] [PipeServer](./IO/PipeServer.hpp) (named pipe server)
- [x] [Network](./Network/)
  - [x] [HttpRequest](./Network/HttpRequest.hpp) (`HINTERNET` and `fetch`)
  - [x] [HttpResponse](./Network/HttpResponse.hpp) (`HINTERNET`)
- [x] [System](./System/)
  - [x] [ClipboardSession](./System/Clipboard.hpp) (`OpenClipboard`)
  - [x] [Hooks](./System/Hooks.hpp) (`HHOOK`)
  - [x] [Service](./System/Service.hpp) (`SC_HANDLE`)
  - [x] [Registry](./System/Registry.hpp) (`HKEY`)
- [x] [Utility](./Utility/)
  - [x] StringUtil (a set of string encodings&conversions utility)
    - [x] [converts](./Utility/StringUtil/converts.hpp) (ACP <=> UTF16)
    - [x] [encodings](./Utility/StringUtil/encodings.hpp) (UTF8 <=> UTF16)
    - [x] [operations](./Utility/StringUtil/operations.hpp) (`replace`, `split`, `trim`)
  - [x] [Caesar String Internal Utility](./Utility/CaesarString.hpp)
  - [x] [ErrorChecker](./Utility/ErrCheck.hpp)
  - [x] [Memory Utility](./Utility/Memory.hpp)
  - [x] [Property](./Utility/Property.hpp)
  - [x] [RAII Helper Class](./Utility/RAII.hpp)

## Quick start

It is not exactly very simple to use this product, but it is also quite simple. Here are some quick ways for you to get started.

### Build static library using CMake

You can build the product using CMake and then link it to your product.

1. Download the product to your local disk
2. Install CMake if you didn't install it
3. Install a suitable compiler such as Microsoft Visual Studio
4. Launch CMake application
5. Either click the `Browse Source…` button or paste the product path to the `Where is the source code:` edit box
6. Click the `Configure` button
7. If the page says `Build directory does not exist, should I create it?` please click `&Yes`
8. Choose the suitable `generator` and `platform` in the page, and make sure the platform match your application (such as `x64`)
9. Click `Finish` button
10. When the page shows a lot of fields in red, please choose the suitable options for you and then click the `Generate` button
11. After there is no more red fields, click the `Open Project` button to open the generated project
12. Choose the suitable configuration in the window, such as `Debug`, `MinSizeRel`, `Release` or `RelWithDebInfo`
13. Press `Ctrl+Shift+B` to build if you are using Microsoft Visual Studio
14. Close the window after the build completes
15. Open the directory you chose for the project generated
16. Completed! The static library should appear under the configuration your chosen (for example, if you chose `Release`, it will be `Release/w32oop.lib`)

To learn more about how to link it to your product, please try to ask a large language model.

### Examples

There are [a lot of examples](./.examples/) under this directory. You can explore them to get started quickly. You can also ask a large language model for help.

## Usage

Include the single header in your project:

```cpp
#define W32USE_SIMPLE  // optional, see below
#include <w32use.hpp>
```

### `W32USE_SIMPLE`

`w32use.hpp` used to add the convenience `using` declarations/directives below to the global namespace unconditionally. To avoid polluting the global namespace, it is optional: the names are only imported when `W32USE_SIMPLE` is defined *before* `<w32use.hpp>` is included.

You can also define it from your build system, for example with `/DW32USE_SIMPLE` on MSVC or `target_compile_definitions(your_target PRIVATE W32USE_SIMPLE)` in CMake. If you do not define `W32USE_SIMPLE`, please use fully qualified names instead (for example `w32oop::ui::Window`).

## License
[MIT](./LICENSE)
