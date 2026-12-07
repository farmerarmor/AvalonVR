# Third-party notices

The project MIT license applies to original AvalonVR code. It does not replace dependency licenses.

- **MinHook** by Tsuda Kageyu and contributors: BSD-style license in `vendor/minhook/LICENSE.txt`.
- **OpenXR SDK headers and static loader** by The Khronos Group and contributors: Apache License 2.0 in `vendor/openxr/LICENSE`; the loader also includes JsonCpp under `vendor/openxr/jsoncpp-LICENSE.txt`.
- **NVIDIA NVAPI headers and static library**: license notices in the headers and `vendor/nvapi/License.txt`; the bundled NVAPI library license is MIT. NVAPI's unused experimental shading features remain disabled by default.

The runtime package includes the corresponding license texts in `licenses/`. The source tree includes those files with its dependencies. No game executable, UnityPlayer/GameAssembly binary, NVIDIA DLSS library, game shader bytecode are distributed. The small bow-reticle cache included for the VR overlay reproduces the game's reticle artwork; game artwork and trademarks remain the property of their respective owners.
