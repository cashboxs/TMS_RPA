# Third-party notices

Third-party material retains its own licenses and additional permissions. Original project material is GPL-3.0-only; see [COPYRIGHT.md](COPYRIGHT.md) and [ADDITIONAL_TERMS.md](ADDITIONAL_TERMS.md).

The build uses the following pinned sources. The download records are in [sources/lock.json](sources/lock.json).

- CommonLibSSE-NG 12.1.0: https://github.com/alandtse/CommonLibSSE-NG/tree/8ffc2b74af015f837de53cc02b0cb470a15678e4 — GPL-3.0-or-later with upstream additional permissions; retain the original [COPYING](licenses/CommonLibSSE-NG/COPYING.txt), [EXCEPTIONS](licenses/CommonLibSSE-NG/EXCEPTIONS.md), [historical MIT](licenses/CommonLibSSE-NG/LICENSE-MIT.txt) and [hde64](licenses/CommonLibSSE-NG/LICENSE-hde64.txt) notices.
- OpenVR: https://github.com/ValveSoftware/openvr/tree/60eb187801956ad277f1cae6680e3a410ee0873b
- MinHook: https://github.com/TsudaKageyu/minhook/tree/c3fcafdc10146beb5919319d0683e44e3c30d537
- vcpkg builtin baseline: `f95cdc13d26e75a4d860bc2d1594afba27643888`.

The [installed notices](licenses/installed) come from the earlier RPA build with the same dependency manifest, registry baseline, overlay and triplets. Check them against the actual host and target packages before distributing a new binary.

## SKSE Menu Framework

- **SKSE Menu Framework consumer SDK header**: `src/SKSEMenuFramework.h` (SHA-256 `17832c21b7728a9571d12b03de6eb32d3af2f7153d7fb3c3b5d168289a8e89a4`), unchanged from the supplied SDK. Upstream: https://www.nexusmods.com/skyrimspecialedition/mods/120352 . The header contains the public `SKSEMenuFramework`/`ImGuiMCP` declarations. It is an external build input that retains its own notices; it is not original project material. The plugin loads the framework only when it is present at runtime. No reference-plugin DLLs, scripts, animations or other source files are bundled.

## Pose references

The original project identifies EVG Conditional Idles, Player Cold (mt_idle) as the reference for the folded-arm pose in `src/RPAHand.h`. The open-hand rotations in `src/RPAFingers.h` use the reference pose from `skeleton.hkx`. Those projects and assets remain the property of their respective authors. This repository includes numeric pose parameters and contains no HKX or NIF files. No permissions for third-party material are granted by this project's license.
