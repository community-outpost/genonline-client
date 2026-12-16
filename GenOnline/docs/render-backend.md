# Render backend

Generals Online renders through Direct3D 9Ex by default. The engine still issues Direct3D 8 calls, and a translation layer
linked into the game turns them into Direct3D 9Ex calls. The layer is based on [d3d8to9](https://github.com/crosire/d3d8to9)
(BSD 2-Clause) and lives in `GenOnline/thirdparty/d3d8to9`.

## Settings

The keys live in the `render` object of `%LOCALAPPDATA%\genonline\settings.client.json`, next to `limit_framerate`,
`fps_limit` and `adaptive_quality`. `backend` is read once at startup, so a change needs a restart. The Display mode and Aspect ratio of the
Options menu write `fullscreen_mode`, `borderless_aspect` and `display.windowed` and switch the running game between fullscreen, windowed
and borderless windowed without a restart.

| Key | Values | Default | Effect |
| --- | --- | --- | --- |
| `render.backend` | `"d3d9ex"`, `"d3d8"`, `"bgfx"` | `"d3d9ex"` | `d3d9ex` uses the linked translation layer. `d3d8` loads the system `d3d8.dll` as the retail game does. `bgfx` uses the bgfx renderer of a bgfx build. |
| `render.fullscreen_mode` | `"borderless"`, `"exclusive"` | `"borderless"` | `borderless` shows fullscreen as a borderless window over the monitor. `exclusive` switches the display mode. Borderless is supported on `d3d9ex` (Windows) and `bgfx` (Windows, macOS, Linux); `d3d8` always runs exclusive fullscreen. |
| `render.borderless_aspect` | `"desktop"`, `"4:3"`, `"16:9"`, `"16:10"`, `"21:9"` | `"desktop"` | `desktop` fills the desktop at its native resolution. Other aspect ratios render at the largest native-pixel resolution of that shape that fits the desktop and pillarbox or letterbox it centered with black bars (supported on `d3d9ex` and `bgfx`). |

An unknown value falls back to the default and the next save writes the default back. Windowed mode (`-win`) is not affected
by `fullscreen_mode` or `borderless_aspect`.

Every build knows every `backend` value, but a build runs only the backends it has. The Direct3D builds have `d3d9ex` and
`d3d8`, a bgfx build has `bgfx`. A build without the stored backend runs its own (`d3d9ex` in a Direct3D build, `bgfx` in a
bgfx build) for that session, logs one `[Settings]` line, and saves the stored value back unchanged. So the Generals game
never resets a `bgfx` value that the Zero Hour game uses.

## Renderer option

The Renderer row on the Display page of the Options menu lists Direct3D 9Ex and bgfx, as far as the running build
has them, and writes `render.backend`. A build with one backend shows it disabled. A change applies at the next start.
The row does not offer Direct3D 8, because the system runtime fails to start on many machines. A `d3d8` value set by
hand still works and shows in the row while it runs.

After a change the game asks to restart when the launcher passed `{"launcher":{"relaunch":true}}` in its `-settings`
overlay and no match is running. Yes quits the game with exit code `0x474F` (18255), and the launcher starts it again.
Without that key, or in a match, the game tells the player to start it again by hand. `launcher.relaunch` is read only
from a `-settings` overlay and never saved.

```json
{
  "render": {
    "backend": "d3d9ex",
    "fullscreen_mode": "borderless",
    "borderless_aspect": "desktop"
  }
}
```

## Borderless fullscreen

- The window covers the monitor it is on and the display mode does not change, so alt tab does not lose the device.
- On Windows D3D9Ex, the swap chain uses the flip model (`D3DSWAPEFFECT_FLIPEX`) at the desktop resolution with two back buffers and one queued frame. On `bgfx` (Windows, macOS, Linux), the swap chain stays at the full desktop/window size while the scene and UI render into a centered content rect.
- On Windows D3D9Ex, a window that is minimized, or without focus for a second, presents through a composed swap chain instead, so a
  variable refresh rate monitor does not run the desktop at the frame rate of the game. Focus brings the flip model back.
- When `borderless_aspect` differs from the desktop aspect ratio (for example `16:9` on a `32:9` display), the game renders at the largest native-pixel resolution of that aspect ratio (`3840×2160` on `7680×2160`) into an offscreen target and presents it centered onto the swap chain with black pillarbox or letterbox bars. Mouse coordinates and cursor capture map strictly to the active centered viewport.
- Multisampling (`AntiAliasing`) and viewport-scoped brightness gamma apply only to the active game viewport so pillarbox/letterbox bars remain pure black.

## Translation layer notes

- Direct3D 9Ex has no managed pool. Managed textures get a device texture and a system memory copy that every lock reads
  and writes, and an unlock copies the changed level to the device. Managed vertex and index buffers become default pool
  buffers.
- Pixel shaders pass to Direct3D 9 unchanged. A shader the Direct3D 9 validator rejects fails to create, and the engine
  falls back to its fixed function path.
- `vs_1_1` vertex shaders get `dcl` instructions from their Direct3D 8 declaration, using the documented register mapping.
- The layer does not use D3DX.
- The Brightness ramp never reaches the hardware. Windows drops a hardware gamma ramp for a windowed swap chain and for
  exclusive fullscreen that runs through the compositor, so the layer draws the ramp over the back buffer with a pixel
  shader before each present, in every display mode including Windowed. Only the game picture changes, never the
  desktop. The layer reports fullscreen gamma support to the engine so the engine never sets the gamma ramp of the
  desktop instead. It needs pixel shader 2.0. The `d3d8` backend keeps the retail behaviour.
- `SetLOD` on a managed texture creates its device copy again without the skipped top levels, so a lower texture quality
  saves video memory as the Direct3D 8 managed pool did. The system memory copy keeps every level.
- A lock that fails hands out scratch memory with the error, because the engine writes through the lock pointer without
  checking the result.

## Failures

- When the D3D9Ex device cannot be created, or the Direct3D 9 runtime is missing, the game falls back to the system
  `d3d8.dll` for that session and logs why. The fallback is not saved, so the next start tries D3D9Ex again.
- A removed or hung device cannot be reset. The game stops rendering, shows a message and quits.

## Release log

Lines that start with `[RENDER]` in `%LOCALAPPDATA%\genonline\logs\genonline_zerohour.log` (or `genonline_generals.log`):

- At device creation: the backend, whether it fell back, the adapter, driver and version, vendor and device id, the
  texture memory the device reports, the swap effect, and for D3D9Ex the dedicated and shared memory from DXGI.
- Every failed device creation or reset, texture or buffer creation, lock, surface upload and copy, with the HRESULT,
  format, pool asked for and pool used, usage, size and levels.
- Every texture that shows the missing texture instead, by name.

Repeated failures of one kind are logged for the first 32 and then every 256th.
