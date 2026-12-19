# Building TMS_RPA

Use an x64 Visual Studio developer terminal with MSVC, C++23, MASM, Windows SDK, CMake 3.24 or newer, Ninja and vcpkg. Set `VCPKG_ROOT` to the vcpkg checkout. Start with a clean build directory.

```powershell
cmake --preset release
cmake --build --preset release
```

The Release preset uses `x64-windows-static-md`, the `x64-windows` host triplet and the MSVC DLL runtime. The output is `build/release/TMS_RPA.dll`. The project does not install files into Skyrim or a mod manager.

## Dependencies

The [overlay port](ports/commonlibsse-ng) supplies CommonLibSSE-NG 12.1.0. Archive URLs and hashes are recorded in [sources/lock.json](sources/lock.json). The registry baseline is in [vcpkg-configuration.json](vcpkg-configuration.json). Keep the overlay files byte-for-byte intact. The project uses the SimpleIni header supplied through the overlay dependencies.

Use SKSE and Address Library for the game runtime being tested. SKSE Menu Framework provides optional in-game controls. The VR player hooks are disabled in the plugin because the targets and thread layout are unverified.

Before distributing a binary, check its imports, plugin exports, matching dependency notices and actual in-game behavior on each target runtime. The build configuration alone does not establish runtime compatibility.
