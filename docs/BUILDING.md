# Building from source

## Requirements

| Component | Needs |
|---|---|
| Core, CLI, tests | C++20 compiler (GCC 11+, Clang 14+, MSVC 2022), CMake 3.21+, Ninja |
| Qt application | Qt 6.4 or newer with the Widgets module |
| Python bindings | Python 3.9+, `pip`, a C++ compiler; scikit-build-core and pybind11 are fetched by pip |

All third-party code needed for the tests is vendored in `third_party/`, so no network access is
needed to build the core, CLI and tests.

## Presets

| Preset | What it builds |
|---|---|
| `core-only` | core, CLI and tests with warnings as errors, **no Qt** |
| `dev` | everything including the Qt app, Debug |
| `release` | everything, Release |
| `ci` | what CI runs: Release, warnings as errors |

```bash
cmake --preset <name>
cmake --build --preset <name>
ctest --preset <name>
```

Output goes to `build/<preset>/`.

## Linux (Ubuntu 24.04)

```bash
sudo apt install build-essential cmake ninja-build qt6-base-dev libgl1-mesa-dev
cmake --preset dev && cmake --build --preset dev && ctest --preset dev
```

Ubuntu 24.04 ships Qt 6.4, which is the minimum supported version. Running the GUI test needs no
display (it uses Qt's `offscreen` platform).

## macOS

```bash
brew install cmake ninja qt
cmake --preset dev -DCMAKE_PREFIX_PATH="$(brew --prefix qt)"
cmake --build --preset dev && ctest --preset dev
```

The application is built as `Locomora.app`.

## Windows

Use a "x64 Native Tools Command Prompt for VS 2022" (so `cl` is on the path), install Qt 6 for
MSVC with the Qt online installer, then:

```bat
cmake --preset dev -DCMAKE_PREFIX_PATH=C:\Qt\6.8.0\msvc2022_64
cmake --build --preset dev
ctest --preset dev
```

Make sure the Qt `bin` directory is on `PATH` so the test can find the Qt DLLs.

## Python bindings

```bash
pip install .                 # release build
pip install -e . --no-build-isolation   # editable, after: pip install scikit-build-core pybind11
python -m pytest
```

## Without Qt

```bash
cmake -S . -B build -G Ninja -DLOCOMORA_BUILD_APP=OFF
```

## Qt licensing

The application links Qt dynamically. Qt is available under the LGPLv3 (and commercial terms).
If you redistribute binaries, you must comply with the LGPLv3: ship the license text, make the
Qt source or an offer for it available, and allow users to replace the Qt libraries (dynamic
linking does this). Locomora's own license (Apache-2.0) is compatible with this arrangement.
This is a summary, not legal advice; check Qt's licensing pages for your case.

## Troubleshooting

- **`Could not find Qt6`**: set `CMAKE_PREFIX_PATH` to your Qt installation, or build with
  `-DLOCOMORA_BUILD_APP=OFF`.
- **`Readme file not found` when running pip**: run it from the repository root.
- **GUI test fails on Linux with a platform plugin error**: install `libxkbcommon0`,
  `libfontconfig1`, `libegl1` and `libgl1`.
