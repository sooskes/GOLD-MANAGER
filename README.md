# Goma dashboard style preview

A visual-only desktop mockup for a gold-store daily sales and purchases dashboard. It uses SFML 3 and TGUI 1.13. Dashboard values and activity start empty rather than showing fabricated figures. Persian and bright mode are the defaults when no saved preferences exist. Open **Settings** to switch language, theme, or display mode; these choices are stored in `%APPDATA%\Goma\settings.ini` and restored the next time the app opens.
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

The app window is titled **GOMA**. On Windows, launching it again restores or foregrounds the existing window instead of opening a second instance.

The melted gold bar cutting page takes the source weight, length, end heights, source purity, and one or more desired-piece weights. All linear dimensions and cut distances are entered and displayed in `mm`. There is no width input: for a bar with constant width, width cancels when finding the fraction of total weight along its length, so it does not change the cut positions. Source purity defaults to 750 and accepts whole-number values from 1 to 999. Requested weights are treated as 750-equivalent targets: the source mass to cut is `target weight × 750 ÷ source purity`, so a purity of 750 preserves the previous calculation. Enter the first target weight, then use **Add another bar** to append a semicolon and enter each additional weight. The calculator places one straight cut per desired piece, measuring cumulative positions along the original bar from End A; the unrequested remainder stays at End B. Results show both the 750-equivalent target and the source mass to cut, and are paged in groups of three cuts with distances from both ends shown in `mm`. The top and side views emphasize the cuts on the current page and keep other cut lines subdued. Distance labels sit beside the top view, aligned with their arrows, and source-piece weights appear on their corresponding side-profile sections when they fit without crossing segment boundaries. The color-key markers are aligned beside their legend labels. The model assumes uniform density, constant width, and a linear height change; it rejects a converted source-weight total that leaves no remainder and ignores saw kerf, so weigh the pieces afterward. The **Register Document** (`ثبت سند`), Transactions, Inventory, and Reports pages currently contain only their section heading and an empty placeholder for future features. Other navigation controls remain visual previews; no transactions are saved. The **Exit** button below Settings closes the application.
