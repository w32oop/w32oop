# w32oop
C++ Win32 Object-Oriented Programming Framework

### Note: This project is still under development.

## Development Progress

- [x] [Core](./Core/)
  - [x] [w32def](./Core/w32def.hpp)
- [x] [GUI](./GUI/)
  - [x] [Window](./GUI/Window.hpp) (`HWND`)
- [ ] [IO](./IO/)
  - [ ] [File](./IO/File.hpp) (`hFile`)
  - [ ] [Pipe](./IO/Pipe.hpp) (`hPipe`)
- [ ] [Concurrency](./Concurrency/)
  - [ ] [Process](./Concurrency/Process.hpp) (`hProcess`)
  - [ ] [Thread](./Concurrency/Thread.hpp) (`hThread`)
  - [x] [EventObject](./Concurrency/EventObject.hpp) (`hEvent`)
- [x] [Network](./Network/)
  - [x] [HttpRequest](./Network/HttpRequest.hpp) (`HINTERNET`)
  - [x] [HttpResponse](./Network/HttpResponse.hpp) (`HINTERNET`)
- [x] [System](./System/)
  - [x] [Service](./System/Service.hpp) (`SC_HANDLE`)
  - [x] [Registry](./System/Registry.hpp) (`HKEY`)
  - [x] [Hooks](./System/Hooks.hpp) (`HHOOK`)
- [x] [Utility](./Utility/)
  - [x] StringUtil (a set of string encodings&conversions utility)
    - [x] [converts](./Utility/StringUtil/converts.hpp)
    - [x] [encodings](./Utility/StringUtil/encodings.hpp)
    - [x] [operations](./Utility/StringUtil/operations.hpp)
  - [x] [RAII Helper Class](./Utility/RAII.hpp)
  - [x] [Memory Utility](./Utility/Memory.hpp)

## Usage

Include the single header in your project:

```cpp
#define W32USE_SIMPLE  // optional, see below
#include <w32use.hpp>
```

### `W32USE_SIMPLE`

`w32use.hpp` used to add the convenience `using` declarations/directives below to the global namespace unconditionally. To avoid polluting the global namespace, this is now opt-in: the names are only imported when `W32USE_SIMPLE` is defined **before** `<w32use.hpp>` is included.

```cpp
#define W32USE_SIMPLE
#include <w32use.hpp>

// Window, Button, EventData, ...
```

You can also define it from your build system, for example with `/DW32USE_SIMPLE` on MSVC or `target_compile_definitions(your_target PRIVATE W32USE_SIMPLE)` in CMake.

If you do not define `W32USE_SIMPLE`, use fully qualified names instead (for example `w32oop::ui::Window`). Existing code that relied on unqualified names such as `Window`, `Button`, `EventData`, or `HttpRequest` must either define `W32USE_SIMPLE` or be updated to fully qualified names.

The bundled examples and the FoundationLib example project are compiled with `W32USE_SIMPLE`; the example build configuration (`build-examples.py` and `ExampleApp.vcxproj`) already passes the definition.

## License
[MIT](./LICENSE)
