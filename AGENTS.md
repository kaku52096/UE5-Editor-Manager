# ExtendEditor

## Automatic C++ build

- After changing C++ sources, headers, module rules (`*.Build.cs`) or target rules (`*.Target.cs`) in this project's Source or Plugins directories, build once after the related edits are complete and before reporting success. Include new and untracked files. Skip tasks that only change documentation, assets, Python or other non-C++ files.
- If the user explicitly asks to skip compilation (for example, “不用编译” or “不需要编译”), do not run any build command. This takes precedence over the automatic build rule.
- From the repository root, run the following in the background via the Windows host shell. The Codex Windows sandbox hides the editor process, so use the tool's `require_escalated` permission for this specific command when sandboxed. If host execution is unavailable, report the blocked check and do not build. Collect the output and exit code before finishing the task.

  ```powershell
  pwsh -NoProfile -NonInteractive -File ./Scripts/build_editor.ps1
  ```

- The script opens ExtendEditor after a successful build. Pass `-NoLaunch` when the user wants only a build or asks to keep the editor closed. Report launch failures separately from build failures and do not rebuild solely to retry a launch.
- The script checks for running UE Editor processes before building and again before launching. If it prints `BUILD SKIPPED`, report the skip and stop building for this task. `LAUNCH SKIPPED` means the build succeeded and an editor is already running. Do not close the editor, trigger Live Coding, wait for it to close, or use Computer Use or Visual Studio to build.
- On a build failure, inspect the first actionable error in the output or the reported log under `Saved/BuildLogs/`. Fix the cause within the task scope, then run the same script again. Repeat while making progress. Do not retry unchanged failures, discard unrelated user edits, or weaken checks to get a passing result. If blocked by the environment or unrelated code, report the blocker and log path.
- Report the final result (succeeded, skipped with reason, or failed). A skip is not a successful build. A successful build does not verify editor behavior.
