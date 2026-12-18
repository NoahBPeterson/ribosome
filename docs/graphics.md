# Graphics settings

`plugins/graphics.dll` ships with Ribosome. Each of its parts has its own setting, on the options screen's
**Image quality** tab (Settings, in the game) and in `ribosome.ini`'s `[graphics]` section, and each can be set
back to the game's own behaviour. The Mods tab turns the whole plugin off.

| Setting (`ribosome.ini`) | What it changes | The game's own |
| --- | --- | --- |
| Render scale (`supersample`) | supersampling: the scene drawn at 2x to 4x the resolution, then scaled down | 1x |
| Anti-aliasing (`antialiasing`) | FXAA or SMAA on the edges | Off |
| Sharpening (`sharpening`) | sharpening after anti-aliasing | Off |
| Creation textures (`creation_textures`) | the size of a baked creation's painted skin: 256 to 2048 | 256 |
| Creation skin (`creation_skin`) | how fine a baked creation's body mesh is | Spore's |
| Screen mode, on the Graphics tab (`borderless`) | adds Borderless to Full Screen and Windowed | Full Screen or Windowed |
| High-resolution screens (`hidpi`) | in a window at 200% or 300% display scale, or on a Mac's Retina screen ([with CrossOver](install.md#wine-crossover-and-proton)): every screen pixel drawn, the menus at their usual size | the system stretches the game |

Ctrl+Shift+S saves a screenshot of the 3D scene at the render scale, in `Pictures\Spore`.

With `[graphics] hotkeys=1`, debug keys for modders: Ctrl+Shift+W shows the creatures as wireframe (to see how
fine their skin is), Ctrl+Shift+X the game's own picture, Ctrl+Shift+A cycles anti-aliasing and Ctrl+Shift+D
measures what it changes.
