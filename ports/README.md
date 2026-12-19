# Overlay ports

`commonlibsse-ng/` contains the exact validated probe recipe and port manifest. Keep both files unchanged for matching ABI inputs and cache reuse. `../sources/lock.json` records the pinned source archives and SHA512 checksums. The project-level `vcpkg-configuration.json` selects this overlay. No import step is required.
