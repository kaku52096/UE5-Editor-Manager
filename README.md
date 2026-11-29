# UE5 Editor Manager

SuperManager is an Unreal Engine 5 editor plugin for batch asset operations, unused asset and empty folder cleanup, and browsing assets in a dockable panel. This repository includes the plugin and a UE 5.7 C++ project for trying it out.

## Features

- **Asset actions** in the Content Browser duplicate selected assets, apply naming prefixes, check selected assets for cleanup, and fix selected redirectors.
- **Delete Unused Assets** checks selected folders and their subfolders. It fixes redirectors in that scope before checking references, then shows Unreal's native deletion confirmation for eligible assets.
- **Delete Empty Folders** cleans up empty subfolders after confirmation and keeps the selected folders themselves.
- **Advance Deletion** opens a dockable Slate tab that lists asset paths from the selected folders and their subfolders.

## Getting started

1. Install Unreal Engine 5.7 and Visual Studio 2022 with the **Game development with C++** workload.
2. Right-click `ExtendEditor.uproject` and choose **Generate Visual Studio project files**.
3. Open `ExtendEditor.sln`, select **Development Editor** and **Win64**, and build the `ExtendEditor` project.
4. Open `ExtendEditor.uproject`. Enable **SuperManager** in **Edit → Plugins** if needed.
5. In the Content Browser, right-click a folder to open **Advance Deletion** or run a cleanup action. Select assets and open **Scripted Actions** to use the asset actions.

Use the included `ToolTestMap` to try the tools on sample content. Folder cleanup may save packages that reference redirectors before the asset deletion confirmation appears. Review the candidates in Unreal's confirmation window before deleting them.

## Project layout

- `Plugins/SuperManager/` holds the editor plugin, including its source code and assets.
- `Content/` holds the example map and assets.
- `Config/` holds the shared Unreal Engine project defaults.
- `.clang-format` defines the shared C++ formatting rules.

You can keep a local `.clangd` file for language server settings and a local `.vsconfig` file for your Visual Studio component selection. Git ignores both files.
