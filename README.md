# QJoysticks

Plug in a gamepad, get a Qt signal. That is the whole idea.

QJoysticks is a small Qt 6 library that reads joysticks and gamepads and hands them to you as axes, buttons and POVs, in C++ and in QML.

![The example application showing a gamepad](/examples/JoystickList/screenshot.png)

## Hello, joystick

Two files make a complete program. You need CMake 3.22, Qt 6.2 and a C++17 compiler, or newer.

`main.cpp`:

```c++
#include <QCoreApplication>
#include <QDebug>
#include <QJoysticks.h>

int main(int argc, char* argv[])
{
  QCoreApplication app(argc, argv);
  QJoysticks joysticks;

  QObject::connect(&joysticks, &QJoysticks::axisChanged,
                   [](int js, int axis, qreal value) {
    qDebug() << "joystick" << js << "axis" << axis << "is at" << value;
  });

  return app.exec();
}
```

`CMakeLists.txt`:

```cmake
cmake_minimum_required(VERSION 3.22)
project(HelloJoystick)

set(CMAKE_CXX_STANDARD 17)
find_package(Qt6 REQUIRED COMPONENTS Core)

include(FetchContent)
FetchContent_Declare(QJoysticks
  GIT_REPOSITORY https://github.com/alex-spataru/QJoysticks.git
  GIT_TAG v2.0.1
)
FetchContent_MakeAvailable(QJoysticks)

add_executable(HelloJoystick main.cpp)
target_link_libraries(HelloJoystick PRIVATE Qt6::Core QJoysticks)
```

Build and run it:

```
cmake -S . -B build
cmake --build build
./build/HelloJoystick
```

Wiggle a stick and watch the numbers scroll. There is no loop to write, no thread to start and nothing to lock: the object polls the devices from a timer on the thread that owns it. That timer is why the program needs `app.exec()`: no event loop, no input.

CMake fetched QJoysticks, and QJoysticks fetched SDL3, which does the actual talking to hardware and is baked into the library. You installed nothing and you ship no extra binary next to your application.

On Linux, install the headers our CI builds with first:

```
sudo apt install libudev-dev libdbus-1-dev
```

## Other ways to get it

**As a folder in your repository.** Add it as a git submodule, then point CMake at it:

```
git submodule add https://github.com/alex-spataru/QJoysticks.git 3rd-party/QJoysticks
```

```cmake
add_subdirectory(3rd-party/QJoysticks)
target_link_libraries(MyApp PRIVATE QJoysticks)
```

**As a prebuilt library.** Each [release](https://github.com/alex-spataru/QJoysticks/releases) has one zip with shared libraries for Linux (x86_64 and aarch64) and Windows (x64, MSVC). There is no macOS build in it: on a Mac, use one of the two ways above.

<details>
<summary>Using the prebuilt library from CMake</summary>

The zip unpacks to a `lib` folder:

```
lib/include/                         the headers
lib/linux_x86/libQJoysticks.so
lib/linux_aarch/libQJoysticks.so
lib/win64/QJoysticks.dll and QJoysticks.lib
```

It has no CMake package file, so describe the library to CMake yourself. For Linux x86_64, with the zip unpacked into `3rd-party/qjoysticks`:

```cmake
set(QJ_SDK ${CMAKE_CURRENT_SOURCE_DIR}/3rd-party/qjoysticks/lib)

add_library(QJoysticks SHARED IMPORTED)
set_target_properties(QJoysticks PROPERTIES
  IMPORTED_LOCATION ${QJ_SDK}/linux_x86/libQJoysticks.so
  INTERFACE_INCLUDE_DIRECTORIES ${QJ_SDK}/include
)

target_link_libraries(MyApp PRIVATE Qt6::Core Qt6::Gui QJoysticks)
```

On Windows, set `IMPORTED_LOCATION` to `win64/QJoysticks.dll` and add `IMPORTED_IMPLIB` pointing at `win64/QJoysticks.lib`.

Ship the `.so` or the `.dll` next to your application. The prebuilt library includes the keyboard joystick, so your application needs Qt Gui as well as Qt Core. `BUILD-MANIFEST.txt` in each folder names the Qt version it was built against.

</details>

## No joystick on your desk?

The keyboard can play the part. Clone this repository, build the example and run it:

```
cmake -S . -B build -DQJOYSTICKS_BUILD_EXAMPLES=ON
cmake --build build
./build/examples/JoystickList/JoystickList
```

The example needs Qt Quick and Qt Widgets on top of Qt Core. With Visual Studio the program lands in a `Debug` or `Release` folder below that path.

[examples/JoystickList](/examples/JoystickList) is one QML file that draws the selected joystick the way the library sees it: its name and kind, a tile for each button, the triggers, and a plot for each stick. Click the window, then press keys:

| Keys | Input |
|------|-------|
| W, A, S, D | Left stick |
| I, J, K, L | Right stick |
| Q, E | Left trigger |
| U, O | Right trigger |
| Arrow keys | POV |
| 1 to 9 | Buttons 1 to 9 |
| 0 | Button 0, and returns every axis to rest |

In your own application the keyboard joystick is one call away:

```c++
joysticks.setVirtualJoystickEnabled(true);
```

<details>
<summary>The fine print on the keyboard joystick</summary>

- It needs the `QJOYSTICKS_VIRTUAL_JOYSTICK` build option, which is off when QJoysticks is a subproject. Without it, the three `setVirtualJoystick...` functions do nothing.
- It is always the last joystick in the list, and it reports as an ordinary joystick, not as a gamepad.
- The keys are fixed.
- `setVirtualJoystickRange()` limits how far an axis travels (1 is full travel).
- `setVirtualJoystickAxisSensibility()` sets how fine the steps are, from 0 (coarsest, the axis gets there fastest) to 1 (finest and slowest).
- `enabledChanged(bool)` reports it being turned on or off.

</details>

## Three signals

Everything a joystick does arrives as one of these:

```c++
void axisChanged(int js, int axis, qreal value);       // -1 to 1, 0 at rest
void buttonChanged(int js, int button, bool pressed);
void povChanged(int js, int pov, int angle);           // degrees, 0 is up, -1 is centered
```

`js` is the joystick's ID: its position in the device list, starting at 0.

Prefer asking to listening? `getAxis(js, axis)`, `getButton(js, button)` and `getPOV(js, pov)` read the current state, and `getNumAxes(js)`, `getNumButtons(js)` and `getNumPOVs(js)` count what is there.

Ask for an axis the device does not have and you get 0. A missing button is `false`, a missing POV is -1. Nothing asserts and nothing throws.

<details>
<summary>More on reading input</summary>

- Devices are polled every 10 ms. `setPollInterval()` changes that.
- `axisEvent`, `buttonEvent` and `POVEvent` carry the same changes as structs with a pointer to the device, for C++ only. The structs are in [JoysticksCommon.h](/src/QJoysticks/JoysticksCommon.h).
- `getVendor(js)` and `getProduct(js)` give the USB ids, 0 when the device does not say.
- If SDL3 cannot start, `available()` returns `false` and the device list stays empty. The library never ends your application.

</details>

## Gamepads are the same everywhere

An Xbox, PlayStation or Switch controller, and most pads built like them, is a **gamepad**. Its inputs are numbered by what they are, so the left stick is axes 0 and 1 on Windows, macOS and Linux alike.

| Axis | Input | Range |
|------|-------|-------|
| 0, 1 | Left stick X, Y | -1 to 1 |
| 2, 3 | Right stick X, Y | -1 to 1 |
| 4 | Left trigger | 0 to 1 |
| 5 | Right trigger | 0 to 1 |

Buttons follow SDL3's order: the four face buttons, Back, Guide, Start, the two stick clicks, the two shoulders, the D-pad as four buttons, then the extras (paddles, touchpad). That makes 26, always, and no POV: the D-pad is those four buttons.

Few pads have all 26, so ask before you draw one:

| Function | Answers |
|----------|---------|
| `isGamepad(js)` | Whether this device is a gamepad at all |
| `hasButton(js, button)` | Whether this pad has that button |
| `getButtonLabel(js, button)` | What is printed on a face button (`A`, `Cross`), empty for the rest |
| `getType(js)` | The kind of pad: `xboxone`, `ps5`, `switchpro`, `standard` |
| `QJoysticks::gamepadButtonName(button)` | A name to save in a file: `a`, `dpup`, `leftshoulder` |
| `QJoysticks::gamepadAxisName(axis)` | The same for an axis: `leftx`, `righttrigger` |

Saving key bindings? Save the name, not the number. The names are SDL's own and will not move.

### Flight sticks, wheels and other joysticks

A flight stick, a throttle or a wheel reports exactly what its driver reports. Nothing is renamed and nothing is dropped, however many axes it has. The price is that the numbers belong to that device on that operating system: button 3 on Windows may be button 5 on Linux.

A pad SDL3 has never heard of shows up this way too. To introduce them, set the `SDL_GAMECONTROLLERCONFIG` environment variable to a mapping line in SDL's format before the application starts.

## Joysticks come and go

IDs are list positions, so they shift when somebody plugs in or pulls out a device. To follow one particular joystick, hold on to something that stays put:

| Identifier | From | Stays the same |
|------------|------|----------------|
| Instance ID | `getInstanceId(js)` | While the device is attached |
| GUID | `getGuid(js)` | Every time that model is plugged in |

`joystickAdded` and `joystickRemoved` report both, and `indexOfInstance()` and `indexOfGuid()` turn either back into an ID. `countChanged` fires after every change to the list, which matches `deviceNames()` and `inputDevices()`.

## Rumble and disabling a joystick

```c++
joysticks.rumble(js, 0.8, 250);        // strength 0 to 1, milliseconds
joysticks.setBlacklisted(js, true);    // stays in the list, reports no input
```

`rumble()` does nothing on a joystick that cannot shake. The list of disabled joysticks lives in memory. Call `setBlacklistPersistent(true)` to keep it in `QSettings` under your application's name.

## QML

Register the object and call the same functions:

```c++
QJoysticks joysticks;
engine.rootContext()->setContextProperty("QJoysticks", &joysticks);
```

```qml
Connections {
    target: QJoysticks

    function onButtonChanged(js, button, pressed) {
        console.log("joystick", js, "button", button, pressed ? "down" : "up")
    }
}

ComboBox {
    model: QJoysticks.deviceNames
}
```

`count`, `deviceNames` and `available` are properties. The getters and `rumble()` are callable from QML. The two static name functions are C++ only.

## Test without hardware

Your CI machine has no gamepad, and it does not need one. Hand a `ScriptedJoysticks` backend to the constructor and play the joystick from code. No device, no display, no SDL.

```c++
#include <QJoysticks.h>
#include <QJoysticks/ScriptedJoysticks.h>

auto* backend = new ScriptedJoysticks;
QJoysticks joysticks(backend);

const int stick = backend->attach("Test stick", "0300abcd", 6, 12, 1);
backend->setAxis(stick, 0, 0.5);      // axisChanged(0, 0, 0.5)
backend->setButton(stick, 3, true);   // buttonChanged(0, 3, true)
backend->detach(stick);               // joystickRemoved(...)

const int pad = backend->attachGamepad("Test pad", "0300beef", "xboxone");
```

`attach()` takes the number of axes, buttons and POVs. `attachGamepad()` adds a device in the gamepad layout. Both return the instance ID the other calls take.

The library tests itself the same way. One suite uses the scripted backend, a second plugs SDL's virtual joysticks into the real SDL backend, and both run under `ctest`:

```
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## Build options

The defaults depend on how you build. On its own, QJoysticks is a shared library with the keyboard joystick and the tests. Inside your project, it is a lean static library.

| Option | Standalone | As a subproject | Meaning |
|--------|-----------|-----------------|---------|
| `QJOYSTICKS_BUILD_SHARED` | ON | OFF | Shared library instead of static |
| `QJOYSTICKS_SDL` | ON | ON | Build the SDL3 backend, which reads real devices |
| `QJOYSTICKS_FETCH_SDL` | ON | ON | Download SDL3 and embed it. OFF uses an installed SDL3 |
| `QJOYSTICKS_VIRTUAL_JOYSTICK` | ON | OFF | Keyboard joystick (needs Qt Gui) |
| `QJOYSTICKS_BUILD_TESTS` | ON | OFF | Build the unit tests |
| `QJOYSTICKS_BUILD_EXAMPLES` | OFF | OFF | Build the example application |

Already using SDL3? If your project defines an `SDL3::SDL3` target, QJoysticks uses it and downloads nothing. The embedded SDL3 is built with joystick input only: no audio, video, GPU or renderer.

## Upgrading from 1.x

<details>
<summary>What changed in 2.0</summary>

- The build is CMake only. The qmake project files and the bundled SDL2 binaries are gone.
- SDL2 is replaced by SDL3. Your code does not include SDL, so nothing changes there.
- `QJoysticks::getInstance()` still works and still keeps its blacklist in `QSettings`. An object you construct yourself keeps it in memory unless you call `setBlacklistPersistent(true)`.
- A centered POV reads -1 from the start. In 1.x it read 0, the same as "up", until it was first moved.
- If SDL cannot start, `available()` returns `false`. In 1.x the library quit your application.
- The keyboard joystick is an option. Without it, the `setVirtualJoystick...` functions do nothing. It needs Qt Gui and no longer Qt Widgets: if your application got Widgets through QJoysticks, link it yourself.
- The bundled controller database is gone: SDL3 ships a current one.
- A gamepad reports in the gamepad layout described above, with its D-pad as four buttons and no POV. Check any gamepad button or axis number you saved under 1.x.
- The keyboard joystick's POV reads 0 for up and -1 when centered, like every other POV. In 1.x it read 360 for up and 0 when centered, and any key that was not an arrow centered it.

</details>

## License

MIT. See [LICENSE](LICENSE.md).

The repository follows the [REUSE](https://reuse.software) specification: every source file names its copyright holder and license in its header, [REUSE.toml](REUSE.toml) covers the files that cannot, and the license text is in [LICENSES](LICENSES). SDL3 is fetched at build time and stays under its own zlib license.
