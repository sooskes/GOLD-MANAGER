# Goma dashboard style preview

A visual-only desktop mockup for a gold-store daily sales and purchases dashboard. It uses SFML 3 and TGUI 1.13. Dashboard values and activity start empty rather than showing fabricated figures. Persian and bright mode are selected by default. Open **Settings** to switch between Persian and English or bright and dark themes; changes are preview-only and are not saved.
The display setting can switch to borderless fullscreen at the desktop resolution; **F11** toggles fullscreen and **Escape** returns to the windowed mode. The layout maps its design coordinates to the current window's pixel dimensions on resize and rasterizes text at the active display scale.

## Build

In this workspace, press **Ctrl+Shift+B** to build with the installed MinGW compiler, or select **Run Goma** from the VS Code task list to build and launch it. Both build configurations create a Windows GUI application, so no extra console window opens.

`.vscode/tasks.json` is optional and only provides the VS Code build/run shortcuts; it is not needed to run the app. Keep `CMakeLists.txt` if you want to configure/build with CMake; it describes the project and its SFML/TGUI dependencies.

Install SFML 3, TGUI 1.13 built with its SFML-Graphics backend, and CMake. Then configure with the folders containing each library's CMake package:

```powershell
cmake -S . -B build -DCMAKE_PREFIX_PATH="C:\path\to\SFML-3.1.0;C:\path\to\TGUI-1.13"
cmake --build build --config Release
.\build\Release\goma.exe
```

The libraries' `bin` folders must be available on `PATH` when launching the app, or their runtime DLLs must be placed beside the executable.

On Windows, Persian labels are shaped and rasterized by the native GDI text renderer with right-to-left reading enabled, then displayed as SFML textures. Persian text uses a slightly larger raster size and medium weight for readability. It uses the system Tahoma font; no font file is copied into the project. TGUI continues to handle the widgets and their interaction.

Navigation controls are visual previews only. No transactions are saved. The **Exit** button below Settings closes the application.
