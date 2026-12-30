# Native desktop application

<img src="resources/app-icon.svg" width="56" height="56" alt="Application icon">

From this directory run

```sh
hapanta test workspace.hap
hapanta run .
```

Run in a desktop session on Windows, Linux with X11 or XWayland and Xft, or macOS with AppKit. On Windows, the title bar and taskbar show the [Hapanta icon](resources/app-icon.svg) embedded by [package.hap](package.hap). Replace this project mark with your own square SVG with a viewBox before distributing the app unless you have separate permission to use it. For a portable icon, replace `env.resources.icon` in [main.hap](main.hap) with a square RGBA8 array shaped `side‿side‿4`, from 1 to 512 pixels per side. You can then remove the SVG resource entry from [package.hap](package.hap).

The application requests a centered window. Set its title, size and `centered` flag in [main.hap](main.hap). Add destinations in [state/navigation.hap](state/navigation.hap), choose palettes in [state/appearance.hap](state/appearance.hap) and compose screens in [views](views/shell.hap). Press Ctrl+B to hide or reopen the navigation panel. After reopening it, press Shift+Tab twice to return to the dark mode switch. The workspace supplies the native window. [Tests](tests.hap) use `std.dev.test.WithWindow` to exercise the same application without opening a window.

## Check views and build for debugging

```sh
hapanta build --target check-views
hapanta build --target build-debug
```

`check-views` checks the [views](views/shell.hap) and their [state](state/navigation.hap) without compiling the application entry or loading its icon. Use it while editing a screen.

`build-debug` runs the headless tests first. If they pass, it builds the application with debug checkpoints and embeds the icon. The executable is `.hapanta/build-debug/main` (`main.exe` on Windows). The task leaves the window closed and keeps your release build separate.

Use `hapanta build --list` to see the available tasks and profiles.
