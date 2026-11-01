# Casino Royale

A small multiplayer 2D platformer in C++17, using SFML 3 for graphics and input and Valve's GameNetworkingSockets for networking.

## Building

You need CMake 3.28 or newer, Ninja, and [vcpkg](https://github.com/microsoft/vcpkg) with the `VCPKG_ROOT` environment variable set to the vcpkg folder. CMake fetches SFML itself; vcpkg installs GameNetworkingSockets from `vcpkg.json`.

On Windows with MSYS2's UCRT64 GCC installed at `C:\msys64`:

```powershell
.\build.ps1
```

The first run configures `build/` with the `mingw` preset, which puts `C:\msys64\ucrt64\bin` first on PATH so vcpkg and the game use the same compiler. MinGW-Builds GCC 16.1 can't build the pinned abseil because its Windows headers define `IReference<unsigned char>` twice. With Visual Studio 2022, use the `debug` or `release` preset instead.

## Running

`.\run.ps1` starts the game: press H to host on port 27020, or J to join a host on localhost. `.\run2.ps1` starts a host and a client that joins it, for testing multiplayer; the `--host` and `--join` arguments do the same as H and J.

| Key | Action |
| --- | --- |
| A, D | Move |
| Space | Jump |
| C | Spawn a coin |
| 1, 2, 3 | Select an inventory slot |
| Q | Drop the selected item |

## Third-party code

SFML is under the zlib licence and GameNetworkingSockets under the BSD 3-Clause licence. See `THIRD_PARTY_NOTICES.md`.
