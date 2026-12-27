# Tourist Trophy R-Spec 0.1.1

This patch fixes an Android issue that could hold the game at 30 fps with a higher target selected. You can now choose **90 fps** or **120 fps** in **Settings → Display → Frame rate target** when your display offers the matching refresh rate at its current resolution.

The R-Spec Menu shortcut on the title screen now shows your mapped Select button when a controller is active.

## Android frame rates

- With **Automatic** thermal control, **Unlimited** uses the fastest refresh rate the display supports. For example, a 144 Hz screen gets a 144 fps ceiling even if Android starts the game at 60 Hz.
- When the device heats up, Automatic can lower high targets to 60 fps and raise them again as it cools. Choosing 30 or 60 fps keeps that target.
- For uncapped rendering, choose **Unlimited**, turn **Thermal control** off and set **VSync** to **Lowest input delay**. Android can still limit performance.

Bring your own *Tourist Trophy* ISO or CHD. US 1.00, Europe 1.00 and Japan 1.02 are supported. No game data or BIOS is included.

The macOS download is for Apple Silicon and is ad-hoc signed. It has not been notarized.

[Player guide](https://github.com/sxdot/GT4-revisited/blob/v0.1.1/docs/GAME.md) · [Online battle](https://github.com/sxdot/GT4-revisited/blob/v0.1.1/docs/ONLINE.md) · [Save editor](https://github.com/sxdot/GT4-revisited/blob/v0.1.1/docs/SAVE_EDITOR.md)
