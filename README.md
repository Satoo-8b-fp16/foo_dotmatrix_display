# foo_dotmatrix_display

A native foobar2000 Default UI (DUI) panel that displays the currently playing track as an LED dot-matrix message.

## Current target

- foobar2000 **2.24.1 x86 (32-bit)**
- Windows
- Default User Interface (DUI)
- Visual Studio 2022, Win32 configuration

## First milestone

The initial implementation provides:

- Current-track metadata through foobar2000 title formatting: `%artist% - %title%`
- A binary, hard-edged glyph mask: each source pixel maps to an on/off dot, with nearest-neighbour scaling only
- Explicit font sizes target the exact visible glyph height in dot rows
- Horizontal scrolling for text wider than the panel
- Optional vertical mode that rotates the completed display image 90 degrees clockwise; the existing renderer and text layout are unchanged
- A right-click **Force scrolling** toggle, stored in the UI element configuration
- Colors inherited from the foobar2000 DUI theme

The panel size is controlled by the foobar2000 Default UI layout and can be changed by dragging its edges or splitters. The settings dialog does not impose a fixed width or height.

## SDK setup

1. Download the official foobar2000 SDK archive. The recommended baseline for this target is **2025-03-07**.
2. Extract the SDK so the following paths exist:

   `lib\foobar2000_sdk\foobar2000\SDK\foobar2000_SDK.vcxproj`

   `lib\foobar2000_sdk\foobar2000\helpers\foobar2000_sdk_helpers.vcxproj`

   `lib\foobar2000_sdk\pfc\pfc.vcxproj`

   `lib\foobar2000_sdk\libPPUI\libPPUI.vcxproj`

3. Open `foo_dotmatrix_display.sln` in Visual Studio 2022.
4. Select **Release** and **Win32**.
5. Build the solution. The component DLL is written to `out\Release\foo_dotmatrix_display.dll`.

The SDK is not committed to this repository. The placeholder file in `lib\foobar2000_sdk` documents where it belongs.

## Installing

Copy `foo_dotmatrix_display.dll` into foobar2000's 32-bit components directory, or use **Preferences → Components → Install...** after packaging it as a `.fb2k-component`.

To add the panel, enter DUI layout editing mode and add **LED Dot Matrix Display** from the available UI elements.

## Notes

This source has been authored for the x86 target but has not yet been compiled with MSVC or tested inside foobar2000. The first test should be a Release/Win32 build against the recommended SDK; report any compiler errors and we can correct them against your installed SDK.


## GitHub Actions build

The workflow at `.github/workflows/build.yml` builds the **Release | Win32** component on a Windows Server 2022 GitHub-hosted runner.

It downloads the official foobar2000 SDK **2025-03-07**, verifies its SHA-256 checksum, builds the Visual Studio solution, and packages the output.

The workflow runs on pushes, pull requests targeting `main`, and manual dispatches. When it succeeds, open the run under the repository's **Actions** tab and download the `foo_dotmatrix_display-win32` artifact. It contains:

- `foo_dotmatrix_display.fb2k-component` — install this in foobar2000.
- `foo_dotmatrix_display.dll` — the unpackaged component DLL.

The SDK is downloaded during the workflow and is not committed to this repository.
