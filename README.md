# UE5 Editor Manager

[English](#english) · [简体中文](#简体中文)

## English

SuperManager is an Unreal Engine 5 editor plugin for batch asset operations, unused asset and empty folder cleanup, and browsing assets in a dockable panel. This repository includes the plugin and a UE 5.7 C++ project for trying it out.

### Features

- **Asset actions** in the Content Browser duplicate selected assets, apply naming prefixes, check selected assets for cleanup, and fix selected redirectors.
- **Delete Unused Assets** checks selected folders and their subfolders. It fixes redirectors in that scope before checking references, then shows Unreal's native deletion confirmation for eligible assets.
- **Delete Empty Folders** cleans up empty subfolders after confirmation and keeps the selected folders themselves.
- **Advance Deletion** opens a dockable Slate tab that lists asset paths from the selected folders and their subfolders.

### Getting started

1. Install Unreal Engine 5.7 and Visual Studio 2022 with the **Game development with C++** workload.
2. Right-click `ExtendEditor.uproject` and choose **Generate Visual Studio project files**.
3. Open `ExtendEditor.sln`, select **Development Editor** and **Win64**, and build the `ExtendEditor` project.
4. Open `ExtendEditor.uproject`. Enable **SuperManager** in **Edit → Plugins** if needed.
5. In the Content Browser, right-click a folder to open **Advance Deletion** or run a cleanup action. Select assets and open **Scripted Actions** to use the asset actions.

Use the included `ToolTestMap` to try the tools on sample content. Folder cleanup may save packages that reference redirectors before the asset deletion confirmation appears. Review the candidates in Unreal's confirmation window before deleting them.

### Project layout

- `Plugins/SuperManager/` holds the editor plugin, including its source code and assets.
- `Content/` holds the example map and assets.
- `Config/` holds the shared Unreal Engine project defaults.
- `.clang-format` defines the shared C++ formatting rules.

You can keep a local `.clangd` file for language server settings and a local `.vsconfig` file for your Visual Studio component selection. Git ignores both files.

## 简体中文

SuperManager 是一个 Unreal Engine 5 编辑器插件，用于批量处理资产、清理未使用的资产和空文件夹，以及在可停靠面板中浏览资产。本仓库包含插件源码和一个可供试用的 UE 5.7 C++ 示例项目。

### 功能

- **资产操作**通过内容浏览器的右键菜单批量复制选中的资产、添加命名前缀、检查未使用的资产，以及修复选中的重定向器。
- **Delete Unused Assets** 检查选中的文件夹及其子目录。它先修复范围内的重定向器，再检查资产引用，并通过 UE 原生窗口确认删除符合条件的资产。
- **Delete Empty Folders** 在确认后清理空子目录，保留选中的文件夹本身。
- **Advance Deletion** 打开一个可停靠的 Slate 标签页，列出选中文件夹及其子目录中的资产路径。

### 快速开始

1. 安装 Unreal Engine 5.7 和 Visual Studio 2022，并在 Visual Studio 安装程序中选择 **使用 C++ 的游戏开发** 工作负载。
2. 右键点击 `ExtendEditor.uproject`，选择 **Generate Visual Studio project files**。
3. 打开 `ExtendEditor.sln`，选择 **Development Editor** 和 **Win64**，然后构建 `ExtendEditor` 项目。
4. 打开 `ExtendEditor.uproject`。如有需要，在 **Edit → Plugins** 中启用 **SuperManager**。
5. 在内容浏览器中右键点击文件夹，即可打开 **Advance Deletion** 或运行清理操作。选中资产后，可从 **Scripted Actions** 使用资产操作。

可以打开示例地图 `ToolTestMap` 试用这些工具。文件夹清理可能在资产删除确认出现前，就保存引用了重定向器的包。确认删除前请核对 UE 窗口列出的候选资产。

### 项目结构

- `Plugins/SuperManager/` 存放编辑器插件的源码和资产。
- `Content/` 存放示例地图和资产。
- `Config/` 存放共享的 Unreal Engine 项目默认配置。
- `.clang-format` 定义共享的 C++ 格式规则。

可以在本地使用 `.clangd` 配置语言服务器，使用 `.vsconfig` 记录 Visual Studio 组件选择。Git 会忽略这两个文件。
