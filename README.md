# 🍺 BEER v0.1 — Native Xbox Series X|S Compatibility Layer for PC

[![Version](https://shields.io)](#)
[![C++20](https://shields.io)](https://isocpp.org)
[![Platform](https://shields.io)](https://microsoft.com)
[![DirectX 12](https://shields.io)](https://microsoft.com)


**BEER** is an ultra-lightweight, single-file C++20 native translation shim engineered to execute **Xbox One** and **Xbox Series X|S** (`Era OS` / `GDK`) binaries directly on Windows PCs at **100% native hardware speed**—with zero CPU emulation overhead.

> **Disclaimer:** BEER is designed strictly for running legally owned, unencrypted Xbox GDK/PE game builds and homebrew software on PC. It does not bypass DRM or decrypt console packages.

---

## ⚡ Key Features

* **Single-File Monolithic Core:** Compiles into a single ultra-lightweight native DLL with zero external dependencies.
* **Self-Deploying Xbox Shim:** Drop `kernelx.dll` into the game's root folder—BEER automatically provisions missing console libraries (`d3d12_x.dll`, `xg.dll`, `xgameplatform.dll`, `dstorage_x.dll`).
* **Zero-Stutter PSO Shader Disk Cache:** Hooks Graphics and Compute PSO creation on `ID3D12Device` to compile shaders in real time and persist GPU pipeline blobs to `beer_shaders.cache`.
* **DirectX 12.X -> PC D3D12 Bridge:** Translates console GPU calls, cache flushes, and texture layouts directly to native WDDM DirectX 12.
* **Plug-and-Play Keyboard & Mouse -> XInput:** Automatically maps `WASD`, mouse movement, and action buttons to `XINPUT_STATE` when no gamepad is connected.

---

## 🛠️ Building from Source

### MinGW-w64 (g++)
```bash
g++ -O3 -std=c++20 -shared -s -static-libgcc -static-libstdc++ Beer.cpp -o kernelx.dll -ld3d12 -ldxgi -lxinput -luser32
```

### MSVC (x64 Native Tools)
```bat
cl /O2 /GL /GS- /std:c++20 /LD Beer.cpp /Fe:kernelx.dll /link /LTCG d3d12.lib dxgi.lib xinput.lib user32.lib
```

---

## 🚀 Usage

1. Download `kernelx.dll` from **Releases** (or build from source).
2. Place `kernelx.dll` inside your game's root executable directory.
3. Launch the game. BEER will automatically deploy required shims and generate `beer_shaders.cache` on first boot.

### Default Keyboard & Mouse Mapping (Auto-Active without Gamepad)

| PC Input | Xbox Series X\|S |
| :--- | :--- |
| `W A S D` | Left Stick |
| `Mouse Move` | Right Stick |
| `Space` / `E` / `R` / `Q` | `A` / `X` / `B` / `Y` |
| `Left Click` / `Shift` | Right Trigger (`RT`) |
| `Right Click` | Left Trigger (`LT`) |

---

## 🤝 Contributing

Contributions and additional `kernelx` / `d3d12_x` API stub implementations are welcome. Open a Pull Request to expand compatibility!
